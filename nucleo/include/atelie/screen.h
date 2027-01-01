// SPDX-License-Identifier: MIT
// Uma tela do jogo escrita em texto, ou montada pelo script: caixas com botão, lista, texto, aba, imagem, controle deslizante e caixa de ligar.
// Aqui está só o que ela tem; onde cada coisa cai e o que foi acionado é `Screens`. O formato do arquivo está em docs/telas.md.
#pragma once
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/scene.h"

namespace atelie {
// Uma coisa da tela. Os campos são os do arquivo, e se leem como os de uma peça da cena: `number`, `text` e `yes`.
struct Control : Piece {
    enum Kind { Box, Text, Button, List, Tabs, Tab, Picture, Slider, Switch, Figure, Grid, Row };  // no arquivo: caixa, texto, botao, lista, abas, aba, imagem, deslizante, ligar, botao-figura, grade e fileira
    std::string id;
    Kind kind = Box;
    bool acts() const { return kind == Button || kind == List || kind == Tabs || kind == Slider || kind == Switch || kind == Figure; }  // recebe toque e foco
    bool seen() const { return yes("visivel", true); }
    bool on() const { return acts() && yes("ativo", true); }
    const Value::Texts& items() const { static const Value::Texts Empty; const Value* v = find("itens"); const auto* t = v ? v->as<Value::Texts>() : nullptr; return t ? *t : Empty; }
};
using ControlFields = std::map<std::string, Value, std::less<>>;

class GameScreen {
public:
    static constexpr int Format = 1;                        // a versão do arquivo: docs/formatos.md
    static constexpr const char* Itself = "tela";           // o nome da própria tela, para ler e mudar os campos dela
    float veil = .6f;                                       // quanto escurece o que está atrás: 0 é nada, 1 é preto
    bool grabs = true;                                      // fica com todo toque e toda tecla. Falso no placar: só os botões dele recebem, e o jogo segue por baixo
    bool built_in = false;                                  // veio pronta do Ateliê. Nem o arquivo nem o script a põem: a que toma o lugar de uma pronta já não é
    std::string first, back;                                // quem começa com o foco, e quem o Esc ou o B aciona

    const std::vector<Control>& controls() const { return all; }  // na ordem em que aparecem; a caixa vem antes do que está nela
    const Control* find(std::string_view id) const;
    // As mudanças devolvem por que não deu, ou nada. O que é recusado não muda nada. `position`: o lugar entre os que estão na mesma caixa, contado do um.
    std::string add(const std::string& id, std::string_view kind, const std::string& parent, const ControlFields& fields = {}, int position = 0);  // zero é no fim
    std::string move(std::string_view id, int position);    // com tudo o que está dentro
    std::string change(std::string_view id, std::string_view field, const Value& value);
    std::string remove(std::string_view id);                // com tudo o que está dentro
    std::optional<Value> read(std::string_view id, std::string_view field) const;  // o valor, ou o de costume se ninguém disse; nada se ela não tem o campo

    static std::optional<GameScreen> read_file(std::string_view text, Flaws& flaws);  // nada se há defeito; cada um vem com a linha
    static std::optional<GameScreen> load(const std::string& path, Flaws& flaws);  // o arquivo se chama NOME.tela.toml

private:
    Control* own(std::string_view id);
    std::vector<std::string> family(std::string_view id) const;  // ele e tudo o que está dentro
    std::string crowded(const Control& grid) const;         // o que está na grade e não tem casa nela
    std::string names_missing() const;                      // `first`, `back` ou uma aba escolhida que não existe
    std::vector<Control> all;
};

// Os campos que se pode dar a alguma coisa da tela, com o que cada um quer dizer: o script os oferece pelo nome.
struct ControlField { std::string_view name, kinds, about; };
std::vector<ControlField> control_fields();
}  // namespace atelie
