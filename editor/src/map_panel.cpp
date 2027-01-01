// SPDX-License-Identifier: MIT
#include "atelie/map_panel.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <utility>

#include "Common_3/Graphics/Interfaces/IGraphics.h"
#include "atelie/gpu.h"
#include "atelie/project.h"

namespace atelie {
constexpr int White = 0;                                    // a primeira imagem de cada lado: um ponto branco, para os fundos. As outras são as folhas
constexpr float Letter = 16, Small = 14;
static const Color Void = hex(0x26282C);                    // atrás do mapa, onde não há azulejo

static std::string text_of(const std::filesystem::path& file) { const auto bytes = load_file(file.string()); return {bytes.begin(), bytes.end()}; }

bool MapPanel::open(Renderer* renderer, Queue* queue, std::string& why) {
    for (SpriteRenderer* r : {&map_on_gpu, &tray_on_gpu}) r->open(renderer, queue), r->add({1, 1, 4, {255, 255, 255, 255}}, Filter::Point);
    return path.empty() || show(path, why);
}
MapTree MapPanel::all_maps() {
    MapTree all = on_disk;
    for (const auto& [name, o] : opened) all.maps.insert_or_assign(name, o.desk->map().outline());
    return all;
}
bool MapPanel::show_map(const std::string& name, std::string& why) {
    if (!opened.contains(name)) {
        const std::string full = (root / name).string();
        Flaws flaws;
        auto map = TileMap::load(full, flaws);
        if (!map) return why = full + ": " + flaws[0].say(), false;
        std::string text = text_of(full);
        const Tileset& set = map->tiles;
        int sheet = -1;
        if (const auto known = sheets.find(set.file); known != sheets.end()) sheet = known->second;
        else if (!set.file.empty()) {
            if (!stays_in(root / set.file, root)) return why = full + ": a folha " + set.file + " é um atalho para fora da pasta do projeto. Copie a imagem para dentro dela.", false;
            const auto bytes = load_file((root / set.file).string());
            const Pixels size = image_size(bytes.data(), bytes.size());
            constexpr int Side = 16384, Most = 16000000;    // o que a placa aceita, e o que cabe na memória por onde a imagem sobe
            if (size.width < 1) return why = full + ": a folha " + set.file + " não abriu. Ela fica a partir da pasta do projeto, que é " + root.string() + ", em PNG ou JPEG.", false;
            if (size.width > Side || size.height > Side || int64_t(size.width) * size.height > Most) return why = full + ": a folha " + set.file + " é grande demais: cabem 16 milhões de pontos.", false;
            const Pixels image = decode_image(bytes.data(), bytes.size(), 4);
            if (image.data.empty()) return why = full + ": a folha " + set.file + " está estragada.", false;
            sheet = map_on_gpu.add(image, Filter::Point), tray_on_gpu.add(image, Filter::Point);  // nos dois, com o mesmo número
            sheets.emplace(set.file, sheet);
        }
        const int tall = sheet < 0 ? 0 : map_on_gpu.sheets[size_t(sheet)].height, rows = (tall - 2 * set.margin + set.gap) / (set.height + set.gap);
        const int count = std::min(std::max(rows, 0) * set.columns, MostTile + 1);
        Opened& o = opened[name];
        o = {std::make_unique<MapDesk>(std::move(*map), count), sheet, std::move(text)};
        if (sheet < 0) o.desk->notice = "O mapa não diz qual é a folha: use o comando folha, da ferramenta mapa.";
    }
    MapDesk* const before = desk;
    desk = opened.at(name).desk.get(), file = name, path = root / name;
    desk->belongs(name, all_maps());
    if (before && before != desk) desk->turn_to(before->page());
    return true;
}
void MapPanel::close() { tray_on_gpu.close(), map_on_gpu.close(); }
void MapPanel::add_shaders() { map_on_gpu.add_shaders(), tray_on_gpu.add_shaders(); }
void MapPanel::remove_shaders() { tray_on_gpu.remove_shaders(), map_on_gpu.remove_shaders(); }
void MapPanel::add_pipelines() { map_on_gpu.add_pipelines(), tray_on_gpu.add_pipelines(); }
void MapPanel::remove_pipelines() { tray_on_gpu.remove_pipelines(), map_on_gpu.remove_pipelines(); }

// ---- o mouse e as teclas ----
void MapPanel::place(Rect panel, float s) {
    body = panel, scale = s, side = {}, canvas = column = {};
    if (!desk || body.w <= 0 || body.h <= 0) return;
    side = desk->tray(body);
    const auto pixels = [&](Rect r) { const float x = std::round(r.x * s), y = std::round(r.y * s); return Rect{x, y, std::round((r.x + r.w) * s) - x, std::round((r.y + r.h) * s) - y}; };
    canvas = pixels(side.canvas), column = pixels(side.all);
    desk->resize(int(canvas.w), int(canvas.h));
}
std::optional<Vec2> MapPanel::on_canvas(Vec2 p) const { return canvas.has(p.x, p.y) ? std::optional(Vec2{p.x - canvas.x, p.y - canvas.y}) : std::nullopt; }
void MapPanel::tap(Vec2 p) {
    if (!desk) return;
    desk->enter();                                          // clicar fora do campo vale como Enter; se o que se escreveu não serve, o aviso diz
    const std::string said = desk->writing.empty() ? "" : desk->notice;
    desk->writing.clear();
    if (const auto at = on_canvas(p)) {
        const auto spot = desk->spot_at(*at);
        if (arriving.empty() || !spot) desk->tap(*at);
        else {                                              // este clique é a chegada de uma passagem, que pode ser de outro mapa
            MapDesk& from = *opened.at(arriving).desk;
            int x = (*spot)[0], y = (*spot)[1];
            desk->map().wrap(x, y);
            from.arrive(file, {x, y});
            const std::string told = from.notice, back = std::exchange(arriving, {});
            std::string why;
            show_map(back, why), desk->notice = told;
        }
    } else {
        desk->tap_tray(side, p.x / scale, p.y / scale);
        if (desk->arriving) arriving = file;
        else if (arriving == file) arriving.clear();        // outro clique no mesmo botão desiste
        if (const std::string name = std::exchange(desk->wanted, {}); !name.empty() && name != file) {
            std::string why;
            MapDesk* const before = desk;
            if (!show_map(name, why)) before->notice = why;
            else if (!arriving.empty()) desk->notice = "Clique onde a passagem de " + arriving + " chega. Esc desiste.";
        }
    }
    if (!said.empty() && desk->notice.empty()) desk->notice = said;
}
void MapPanel::drag(bool held, Vec2 from, Vec2 at, bool move) {
    if (!desk) return;
    desk->expecting = !arriving.empty();
    desk->drag(held, {from.x - canvas.x, from.y - canvas.y}, {at.x - canvas.x, at.y - canvas.y}, move);
    if (const auto p = std::exchange(desk->pointed, {})) tap({p->x + canvas.x, p->y + canvas.y});
}
void MapPanel::cancel() {
    if (desk) desk->drop();
    stop_arriving();
}
void MapPanel::stop_arriving() {
    if (const std::string from = std::exchange(arriving, {}); !from.empty()) opened.at(from).desk->arriving = false;
}
// O passo que volta ou que vem pode tirar a passagem que esperava a chegada: quem desfaz desiste de apontar.
void MapPanel::undo() { if (stop_arriving(); desk) desk->notice = desk->undo() ? "Desfeito." : "Não há o que desfazer."; }
void MapPanel::redo() { if (stop_arriving(); desk) desk->notice = desk->redo() ? "Refeito." : "Não há o que refazer."; }
std::map<std::string, std::string> MapPanel::pending() const {
    std::map<std::string, std::string> all;
    for (const auto& [name, one] : opened) if (one.desk->changed()) all.emplace((root / name).lexically_normal().string(), one.desk->map().write());
    return all;
}
void MapPanel::save() { if (desk) save(file); }
bool MapPanel::save(const std::string& name) {
    auto& [one, sheet, text] = opened.at(name);
    const std::filesystem::path full = root / name;
    std::error_code bad;
    if (std::filesystem::exists(full, bad) && !(std::filesystem::is_regular_file(full, bad) && text_of(full) == text)) return one->notice = "Não gravou: " + name + " mudou por fora. Mude o nome do que está lá, ou abra o mapa de novo.", false;
    Flaws why;
    if (!one->map().save(full.string(), why)) return one->notice = "Não gravou: " + (why.empty() ? std::string("não sei por quê") : why[0].say()), false;
    text = one->map().write(), one->kept(), one->notice = "Gravado em " + name + ".";
    if (saved) saved();
    return true;
}
std::string MapPanel::save_all() {
    for (const std::string& name : unsaved()) if (!save(name)) return opened.at(name).desk->notice;
    return {};
}
std::vector<std::string> MapPanel::unsaved() const {
    std::vector<std::string> all;
    for (const auto& [name, o] : opened) if (o.desk->changed()) all.push_back(name);
    return all;
}
bool MapPanel::show(const std::filesystem::path& full, std::string& why) {
    if (root.empty()) root = project_root(full), on_disk = MapTree::load(root.string());
    cancel();
    return show_map(full.lexically_relative(root).generic_string(), why);
}
void MapPanel::forget() { desk = nullptr, opened.clear(), sheets.clear(), on_disk = {}, root.clear(), path.clear(), file.clear(), arriving.clear(); }
static std::string utf8(const std::vector<char32_t>& letters) {  // com o apagar, que é o 8; as outras teclas sem letra não contam
    std::string now;
    for (const char32_t c : letters) {
        if ((c < 32 && c != 8) || c == 127) continue;
        if (c < 0x80) now += char(c);
        else if (c < 0x800) now += char(0xC0 | c >> 6), now += char(0x80 | (c & 0x3F));
        else if (c < 0x10000) now += char(0xE0 | c >> 12), now += char(0x80 | (c >> 6 & 0x3F)), now += char(0x80 | (c & 0x3F));
        else now += char(0xF0 | c >> 18), now += char(0x80 | (c >> 12 & 0x3F)), now += char(0x80 | (c >> 6 & 0x3F)), now += char(0x80 | (c & 0x3F));
    }
    return now;
}
void MapPanel::keys(const std::vector<char32_t>& letters, const Keyboard& k) {
    if (!desk) return;
    if (!k.down(K_LCTRL) && !k.down(K_RCTRL)) desk->letters(utf8(letters));
    if (k.pressed(K_ENTER) || k.pressed(K_KP_ENTER) || k.pressed(K_TAB)) desk->enter();
}
void MapPanel::keys(const Keyboard& k, float seconds, std::optional<Vec2> pointer) {
    if (!desk) return;
    MapDesk& d = *desk;
    if (const int turn = int(k.down(MOUSE_WHEEL_UP)) - int(k.down(MOUSE_WHEEL_DOWN)); turn) {
        const Vec2 middle{float(d.width / 2), float(d.height / 2)};
        if (pointer && !on_canvas(*pointer)) d.roll(side, pointer->x / scale, pointer->y / scale, -turn);
        else d.zoom(turn, pointer ? *on_canvas(*pointer) : middle);
    }
    if (k.down(K_LCTRL) || k.down(K_RCTRL)) return;
    for (const auto& [key, tool] : {std::pair{K_P, MapDesk::Pencil}, {K_X, MapDesk::Eraser}, {K_B, MapDesk::Bucket}}) if (k.pressed(key)) d.cancel(), d.tool = tool;
    if (k.pressed(K_G)) d.set_grid(!d.grid());
    if (k.pressed(K_F)) d.look_at_all();
    if (k.pressed(K_PGUP)) d.step_layer(1);
    if (k.pressed(K_PGDN)) d.step_layer(-1);
    const auto held = [&](InputEnum one, InputEnum other) { return float(k.down(one) || k.down(other)); };
    const float pace = 600 * scale * seconds;
    d.pan({(held(K_A, K_LEFTARROW) - held(K_D, K_RIGHTARROW)) * pace, (held(K_W, K_UPARROW) - held(K_S, K_DOWNARROW)) * pace});
}

// ---- o desenho ----
void MapPanel::draw(Cmd* cmd, int frame, int width, int height) {
    if (!desk || canvas.w < 1 || canvas.h < 1) return;
    const MapDesk& d = *desk;
    const auto within = [&](Rect r) { cmdSetViewport(cmd, r.x, r.y, r.w, r.h, 0, 1), cmdSetScissor(cmd, uint32_t(r.x), uint32_t(r.y), uint32_t(r.w), uint32_t(r.h)); };
    tiles.list.clear(), tiles.only_middle = false, tiles.layers.resize(1);             // as camadas do mapa mudam de ordem e somem: são refeitas a cada quadro
    const int back = tiles.add_layer({.name = " ", .order = INT_MIN, .parallax = {0, 0}});
    tiles.list.push_back({.image = White, .layer = back, .size = {canvas.w / d.camera.zoom + 4, canvas.h / d.camera.zoom + 4}, .color = Void});
    const int sheet = opened.at(file).sheet;
    if (sheet >= 0) atelie::show(d.shown(), tiles, d.camera, int(canvas.w), int(canvas.h), sheet, {}, !d.framing);  // enquanto se diz o tamanho, o mapa aparece uma vez só
    tiles.arrange(d.camera, map_on_gpu.sheets, int(canvas.w), int(canvas.h));
    within(canvas), map_on_gpu.draw(cmd, frame, tiles, int(canvas.w), int(canvas.h));

    if (column.w >= 1) {
        const Camera2D flat{.at = {std::floor(column.w / 2), std::floor(column.h / 2)}};  // um ponto da cena é um ponto da coluna
        const Style style;
        choices.list.clear();
        choices.list.push_back({.image = White, .at = {0, 0}, .size = {column.w, column.h}, .anchor = {0, 0}, .color = mix(style.background, style.text, .085f)});
        for (const MapDesk::Tray::Tile& t : side.tiles) {
            const float x = std::round(t.box.x * scale) - column.x, y = std::round(t.box.y * scale) - column.y, room = std::floor(t.box.w * scale) - 4;
            const float w = float(d.map().tiles.width), h = float(d.map().tiles.height), fit = room / std::max(w, h), by = fit >= 1 ? std::floor(fit) : fit;  // ampliado só por inteiro, para não deformar
            choices.list.push_back({.image = White, .at = {x, y}, .size = {room + 4, room + 4}, .anchor = {0, 0}, .color = Void});
            choices.list.push_back({.image = sheet, .region = d.map().tiles.region(t.tile), .at = {x + 2 + std::floor((room - w * by) / 2), y + 2 + std::floor((room - h * by) / 2)}, .size = {w * by, h * by}, .anchor = {0, 0}, .order = 1});
        }
        choices.arrange(flat, tray_on_gpu.sheets, int(column.w), int(column.h));
        within(column), tray_on_gpu.draw(cmd, frame, choices, int(column.w), int(column.h));
    }
    within({0, 0, float(width), float(height)});
}
void MapPanel::paint(Brush& brush, std::optional<Vec2> pointer) const {
    const Style& style = brush.style;
    if (!desk) {
        if (body.h > 60) brush.text(brush.shorten("Abra o editor com o caminho de um mapa: atelie fase.mapa.toml", 20, body.w - 24), with(style.text, .6f), body.x + body.w / 2, body.y + body.h / 2 - 12, 20, Face::Body, Align::Center);
        return;
    }
    if (canvas.w < 1 || canvas.h < 1) return;
    const MapDesk& d = *desk;
    const Rect c{canvas.x / scale, canvas.y / scale, canvas.w / scale, canvas.h / scale};
    if (d.grid()) for (const MapDesk::Line& l : d.grid_lines()) {
        const Color ink = with(hex(0xFFFFFF), l.strong ? .42f : .17f);
        if (l.upright) brush.vline(ink, c.x + l.at / scale, c.y, c.h); else brush.hline(ink, c.x, c.y + l.at / scale, c.w);
    }
    paint_signs(brush, c);
    std::string where;
    if (const auto at = pointer ? on_canvas(*pointer) : std::nullopt) if (const auto spot = d.spot_at(*at)) {  // o lugar em que se vai pintar
        const float w = float(d.map().tiles.width), h = float(d.map().tiles.height);
        const Vec2 a = d.camera.to_screen({float((*spot)[0]) * w, float((*spot)[1]) * h}, d.sight(), d.width, d.height), b = d.camera.to_screen({float((*spot)[0] + 1) * w, float((*spot)[1] + 1) * h}, d.sight(), d.width, d.height);
        const float x0 = std::max(a.x, 0.f), y0 = std::max(a.y, 0.f), x1 = std::min(b.x, canvas.w), y1 = std::min(b.y, canvas.h);
        brush.outline(style.accent, c.x + x0 / scale, c.y + y0 / scale, (x1 - x0) / scale, (y1 - y0) / scale);
        where = "    lugar " + std::to_string((*spot)[0]) + ", " + std::to_string((*spot)[1]);
    }
    if (c.h > 120) {
        static const char* const Doing[] = {"", "O que cada azulejo faz", "Regiões", "Passagens e mapas"};
        const std::string head = (opened.size() > 1 ? file + "    " : "") + (d.page() != MapDesk::Tiles ? std::string(Doing[d.page()]) : d.layer().empty() ? std::string("Sem camada") : "Camada: " + d.label(d.layer())) + where + (d.notice.empty() ? "" : "    " + d.notice);
        brush.text(brush.shorten(head, Letter, c.w - 28), d.notice.empty() ? style.text : hex(0xF0B060), c.x + 14, c.y + 10, Letter, Face::Body, Align::Left, true);
        if (d.page() == MapDesk::Maps && !d.trouble().empty()) brush.text(brush.shorten(d.trouble(), Small, c.w - 28), hex(0xF0B060), c.x + 14, c.y + 34, Small, Face::Body, Align::Left, true);
        if (only_middle()) brush.text(brush.shorten("De tão longe, só o meio do mapa aparece. Aproxime com a roda para ver o resto.", Small, c.w - 28), hex(0xF0B060), c.x + 14, c.y + 54, Small, Face::Body, Align::Left, true);
        const char* const hint = "[Shift] arrastar a vista  [Roda] aproximar  [F] enquadrar  [Ctrl] [Z] desfazer  [Ctrl] [S] gravar";
        if (brush.measure_phrase(hint, Small) < c.w - 28) brush.phrase(hint, with(style.text, .85f), c.x + 14, c.y + c.h - 22, Small, Align::Left, true);
    }
    paint_tray(brush);
}
static Color zone_color(int zone) {                         // uma cor para cada número, e vizinhos bem diferentes
    const float turn = float(zone) * .618034f, h = (turn - std::floor(turn)) * 6;
    const auto part = [&](float from) { const float v = std::fabs(std::fmod(h + from, 6.f) - 3) - 1; return .25f + .75f * std::clamp(v, 0.f, 1.f); };
    return {part(0), part(4), part(2), 1};
}
// O que um azulejo faz, por cima dele: uma barra em cada lado fechado, e uma letra, ou o dano, no meio.
static void paint_rules(Brush& brush, const TileRules& r, Rect at) {
    const float bar = std::max(2.f, std::round(std::min(at.w, at.h) * .12f));
    const Color shut = hex(0xFF4040, .95f);
    if (r.shut & 1) brush.rect(shut, at.x, at.y, at.w, bar);
    if (r.shut & 2) brush.rect(shut, at.x + at.w - bar, at.y, bar, at.h);
    if (r.shut & 4) brush.rect(shut, at.x, at.y + at.h - bar, at.w, bar);
    if (r.shut & 8) brush.rect(shut, at.x, at.y, bar, at.h);
    if (r.harm) brush.rect(hex(0xFF8020, .35f), at.x + bar, at.y + bar, at.w - 2 * bar, at.h - 2 * bar);
    std::string letters = r.harm ? std::to_string(r.harm) : "";
    if (r.counter) letters += "B";
    if (r.ladder) letters += "E";
    if (!r.mark.empty()) letters += "*";
    const float tall = std::min(Small, at.h * .6f);
    if (!letters.empty() && tall >= 8 && at.w > 4) brush.text(brush.shorten(letters, tall, at.w - 2), hex(0xFFFFFF), at.x + at.w / 2, at.y + (at.h - tall * 1.3f) / 2, tall, Face::Strong, Align::Center, true);
}
void MapPanel::paint_signs(Brush& brush, Rect c) const {
    using Sign = MapDesk::Sign;
    const MapDesk& d = *desk;
    for (const Sign& s : d.signs()) {
        const Rect p = d.on_screen(s.cells), at{c.x + p.x / scale, c.y + p.y / scale, p.w / scale, p.h / scale};
        if (s.kind == Sign::Rule) { paint_rules(brush, s.rules, at); continue; }
        const Color ink = s.kind == Sign::Zone ? zone_color(s.zone) : s.kind == Sign::Size ? hex(0xFFE060) : s.kind == Sign::Box ? brush.style.accent : hex(0x50C8FF);
        if (s.kind != Sign::Size) brush.rect(with(ink, s.chosen ? .5f : .3f), at.x, at.y, at.w, at.h);
        if (s.kind != Sign::Zone) brush.outline(ink, at.x, at.y, at.w, at.h);
        if (!s.text.empty() && at.h >= 14 && at.w >= 10) brush.text(brush.shorten(s.text, Small, std::max(at.w, s.kind == Sign::Door ? 120.f : 0.f)), hex(0xFFFFFF), at.x + 3, at.y, Small, Face::Strong, Align::Left, true);
    }
}
void MapPanel::paint_tray(Brush& brush) const {
    const MapDesk& d = *desk;
    const Style& style = brush.style;
    const auto words = [&](const std::string& text, Rect r, float indent, Color ink, float size = Letter) {
        const std::string cut = brush.shorten(text, size, r.w - indent - 4);
        brush.text(cut, ink, r.x + indent, r.y + (r.h - brush.measure(cut, size).y) / 2, size);
    };
    const auto plate = [&](Rect r, bool lit) { brush.box(lit ? mix(style.background, style.accent, .45f) : mix(style.background, style.text, .05f), r.x, r.y, r.w, r.h, 5, true); };
    static const char* const Names[] = {"Pincel", "Apagar", "Balde", "Grade"};
    static const char* const Pages[] = {"Azulejos", "Regras", "Regiões", "Mapas"};
    const auto button = [&](const std::string& text, Rect r, bool lit) {
        if (r.w <= 0) return;
        plate(r, lit);
        const std::string cut = brush.shorten(text, Small, r.w - 4);
        brush.text(cut, style.text, r.x + r.w / 2, r.y + (r.h - brush.measure(cut, Small).y) / 2, Small, Face::Body, Align::Center);
    };
    for (size_t i = 0; i < 4; i++) button(Names[i], side.tools[i], i == 3 ? d.grid() : d.tool == MapDesk::Tool(i));
    for (size_t i = 0; i < 4; i++) button(Pages[i], side.pages[i], d.page() == MapDesk::Page(i));
    for (const MapDesk::Tray::Row& r : side.buttons) button(d.caption(r.id), r.box, d.lit(r.id));
    const float x = side.all.x + 12, wide = side.all.w - 24;
    for (const MapDesk::Tray::Title& t : side.titles) brush.text(brush.shorten(t.text, Small, wide), with(style.text, .7f), x, t.y, Small);
    for (const MapDesk::Tray::Row& r : side.fields) {
        const bool open = d.writing == r.id;
        plate(r.box, open), words(open ? d.written + "|" : d.field_text(r.id), r.box, 8, style.text);
    }
    for (const MapDesk::Tray::Row& r : side.zones) {
        const int number = std::stoi(r.id);
        const std::string& name = d.map().zones.at(number).name;
        if (number == d.zone) plate(r.box, true);
        brush.rect(zone_color(number), r.box.x + 8, r.box.y + 7, 13, 13), words(name.empty() ? "Região " + r.id : r.id + "  " + name, r.box, 30, style.text);
    }
    for (const MapDesk::Tray::Row& r : side.doors) {
        const Passage& p = d.map().passages.at(r.id);
        if (r.id == d.passage) plate(r.box, true);
        words(r.id + (p.to.empty() ? "" : ": " + p.to), r.box, 8, style.text);
    }
    for (const MapDesk::Tray::Row& r : side.files) {
        if (r.id == file) plate(r.box, true);
        words((changed(r.id) ? "* " : "") + r.id, r.box, 8 + 16 * float(std::min(r.depth, 8)), style.text);
    }
    for (const MapDesk::Tray::Row& r : side.layers) {
        const bool seen = d.map().layers.at(r.id).visible;
        if (r.id == d.layer()) plate(r.box, true);
        words(d.label(r.id), {r.box.x, r.box.y, r.box.w - r.eye.w, r.box.h}, 8, with(style.text, seen ? 1 : .45f));
        brush.symbol(seen ? Symbol::Disc : Symbol::Ring, with(style.text, seen ? .9f : .45f), r.eye.x + r.eye.w / 2 - 6, r.eye.y + r.eye.h / 2 - 6, 12, 12);  // cheio: aparece; vazado: escondida
    }
    if (side.add.w > 0) plate(side.add, false), words(d.page() == MapDesk::Zones ? "+ Região nova" : "+ Camada nova", side.add, 8, style.text);
    for (const MapDesk::Tray::Row& r : side.lands) {
        const std::string& name = d.map().terrains.at(r.id).name;
        if (d.page() == MapDesk::Tiles && r.id == d.ink.terrain) plate(r.box, true);
        words(name.empty() ? r.id : name, r.box, 8, style.text);
    }
    if (d.page() == MapDesk::Rules) for (const MapDesk::Tray::Tile& t : side.tiles) paint_rules(brush, d.map().rules_of(t.tile), t.box);
    else if (d.ink.terrain.empty()) for (const MapDesk::Tray::Tile& t : side.tiles) if (t.tile == d.ink.tile) brush.outline(style.accent, t.box.x, t.box.y, t.box.w, t.box.h);
}
}  // namespace atelie
