// SPDX-License-Identifier: MIT
#include "atelie/arrange.h"

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <set>

namespace atelie {
constexpr float Marker = .25f;                              // a meia medida da caixa de quem não tem forma nenhuma
constexpr float FarGround = 1000;                           // metros: além disto, o chão sob o ponteiro já é quase o horizonte, e não se põe peça lá
constexpr int DeepFolders = 3, MostLooked = 5000;           // até onde se procuram cenas na pasta do projeto: pastas dentro de pastas, e arquivos olhados
constexpr size_t MostOffers = 32, MostLetters = 200;        // quantas peças prontas se oferecem, e o tamanho do nome que o comando aceita

Arrange::Arrange(Scene scene, std::string folder, std::string f, Read r, Cards cards) : library(folder), editor(std::move(scene), &library, f, std::move(cards)), file(std::move(f)), read(std::move(r)) { refresh(), find_offers(folder); }

static std::string field_of(std::string_view name) { return name == "giro" ? "lugar.giro" : "lugar.em"; }
static std::string in_quotes(const std::string& id) { return "\"" + id + "\""; }
static Value three(const std::array<double, 3>& n) { return Value(Vec3{float(n[0]), float(n[1]), float(n[2])}); }  // pelo float: 0,1 + 0,2 sai 0.3, e não 0.30000000000000004

std::array<double, 3> Arrange::numbers(const Piece& p, std::string_view name) const {
    std::array<double, 3> n{};
    const Value* v = p.find(field_of(name));
    if (const auto* list = v ? v->as<Value::Numbers>() : nullptr) for (size_t k = 0; k < std::min<size_t>(3, list->size()); k++) n[k] = (*list)[k];
    return n;
}
std::array<double, 3> Arrange::numbers(std::string_view name) const {
    const auto me = whole.pieces.find(chosen);
    return me == whole.pieces.end() ? std::array<double, 3>{} : numbers(me->second, name);
}

// ---- o que se vê ----
const Arrange::Shape* Arrange::shape(const std::string& id, const std::string& model) {
    const auto [at, fresh] = shapes.try_emplace(model);
    Shape& s = at->second;
    if (!fresh || !read) return s.ok ? &s : nullptr;
    std::string why;
    auto mesh = read(model, why);
    if (!mesh || mesh->points.empty()) { flaws.push_back({id, "malha.arquivo", model + ": " + (why.empty() ? "não deu para ler" : why)}); return nullptr; }
    s.mesh = std::move(*mesh), s.low = {INFINITY, INFINITY, INFINITY}, s.high = -s.low, s.ok = true;
    for (const Point& p : s.mesh.points) for (int k = 0; k < 3; k++) s.low[k] = std::min(s.low[k], p.p[k]), s.high[k] = std::max(s.high[k], p.p[k]);
    return &s;
}
void Arrange::refresh() {
    Flaws missing;
    whole = library.whole(editor.scene(), file, missing), grid = grid_of(editor.scene());
    std::erase_if(flaws, [](const Flaw& f) { return f.field != "malha.arquivo"; });  // o modelo que não abriu continua sem abrir; o resto se confere de novo
    flaws.insert(flaws.end(), missing.begin(), missing.end());
    if (!chosen.empty() && !whole.pieces.contains(chosen)) chosen.clear();
    std::set<std::string_view> holders;                     // quem tem peça dentro não ganha caixa de marca: o que se vê é o que está nela
    for (const auto& [id, p] : whole.pieces) if (!p.parent.empty()) holders.insert(p.parent);
    seen.clear();
    for (const auto& [id, p] : whole.pieces) {
        Target t{id, {}, {-Marker, -Marker, -Marker}, {Marker, Marker, Marker}, nullptr, true};
        const std::string model = p.text("malha.arquivo");
        const Value* size = p.find("colisao.medida");
        const auto* box = size ? size->as<Value::Numbers>() : nullptr;
        if (const Shape* s = model.empty() ? nullptr : shape(id, model)) t.mesh = &s->mesh, t.low = s->low, t.high = s->high, t.marker = false;
        else if (box && box->size() == 3 && std::min({(*box)[0], (*box)[1], (*box)[2]}) > 0) t.high = Vec3{float((*box)[0]), float((*box)[1]), float((*box)[2])} * .5f, t.low = -t.high, t.marker = false;
        else if (holders.contains(id) || p.original()) continue;
        seen.push_back(std::move(t));
    }
    place_all();
}
void Arrange::place_all() { for (Target& t : seen) t.place = whole.place(t.id); }
bool Arrange::look_at(const std::string& piece) {
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
    for (const Target& t : seen) if (piece.empty() || owner(t.id) == piece) for (int i = 0; i < 8; i++) {
        const Vec3 corner = t.place.apply({i & 1 ? t.high.x : t.low.x, i & 2 ? t.high.y : t.low.y, i & 4 ? t.high.z : t.low.z});
        for (int k = 0; k < 3; k++) low[k] = std::min(low[k], corner[k]), high[k] = std::max(high[k], corner[k]);
    }
    if (!(low.x <= high.x)) return false;
    sight.frame((low + high) * .5f, length(high - low) * .5f);
    return true;
}

// ---- o ponteiro ----
std::optional<Handles> Arrange::handles(Rect view) const {
    if (whole.flat || !editor.scene().pieces.contains(chosen)) return std::nullopt;  // só se move o que é desta cena, e não o de dentro de uma peça pronta
    return handles_for(whole, chosen, sight, view);
}
bool Arrange::tap(float x, float y, Rect view) {
    if (!view.has(x, y) || whole.flat) return false;
    if (const auto h = handles(view); h && h->at(sight, view, x, y) != Grip::None) return false;  // um clique na alça, sem arrastar, não troca a escolha
    const auto hit = pick(sight.ray(x, y, view), seen);
    std::string now = hit ? owner(seen[size_t(hit->target)].id) : std::string();
    if (now == chosen) return false;
    chosen = std::move(now);
    return true;
}
bool Arrange::drag(bool down, Vec2 from, Vec2 at, Rect view, bool pan, bool loose) {
    if (!down) {
        const bool changed = mode == Mode::Carrying && drop();
        mode = Mode::Idle, stuck.reset();
        return changed;
    }
    if (mode == Mode::Ignored) return false;
    if (mode == Mode::Idle) {                               // o arrasto começou: numa alça, leva a peça; fora dela, mexe a câmera
        refused.clear();
        if (!view.has(from.x, from.y) || whole.flat) { mode = Mode::Ignored; return false; }
        const auto h = handles(view);
        grip = h ? h->at(sight, view, from.x, from.y) : Grip::None;
        mode = grip == Grip::None ? Mode::Looking : Mode::Carrying, moved = false, last = from, sight_before = sight;
        if (h) held = *h, at_before = numbers("em"), turn_before = numbers("giro");
    }
    if (!moved && std::hypot(at.x - from.x, at.y - from.y) < slop) return false;
    moved = true;
    if (mode == Mode::Looking) {
        if (pan) sight.pan(at.x - last.x, at.y - last.y, view); else sight.orbit(at.x - last.x, at.y - last.y);
        last = at;
        return false;
    }
    Piece& piece = whole.pieces.at(chosen);
    const Ray start = sight.ray(from.x, from.y, view), now = sight.ray(at.x, at.y, view);
    const int k = axis_of(grip);
    auto place = at_before, turn = turn_before;
    stuck.reset();
    if (moves(grip)) {
        place[size_t(k)] += double(slide(start, now, held.origin, held.move[k]) / held.stretch[k]);
        if (!loose) place[size_t(k)] = grid.place(place[size_t(k)]);
    } else {
        turn[size_t(k)] += double(swing(start, now, held.origin, held.turn[k]));
        if (!loose) turn[size_t(k)] = grid.angle(turn[size_t(k)]);
    }
    const auto put = [&](const char* field, const std::array<double, 3>& to, const std::array<double, 3>& was) {  // o que não saiu do lugar fica como estava escrito
        const Value* written = editor.scene().pieces.at(chosen).find(field);
        if (to != was) piece.fields.insert_or_assign(field, three(to)); else if (written) piece.fields.insert_or_assign(field, *written); else piece.fields.erase(field);
    };
    put("lugar.em", place, at_before), put("lugar.giro", turn, turn_before);
    if (moves(grip) && !loose && (stuck = join(whole, chosen, reach))) {
        piece.fields.insert_or_assign("lugar.em", stuck->at);
        if (stuck->turn) piece.fields.insert_or_assign("lugar.giro", *stuck->turn);
    }
    place_all();
    return false;
}
bool Arrange::drop() {
    const Piece &now = whole.pieces.at(chosen), &was = editor.scene().pieces.at(chosen);
    std::vector<std::string> lines;
    for (const auto& [command, parameter, field] : {std::tuple{"mover", "em", "lugar.em"}, {"girar", "giro", "lugar.giro"}}) {
        const Value *a = now.find(field), *b = was.find(field);
        if (a && (!b || *a != *b)) lines.push_back(std::string(command) + " peca=" + in_quotes(chosen) + " " + parameter + "=" + a->write());
    }
    if (lines.empty()) return false;
    const Answer a = apply(lines);                          // recusado, a peça volta para onde estava, e o motivo fica para quem mostra
    if (!a.ok) refused = a.said;
    return a.ok;
}
void Arrange::cancel() {
    if (mode == Mode::Looking) sight = sight_before;
    if (mode == Mode::Carrying) refresh();                  // a cena de antes, sem o que o arrasto tinha mudado
    if (mode != Mode::Idle) mode = Mode::Ignored;
    stuck.reset();
}

// ---- criar, duplicar e apagar ----
void Arrange::find_offers(const std::string& folder) {
    offered = {{"Caixa", "", {1, 1, 1}}, {"Parede", "", {4, .25f, 3}, true}, {"Vazia", "", {}}};
    if (folder.empty()) return;
    namespace fs = std::filesystem;
    std::error_code wrong;
    std::vector<std::string> found;
    int looked = 0;
    for (fs::recursive_directory_iterator i(folder, fs::directory_options::skip_permission_denied, wrong), end; !wrong && i != end && looked < MostLooked; i.increment(wrong), looked++) {
        const std::string name = i->path().filename().string();
        if (i->is_directory(wrong)) { if (name.starts_with('.') || i.depth() >= DeepFolders) i.disable_recursion_pending(); }
        else if (name.ends_with(".cena.toml")) found.push_back(i->path().lexically_relative(folder).generic_string());
    }
    std::sort(found.begin(), found.end());                  // a ordem do disco muda de uma máquina para outra
    for (const std::string& path : found) {
        if (offered.size() >= MostOffers) break;
        if (path == file || !library.refuses(editor.scene(), file, path).empty()) continue;  // a que não se lê, a de outro tipo e a que traria esta cena para dentro dela mesma
        const std::string name = path.substr(path.rfind('/') + 1);
        offered.push_back({name.substr(0, name.size() - std::string_view(".cena.toml").size()), path, {}});
    }
}
std::optional<Vec3> Arrange::ground(float x, float y, Rect view) const {
    if (whole.flat || !view.has(x, y)) return std::nullopt;
    const Ray r = sight.ray(x, y, view);
    if (std::fabs(r.way.z) < 1e-4f) return std::nullopt;
    const float far = -r.from.z / r.way.z;                  // o chão é o plano de z = 0
    if (!(far > 0 && far <= FarGround)) return std::nullopt;
    const Vec3 p = r.at(far);
    return Vec3{float(grid.place(double(p.x))), float(grid.place(double(p.y))), 0};
}
// "Caixa", e depois "Caixa 2", "Caixa 3": o primeiro que nenhuma peça desta cena tem. A cópia de "Caixa 2" é "Caixa 3", e não "Caixa 2 2".
std::string Arrange::fresh_name(std::string like) const {
    const std::string given = like;
    size_t end = like.size();
    while (end > 0 && like[end - 1] >= '0' && like[end - 1] <= '9') end--;
    if (end < like.size() && end > 1 && like[end - 1] == ' ') like.resize(end - 1);
    std::set<std::string_view> taken;
    for (const auto& [id, p] : editor.scene().pieces) taken.insert(p.name);
    std::string name = like;
    for (int n = 2; taken.contains(name); n++) name = like + " " + std::to_string(n);
    const auto letters = std::count_if(name.begin(), name.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; });
    return size_t(letters) > MostLetters ? given : name;    // nome que o número deixaria comprido demais fica repetido: o comando aceita
}
std::string Arrange::create(size_t offer, float x, float y, Rect view) {
    if (offer >= offered.size()) return "não há isso para criar";
    if (whole.flat) return "a vista ainda não mostra cena 2D: não há chão em que pôr a peça";
    const auto spot = ground(x, y, view);
    if (!spot) return "aponte para o chão: ali é céu, ou longe demais";
    const Offer& o = offered[offer];
    const std::string name = fresh_name(o.label), id = editor.scene().new_id(name);
    const std::string common = " nome=" + Value(name).write() + " numero=" + in_quotes(id) + " em=" + Value(Vec3{spot->x, spot->y, o.size.z / 2}).write();  // a caixa fica em pé no chão
    std::vector<std::string> lines;
    const auto give = [&](const char* field, const Value& v) { lines.push_back("mudar peca=" + in_quotes(id) + " campo=\"" + field + "\" valor=" + v.write()); };
    if (!o.file.empty()) lines.push_back("usar arquivo=" + Value(o.file).write() + common);
    else lines.push_back("criar" + common);
    if (o.size.x > 0) give("colisao.medida", o.size);
    if (o.ends) give("encaixe.leste", Value::Numbers{double(o.size.x) / 2, 0, 0, 1, 0, 0}), give("encaixe.oeste", Value::Numbers{-double(o.size.x) / 2, 0, 0, -1, 0, 0});
    const Answer a = run(lines);                            // a peça, a forma e os pontos de encaixe entram juntos: um passo só
    if (!a.ok) return a.said;
    chosen = id;
    return "";
}
std::string Arrange::duplicate() {
    const auto me = editor.scene().pieces.find(chosen);
    if (me == editor.scene().pieces.end()) return "escolha uma peça primeiro";
    auto at = numbers(me->second, "em");
    at[0] += grid.step > 0 ? grid.step : .5;                // ao lado, para a nova não ficar escondida dentro da outra
    Value::Numbers place{at[0], at[1]};
    if (!whole.flat) place.push_back(at[2]);
    std::string line = "copiar peca=" + in_quotes(chosen) + " em=" + Value(place).write();
    if (!me->second.name.empty()) line += " nome=" + Value(fresh_name(me->second.name)).write();
    const Answer a = run({line});
    if (!a.ok) return a.said;
    chosen = a.said;
    return "";
}
std::string Arrange::erase() {
    if (chosen.empty()) return "escolha uma peça primeiro";
    const Answer a = run({"apagar peca=" + in_quotes(chosen)});  // o comando leva o que está nela, e recusa a de dentro de uma peça pronta
    return a.ok ? "" : a.said;
}

