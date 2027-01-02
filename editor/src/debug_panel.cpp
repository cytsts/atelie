// SPDX-License-Identifier: MIT
#include "atelie/debug_panel.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "atelie/text_keys.h"

namespace atelie {
static const Color Wrong = hex(0xE8836B), Careful = hex(0xF0B060), Good = hex(0x8FC46A);
static std::string where(const std::string& file, int line) { return file + ":" + std::to_string(line); }
static std::string one_line(std::string s) { std::replace(s.begin(), s.end(), '\n', ' '); return s.substr(0, 1000); }
static size_t number(const std::string& id) { return size_t(std::stoul(id.substr(id.rfind(' ') + 1))); }
static size_t moved(size_t top, long by, size_t count, size_t fit) { return size_t(std::clamp(long(top) + by, 0L, long(count > fit ? count - fit : 0))); }

// ---- o depurador ----
void DebugPanel::look_up() { files = desk.scripts(); if (desk.file.empty() && files.size() == 1) desk.read(files[0]); }
void DebugPanel::change(const std::filesystem::path& project, const std::filesystem::path& kept) {
    desk.detach(), desk.project = project, desk.kept = kept, desk.file.clear(), desk.lines.clear(), desk.message.clear(), desk.refused = false;
    writing = Nothing, top = side_top = 0, line = 0, desk.load(), look_up();
}
void DebugPanel::show(const std::string& file, int at) {
    if (desk.file != file) desk.read(file), top = 0;
    line = at;
    if (at && (size_t(at) <= top || size_t(at) > top + fit)) top = size_t(std::max(0L, long(at) - 1 - long(fit) / 2));
}
void DebugPanel::place(Brush& brush, Rect body) {
    all.clear();
    if (body.w < 160 || body.h < Bar + Line) return;
    const Rect r = rows(body);
    fit = side_fit = size_t(std::max(1.f, r.h / Line)), middle = body.x + std::round(body.w * .58f);
    const bool paused = desk.state() == DebugDesk::Paused;
    // Quem escreve uma condição a termina: só depois a parada leva à linha dela.
    if (writing != Condition && !desk.calls.empty() && (seen != desk.stops() || seen_call != desk.call)) {
        if (seen != desk.stops()) side_top = 0, listing = false, writing = Nothing;
        seen = desk.stops(), seen_call = desk.call;
        if (const auto& c = desk.calls[desk.call]; !c.file.empty()) top = c.file == desk.file ? top : 0, show(c.file, c.line);
    }
    const auto held = desk.points.find(desk.file);
    const bool has_point = held != desk.points.end() && held->second.contains(line);
    const RunPanel::Spot with{has_point ? "condicao" : "", {}, "Condição"}, more{"lista", {}, listing ? "Variáveis" : "Scripts"};
    if (desk.state() == DebugDesk::Off && playing && playing()) line_up(brush, all, body, body.x + 6, Letter, {{"parar", {}, "Parar", true}, {"procurar", {}, "Procurar scripts"}, with});
    else if (desk.state() == DebugDesk::Off) line_up(brush, all, body, body.x + 6, Letter, {{"depurar", {}, "Depurar", true}, {"procurar", {}, "Procurar scripts"}, with});
    else if (paused) line_up(brush, all, body, body.x + 6, Letter, {{"seguir", {}, "Seguir F6", true}, {"entrar", {}, "Entrar F7"}, {"passar", {}, "Passar F8"}, {"sair", {}, "Sair F9"}, {"parar", {}, "Parar"}, more, with});
    else line_up(brush, all, body, body.x + 6, Letter, {{"pausar", {}, "Pausar F6"}, {"parar", {}, "Parar", true}, with});

    constexpr float Margin = 54;
    top = moved(top, 0, desk.lines.size(), fit);
    const int current = paused && desk.call < desk.calls.size() && desk.calls[desk.call].file == desk.file ? desk.calls[desk.call].line : 0;
    for (size_t i = top; i < std::min(desk.lines.size(), top + fit); i++) {
        const float y = r.y + float(i - top) * Line;
        const std::string n = std::to_string(i + 1);
        all.push_back({"linha margem " + n, {r.x, y, Margin, Line}, n, held != desk.points.end() && held->second.contains(int(i) + 1)});
        all.push_back({"linha texto " + n, {r.x + Margin, y, middle - r.x - Margin - 4, Line}, desk.lines[i], int(i) + 1 == current});
    }
    // Do outro lado, parado: a pilha e as variáveis; se não, os scripts e os pontos de parada.
    const bool inside = paused && !listing;
    const size_t first = inside ? desk.calls.size() : files.size();
    std::vector<std::pair<std::string, int>> points;
    if (!inside) for (const auto& [file, some] : desk.points) for (const auto& [at, condition] : some) points.emplace_back(file, at);
    side_count = first + (inside ? desk.rows.size() : points.size()), side_top = moved(side_top, 0, side_count, side_fit);
    for (size_t i = side_top; i < std::min(side_count, side_top + side_fit); i++) {
        const Rect b{middle, r.y + float(i - side_top) * Line, body.x + body.w - middle, Line};
        if (i < first) {
            if (inside) all.push_back({"linha pilha " + std::to_string(i), b, desk.calls[i].name + "  " + where(desk.calls[i].file, desk.calls[i].line), i == desk.call});
            else all.push_back({"linha arquivo " + std::to_string(i), b, files[i], files[i] == desk.file});
        } else if (const size_t n = i - first; inside) {
            const DebugDesk::Row& v = desk.rows[n];
            const float in = 22 + 16 * float(std::min(v.depth, 12)), name = v.of ? std::min(brush.measure(v.name, Letter).x + 14, b.w * .45f) : b.w - in;
            all.push_back({"linha nome " + std::to_string(n), {b.x + in - 18, b.y, name + 18, b.h}, (v.inside ? desk.is_open(v) ? "- " : "+ " : "") + v.name});
            if (v.of) all.push_back({"linha valor " + std::to_string(n), {b.x + in + name, b.y, b.w - in - name, b.h}, one_line(v.value), writing == Value && v.path == path});
        } else {
            const std::string& condition = desk.points[points[n].first][points[n].second];
            all.push_back({"linha ponto " + std::to_string(n), b, where(points[n].first, points[n].second) + (condition.empty() ? "" : " se " + condition)});
        }
    }
}
void DebugPanel::paint(Brush& brush, Rect body) {
    place(brush, body);
    if (all.empty()) return;
    const Style& style = brush.style;
    buttons(brush, body, body.x);
    const Rect r = rows(body);
    brush.vline(with(style.text, .12f), middle - 2, r.y, r.h);
    const auto held = desk.points.find(desk.file);
    for (const Spot& s : all) if (s.id.starts_with("linha ")) {
        const std::string kind = s.id.substr(6, s.id.rfind(' ') - 6);
        const auto words = [&](const std::string& what, Color ink, float in) { brush.text(brush.shorten(what, Letter, s.box.w - in - 4), ink, s.box.x + in, s.box.y + 3, Letter); };
        if (kind == "margem") {
            if (s.lit) { const bool always = held->second.at(std::stoi(s.text)).empty(); brush.box(always ? Wrong : Careful, s.box.x + 5, s.box.y + 6, 12, 12, 6, true); }
            brush.text(s.text, with(style.text, .5f), s.box.x + s.box.w - 8, s.box.y + 5, Letter - 2, Face::Body, Align::Right);
            continue;
        }
        if (s.lit) brush.rect(with(style.accent, .28f), s.box.x, s.box.y, s.box.w, s.box.h);
        else if (kind == "texto" && int(number(s.id)) == line) brush.rect(with(style.text, .06f), s.box.x, s.box.y, s.box.w, s.box.h);
        if (kind == "nome") words(s.text, desk.rows[number(s.id)].of ? style.text : style.accent, desk.rows[number(s.id)].inside ? 2 : 18);
        else words(s.text, kind == "valor" ? Good : kind == "ponto" ? Careful : style.text, 8);
    }
    if (desk.lines.empty()) brush.text(brush.shorten(files.empty() ? "O projeto não tem script." : "Escolha um script ao lado. Na margem dele se põe o ponto de parada.", Letter, middle - body.x - 24), with(style.text, .5f), body.x + 14, r.y + 8, Letter);
    const std::string place = desk.file.empty() ? "" : line ? where(desk.file, line) : desk.file;
    if (writing == Condition) return foot(brush, body, where(target.first, target.second) + ": parar só se (Enter guarda, vazio para sempre)", typed + "|", style.accent);
    if (writing == Value) return foot(brush, body, path.substr(path.rfind('\n') + 1) + " passa a ser, em Lua (Enter muda)", typed + "|", style.accent);
    if (!desk.message.empty()) return foot(brush, body, place, desk.message, desk.refused ? Wrong : style.text);
    if (held != desk.points.end()) if (const auto at = held->second.find(line); at != held->second.end()) return foot(brush, body, place, at->second.empty() ? "Para aqui sempre." : "Para aqui se " + at->second, style.text);
    foot(brush, body, place, desk.state() == DebugDesk::Running ? "O jogo está rodando." : "", style.text);
}
bool DebugPanel::tap(float x, float y) {
    const Spot* found = hit(x, y);
    writing = Nothing;                                         // o que não foi confirmado com Enter se larga
    if (!found) return false;
    const std::string id = found->id;
    const auto is = [&](const char* kind) { return id.starts_with(std::string("linha ") + kind + " "); };
    if (id == "depurar") { if (start) start(); }
    else if (id == "parar") { if (stop) stop(); }
    else if (id == "seguir") desk.go("continue");
    else if (id == "entrar") desk.go("stepIn");
    else if (id == "passar") desk.go("next");
    else if (id == "sair") desk.go("stepOut");
    else if (id == "pausar") desk.go("pause");
    else if (id == "procurar") look_up();
    else if (id == "lista") listing = !listing, side_top = 0;
    else if (id == "condicao") writing = Condition, target = {desk.file, line}, typed = desk.points[desk.file][line];
    else if (is("margem")) {
        line = int(number(id)), desk.toggle(desk.file, line);
        if (const auto held = desk.points.find(desk.file); held != desk.points.end()) if (const auto next = held->second.lower_bound(line); next != held->second.end() && !held->second.contains(line)) line = next->first;
    }
    else if (is("texto")) line = int(number(id));
    else if (is("pilha")) desk.choose(number(id));
    else if (is("arquivo")) { if (number(id) < files.size()) show(files[number(id)], 0), top = 0; }
    else if (is("ponto")) {
        size_t n = number(id);
        for (const auto& [file, some] : desk.points) { if (n < some.size()) { show(std::string(file), std::next(some.begin(), long(n))->first); break; } n -= some.size(); }
    }
    else if (const size_t n = number(id); n < desk.rows.size()) {
        if (is("nome")) desk.open(n);
        else if (is("valor")) {
            path = desk.rows[n].path, typed = desk.rows[n].value, writing = Value;
            if (path.starts_with("Campos") && typed.starts_with('[')) std::replace(typed.begin(), typed.end(), '[', '{'), std::replace(typed.begin(), typed.end(), ']', '}');  // a lista da cena, escrita em Lua
        }
    }
    return true;
}
void DebugPanel::write(const std::vector<char32_t>& letters) {
    if (writing == Nothing) return;
    for (const char32_t c : letters) {
        if (c == 8) { while (!typed.empty() && (typed.back() & 0xC0) == 0x80) typed.pop_back(); if (!typed.empty()) typed.pop_back(); }
        else if (c >= 32 && c != 127 && typed.size() < 1000) put_letter(typed, c);
    }
}
void DebugPanel::enter() {
    const auto was = std::exchange(writing, Nothing);
    if (was == Condition) desk.condition(target.first, target.second, typed);
    if (was == Value) for (size_t i = 0; i < desk.rows.size(); i++) if (desk.rows[i].path == path && desk.rows[i].of) return desk.set(i, typed);
}
void DebugPanel::scroll(float x, long by) { if (x < middle) top = moved(top, by, desk.lines.size(), fit); else side_top = moved(side_top, by, side_count, side_fit); }
void DebugPanel::press(Key k) { scroll(0, step_of(k, fit)); }

// ---- o pacote ----
void ExportPanel::place(Brush& brush, Rect body) {
    all.clear();
    if (body.w < 80 || body.h < Bar + Line) return;
    const auto kind = [&](const char* id, const char* name) { return Spot{id, {}, name, desk.kind == id}; };
    if (desk.busy()) line_up(brush, all, body, body.x + 6, Letter, {{"parar", {}, "Parar", true}});
    else line_up(brush, all, body, body.x + 6, Letter, {{"exportar", {}, "Exportar para Linux", true}, kind("tar", ".tar.gz"), kind("deb", ".deb"), kind("rpm", ".rpm"), {ask_folder ? "pasta" : "", {}, "Escolher a pasta"}, {desk.made.empty() ? "" : "abrir", {}, "Abrir a pasta"}});
    const Rect r = rows(body);
    const size_t count = desk.lacks.size() + desk.said.size();
    fit = size_t(std::max(1.f, r.h / Line)), top = moved(top, 0, count, fit);
    for (size_t i = top; i < std::min(count, top + fit); i++) all.push_back({"linha " + std::to_string(i), {r.x, r.y + float(i - top) * Line, r.w, Line}, i < desk.lacks.size() ? desk.lacks[i].text : desk.said[i - desk.lacks.size()]});
}
void ExportPanel::paint(Brush& brush, Rect body) {
    place(brush, body);
    if (all.empty()) return;
    const Style& style = brush.style;
    buttons(brush, body, body.x);
    for (const Spot& s : all) if (s.id.starts_with("linha ")) {
        const size_t i = number(s.id);
        const Color ink = i >= desk.lacks.size() ? with(style.text, .7f) : desk.lacks[i].wrong ? Wrong : Careful;
        brush.rect(ink, s.box.x + 4, s.box.y + 5, 3, s.box.h - 10);
        brush.text(brush.shorten(s.text, Letter, s.box.w - 24), ink, s.box.x + 14, s.box.y + 3, Letter);
    }
    if (desk.lacks.empty() && desk.said.empty()) brush.text(brush.shorten("O jogo inteiro num arquivo só, que abre em outro computador. O que faltar, como arte sem crédito, aparece aqui.", Letter, body.w - 24), with(style.text, .5f), body.x + 14, body.y + Bar + 8, Letter);
    foot(brush, body, desk.out.empty() ? notice : "Vai para " + desk.out.string(), desk.message, desk.refused ? Wrong : style.text);
}
bool ExportPanel::tap(float x, float y) {
    const Spot* found = hit(x, y);
    if (!found) return false;
    const std::string id = found->id;
    if (id == "exportar") {
        const std::string why = ready ? ready() : "";
        if (why.empty()) notice.clear(), desk.start(); else desk.message = why, desk.refused = true;
    }
    else if (id == "parar") desk.stop();
    else if (id == "pasta") ask_folder([this](const std::filesystem::path& to) { if (!to.empty()) desk.out = to; });
    else if (id == "abrir") { if (desk.open_folder) desk.open_folder(desk.made.parent_path()); }
    else if (!id.starts_with("linha ")) desk.kind = id;
    else if (const size_t i = number(id); i < desk.lacks.size()) go(desk.lacks[i].file, 0);
    return true;
}
void ExportPanel::scroll(long by) { top = moved(top, by, desk.lacks.size() + desk.said.size(), fit); }
void ExportPanel::press(Key k) { scroll(step_of(k, fit)); }
}  // namespace atelie
