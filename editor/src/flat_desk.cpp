// SPDX-License-Identifier: MIT
#include "atelie/flat_desk.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace atelie {
constexpr float Slop = 4, Knob = 26, KnobReach = 11, Tall = 17, Dot = 14;  // na unidade das letras: o que o ponteiro anda antes de valer, as alças e a linha de um nome
constexpr int Clear = 16;                                   // opacidade, de 0 a 255, abaixo da qual se clica através da imagem
constexpr size_t MostStacked = 12;                          // nomes um debaixo do outro no mesmo lugar; os outros se escolhem na lista das peças

static Vec2 flat(Vec3 v) { return {v.x, v.y}; }
static bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }
static Vec2 pair_of(const Piece& p, std::string_view field) {
    const Value* v = p.find(field);
    const auto* n = v ? v->as<Value::Numbers>() : nullptr;
    return n && n->size() == 2 ? Vec2{float((*n)[0]), float((*n)[1])} : Vec2{};
}
static bool within(const FlatDesk::Corners& c, Vec2 p) {     // dentro do quadrilátero: o ponto fica do mesmo lado das quatro beiras
    int side = 0;
    for (int i = 0; i < 4; i++) {
        const Vec2 a = c[size_t(i)], b = c[size_t((i + 1) % 4)];
        const float turn = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        side += turn > 0 ? 1 : turn < 0 ? -1 : 0;
    }
    return std::abs(side) >= 3;
}

FlatDesk::FlatDesk(Arrange& a, std::string folder, const std::string& file) : arrange(a) {
    Flaws flaws;
    if (auto read = Project::load(folder, flaws)) stage.project = std::move(*read);
    else if (std::error_code none; std::filesystem::exists(folder + "/projeto.toml", none)) for (const Flaw& f : flaws) stage.trouble("projeto.toml: " + f.say());
    of_project = stage.troubles;
    stage.home(std::move(folder), file), stage.check(a.shown());
    // Sem passo dito, a cena anda de meio em meio azulejo; sem mapa, de dez em dez centímetros.
    stage.dress(a.shown());
    const auto& floors = stage.grounds();
    a.set_flat_step(floors.empty() ? std::max(1.f, std::round(stage.project.points_per_metre / 10)) : std::max(1.f, float(std::min(floors[0].map->tiles.width, floors[0].map->tiles.height)) / 2));
}