// ---- a lista das peças ----
// A ordem de quem lê: "Caixa 2" antes de "Caixa 10".
static bool reads_before(std::string_view a, std::string_view b) {
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    size_t i = 0, j = 0;
    while (i < a.size() && j < b.size()) {
        if (!digit(a[i]) || !digit(b[j])) { if (a[i] != b[j]) return a[i] < b[j]; i++, j++; continue; }
        size_t i_end = i, j_end = j;
        while (i_end < a.size() && digit(a[i_end])) i_end++;
        while (j_end < b.size() && digit(b[j_end])) j_end++;
        const std::string_view x = a.substr(i, i_end - i), y = b.substr(j, j_end - j);
        if (x.size() != y.size()) return x.size() < y.size();
        if (x != y) return x < y;
        i = i_end, j = j_end;
    }
    return a.size() - i < b.size() - j;
}
std::string Arrange::label(const std::string& id) const {
    const auto p = whole.pieces.find(id);
    return p == whole.pieces.end() || p->second.name.empty() ? id : p->second.name;
}
std::vector<Arrange::Row> Arrange::rows() const {
    const auto& pieces = editor.scene().pieces;
    std::map<std::string_view, std::vector<std::string_view>> inside;  // o que a peça pronta tem de diferente ("poste/lampada") não é peça desta cena
    for (const auto& [id, p] : pieces) if (id.find('/') == id.npos) inside[p.parent].push_back(id);
    const auto shown_as = [&](std::string_view id) -> std::string_view { const Piece& p = pieces.find(id)->second; return p.name.empty() ? id : std::string_view(p.name); };
    for (auto& [parent, list] : inside) std::sort(list.begin(), list.end(), [&](std::string_view a, std::string_view b) {
        const std::string_view x = shown_as(a), y = shown_as(b);
        return x != y ? reads_before(x, y) : a < b;         // com o mesmo nome, decide o número fixo, que não muda
    });
    std::vector<Row> out, next;
    const auto open = [&](std::string_view parent, int depth) { if (const auto in = inside.find(parent); in != inside.end()) for (auto i = in->second.rbegin(); i != in->second.rend(); ++i) next.push_back({std::string(*i), depth}); };
    open("", 0);
    while (!next.empty()) {
        Row row = std::move(next.back());
        next.pop_back();
        open(row.id, row.depth + 1), out.push_back(std::move(row));
    }
    return out;
}
bool Arrange::choose(const std::string& id) {
    if (id == chosen || (!id.empty() && !editor.scene().pieces.contains(id))) return false;
    if (mode == Mode::Carrying) cancel();                   // a peça que estava sendo levada volta para o lugar
    chosen = id;
    return true;
}

