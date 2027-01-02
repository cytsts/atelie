// SPDX-License-Identifier: MIT
#include "atelie/import.h"

#include <cstdio>
#include <filesystem>
#include <memory>

#include "atelie/material.h"
#include "atelie/model.h"
#include "reader.h"

namespace atelie {
namespace fs = std::filesystem;

static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
static std::string megabytes(uintmax_t bytes) {
    char said[40];
    snprintf(said, sizeof said, bytes < (1 << 20) ? "%.2f MB" : "%.0f MB", double(bytes) / 1048576);
    return said;
}
static bool same_bytes(const fs::path& a, const fs::path& b) {
    std::error_code bad;
    if (!fs::is_regular_file(a, bad) || !fs::is_regular_file(b, bad) || fs::file_size(a, bad) != fs::file_size(b, bad)) return false;
    FILE *one = fopen(a.c_str(), "rb"), *two = fopen(b.c_str(), "rb");
    bool same = one && two;
    std::vector<char> left(1 << 16), right(1 << 16);
    for (size_t got = 1; same && got;) got = fread(left.data(), 1, left.size(), one), same = fread(right.data(), 1, right.size(), two) == got && std::equal(left.begin(), left.begin() + ptrdiff_t(got), right.begin());
    if (one) fclose(one);
    if (two) fclose(two);
    return same;
}

// ---- trazer ----
static std::string bring(Change& c, const Arguments& a, const std::string& root, uintmax_t most) {
    std::error_code bad;
    const std::string given = text(a, "arquivo"), at = given + ": ";
    const fs::path source = fs::weakly_canonical(fs::absolute(given, bad), bad), project = fs::weakly_canonical(fs::absolute(root.empty() ? "." : root, bad), bad);
    if (!is_model(given)) return at + "o modelo é um arquivo .glb ou .gltf";
    if (const std::string wrong = c.forbids(source.string()); !wrong.empty()) return at + wrong;
    if (!fs::is_regular_file(source, bad)) return at + "não há este arquivo";
    uintmax_t weight = fs::file_size(source, bad);
    const auto heavy = [&] { return at + "pesa " + megabytes(weight) + " com o que vai ao lado dele, e o limite é " + megabytes(most); };
    if (bad || weight > most) return heavy();
    if (const std::string wrong = barred_model(source.string(), c.forbids); !wrong.empty()) return at + wrong;
    std::string why;
    const auto beside = model_files(source.string(), why);
    if (!beside) return at + why;

    // Para onde vai. O que já está na pasta do projeto fica onde está.
    const std::string here = source.lexically_relative(project).generic_string(), name = source.filename().string();
    const bool stays = toml::inside(here);
    const std::string to = stays ? "" : a.contains("para") ? text(a, "para") : "modelos";
    if (!stays && !(toml::inside(to) && toml::utf8(to))) return "para: é uma pasta do projeto, como \"modelos\", sem .. nem barra no começo";
    const std::string file = stays ? here : to + "/" + name;
    if (!toml::inside(file) || !toml::utf8(file)) return at + "o nome do arquivo tem letra que a cena não guarda: mude o nome";
    std::vector<std::pair<fs::path, std::string>> copies;   // de onde vem, e onde fica no projeto
    if (!stays) {
        copies.emplace_back(source, file);
        for (const std::string& other : *beside) if (const fs::path from = source.parent_path() / other; fs::is_regular_file(from, bad)) copies.emplace_back(from, to + "/" + other), weight += fs::file_size(from, bad);
        if (weight > most) return heavy();
        for (const auto& [from, target] : copies) for (const char* end : {"", ".parte"})  // o que se grava primeiro, e depois toma o lugar do outro
            if (const std::string wrong = c.forbids((project / target).string() + end); !wrong.empty()) return at + target + end + ": " + wrong;
        std::erase_if(copies, [&](const auto& copy) { return same_bytes(copy.first, project / copy.second); });  // o mesmo modelo, trazido de novo, não se copia
        for (const auto& [from, target] : copies) if (fs::exists(project / target, bad)) return at + "já há no projeto um " + target + " diferente: mude o nome do arquivo, ou diga outra pasta em para";
    }

    Arguments with = a;
    with.erase("arquivo"), with.erase("para");
    if (!a.contains("nome")) with.insert_or_assign("nome", name.substr(0, name.rfind('.')));
    if (const std::string wrong = create_piece(c, with); !wrong.empty()) return wrong;
    c.edit(c.made).fields.insert_or_assign("malha.arquivo", file);
    if (const Flaws flaws = c.scene().flaws({c.made}); !flaws.empty()) return flaws[0].say();  // antes de pôr qualquer coisa na pasta

    // Só agora a pasta muda. O que entra fica anotado: se este pedido não valer, por isto ou pelo comando seguinte, sai tudo.
    const auto put = std::make_shared<std::vector<fs::path>>();
    c.made_outside([put] { std::error_code gone; for (auto i = put->rbegin(); i != put->rend(); ++i) fs::remove(*i, gone); });
    for (const auto& [from, target] : copies) {
        const fs::path whole = project / target, part = whole.string() + ".parte";  // tudo ou nada: grava ao lado e troca o nome
        std::vector<fs::path> missing;
        for (fs::path folder = whole.parent_path(); folder != project && !fs::exists(folder, bad); folder = folder.parent_path()) missing.push_back(folder);
        for (auto folder = missing.rbegin(); folder != missing.rend(); ++folder) if (fs::create_directory(*folder, bad)) put->push_back(*folder);
        put->push_back(part);
        if (!fs::copy_file(from, part, fs::copy_options::overwrite_existing, bad)) return at + "não consegui gravar " + target + " na pasta do projeto";
        put->push_back(whole);
        fs::rename(part, whole, bad);
        if (bad) return at + "não consegui gravar " + target + " na pasta do projeto";
    }
    return "";
}

// ---- revestir ----
static std::string coat(Change& c, const Arguments& a, const std::string& root) {
    const std::string id = text(a, "peca"), file = text(a, "material");
    Piece& piece = c.edit(id);
    const std::string mesh = piece.text("malha.arquivo");
    if (mesh.empty()) return id + ": não tem malha.arquivo; material é para a peça que mostra um modelo";
    if (!toml::inside(mesh)) return id + ", malha.arquivo: " + mesh + " não é um caminho a partir da pasta do projeto";
    std::string field = "material.arquivo", why;
    if (const auto part = a.find("parte"); part != a.end()) {
        const std::string model = (root.empty() ? "" : root + "/") + mesh;
        if (const std::string wrong = barred_model(model, c.forbids); !wrong.empty()) return mesh + ": " + wrong;
        const auto parts = model_parts(model, why);
        if (!parts) return mesh + ": " + why;
        const double* number = part->second.as<double>();
        const std::string* name = part->second.as<std::string>();
        const auto named = name ? std::count(parts->begin(), parts->end(), *name) : 0;
        size_t which = number && *number == std::floor(*number) && *number >= 1 && *number <= double(parts->size()) ? size_t(*number) : 0;
        if (named == 1) which = size_t(std::find(parts->begin(), parts->end(), *name) - parts->begin()) + 1;
        std::string all;
        for (size_t i = 0; i < parts->size(); i++) all += (i ? ", " : "") + std::to_string(i + 1) + " " + Value((*parts)[i].substr(0, 80)).write();
        if (named > 1) return "parte: " + mesh + " tem " + std::to_string(named) + " partes chamadas " + part->second.write() + ": diga o número. Ele tem " + all;
        if (!which) return "parte: " + part->second.write() + " não é parte de " + mesh + ", que tem " + all;
        field = "material.parte_" + std::to_string(which);
    }
    if (!a.contains("material")) return piece.fields.erase(field) ? "" : "material: a peça não tem " + field + " para tirar";
    if (const std::string wrong = barred_material(root, file, c.forbids); !wrong.empty()) return file + ": " + wrong;
    if (!MaterialFile::load(root, file, why)) return file + ": " + why;
    piece.fields.insert_or_assign(field, file);
    return "";
}

void teach_models(Editor& editor, std::string folder, uintmax_t most) {
    editor.teach(Rule{"malha.arquivo", "o modelo que a peça mostra: um .glb ou .gltf, a partir da pasta do projeto", Rule::Text, 0, 1000});
    editor.teach(Rule{"material.arquivo", "o material do modelo inteiro: um .material.toml, a partir da pasta do projeto", Rule::Text, 0, 1000});
    std::vector<Rule> rules{{"arquivo", "o .glb ou .gltf, onde ele estiver no disco", Rule::Text, 0, 4000}};
    for (const Command& known : editor.commands()) if (known.name == "usar") for (const Rule& rule : known.rules) if (rule.name != "arquivo") rules.push_back(rule);  // nome, numero, pai e em, como em `usar`
    rules.push_back({"para", "a pasta do projeto em que ele entra; sem isto, modelos", Rule::Text, 0, 1000, false});
    editor.teach(Command{"trazer", "Traz um modelo de fora para a pasta do projeto, cria a peça que o mostra e diz o número dela.", std::move(rules), [folder, most](Change& c, const Arguments& a) { return bring(c, a, folder, most); }});
    editor.teach(Command{"revestir", "Dá um material do projeto à peça, ou a uma parte do modelo dela. Sem material, volta o que veio no modelo.",
                         {{"peca", "a peça", Rule::OnePiece},
                          {"material", "o arquivo do material, como \"materiais/pedra.material.toml\"; sem isto, volta o que veio no modelo", Rule::Text, 0, 1000, false},
                          {"parte", "só uma parte do modelo: o número dela, contado de 1, ou o nome do material que veio nela", Rule::Any, -1e6, 1e6, false}},
                         [folder](Change& c, const Arguments& a) { return coat(c, a, folder); }});
}
}  // namespace atelie
