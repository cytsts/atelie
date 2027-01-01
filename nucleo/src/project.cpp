// SPDX-License-Identifier: MIT
#include "atelie/project.h"

#include <set>

#include "atelie/image.h"
#include "reader.h"

namespace atelie {
using namespace toml;

std::optional<Project> Project::read(std::string_view text, Flaws& out) {
    out.clear();
    Project p;
    std::set<std::string, std::less<>> seen;
    bool open = false;
    double format = 0;
    int told = 0;                                           // a linha em que ele veio
    Reader r{text};
    const auto wrong = [&](std::string field, std::string what, int line = 0) { out.push_back({open ? "projeto" : "", std::move(field), std::move(what), line}); };
    while (r.next()) {
        const int n = r.line;
        if (!utf8(r.s)) { wrong("", "a linha não é UTF-8", n); continue; }
        r.why.clear(), r.space();
        if (r.s.empty() || r.s[0] == '#') continue;
        if (r.s[0] == '[') {
            if (!r.s.starts_with("[projeto]") || open) wrong("", "aqui só há uma tabela, [projeto]", n);
            open = true;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!open || !r.take('=')) { wrong(field, open ? "não entendi a linha: ela é campo = valor" : "antes dos campos vem a linha [projeto]", n); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why, n); continue; }
        if (!r.s.empty() && r.s[0] != '#') { wrong(field, "sobrou algo depois do valor", n); continue; }
        if (!seen.insert(field).second) { wrong(field, "o campo veio duas vezes", n); continue; }
        const auto* word = value->as<std::string>();
        const auto* number = value->as<double>();
        const auto* list = value->as<Value::Numbers>();
        if (field == "formato") format = number ? *number : 0, told = n;
        else if (field == "nome") { if (word && !word->empty()) p.name = *word; else wrong(field, "é um \"texto\", como \"Meu jogo\"", n); }
        else if (field == "cena") { if (word && word->ends_with(".cena.toml") && inside(*word)) p.scene = *word; else wrong(field, "é o caminho a partir da pasta do projeto, como \"cenas/inicio.cena.toml\"", n); }
        else if (field == "pontos_por_metro") { if (number && *number >= 1 && *number <= 10000) p.points_per_metre = float(*number); else wrong(field, "é um número de 1 a 10000", n); }
        else if (field == "janela") {
            const auto side = [](double v) { return v >= 64 && v <= 16384 && v == std::floor(v); };
            if (list && list->size() == 2 && side((*list)[0]) && side((*list)[1])) p.width = int((*list)[0]), p.height = int((*list)[1]);
            else wrong(field, "é [largura, altura], em pontos inteiros da tela, de 64 a 16384", n);
        }
        else if (good_field(field)) p.fields.insert_or_assign(field, *value);
        else wrong(field, "o projeto tem formato, nome, cena, pontos_por_metro e janela; o resto se escreve parte.campo", n);
    }
    if (format > Format) out.clear(), wrong("formato", "foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format), told);
    else if (!open) wrong("", "falta a linha [projeto]");
    else {
        if (format != Format) wrong("formato", "falta formato = " + std::to_string(Format));
        for (const char* needed : {"nome", "cena", "pontos_por_metro"}) if (!seen.contains(needed)) wrong(needed, "falta");
    }
    return out.empty() ? std::optional(std::move(p)) : std::nullopt;
}
std::optional<Project> Project::load(const std::string& folder, Flaws& out) {
    const std::string path = folder + "/projeto.toml";
    const auto bytes = load_file(path);
    if (!bytes.empty()) return read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, out);
    out = {{"", "", "não consegui ler " + path + ", ou está vazio"}};
    return std::nullopt;
}
std::filesystem::path project_root(const std::filesystem::path& file) {
    if (file.empty()) return {};
    const auto home = std::filesystem::absolute(file).lexically_normal().parent_path();
    std::error_code unseen;
    for (auto at = home;; at = at.parent_path()) {
        if (std::filesystem::is_regular_file(at / "projeto.toml", unseen)) return at;
        if (at == at.parent_path()) return home;
    }
}
}  // namespace atelie
