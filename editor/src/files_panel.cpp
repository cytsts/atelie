// SPDX-License-Identifier: MIT
#include "atelie/files_panel.h"

#include <algorithm>

namespace atelie {
constexpr float Margin = 12, Letter = 17, Line = 27, Tall = 30, Gap = 8, Indent = 18;
static constexpr struct { const char *id, *text; bool needs; } Buttons[] = {{"criar", "Criar", false}, {"nome", "Mudar o nome", true}, {"lixeira", "Lixeira", true}, {"novo", "Novo projeto", false}, {"projeto", "Abrir projeto", false}, {"guardar", "Guardar cena como", false}, {"texto", "Editor de texto", false}};
static const char* kind_name(FilesDesk::Kind k) {
    switch (k) {
        case FilesDesk::Kind::Scene: return "cena";
        case FilesDesk::Kind::Map: return "mapa";
        case FilesDesk::Kind::Cards: return "fichas";
        case FilesDesk::Kind::Event: return "evento";
        case FilesDesk::Kind::Text: return "texto";
        case FilesDesk::Kind::Picture: return "imagem";
        case FilesDesk::Kind::Sound: return "som";
        default: return "";
    }
}
void FilesPanel::update(float seconds) { if ((since += seconds) >= 1) since = 0, desk.refresh(); }
void FilesPanel::use(const std::string& file) {
    desk.chosen = file;
    for (const FilesDesk::Row& r : desk.rows()) if (r.file == file) {
        if (r.kind == FilesDesk::Kind::Folder) { say(""), desk.turn(file); if (desk.rows().empty() || desk.chosen != file) desk.chosen = file; }
        else if (open) open(file);
        return;
    }
}
void FilesPanel::tap(float x, float y) {
    for (const Spot& s : shown) if (s.box.has(x, y)) {
        const Spot hit = s;                                 // o que se faz pode mudar a lista
        if (hit.id.starts_with("arquivo ")) use(hit.id.substr(8)); else if (does) does(hit.id);
        return;
    }
}
void FilesPanel::scroll(int lines) { first = size_t(std::max(0l, long(first) + lines)); }
void FilesPanel::keep_in_sight() {
    const auto& rows = desk.rows();
    for (size_t i = 0; i < rows.size(); i++) if (rows[i].file == desk.chosen) first = std::clamp(first, i + 1 > fit ? i + 1 - fit : 0, i);
}
void FilesPanel::press(Key key) {
    const auto& rows = desk.rows();
    if (key == Key::F2 || key == Key::Delete) { if (does && !desk.chosen.empty()) does(key == Key::F2 ? "nome" : "lixeira"); return; }
    if (key == Key::Enter) { if (const std::string file = desk.chosen; !file.empty()) use(file); return; }
    if (rows.empty()) return;
    long at = -1;
    for (size_t i = 0; i < rows.size(); i++) if (rows[i].file == desk.chosen) at = long(i);
    at += key == Key::Up ? -1 : key == Key::Down ? 1 : key == Key::PageUp ? -long(fit) : long(fit);
    desk.chosen = rows[size_t(std::clamp(at, 0l, long(rows.size()) - 1))].file, keep_in_sight();
}
void FilesPanel::paint(Brush& brush, Rect body) {
    const Style& style = brush.style;
    shown.clear();
    const float wide = body.w - 2 * Margin;
    if (wide < 80 || body.h < 40) return;
    float x = 0, y = body.y + Margin;
    for (const auto& b : Buttons) {
        const float w = std::min(brush.measure(b.text, Letter).x + 22, wide);
        if (x > 0 && x + w > wide) x = 0, y += Tall + Gap;
        if (y + Tall > body.y + body.h) return;
        const Rect r{body.x + Margin + x, y, w, Tall};
        const bool dull = (b.needs && desk.chosen.empty()) || (desk.root().empty() && std::string_view(b.id) == "criar");
        brush.box(mix(style.background, style.text, .09f), r.x, r.y, r.w, r.h, 5, true);
        brush.text(brush.shorten(b.text, Letter, w - 8), with(style.text, dull ? .35f : 1), r.x + r.w / 2, r.y + (Tall - brush.measure(b.text, Letter).y) / 2, Letter, Face::Body, Align::Center);
        shown.push_back({b.id, r}), x += w + Gap;
    }
    y += Tall + Gap;
    const auto words = [&](const std::string& text, Color ink) { if (y + Line <= body.y + body.h) brush.text(brush.shorten(text, Letter, wide), ink, body.x + Margin, y, Letter), y += Line; };
    if (!message.empty()) words(message, refused ? hex(0xF0B060) : style.accent);
    if (desk.root().empty()) return words("Abra a pasta de um projeto, a que tem o projeto.toml.", with(style.text, .6f));
    const auto& rows = desk.rows();
    fit = size_t(std::max(1.f, (body.y + body.h - 6 - y) / Line));
    first = std::min(first, rows.size() > fit ? rows.size() - fit : 0);
    if (rows.empty()) return words("A pasta está vazia.", with(style.text, .6f));
    for (size_t i = first; i < rows.size() && i < first + fit && y + Line <= body.y + body.h; i++, y += Line) {
        const FilesDesk::Row& r = rows[i];
        const Rect box{body.x + Margin, y, wide, Line};
        const bool chosen = r.file == desk.chosen, folder = r.kind == FilesDesk::Kind::Folder;
        if (chosen) brush.box(mix(style.background, style.accent, .45f), box.x, box.y, box.w, box.h, 5, true);
        const float from = 8 + float(r.depth) * Indent, side = 90, top = box.y + (Line - Letter * 1.3f) / 2;
        if (box.w - from - side < 40) continue;
        brush.text(brush.shorten((folder ? (r.open ? "- " : "+ ") : "   ") + r.file.substr(r.file.rfind('/') + 1), Letter, box.w - from - side), folder || chosen ? style.text : with(style.text, .85f), box.x + from, top, Letter);
        brush.text(kind_name(r.kind), with(style.text, .5f), box.x + box.w - 8, top, Letter - 2, Face::Body, Align::Right);
        shown.push_back({"arquivo " + r.file, box});
    }
}
}  // namespace atelie
