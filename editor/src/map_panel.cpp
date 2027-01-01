// SPDX-License-Identifier: MIT
#include "atelie/map_panel.h"

#include <algorithm>
#include <climits>
#include <cmath>

#include "Common_3/Graphics/Interfaces/IGraphics.h"
#include "atelie/gpu.h"

namespace atelie {
constexpr int White = 0, Folio = 1;                         // as duas imagens de cada lado: um ponto branco, para os fundos, e a folha
constexpr float Letter = 16, Small = 14;
static const Color Void = hex(0x26282C);                    // atrás do mapa, onde não há azulejo

// O arquivo fica dentro da pasta também depois de seguidos os atalhos: um projeto baixado não faz o editor ler o que é de fora dele.
static bool stays_in(const std::filesystem::path& file, const std::filesystem::path& folder) {
    std::error_code bad, worse;
    const auto real = std::filesystem::weakly_canonical(file, bad), top = std::filesystem::weakly_canonical(folder, worse);
    return !bad && !worse && std::mismatch(top.begin(), top.end(), real.begin(), real.end()).first == top.end();
}
static std::string text_of(const std::filesystem::path& file) { const auto bytes = load_file(file.string()); return {bytes.begin(), bytes.end()}; }

bool MapPanel::open(Renderer* renderer, Queue* queue, std::string& why) {
    map_on_gpu.open(renderer, queue), tray_on_gpu.open(renderer, queue);
    if (path.empty()) return true;
    Flaws flaws;
    auto map = TileMap::load(path.string(), flaws);
    if (!map) return why = path.string() + ": " + flaws[0].say(), false;
    on_disk = text_of(path);
    const Tileset& set = map->tiles;
    Pixels image;
    if (!set.file.empty()) {
        const auto folder = std::filesystem::absolute(path).parent_path();  // por enquanto, a pasta do projeto é a do mapa
        if (!stays_in(folder / set.file, folder)) return why = path.string() + ": a folha " + set.file + " é um atalho para fora da pasta do mapa. Copie a imagem para dentro dela.", false;
        const auto file = load_file((folder / set.file).string());
        const Pixels size = image_size(file.data(), file.size());
        constexpr int Side = 16384, Most = 16000000;        // o que a placa aceita, e o que cabe na memória por onde a imagem sobe
        if (size.width < 1) return why = path.string() + ": a folha " + set.file + " não abriu. Ela fica a partir da pasta do mapa, em PNG ou JPEG.", false;
        if (size.width > Side || size.height > Side || int64_t(size.width) * size.height > Most) return why = path.string() + ": a folha " + set.file + " é grande demais: cabem 16 milhões de pontos.", false;
        image = decode_image(file.data(), file.size(), 4);
        if (image.data.empty()) return why = path.string() + ": a folha " + set.file + " está estragada.", false;
    }
    const int rows = (image.height - 2 * set.margin + set.gap) / (set.height + set.gap);
    for (SpriteRenderer* r : {&map_on_gpu, &tray_on_gpu}) {
        r->add({1, 1, 4, {255, 255, 255, 255}}, Filter::Point);
        if (!image.data.empty()) r->add(image, Filter::Point);
    }
    desk = std::make_unique<MapDesk>(std::move(*map), std::min(std::max(rows, 0) * set.columns, MostTile + 1));
    if (image.data.empty()) desk->notice = "O mapa não diz qual é a folha: use o comando folha, da ferramenta mapa.";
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
    if (const auto at = on_canvas(p)) desk->tap(*at); else desk->tap_tray(side, p.x / scale, p.y / scale);
}
void MapPanel::drag(bool held, Vec2 from, Vec2 at, bool move) { if (desk) desk->drag(held, {from.x - canvas.x, from.y - canvas.y}, {at.x - canvas.x, at.y - canvas.y}, move); }
void MapPanel::cancel() { if (desk) desk->cancel(); }
void MapPanel::undo() { if (desk) desk->notice = desk->undo() ? "Desfeito." : "Não há o que desfazer."; }
void MapPanel::redo() { if (desk) desk->notice = desk->redo() ? "Refeito." : "Não há o que refazer."; }
void MapPanel::save() {
    if (!desk) return;
    const std::string name = path.filename().string();
    std::error_code bad;
    if (std::filesystem::exists(path, bad) && !(std::filesystem::is_regular_file(path, bad) && text_of(path) == on_disk)) { desk->notice = "Não gravou: " + name + " mudou por fora. Mude o nome do que está lá, ou abra o mapa de novo."; return; }
    Flaws why;
    if (!desk->map().save(path.string(), why)) { desk->notice = "Não gravou: " + (why.empty() ? std::string("não sei por quê") : why[0].say()); return; }
    on_disk = desk->map().write(), desk->notice = "Gravado em " + name + ".";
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
    tiles.list.clear(), tiles.layers.resize(1);             // as camadas do mapa mudam de ordem e somem: são refeitas a cada quadro
    const int back = tiles.add_layer({.name = " ", .order = INT_MIN, .parallax = {0, 0}});
    tiles.list.push_back({.image = White, .layer = back, .size = {canvas.w / d.camera.zoom + 4, canvas.h / d.camera.zoom + 4}, .color = Void});
    if (map_on_gpu.sheets.size() > Folio) show(d.shown(), tiles, d.camera, int(canvas.w), int(canvas.h), Folio);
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
            choices.list.push_back({.image = Folio, .region = d.map().tiles.region(t.tile), .at = {x + 2 + std::floor((room - w * by) / 2), y + 2 + std::floor((room - h * by) / 2)}, .size = {w * by, h * by}, .anchor = {0, 0}, .order = 1});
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
    std::string where;
    if (const auto at = pointer ? on_canvas(*pointer) : std::nullopt) if (const auto spot = d.spot_at(*at)) {  // o lugar em que se vai pintar
        const float w = float(d.map().tiles.width), h = float(d.map().tiles.height);
        const Vec2 a = d.camera.to_screen({float((*spot)[0]) * w, float((*spot)[1]) * h}, Layer{}, d.width, d.height), b = d.camera.to_screen({float((*spot)[0] + 1) * w, float((*spot)[1] + 1) * h}, Layer{}, d.width, d.height);
        const float x0 = std::max(a.x, 0.f), y0 = std::max(a.y, 0.f), x1 = std::min(b.x, canvas.w), y1 = std::min(b.y, canvas.h);
        brush.outline(style.accent, c.x + x0 / scale, c.y + y0 / scale, (x1 - x0) / scale, (y1 - y0) / scale);
        where = "    lugar " + std::to_string((*spot)[0]) + ", " + std::to_string((*spot)[1]);
    }
    if (c.h > 120) {
        const std::string head = (d.layer().empty() ? std::string("Sem camada") : "Camada: " + d.label(d.layer())) + where + (d.notice.empty() ? "" : "    " + d.notice);
        brush.text(brush.shorten(head, Letter, c.w - 28), d.notice.empty() ? style.text : hex(0xF0B060), c.x + 14, c.y + 10, Letter, Face::Body, Align::Left, true);
        const char* const hint = "[Shift] arrastar a vista  [Roda] aproximar  [F] enquadrar  [Ctrl] [Z] desfazer  [Ctrl] [S] gravar";
        if (brush.measure_phrase(hint, Small) < c.w - 28) brush.phrase(hint, with(style.text, .85f), c.x + 14, c.y + c.h - 22, Small, Align::Left, true);
    }
    paint_tray(brush);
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
    for (size_t i = 0; i < 4; i++) if (const Rect r = side.tools[i]; r.w > 0) {
        plate(r, i == 3 ? d.grid() : d.tool == MapDesk::Tool(i));
        const std::string cut = brush.shorten(Names[i], Small, r.w - 4);
        brush.text(cut, style.text, r.x + r.w / 2, r.y + (r.h - brush.measure(cut, Small).y) / 2, Small, Face::Body, Align::Center);
    }
    const float x = side.all.x + 12, wide = side.all.w - 24;
    const auto title = [&](const char* text, float y) { if (y > 0) brush.text(brush.shorten(text, Small, wide), with(style.text, .7f), x, y, Small); };
    title("Camadas, a da frente em cima", side.layers_title), title("Terrenos", side.lands_title), title("Azulejos da folha", side.tiles_title);
    for (const MapDesk::Tray::Row& r : side.layers) {
        const bool seen = d.map().layers.at(r.id).visible;
        if (r.id == d.layer()) plate(r.box, true);
        words(d.label(r.id), {r.box.x, r.box.y, r.box.w - r.eye.w, r.box.h}, 8, with(style.text, seen ? 1 : .45f));
        brush.symbol(seen ? Symbol::Disc : Symbol::Ring, with(style.text, seen ? .9f : .45f), r.eye.x + r.eye.w / 2 - 6, r.eye.y + r.eye.h / 2 - 6, 12, 12);  // cheio: aparece; vazado: escondida
    }
    if (side.add.w > 0) plate(side.add, false), words("+ Camada nova", side.add, 8, style.text);
    for (const MapDesk::Tray::Row& r : side.lands) {
        const std::string& name = d.map().terrains.at(r.id).name;
        if (r.id == d.ink.terrain) plate(r.box, true);
        words(name.empty() ? r.id : name, r.box, 8, style.text);
    }
    if (d.ink.terrain.empty()) for (const MapDesk::Tray::Tile& t : side.tiles) if (t.tile == d.ink.tile) brush.outline(style.accent, t.box.x, t.box.y, t.box.w, t.box.h);
}
}  // namespace atelie
