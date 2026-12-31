// SPDX-License-Identifier: MIT
// Escreve ao lado de cada modelo e de cada cena o resumo dele, que uma IA lê no lugar do arquivo, e aponta o que ficou velho.
#include <cstdio>
#include <filesystem>
#include <set>

#include "atelie/image.h"
#include "atelie/summary.h"

using namespace atelie;
namespace fs = std::filesystem;

// Os modelos e as cenas da pasta, e os resumos que já há. Pasta escondida, out/ e build/ não são do projeto.
static void look(const fs::path& folder, std::set<std::string>& files, std::set<std::string>& summaries) {
    std::error_code bad;
    for (auto i = fs::recursive_directory_iterator(folder, fs::directory_options::skip_permission_denied, bad); !bad && i != fs::end(i); i.increment(bad)) {
        const std::string name = i->path().filename().string(), path = i->path().lexically_normal().generic_string();
        if (i->is_directory(bad)) { if (name.starts_with('.') || name == "out" || name == "build") i.disable_recursion_pending(); continue; }
        if (has_summary(path)) files.insert(path);
        if (name.ends_with(".resumo.json")) summaries.insert(path);
    }
}

int main(int argc, char** argv) {
    const bool only_look = argc > 1 && std::string_view(argv[1]) == "--conferir";
    if (argc < 2 + only_look || (!only_look && argv[1][0] == '-')) return fprintf(stderr, "uso, na pasta do projeto: resumo PASTA_OU_ARQUIVO...\n                          resumo --conferir PASTA_OU_ARQUIVO...\n"), 2;
    std::set<std::string> files, summaries;
    int bad = 0;
    for (int i = 1 + only_look; i < argc; i++) {
        const std::string path = fs::path(argv[i]).lexically_proximate(fs::current_path()).generic_string();
        if (fs::is_directory(path)) look(path, files, summaries);
        else if (has_summary(path) && fs::exists(path)) files.insert(path);
        else bad++, printf("%s: não é pasta, modelo .glb ou .gltf, nem cena .cena.toml\n", argv[i]);
    }
    Library library(".");
    for (const auto& file : files) {
        std::string why;
        const std::string now = summarize(file, library, why), name = summary_name(file);
        if (now.empty()) { bad++, printf("%s: %s\n", file.c_str(), why.c_str()); continue; }
        const auto was = load_file(name);
        const bool same = std::string(was.begin(), was.end()) == now;
        if (only_look && !same) bad++, printf("%s: %s: rode resumo %s\n", file.c_str(), was.empty() ? "não tem resumo" : "o resumo está velho", file.c_str());
        if (only_look || same) continue;
        if (save_file(name, now.data(), now.size())) printf("%s\n", name.c_str());
        else bad++, printf("%s: não consegui gravar\n", name.c_str());
    }
    for (const auto& name : summaries) if (const std::string file = name.substr(0, name.size() - summary_name("").size()); !fs::exists(file)) bad++, printf("%s: é o resumo de um arquivo que não existe mais: apague\n", name.c_str());
    if (!bad) printf("%zu %s em dia\n", files.size(), files.size() == 1 ? "resumo" : "resumos");
    return bad ? 1 : 0;
}
