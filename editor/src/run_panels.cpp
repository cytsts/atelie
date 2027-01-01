// SPDX-License-Identifier: MIT
#include "atelie/run_panels.h"

#include <algorithm>

#include "atelie/text_keys.h"

namespace atelie {
static const Color Wrong = hex(0xE8836B), Careful = hex(0xF0B060), Good = hex(0x8FC46A);
static std::string where(const std::string& file, int line) { return file.empty() ? "" : line ? file + ":" + std::to_string(line) : file; }
static std::string first_line(const std::string& text) { return text.substr(0, text.find('\n')); }

void RunPanel::go(const std::string& file, int line) {
    if (file.empty()) return;
    notice = where(file, line);
    if (open_file) open_file(file, line);
}
const RunPanel::Spot* RunPanel::hit(float x, float y) const {
    const auto i = std::find_if(all.begin(), all.end(), [&](const Spot& s) { return s.box.has(x, y); });
    return i == all.end() ? nullptr : &*i;
}
float RunPanel::buttons(Brush& brush, Rect body, float x) {
    for (const Spot& s : all) if (!s.id.starts_with("linha ")) {
        brush.box(mix(brush.style.background, s.lit ? brush.style.accent : brush.style.text, s.lit ? .4f : .07f), s.box.x, s.box.y, s.box.w, s.box.h, 5, true);
        brush.text(brush.shorten(s.text, Letter, s.box.w - 12), brush.style.text, s.box.x + 6, s.box.y + (s.box.h - brush.measure(s.text, Letter).y) / 2, Letter);
        x = std::max(x, s.box.x + s.box.w);
    }
    brush.hline(with(brush.style.text, .12f), body.x, body.y + Bar - 1, body.w);
    return x;
}
void RunPanel::foot(Brush& brush, Rect body, const std::string& place, const std::string& text, Color ink) {
    const float top = body.y + body.h - Foot, wide = body.w - 2 * Edge;
    if (body.h < Bar + Foot + Line) return;
    brush.rect(mix(brush.style.background, brush.style.text, .04f), body.x, top, body.w, Foot);
    brush.text(brush.shorten(place, Letter - 1, wide), brush.style.accent, body.x + Edge, top + 6, Letter - 1);
    size_t from = 0;
    for (int i = 0; i < 2 && from < text.size(); i++) {     // duas linhas: cada uma até onde cabe, ou até a quebra
        const std::string rest = first_line(text.substr(from, 2000));
        std::string shown = rest;
        if (i == 0 && brush.measure(rest, Letter).x > wide) {
            size_t least = 0, most = rest.size();
            while (least < most) { const size_t half = (least + most + 1) / 2; if (brush.measure(rest.substr(0, half), Letter).x <= wide) least = half; else most = half - 1; }
            if (const size_t space = rest.rfind(' ', least); space != rest.npos && space > 0) least = space;
            while (least > 1 && least < rest.size() && (rest[least] & 0xC0) == 0x80) least--;
            shown = rest.substr(0, std::max<size_t>(least, 1));
        }
        brush.text(brush.shorten(shown, Letter, wide), ink, body.x + Edge, top + 27 + float(i) * 22, Letter);
        from += shown.size();
        while (from < text.size() && (text[from] == '\n' || text[from] == ' ')) from++;
    }
}

// Os botões, da esquerda para a direita, enquanto couberem.
static void line_up(Brush& brush, std::vector<RunPanel::Spot>& all, Rect body, float x, float letter, std::initializer_list<RunPanel::Spot> buttons) {
    for (RunPanel::Spot s : buttons) {
        s.box = {x, body.y + 6, brush.measure(s.text, letter).x + 14, 27};
        if (s.box.x + s.box.w > body.x + body.w - 6) return;
        x += s.box.w + 6, all.push_back(std::move(s));
    }
}

// ---- o registro ----
void LogPanel::place(Brush& brush, Rect body) {
    all.clear();
    if (body.w < 80 || body.h < Bar + Line) return;
    const float wide = std::clamp(body.w * .3f, 70.f, 300.f);
    all.push_back({"procura", {body.x + 6, body.y + 6, wide, 27}, desk.searching().empty() ? "Escreva para procurar" : desk.searching() + "|", !desk.searching().empty()});
    const auto chip = [&](const char* id, const char* name, LogLine::Kind k) { return Spot{id, {}, name + (" " + std::to_string(desk.count(k))), desk.shows(k)}; };
    line_up(brush, all, body, body.x + wide + 14, Letter, {chip("ditos", "Ditos", LogLine::Said), chip("avisos", "Avisos", LogLine::Warning), chip("erros", "Erros", LogLine::Error), {"limpar", {}, "Limpar"}});
    const Rect r = rows(body);
    fit = size_t(std::max(1.f, r.h / Line)), desk.fits(fit);
    const size_t top = desk.top();
    for (size_t i = top; i < std::min(desk.size(), top + fit); i++) {
        const LogDesk::Row& one = desk.at(i);
        all.push_back({"linha " + std::to_string(i), {r.x, r.y + float(i - top) * Line, r.w, Line}, first_line(one.what.text.substr(0, 1000)) + (one.times > 1 ? "  ×" + std::to_string(one.times) : ""), desk.is_picked(i)});
    }
}
void LogPanel::paint(Brush& brush, Rect body) {
    place(brush, body);
    if (all.empty()) return;
    const Style& style = brush.style;
    const float end = buttons(brush, body, body.x);
    const std::string seen = desk.size() == desk.total() ? std::to_string(desk.total()) + (desk.total() == 1 ? " linha" : " linhas") : std::to_string(desk.size()) + " de " + std::to_string(desk.total());
    if (const float wide = brush.measure(seen, Letter).x; end + wide + 20 < body.x + body.w) brush.text(seen, with(style.text, .5f), body.x + body.w - Edge, body.y + 11, Letter, Face::Body, Align::Right);
    for (const Spot& s : all) if (s.id.starts_with("linha ")) {
        const LogLine& l = desk.at(size_t(std::stoul(s.id.substr(6)))).what;
        if (s.lit) brush.rect(with(style.accent, .28f), s.box.x, s.box.y, s.box.w, s.box.h);
        const Color ink = l.kind == LogLine::Error ? Wrong : l.kind == LogLine::Warning ? Careful : style.text;
        const std::string place = brush.shorten(where(l.file, l.line), Letter - 2, s.box.w * .35f);
        const float taken = place.empty() ? 0 : brush.measure(place, Letter - 2).x + 16;
        brush.rect(ink, s.box.x + 4, s.box.y + 5, 3, s.box.h - 10);
        brush.text(brush.shorten(s.text, Letter, s.box.w - taken - 24), ink, s.box.x + 14, s.box.y + 3, Letter);
        if (taken > 0) brush.text(place, with(style.text, .5f), s.box.x + s.box.w - Edge, s.box.y + 5, Letter - 2, Face::Body, Align::Right);
    }
    if (!desk.total()) brush.text(brush.shorten("F5 joga, e o que o jogo disser aparece aqui.", Letter, body.w - 24), with(style.text, .5f), body.x + 14, body.y + Bar + 8, Letter);
    if (const auto* one = desk.picked()) foot(brush, body, where(one->what.file, one->what.line), one->what.text, style.text);
    else foot(brush, body, notice, "", style.text);
}
bool LogPanel::tap(float x, float y) {
    const Spot* found = hit(x, y);
    if (!found) return false;
    const std::string id = found->id;                       // mudar a mesa não muda `all`, mas o próximo `place` muda
    if (id == "ditos") desk.toggle(LogLine::Said);
    else if (id == "avisos") desk.toggle(LogLine::Warning);
    else if (id == "erros") desk.toggle(LogLine::Error);
    else if (id == "limpar") desk.clear(), notice.clear();
    else if (id.starts_with("linha ")) if (const size_t i = std::stoul(id.substr(6)); i < desk.size()) {
        const LogLine l = desk.at(i).what;
        desk.choose(i), go(l.file, l.line);
    }
    return true;
}
void LogPanel::write(const std::vector<char32_t>& letters) {
    std::string now = desk.searching();
    for (const char32_t c : letters) {
        if (c == 8) { while (!now.empty() && (now.back() & 0xC0) == 0x80) now.pop_back(); if (!now.empty()) now.pop_back(); }
        else if (c >= 32 && c != 127 && now.size() < 200) put_letter(now, c);
    }
    desk.search(now);
}
static long step_of(RunPanel::Key k, size_t fit) {
    using Key = RunPanel::Key;
    const long all = 1L << 40, page = long(std::max<size_t>(fit, 1));
    return k == Key::Up ? -1 : k == Key::Down ? 1 : k == Key::PageUp ? -page : k == Key::PageDown ? page : k == Key::Home ? -all : all;
}
void LogPanel::press(Key k) { desk.scroll(step_of(k, fit)); }

// ---- os testes ----
void TestsPanel::place(Brush& brush, Rect body) {
    all.clear();
    if (body.w < 80 || body.h < Bar + Line) return;
    if (chosen >= desk.tests.size()) chosen = size_t(-1);
    if (desk.busy()) line_up(brush, all, body, body.x + 6, Letter, {{"parar", {}, "Parar", true}});
    else if (chosen != size_t(-1)) line_up(brush, all, body, body.x + 6, Letter, {{"todos", {}, "Rodar todos", true}, {"um", {}, "Rodar o escolhido"}, {"abrir", {}, "Abrir o arquivo"}, {"lista", {}, "Procurar testes"}});
    else line_up(brush, all, body, body.x + 6, Letter, {{"todos", {}, "Rodar todos", true}, {"lista", {}, "Procurar testes"}});
    const Rect r = rows(body);
    fit = size_t(std::max(1.f, r.h / Line)), top = std::min(top, desk.tests.size() > fit ? desk.tests.size() - fit : 0);
    for (size_t i = top; i < std::min(desk.tests.size(), top + fit); i++) all.push_back({"linha " + std::to_string(i), {r.x, r.y + float(i - top) * Line, r.w, Line}, desk.tests[i].name, i == chosen});
}
void TestsPanel::paint(Brush& brush, Rect body) {
    place(brush, body);
    if (all.empty()) return;
    const Style& style = brush.style;
    const float end = buttons(brush, body, body.x), left = body.x + body.w - end - 24;
    const std::string sum = !desk.message.empty() ? first_line(desk.message) : desk.tests.empty() ? "" : std::to_string(desk.count(TestsDesk::Right)) + " certos, " + std::to_string(desk.count(TestsDesk::Fallen)) + " caídos, de " + std::to_string(desk.tests.size());
    if (left > 60) brush.text(brush.shorten(sum, Letter, left), desk.refused ? Wrong : with(style.text, .7f), body.x + body.w - Edge, body.y + 11, Letter, Face::Body, Align::Right);
    static const char* const Words[] = {"", "rodando", "certo", "caiu"};
    const Color inks[] = {with(style.text, .6f), style.accent, Good, Wrong};
    for (const Spot& s : all) if (s.id.starts_with("linha ")) {
        const TestsDesk::Test& t = desk.tests[size_t(std::stoul(s.id.substr(6)))];
        if (s.lit) brush.rect(with(style.accent, .28f), s.box.x, s.box.y, s.box.w, s.box.h);
        brush.rect(inks[t.state], s.box.x + 4, s.box.y + 5, 3, s.box.h - 10);
        brush.text(Words[t.state], inks[t.state], s.box.x + 14, s.box.y + 3, Letter);
        const std::string file = brush.shorten(t.file, Letter - 2, s.box.w * .3f);
        const float taken = brush.measure(file, Letter - 2).x + 16;
        brush.text(brush.shorten(t.why.empty() ? t.name : t.name + ": " + t.why, Letter, s.box.w - taken - 90), t.state == TestsDesk::Fallen ? Wrong : style.text, s.box.x + 80, s.box.y + 3, Letter);
        brush.text(file, with(style.text, .5f), s.box.x + s.box.w - Edge, s.box.y + 5, Letter - 2, Face::Body, Align::Right);
    }
    if (chosen != size_t(-1)) {
        const TestsDesk::Test& t = desk.tests[chosen];
        foot(brush, body, where(t.where.empty() ? t.file : t.where, t.line), t.why.empty() ? t.said : t.why + (t.said.empty() ? "" : "\n" + t.said), t.why.empty() ? style.text : Wrong);
    } else foot(brush, body, notice, "", style.text);
}
bool TestsPanel::tap(float x, float y) {
    const Spot* found = hit(x, y);
    if (!found) return false;
    const std::string id = found->id;
    const auto open = [&](const TestsDesk::Test& t) { const auto [file, line] = desk.place(t); go(file, line); };
    if (id == "parar") desk.stop();
    else if (id == "todos") desk.run();
    else if (id == "lista") desk.look();
    else if (id == "um") desk.run(chosen);
    else if (id == "abrir" && chosen < desk.tests.size()) open(desk.tests[chosen]);
    else if (id.starts_with("linha ")) if (const size_t i = std::stoul(id.substr(6)); i < desk.tests.size()) {
        chosen = i;
        if (desk.tests[i].state == TestsDesk::Fallen) open(desk.tests[i]);  // o que caiu já abre onde caiu
    }
    return true;
}
void TestsPanel::scroll(long by) { top = size_t(std::clamp(long(top) + by, 0L, long(desk.tests.size() > fit ? desk.tests.size() - fit : 0))); }
void TestsPanel::press(Key k) { scroll(step_of(k, fit)); }
}  // namespace atelie