// ---- o que se vê ----
void FlatDesk::show(const Scene* playing) {
    if (width < 1 || height < 1) return;
    const Scene& scene = playing ? *playing : seen();
    bool fresh = false;
    if (const auto now = std::chrono::steady_clock::now(); now - looked > std::chrono::milliseconds(500)) looked = now, fresh = stage.refresh();
    if (fresh) opened.clear();
    if (const size_t now = playing ? size_t(-1) : arrange.commands().changes(); fresh || reviewed != now) reviewed = now, stage.review(scene, of_project);
    stage.dress(scene), stage.sprites = Sprites(), stage.arrange_layers(scene);
    const int w = stage.project.width, h = stage.project.height;
    stage.aim(scene, w, h), game = stage.camera;
    if (!free) {
        eye = game.at, near = std::min({game.zoom, game.zoom * float(width) / float(w), game.zoom * float(height) / float(h)});
        if (game.whole() && near < game.zoom && near >= 1) near = std::floor(near);  // pixel art menor, mas ainda inteira
    }
    stage.camera.at = eye, stage.camera.zoom = near;
    rest_layers(), stage.put(scene, width, height), place_marks(scene);
}
// A paralaxe no repouso: cada camada fica onde a câmera do jogo a mostra ao começar, e quem monta passeia por cima disso como por um desenho parado.
// O deslocamento fecha em ponto inteiro da tela quando a câmera encaixa neles, para a vista sair igual ao jogo, ponto por ponto.
void FlatDesk::rest_layers() {
    const float z = stage.camera.zoom;
    const auto still = [&](float at, float follows) {
        const auto whole = [&](float v) { return std::floor(std::fma(z, v, .5f)); };
        return stage.camera.whole() ? (whole(at) - whole(at * follows)) / z : at * (1 - follows);
    };
    for (Layer& l : stage.sprites.layers) l.offset.x += still(game.at.x, l.parallax.x), l.offset.y += still(game.at.y, l.parallax.y), l.parallax = {1, 1}, l.from_map = false;
}
std::array<Vec2, 2> FlatDesk::game_frame() const {
    const Vec2 half{float(stage.project.width) / game.zoom / 2, float(stage.project.height) / game.zoom / 2};
    return {on_screen({game.at.x - half.x, game.at.y - half.y}), on_screen({game.at.x + half.x, game.at.y + half.y})};
}
void FlatDesk::place_marks(const Scene& scene) {
    tags.clear();
    if (!named) return;
    std::map<std::string, bool, std::less<>> visible;
    for (const Stage::Drawn& d : stage.drawn) visible[arrange.owner(d.piece)] = true;
    for (const Stage::Ground& g : stage.grounds()) visible[arrange.owner(g.piece)] = true;  // o mapa fora da tela também é desenho, e não marca
    std::map<std::pair<int, int>, size_t> stacked;
    for (const auto& [id, p] : scene.pieces) {
        if (id.find('/') != id.npos || visible.contains(id) || has_part(p, "camada.")) continue;  // a camada não fica em lugar nenhum: é na lista que se escolhe
        const Vec2 at = on_screen(flat(scene.place(id).at));
        const size_t row = stacked[{int(std::floor(at.x)), int(std::floor(at.y))}]++;
        if (row >= MostStacked) continue;
        const char* const kind = has_part(p, "camera.") ? "câmera" : has_part(p, "som.") || p.find("valor.musica") ? "som" : has_part(p, "evento.") || p.yes("corpo.sensor") ? "gatilho"
                                 : has_part(p, "script.") ? "script" : has_part(p, "imagem.") || has_part(p, "quadros.") ? "escondida" : "vazia";
        Mark m{id, (p.name.empty() ? id : p.name) + " (" + kind + ")", kind, at, {}};
        const float across = wide ? wide(m.text) : float(m.text.size()) * 7;
        m.box = {at.x - Dot / 2 * unit, at.y + (float(row) * Tall - Tall / 2) * unit, (Dot + 4 + across + 4) * unit, Tall * unit};
        tags.push_back(std::move(m));
    }
}
std::vector<FlatDesk::Corners> FlatDesk::outlines(const std::string& piece) const {
    std::vector<Corners> found;
    if (piece.empty()) return found;
    for (const Stage::Drawn& d : stage.drawn) if (!d.tiles && arrange.owner(d.piece) == piece && d.end - d.first == 1) {  // a que se repete enche a tela: não tem contorno
        const Sprite& s = stage.sprites.list[d.first];
        const float a = s.turn * 3.14159265f / 180, k = std::cos(a), t = std::sin(a);
        Corners c;
        for (int i = 0; i < 4; i++) {
            const float x = ((i == 1 || i == 2) - s.anchor.x) * s.size.x, y = ((i >= 2) - s.anchor.y) * s.size.y;
            c[size_t(i)] = stage.camera.to_screen({s.at.x + x * k - y * t, s.at.y + x * t + y * k}, stage.sprites.layers[size_t(s.layer)], width, height);
        }
        found.push_back(c);
    }
    for (const Stage::Ground& g : stage.grounds()) if (arrange.owner(g.piece) == piece && !g.bounds.empty()) {
        const float w = float(g.map->tiles.width), h = float(g.map->tiles.height), x0 = g.at.x + float(g.bounds.x0) * w, y0 = g.at.y + float(g.bounds.y0) * h, x1 = g.at.x + float(g.bounds.x1 + 1) * w, y1 = g.at.y + float(g.bounds.y1 + 1) * h;
        found.push_back({on_screen({x0, y0}), on_screen({x1, y0}), on_screen({x1, y1}), on_screen({x0, y1})});
    }
    const Scene& scene = seen();
    if (const auto p = scene.pieces.find(piece); p != scene.pieces.end()) for (const char* field : {"evento.tamanho", "corpo.medida"}) if (const Vec2 size = pair_of(p->second, field); size.x > 0 && size.y > 0) {
        const Affine a = scene.place(piece);
        const auto corner = [&](float x, float y) { return on_screen(flat(a.apply({x * size.x / 2, y * size.y / 2, 0}))); };
        found.push_back({corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)});
    }
    return found;
}
std::optional<Vec2> FlatDesk::knob() const {
    if (!arrange.scene().pieces.contains(arrange.chosen)) return std::nullopt;  // só se gira o que é desta cena
    for (const Stage::Ground& g : stage.grounds()) if (g.piece == arrange.chosen) return std::nullopt;  // o mapa não gira
    const Vec2 middle = pivot();
    float up = 0;
    for (const Corners& c : outlines(arrange.chosen)) for (const Vec2 p : c) up = std::max(up, std::hypot(p.x - middle.x, p.y - middle.y));
    up = std::min(up, .4f * float(std::min(width, height))) + Knob * unit;
    // Para cima da peça, no giro dela: a mão que a leva leva o botão junto.
    const Affine a = seen().place(arrange.chosen);
    const float turn = std::atan2(a.x.y, a.x.x);
    return Vec2{middle.x + std::sin(turn) * up, middle.y - std::cos(turn) * up};
}
std::vector<FlatDesk::Line> FlatDesk::grid_lines() const {
    std::vector<Line> lines;
    double step = arrange.grid.step;
    if ((!grid && mode != Moving) || step <= 0) return lines;
    while (step * double(near) < 8) step *= 2;
    const Vec2 low = in_scene({0, 0}), high = in_scene({float(width), float(height)});
    for (const bool upright : {true, false}) {
        const double from = double(upright ? low.x : low.y), to = double(upright ? high.x : high.y);
        for (double k = std::ceil(from / step); k * step <= to; k++) {
            const Vec2 p = on_screen({float(k * step), float(k * step)});
            lines.push_back({upright ? p.x : p.y, upright, std::fmod(k, 2) == 0});
        }
    }
    return lines;
}

