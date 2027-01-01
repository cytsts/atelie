// SPDX-License-Identifier: MIT
// Os comandos do mapa de azulejos: pintar, acertar a borda, e dizer o que o jogo entende dele, com limites e desfazer. Escrevem-se como os da cena, e botão,
// script e agente usam os mesmos. Lista em docs/mapa-de-azulejos.md.
#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "atelie/commands.h"
#include "atelie/tilemap.h"

namespace atelie {

// O mapa na mão de um comando. O que ele pinta vai por `cells`, e o resto, por `outline`: é assim que todo comando se desfaz, sem escrever como.
struct Stroke {
    TileMap& map;
    Edits cells;                                            // passe a `paint`, `fill` e as outras, no lugar de `log`
    std::optional<TileMap> before;                          // o mapa sem os azulejos, como estava
    TileMap& outline();                                     // chame antes de mudar qualquer outra coisa; os azulejos e as regiões pintadas, só por `cells`
};

struct MapCommand {
    std::string name, about;
    std::vector<Rule> rules;                                // conferidas antes de rodar
    std::function<std::string(Stroke&, const Arguments&)> run;  // devolve por que não deu, ou nada
};

class MapEditor {
public:
    explicit MapEditor(TileMap map = {});
    const TileMap& map() const { return live; }
    const std::vector<MapCommand>& commands() const { return known; }
    void teach(MapCommand c);                               // um comando do jogo; com o nome de outro, fica no lugar dele

    // Se um comando não dá certo, ou deixaria o mapa com defeito, nada muda. Na resposta vem quantos lugares mudaram, ou por que não deu.
    Answer run(std::string_view line);                      // pintar camada="chao" em=[3, 4] terreno="grama"
    Answer run(const std::vector<std::string>& lines);      // todos ou nenhum, e um desfazer tira todos

    std::string undo();                                     // o que foi desfeito, ou nada se não havia o que desfazer
    std::string redo();
    size_t undoable() const { return now; }                 // quantos passos há para desfazer, e para refazer
    size_t redoable() const { return steps.size() - now; }

private:
    struct Step { std::string what; Edits cells; std::optional<std::pair<TileMap, TileMap>> outline; };
    std::string apply(Stroke& stroke, std::string_view line) const;
    TileMap live;
    std::vector<MapCommand> known;
    std::vector<Step> steps;
    size_t now = 0;                                         // quantos passos valem; os de depois são os desfeitos
};

}  // namespace atelie
