// SPDX-License-Identifier: MIT
#include "atelie/map_tree.h"

#include <algorithm>
#include <filesystem>
#include <functional>
#include <set>

namespace atelie {
std::string scene_of_map(const std::string& map) {
    static const std::string From = "mapas/", End = ".mapa.toml";
    if (!map.starts_with(From) || !map.ends_with(End) || map.size() <= From.size() + End.size()) return "";
    return "cenas/" + map.substr(From.size(), map.size() - From.size() - End.size()) + ".cena.toml";
}
namespace fs = std::filesystem;
static fs::path links, original;                            // a pasta de atalhos que se joga, e a do projeto dela
void plays_copy_of(const fs::path& folder, const fs::path& project) {
    std::error_code none;
    links = fs::canonical(folder, none), original = fs::canonical(project, none);
}
bool stays_in(const fs::path& file, const fs::path& folder) {
    std::error_code bad, worse;
    const auto real = fs::weakly_canonical(file, bad), top = fs::weakly_canonical(folder, worse);
    const auto under = [&](const fs::path& home) { return std::mismatch(home.begin(), home.end(), real.begin(), real.end()).first == home.end(); };
    return !bad && !worse && (under(top) || (!original.empty() && top == links && under(original)));
}
MapTree MapTree::load(const std::string& root) {
    MapTree tree;
    std::error_code bad;
    int looked = 0;
    for (fs::recursive_directory_iterator i(root, fs::directory_options::skip_permission_denied, bad), end; !bad && i != end; i.increment(bad)) {
        if (++looked > MostLooked) { tree.unread.push_back("a pasta tem mais de " + std::to_string(MostLooked) + " arquivos: a árvore pode estar incompleta"); break; }
        std::error_code unseen;
        const std::string name = i->path().filename().string();
        if (i->is_directory(unseen)) { if (name.starts_with(".")) i.disable_recursion_pending(); continue; }
        if (!name.ends_with(".mapa.toml")) continue;
        const std::string file = i->path().lexically_relative(root).generic_string();
        if (i->is_symlink(unseen) && !stays_in(i->path(), root)) { tree.unread.push_back(file + ": é um atalho para fora da pasta do projeto"); continue; }
        if (i->is_regular_file(unseen) && i->file_size(unseen) > MostBytes) { tree.unread.push_back(file + ": passa de " + std::to_string(MostBytes >> 20) + " MB, e a árvore não o leu"); continue; }
        Flaws flaws;
        if (const auto map = TileMap::load(i->path().string(), flaws)) tree.maps.emplace(file, map->outline());
        else tree.unread.push_back(file + ": " + flaws[0].say());
    }
    return tree;
}
bool MapTree::within(std::string file, const std::string& other) const {
    std::set<std::string> passed;
    for (auto at = maps.find(file); at != maps.end() && passed.insert(file).second; at = maps.find(file)) {
        if (file == other) return true;
        file = at->second.parent;
    }
    return false;
}
std::vector<MapTree::Line> MapTree::lines() const {
    std::map<std::string, std::vector<std::string>> inside;
    std::vector<std::string> loose;
    for (const auto& [file, map] : maps) if (!map.parent.empty() && map.parent != file && maps.contains(map.parent)) inside[map.parent].push_back(file); else loose.push_back(file);
    std::vector<Line> all;
    std::set<std::string> shown;
    const std::function<void(const std::string&, int)> put = [&](const std::string& file, int depth) {
        if (!shown.insert(file).second) return;
        all.push_back({file, depth});
        if (const auto i = inside.find(file); i != inside.end()) for (const std::string& child : i->second) put(child, depth + 1);
    };
    for (const std::string& file : loose) put(file, 0);
    for (const auto& [file, map] : maps) put(file, 0);      // os que só têm pai em círculo também aparecem
    return all;
}
std::vector<std::string> MapTree::flaws() const {
    std::vector<std::string> wrong = unread;
    const auto missing = [&](const std::string& file) -> std::string {  // o que está na pasta e não se leu não é o mesmo que o que não há
        for (const std::string& u : unread) if (u.starts_with(file + ": ")) return "não foi lido: " + u.substr(file.size() + 2);
        return "não está no projeto";
    };
    for (const auto& [file, map] : maps) {
        if (!map.parent.empty() && !maps.contains(map.parent)) wrong.push_back(file + ": o pai, " + map.parent + ", " + missing(map.parent));
        if (within(map.parent, file)) wrong.push_back(file + ": ele fica dentro de si mesmo na árvore, por " + map.parent);  // o círculo de outros, quem está nele já diz
        for (const auto& [id, p] : map.passages) {
            const auto to = p.to.empty() ? maps.find(file) : maps.find(p.to);
            if (to == maps.end()) wrong.push_back(file + ", passagem." + id + ": leva a " + p.to + ", que " + missing(p.to));
            else if (int x = p.x, y = p.y; to->second.wrap(x, y), !to->second.area.empty() && !to->second.area.has(x, y)) wrong.push_back(file + ", passagem." + id + ": chega em [" + std::to_string(p.x) + ", " + std::to_string(p.y) + "], fora do tamanho de " + to->first);
        }
    }
    return wrong;
}
}  // namespace atelie