// ---- a câmera ----
void FlatDesk::pan(Vec2 by) {
    if (by.x == 0 && by.y == 0) return;
    free = true, eye.x -= by.x / near, eye.y -= by.y / near, stage.camera.at = eye;
}
void FlatDesk::zoom(int by, Vec2 around) {
    if (!by) return;
    const Vec2 from_middle{around.x - float(width / 2), around.y - float(height / 2)};
    pan({-from_middle.x, -from_middle.y}), free = true;     // o ponto vai para o meio, a vista se aproxima, e ele volta
    for (; by > 0; by--) { const auto next = std::upper_bound(Zooms.begin(), Zooms.end(), near * 1.001f); if (next != Zooms.end()) near = *next; }
    for (; by < 0; by++) { const auto next = std::lower_bound(Zooms.begin(), Zooms.end(), near * .999f); if (next != Zooms.begin()) near = *(next - 1); }
    stage.camera.zoom = near, pan(from_middle);
}
void FlatDesk::look_at() {
    std::vector<Vec2> points;
    const auto add = [&](const std::string& id) { for (const Corners& c : outlines(id)) for (const Vec2 p : c) points.push_back(in_scene(p)); points.push_back(place_of(id)); };
    if (!arrange.chosen.empty()) add(arrange.chosen);
    else {
        for (const Vec2 p : game_frame()) points.push_back(in_scene(p));
        for (const Stage::Ground& g : stage.grounds()) add(g.piece);
        for (const auto& [id, p] : seen().pieces) points.push_back(flat(seen().place(id).at));  // o lugar basta: o fundo é maior que a cena de propósito
    }
    Vec2 low = points[0], high = low;
    for (const Vec2 p : points) low = {std::min(low.x, p.x), std::min(low.y, p.y)}, high = {std::max(high.x, p.x), std::max(high.y, p.y)};
    const float room = arrange.chosen.empty() ? .92f : .5f, across = std::max(high.x - low.x, 1.f), down = std::max(high.y - low.y, 1.f);
    free = true, eye = {(low.x + high.x) / 2, (low.y + high.y) / 2}, near = Zooms[0];
    for (const float z : Zooms) if (z <= 8 && across * z <= float(width) * room && down * z <= float(height) * room) near = z;
}
Vec3 FlatDesk::spot(Vec2 pixel) const {
    const Vec2 at = in_scene(pixel);
    return {float(arrange.grid.place(double(at.x))), float(arrange.grid.place(double(at.y))), 0};
}

