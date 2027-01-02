// SPDX-License-Identifier: MIT
// Os mapas de um projeto: a árvore, em que cada um diz quem é o pai, e a conferência das passagens de um para outro.
//     MapTree tree = MapTree::load("jogo");               // lê todo .mapa.toml da pasta, e das que estão nela
//     for (const MapTree::Line& l : tree.lines()) ...     // na ordem em que se mostra, com a profundidade
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "atelie/tilemap.h"

namespace atelie {
// Se o arquivo fica dentro da pasta também depois de seguidos os atalhos: um projeto baixado não faz o programa ler o que é de fora dele.
bool stays_in(const std::filesystem::path& file, const std::filesystem::path& folder);
// O editor joga o que ainda não foi gravado numa pasta de atalhos para o projeto: nela, e só nela, o que está mesmo em `project` também está na pasta.
// Diga uma vez, antes de abrir o jogo.
void plays_copy_of(const std::filesystem::path& folder, const std::filesystem::path& project);
// A cena de um mapa, pelo nome: mapas/vila.mapa.toml é o de cenas/vila.cena.toml. Vazio se ele não fica em mapas/. Não olha se ela existe.
std::string scene_of_map(const std::string& map);

class MapTree {
public:
    static constexpr int MostLooked = 20000;                // arquivos e pastas que se olham; além disso a pasta não é a de um projeto
    static constexpr uintmax_t MostBytes = 64u << 20;       // de um mapa: maior do que isto, a árvore não o lê
    struct Line { std::string file; int depth; bool operator==(const Line&) const = default; };

    std::map<std::string, TileMap, std::less<>> maps;       // pelo caminho a partir da pasta do projeto; cada um sem os azulejos, como em `TileMap::outline`
    std::vector<std::string> unread;                        // os que não abriram, com o motivo

    static MapTree load(const std::string& root);           // as pastas que começam por ponto ficam de fora
    bool within(std::string file, const std::string& other) const;  // se `file` é o outro, ou fica dentro dele em qualquer altura; num círculo, para
    std::vector<Line> lines() const;                        // os filhos logo depois do pai. Quem não tem pai, ou diz um que não há, fica solto
    std::vector<std::string> flaws() const;                 // pai que não há ou que dá a volta, e passagem que leva a mapa que não há ou para fora dele
};
}  // namespace atelie
