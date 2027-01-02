// SPDX-License-Identifier: MIT
#include "atelie/talk.h"

#include <algorithm>
#include <utility>

namespace atelie {
static size_t letter_size(char c) { const auto b = uint8_t(c); return b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4; }
static size_t letters(const std::string& s) { return size_t(std::count_if(s.begin(), s.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; })); }

// Onde partir estas linhas: no fim da última frase, se com ela se passa da metade das letras; senão, na última pausa do quarto do fim. A linha, e o byte dela; sem um lugar assim, nada.
static std::optional<std::pair<size_t, size_t>> pause(const std::vector<std::string>& lines, size_t total) {
    std::optional<std::pair<size_t, size_t>> best, other;
    size_t before = 0;
    for (size_t l = 0; l < lines.size(); before += letters(lines[l++])) for (size_t i = 0; i < lines[l].size();) {
        const std::string_view rest = std::string_view(lines[l]).substr(i);
        size_t end = i + (rest.starts_with("…") ? 3 : rest[0] == '.' || rest[0] == '!' || rest[0] == '?' ? 1 : 0);
        if (end == i) {
            if ((rest[0] == ',' || rest[0] == ';' || rest[0] == ':') && (rest.size() == 1 || rest[1] == ' ') && (before + letters(lines[l].substr(0, i + 1))) * 4 >= total * 3) other = {l, i + 1};
            i += letter_size(rest[0]);
            continue;
        }
        for (bool more = true; more;) { more = false; for (const std::string_view close : {"\"", "'", ")", "”", "»", ".", "!", "?", "…"}) if (std::string_view(lines[l]).substr(end).starts_with(close)) end += close.size(), more = true; }
        if ((end == lines[l].size() || lines[l][end] == ' ') && (before + letters(lines[l].substr(0, end))) * 2 >= total) best = {l, end};
        i = end;
    }
    return best ? best : other;
}

std::string talk_plain(std::string s) { return s.starts_with('@') ? "@" + s : s; }
GameScreen talk_screen() {
    GameScreen s;
    s.built_in = true;
    s.change(GameScreen::Itself, "fundo", 0);
    s.add("quadro", "caixa", "", {{"largura", 1400}, {"ancora", "baixo"}, {"linha", true}});
    s.add("rosto", "imagem", "quadro", {{"largura", 200}, {"altura", 200}, {"visivel", false}});
    s.add("falas", "caixa", "quadro", {{"moldura", false}});
    s.add("quem", "texto", "falas", {{"tamanho", "pequeno"}, {"visivel", false}}), s.add("texto", "texto", "falas");
    s.add("opcoes", "lista", "falas", {{"visivel", false}}), s.add("numero", "deslizante", "falas", {{"visivel", false}}), s.add("certo", "botao", "falas", {{"texto", "@conversa.certo"}, {"visivel", false}});
    return s;
}
TalkPage talk_page(std::vector<std::string> lines, const std::string& rest) {
    size_t used = 0, total = 0;                             // do texto, até onde vai esta página: as linhas não têm o espaço em que foram quebradas
    if (lines.size() > size_t(TalkLines)) {                 // não é a última: acaba num fim de frase ou numa pausa, se não deixa mais de metade da caixa vazia
        lines.resize(size_t(TalkLines));
        for (const std::string& line : lines) total += letters(line);
        if (const auto end = pause(lines, std::exchange(total, 0))) lines.resize(end->first + 1), lines.back().resize(end->second);
    }
    for (const std::string& line : lines) {
        for (size_t i = 0; i < line.size(); i++) { while (used < rest.size() && rest[used] != line[i]) used++; used++; }
        total += letters(line);
    }
    while (used < rest.size() && (rest[used] == ' ' || rest[used] == '\n')) used++;
    return {std::move(lines), used, total};
}
std::vector<TalkPage> talk_pages(Screens& screens, const std::string& text) {
    std::vector<TalkPage> all;
    GameScreen* box = screens.find(TalkScreen);
    for (std::string rest = text; box && !rest.empty() && all.size() < 1000;) {
        box->change("texto", "texto", talk_plain(rest)), screens.arrange();
        std::vector<std::string> lines{rest};
        for (const auto& s : screens.shown()) if (s.name == TalkScreen) if (const auto* spot = s.find("texto"); spot && !spot->lines.empty()) lines = spot->lines;
        all.push_back(talk_page(std::move(lines), rest));
        if (!all.back().used) break;
        rest.erase(0, all.back().used);
    }
    return all;
}
}  // namespace atelie