// ---- o ponteiro ----
bool FlatDesk::opaque(const Sprite& s, float u, float v) {
    const auto [at, fresh] = opened.try_emplace(s.image);
    if (fresh) if (const Stage::Picture& p = stage.pictures[size_t(s.image)]; p.width) {
        const auto bytes = load_file(stage.path(p.file));
        at->second = decode_image(bytes.data(), bytes.size(), 4);
    }
    const Pixels& image = at->second;
    if (image.data.empty()) return true;                    // a que não abriu aparece como um quadrado inteiro
    const Region r = s.region.w > 0 ? s.region : Region{0, 0, float(image.width), float(image.height)};
    const int x = std::clamp(int(r.x + (s.flip_x ? 1 - u : u) * r.w), 0, image.width - 1), y = std::clamp(int(r.y + (s.flip_y ? 1 - v : v) * r.h), 0, image.height - 1);
    return image.data[(size_t(y) * size_t(image.width) + size_t(x)) * 4 + 3] >= Clear;
}
bool FlatDesk::over_chosen(Vec2 at) const {
    if (!arrange.scene().pieces.contains(arrange.chosen)) return false;
    for (const Mark& m : tags) if (m.id == arrange.chosen && m.box.has(at.x, at.y)) return true;
    for (const Corners& c : outlines(arrange.chosen)) if (within(c, at)) return true;
    for (const Stage::Drawn& d : stage.drawn) if (arrange.owner(d.piece) == arrange.chosen && d.end - d.first > 1 && !d.tiles) return true;  // a que se repete enche a tela
    return false;
}
bool FlatDesk::tap(Vec2 at) {
    if (const auto k = knob(); k && std::hypot(k->x - at.x, k->y - at.y) <= KnobReach * unit) return false;  // um clique no botão, sem arrastar, não troca a escolha
    for (auto m = tags.rbegin(); m != tags.rend(); ++m) if (m->box.has(at.x, at.y)) return arrange.choose(m->id);
    const Stage::Drawn* hit = stage.front(at, width, height, [&](const Stage::Drawn&, const Sprite& s, float u, float v) { return opaque(s, u, v); });
    return arrange.choose(hit ? arrange.owner(hit->piece) : "");
}
bool FlatDesk::drag(bool held, Vec2 from, Vec2 at, bool move, bool loose) {
    if (carrying() && carried != arrange.chosen) cancel();   // no meio do arrasto, ela foi apagada, ou a escolha é outra
    if (!held) {
        const bool changed = carrying() && moved && drop();
        mode = Idle;
        return changed;
    }
    if (mode == Ignored) return false;
    if (mode == Idle) {
        const auto k = knob();
        mode = move ? Panning : k && std::hypot(k->x - from.x, k->y - from.y) <= KnobReach * unit ? Turning : over_chosen(from) ? Moving : Panning;
        moved = false, last = from, arrange.refused.clear();
        if (carrying()) carried = arrange.chosen, moving = arrange.shown(), at_before = arrange.numbers("em"), turn_before = arrange.numbers("giro");
    }
    if (!moved && std::hypot(at.x - from.x, at.y - from.y) < Slop * unit) return false;
    moved = true;
    if (mode == Panning) { pan({at.x - last.x, at.y - last.y}), last = at; return false; }
    Piece& piece = moving.pieces.at(arrange.chosen);
    const auto tidy = [](double v) { return std::round(v * 100) / 100; };  // solto da grade, para em centésimo de ponto
    if (mode == Moving) {                                   // o ponteiro anda na cena, e o lugar da peça se mede de dentro do pai
        const Affine in = piece.parent.empty() ? Affine() : moving.place(piece.parent);
        const double dx = double((at.x - from.x) / near), dy = double((at.y - from.y) / near), all = double(in.x.x) * double(in.y.y) - double(in.y.x) * double(in.x.y);
        if (std::fabs(all) < 1e-9) return false;
        const double by[2] = {(dx * double(in.y.y) - dy * double(in.y.x)) / all, (dy * double(in.x.x) - dx * double(in.x.y)) / all};
        Value::Numbers place{at_before[0], at_before[1]};
        for (size_t i = 0; i < 2; i++) if (std::fabs(by[i]) * double(near) >= double(Slop * unit)) place[i] = loose ? tidy(at_before[i] + by[i]) : arrange.grid.place(at_before[i] + by[i]);  // quase reto é reto: o outro lado não sai do lugar
        piece.fields.insert_or_assign("lugar.em", Value(place));
    } else {
        const Vec2 c = pivot();
        double turn = turn_before[2] + double((std::atan2(at.y - c.y, at.x - c.x) - std::atan2(from.y - c.y, from.x - c.x)) * 180 / 3.14159265f);
        turn = loose ? tidy(turn) : arrange.grid.angle(turn);
        turn = std::remainder(turn, 360);
        piece.fields.insert_or_assign("lugar.giro", Value(turn == 0 ? 0. : turn));  // sem o zero negativo
    }
    return false;
}
bool FlatDesk::drop() {
    const bool turning = mode == Turning;
    const char* const field = turning ? "lugar.giro" : "lugar.em";
    const Value& now = *moving.pieces.at(arrange.chosen).find(field);
    const auto to = arrange.numbers(moving.pieces.at(arrange.chosen), turning ? "giro" : "em");
    if (to == (turning ? turn_before : at_before)) return false;  // voltou ao lugar: não é passo
    const Answer a = arrange.run({std::string(turning ? "girar" : "mover") + " peca=\"" + arrange.chosen + "\" " + (turning ? "giro=" : "em=") + now.write()});
    if (!a.ok) arrange.refused = a.said;
    return a.ok;
}
void FlatDesk::cancel() { if (mode != Idle) mode = Ignored; }
}  // namespace atelie
