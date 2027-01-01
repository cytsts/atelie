// SPDX-License-Identifier: MIT
#include "atelie/card_table.h"

#include <algorithm>

namespace atelie {
namespace {
constexpr size_t LongestTyped = 2000;                       // em bytes: mais do que isto, a cada letra, pesa no desenho. O limite do campo quem cobra é o comando
void put(std::string& s, char32_t u) {                      // a letra, em UTF-8
    if (u < 0x80) s += char(u);
    else if (u < 0x800) s += char(0xC0 | u >> 6), s += char(0x80 | (u & 0x3F));
    else if (u < 0x10000) s += char(0xE0 | u >> 12), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
    else s += char(0xF0 | u >> 18), s += char(0x80 | (u >> 12 & 0x3F)), s += char(0x80 | (u >> 6 & 0x3F)), s += char(0x80 | (u & 0x3F));
}
void drop_last(std::string& s) {                            // a última letra inteira, e não só o último byte dela
    while (!s.empty()) {
        const bool more = (uint8_t(s.back()) & 0xC0) == 0x80;
        s.pop_back();
        if (!more) break;
    }
}
}  // namespace

// ---- o que aparece ----
void CardTable::place(Rect body) {
    area = body;
    const Cards& all = editor.cards();
    if (!all.types.contains(chosen)) chosen = all.types.empty() ? "" : all.types.begin()->first, top = left = 0, open_card.clear();
    if (editing() && !all.find(chosen, open_card)) open_card.clear();  // a ficha saiu por outro caminho, como um desfazer
    listed.clear(), heads.clear(), lines.clear(), shown.clear();
    float y = body.y;
    for (const auto& [id, type] : all.types) {
        if (y + line > body.y + body.h) break;
        listed.push_back({{body.x, y, types_width, line}, id, type.name, all.count(id), id == chosen});
        y += line;
    }
    const float x0 = body.x + types_width, width = std::max(0.f, body.w - types_width), end = x0 + width;
    foot = {x0, body.y + body.h - line, width, line};
    adding = {x0 + 6, foot.y + 3, std::min(150.f, width), line - 6};
    count = int(all.count(chosen));
    fit = std::max(0, int((body.h - 2 * line) / line));     // fora o cabeçalho e o rodapé
    top = std::clamp(top, 0, std::max(0, count - fit));
    const auto type = all.types.find(chosen);
    if (type == all.types.end() || width <= remove_width + name_width) return;
    const std::vector<CardField>& fields = type->second.fields;
    const int across = std::max(1, int((width - remove_width - name_width) / column_width));
    left = std::clamp(left, 0, std::max(0, int(fields.size()) - across));
    float x = x0 + remove_width;
    heads.push_back({{x, body.y, name_width, line}, "", "ficha"});
    x += name_width;
    for (int i = left; i < int(fields.size()) && i < left + across; i++, x += column_width) heads.push_back({{x, body.y, std::min(column_width, end - x), line}, fields[size_t(i)].id, fields[size_t(i)].name});
    const auto table = all.cards.find(chosen);
    if (table == all.cards.end()) return;
    auto card = std::next(table->second.begin(), top);      // só as linhas que aparecem: a tabela inteira não é montada nem desenhada
    for (int r = top; r < count && r < top + fit; r++, ++card) {
        const float row_y = body.y + line * float(1 + r - top);
        lines.push_back({{x0, row_y, remove_width, line}, r, card->first});
        for (const Column& c : heads) {
            const CardField* f = type->second.find(c.id);
            const bool is_open = card->first == open_card && c.id == open_field;
            shown.push_back({{c.rect.x, row_y, c.rect.w, line}, r, card->first, c.id, is_open ? buffer : f ? f->show(*all.value(chosen, card->first, c.id)) : card->first, is_open});
        }
    }
}
void CardTable::reveal(const std::string& card) {
    const auto table = editor.cards().cards.find(chosen);
    const auto found = table == editor.cards().cards.end() ? Cards::Table::const_iterator() : table->second.find(card);
    if (table == editor.cards().cards.end() || found == table->second.end()) return;
    const int at = int(std::distance(table->second.begin(), found));
    if (at < top || fit <= 0) top = at;
    else if (at >= top + fit) top = at - fit + 1;
}

// ---- mudar ----
bool CardTable::run(const std::string& command, const Arguments& with) {
    const Answer a = editor.run(command, with);
    refused = !a.ok, message = a.ok ? "" : a.said, changes += a.ok;
    return a.ok;
}
void CardTable::choose(const std::string& type) {
    if (type != chosen) chosen = type, top = left = 0, open_card.clear(), message.clear(), refused = false;
    place(area);
}
bool CardTable::open(const std::string& card, const std::string& field) {
    const auto type = editor.cards().types.find(chosen);
    const CardField* f = type == editor.cards().types.end() ? nullptr : type->second.find(field);
    const Value* now = f ? editor.cards().value(chosen, card, field) : nullptr;
    if (!editor.cards().find(chosen, card) || (!field.empty() && !now)) return false;
    bool done = true;
    if (f && f->kind == CardField::Yes) done = run("mudar_ficha", {{"tipo", chosen}, {"nome", card}, {"campo", field}, {"valor", !*now->as<bool>()}});  // sim ou não troca no toque
    else open_card = card, open_field = field, buffer = f ? f->show(*now) : card;
    place(area);
    return done;
}
bool CardTable::commit() {
    if (!editing()) return true;
    const std::string card = open_card, field = open_field;
    const auto type = editor.cards().types.find(chosen);
    const CardField* f = type == editor.cards().types.end() ? nullptr : type->second.find(field);
    const Value* now = f ? editor.cards().value(chosen, card, field) : nullptr;
    bool done = true;                                       // o que não mudou não vira comando, nem passo de desfazer
    if (field.empty()) done = buffer == card || run("nomear_ficha", {{"tipo", chosen}, {"nome", card}, {"novo", buffer}});
    else if (now && buffer != f->show(*now)) done = run("mudar_ficha", {{"tipo", chosen}, {"nome", card}, {"campo", field}, {"valor", f->read(buffer)}});
    if (done) open_card.clear(), reveal(field.empty() ? buffer : card);
    place(area);
    return done;
}
bool CardTable::create() {
    if (chosen.empty()) return false;
    std::string name = "nova";
    for (int n = 2; editor.cards().find(chosen, name); n++) name = "nova-" + std::to_string(n);
    const bool done = run("criar_ficha", {{"tipo", chosen}, {"nome", name}});
    if (done) place(area), reveal(name), open_card = name, open_field.clear(), buffer = name;  // já aberta, para escrever o nome certo
    place(area);
    return done;
}
bool CardTable::remove(const std::string& card) {
    const bool done = run("apagar_ficha", {{"tipo", chosen}, {"nome", card}});
    place(area);
    return done;
}
void CardTable::followed(const std::string& what, bool back) {
    open_card.clear(), refused = what.empty(), changes += !what.empty();
    message = what.empty() ? (back ? "não há o que desfazer" : "não há o que refazer") : (back ? "desfeito: " : "refeito: ") + what;
    place(area);
}
void CardTable::undo() { followed(editor.undo(), true); }
void CardTable::redo() { followed(editor.redo(), false); }
bool CardTable::save(const std::string& folder) {
    Flaws flaws;
    pending.clear();
    if (editor.cards().save(folder, flaws)) return true;
    refused = true, pending = message = flaws.at(0).say();
    return false;
}

bool CardTable::tap(float x, float y) {
    if (!area.has(x, y)) return false;
    const auto hit = [&](const auto& list, auto rect) { return std::find_if(list.begin(), list.end(), [&](const auto& one) { return (one.*rect).has(x, y); }); };
    if (editing()) {
        if (const auto cell = hit(shown, &Cell::rect); cell != shown.end() && cell->open) return true;
        if (!commit()) return true;                         // recusado: a célula continua aberta, com o motivo à vista, e o toque não vale
    }
    if (const auto type = hit(listed, &Type::rect); type != listed.end()) return choose(std::string(type->id)), true;
    if (adding.has(x, y)) return create(), true;
    if (const auto row = hit(lines, &Row::remove); row != lines.end()) return remove(std::string(row->card)), true;
    if (const auto cell = hit(shown, &Cell::rect); cell != shown.end()) return open(std::string(cell->card), std::string(cell->field)), true;
    return true;
}
void CardTable::scroll(int by) { top += by, place(area); }
void CardTable::write(const std::vector<char32_t>& typed) {
    if (!editing()) return;
    for (const char32_t c : typed) {
        if (c == 8) drop_last(buffer);
        else if (c < 32 || c == 127) continue;
        else if (buffer.size() < LongestTyped) put(buffer, c);
        else refused = true, message = "a célula está cheia, com " + std::to_string(LongestTyped) + " bytes: texto maior se escreve no arquivo";
    }
    place(area);
}
void CardTable::press(Key key) {
    if (key == Key::Enter) { commit(); return; }
    if (key == Key::Escape) open_card.clear(), message.clear(), refused = false;
    else if (editing()) return;                             // escrevendo, as setas não tiram a célula de debaixo de quem escreve
    else if (key == Key::Left || key == Key::Right) left += key == Key::Left ? -1 : 1;
    else top += key == Key::Up ? -1 : key == Key::Down ? 1 : key == Key::PageUp ? -std::max(1, fit) : std::max(1, fit);
    place(area);
}

// ---- o desenho ----
void draw_cards(Brush& brush, const CardTable& t) {
    const Style& style = brush.style;
    const Color faint = with(style.text, .55f), thin = with(style.text, .1f), wrong = hex(0xE8836B);
    const auto label = [&](const std::string& text, Color ink, Rect r, Face face = Face::Body) {  // à esquerda e no meio da altura, cortado se não couber
        if (r.w <= 16) return;
        const std::string fits = brush.shorten(text, t.letter, r.w - 16, face);
        brush.text(fits, ink, r.x + 8, r.y + (r.h - brush.measure(fits, t.letter, face).y) / 2, t.letter, face);
    };
    for (const CardTable::Type& type : t.types()) {
        const std::string count = std::to_string(type.count);
        const float taken = brush.measure(count, t.letter).x + 16;
        if (type.chosen) brush.rect(with(style.accent, .28f), type.rect.x, type.rect.y, type.rect.w, type.rect.h);
        label(type.title, with(style.text, type.chosen ? 1 : .75f), {type.rect.x, type.rect.y, type.rect.w - taken, type.rect.h});
        label(count, faint, {type.rect.x + type.rect.w - taken, type.rect.y, taken, type.rect.h});
    }
    const Rect foot = t.footer();
    if (t.types().empty()) return label("Nenhum tipo de ficha aberto: cada um é um arquivo NOME.tipo.toml.", faint, foot);
    if (!t.columns().empty()) brush.vline(thin, foot.x, t.columns()[0].rect.y, foot.y + foot.h - t.columns()[0].rect.y);
    for (const CardTable::Column& c : t.columns()) label(c.title, faint, c.rect, Face::Strong), brush.hline(with(style.text, .25f), c.rect.x, c.rect.y + c.rect.h - 1, c.rect.w);
    for (const CardTable::Row& row : t.rows()) label("×", faint, row.remove), brush.hline(thin, row.remove.x, row.remove.y + row.remove.h - 1, foot.w);
    for (const CardTable::Cell& cell : t.cells()) {
        if (cell.open) brush.rect(mix(style.background, style.accent, .3f), cell.rect.x, cell.rect.y, cell.rect.w, cell.rect.h), brush.outline(style.accent, cell.rect.x, cell.rect.y, cell.rect.w, cell.rect.h);
        label(cell.open ? cell.text + "|" : cell.text, with(style.text, cell.open || cell.field.empty() ? 1 : .85f), cell.rect);
    }
    const Rect add = t.add();
    brush.rect(mix(style.background, style.text, .04f), foot.x, foot.y, foot.w, foot.h);
    brush.box(mix(style.background, style.accent, .4f), add.x, add.y, add.w, add.h, 5, true), label("+ Nova ficha", style.text, add);
    const int last = std::min(t.total(), t.first() + int(t.rows().size()));
    const std::string where = t.total() ? std::to_string(t.first() + 1) + " a " + std::to_string(last) + " de " + std::to_string(t.total()) : "nenhuma ficha";
    const float taken = brush.measure(where, t.letter).x + 24;
    label(where, faint, {foot.x + foot.w - taken, foot.y, taken, foot.h});
    const std::string& why = t.unsaved();                   // fica à vista até gravar; o motivo dá o lugar a um recado mais novo, e volta quando ele some
    const float mark = why.empty() ? 0 : brush.measure("não gravado", t.letter, Face::Strong).x + 20, left = add.x + add.w + 8;
    if (mark > 0) label("não gravado", wrong, {left, foot.y, std::min(mark, foot.x + foot.w - taken - left), foot.h}, Face::Strong);
    label(t.message.empty() ? why : t.message, t.refused || t.message.empty() ? wrong : faint, {left + mark, foot.y, foot.w - add.w - taken - 14 - mark, foot.h});
}
}  // namespace atelie