// ---- por número, e desfazer ----
Answer Arrange::apply(const std::vector<std::string>& lines) {
    const Scene before = editor.scene();
    Answer a = editor.run(lines);
    if (a.ok && !(editor.scene() == before)) changes++;
    refresh();
    return a;
}
Answer Arrange::run(const std::vector<std::string>& lines) {
    if (mode == Mode::Carrying) cancel();                   // o comando pode tirar a peça que está sendo levada: o arrasto não vale mais
    return apply(lines);
}
std::string Arrange::set(std::string_view name, int axis, std::string_view text) {
    if (!editor.scene().pieces.contains(chosen)) return "escolha uma peça primeiro";
    if (axis < 0 || axis > 2 || (name != "em" && name != "giro")) return "o número é de em ou de giro, em x, y ou z";
    std::string plain(text);
    std::erase_if(plain, [](char c) { return c == ' ' || c == '\t'; });
    std::replace(plain.begin(), plain.end(), ',', '.');
    if (plain.empty()) return "";                           // quem abriu o campo e não escreveu nada fica com o valor de antes
    const size_t sign = plain.starts_with('+') ? 1 : 0;
    double v = 0;
    const auto [end, problem] = std::from_chars(plain.data() + sign, plain.data() + plain.size(), v);
    if (problem != std::errc() || end != plain.data() + plain.size() || !std::isfinite(v)) return "não é um número: " + std::string(text);
    auto n = numbers(editor.scene().pieces.at(chosen), name);
    n[size_t(axis)] = v;
    const Answer a = run({std::string(name == "giro" ? "girar" : "mover") + " peca=" + in_quotes(chosen) + " " + std::string(name) + "=" + Value(Value::Numbers{n[0], n[1], n[2]}).write()});
    return a.ok ? "" : a.said;
}
bool Arrange::step(bool back, std::string* what) {
    cancel();
    const Scene before = editor.scene();
    std::string did = back ? editor.undo() : editor.redo();
    if (!(editor.scene() == before)) changes++, refresh();  // o passo pode ser só das fichas
    const bool any = !did.empty();
    if (what) *what = std::move(did);
    return any;
}
bool Arrange::undo(std::string* what) { return step(true, what); }
bool Arrange::redo(std::string* what) { return step(false, what); }
}  // namespace atelie
