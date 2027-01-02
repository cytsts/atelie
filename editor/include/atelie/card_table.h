// SPDX-License-Identifier: MIT
// A tabela das fichas do jogo num painel: os tipos de um lado e, do outro, as fichas do tipo escolhido em linhas e colunas. Aqui estão as contas e o
// desenho com o pincel: o que aparece, o que um toque escolhe e o que se escreve numa célula. Toda mudança é um comando do editor, o mesmo do script e do
// agente, e a recusa dele fica em `message`, com o motivo. Só as linhas que aparecem são montadas e desenhadas. Não conhece janela nem placa de vídeo.
// Guia em docs/fichas.md.
//     CardTable table(editor);
//     table.place(body);                                   // a cada quadro, com o miolo do painel
//     if (tapped) table.tap(x, y);                         // escolhe o tipo, abre a célula, cria ou apaga a linha
//     table.write(typed), table.press(CardTable::Key::Enter);  // escreve na célula aberta, e manda o comando
//     draw_cards(brush, table);
#pragma once
#include <string>
#include <vector>

#include "atelie/brush.h"
#include "atelie/commands.h"
#include "atelie/dock.h"

namespace atelie {
class CardTable {
public:
    enum class Key { Enter, Escape, Up, Down, Left, Right, PageUp, PageDown };
    struct Type { Rect rect; std::string id, title; size_t count = 0; bool chosen = false; };
    struct Column { Rect rect; std::string id, title; };    // o cabeçalho; `id` vazio é a coluna do nome fixo da ficha
    struct Cell { Rect rect; int row = 0; std::string card, field, text; bool open = false; };  // `row` conta do começo da tabela; `field` vazio é o nome
    struct Row { Rect remove; int row = 0; std::string card; };  // o botão de apagar, à esquerda da linha

    // As medidas, na unidade de quem chama `place`.
    float line = 30, letter = 16, types_width = 210, name_width = 200, column_width = 170, remove_width = 30;

    explicit CardTable(Editor& e) : editor(e) {}            // o editor vive mais que a tabela

    // ---- o que aparece ----
    void place(Rect body);                                  // a cada quadro: as fichas podem ter mudado por outro caminho, como um desfazer
    const std::vector<Type>& types() const { return listed; }
    const std::vector<Column>& columns() const { return heads; }
    const std::vector<Row>& rows() const { return lines; }  // só as que aparecem
    const std::vector<Cell>& cells() const { return shown; }
    const std::string& type() const { return chosen; }      // o tipo escolhido; vazio se não há tipo nenhum
    Rect add() const { return adding; }                     // o botão que cria uma ficha
    Rect footer() const { return foot; }
    int first() const { return top; }                       // a primeira linha que aparece, contando do zero
    int total() const { return count; }                     // quantas fichas o tipo escolhido tem
    bool editing() const { return !open_card.empty(); }
    const std::string& typing() const { return buffer; }    // o que está escrito na célula aberta
    std::string message;                                    // a última recusa, com o motivo; ou o que foi desfeito
    bool refused = false;                                   // `message` é uma recusa
    int changes = 0;                                        // sobe a cada comando aceito, e a cada desfazer: é a hora de quem usa gravar

    // ---- mudar ----
    void choose(const std::string& type);
    bool tap(float x, float y);                             // verdadeiro se o toque era da tabela
    void scroll(int lines);                                 // positivo desce
    void write(const std::vector<char32_t>& typed);         // as letras, como vêm de `TextInput::read`; 8 apaga a última
    void press(Key);                                        // Enter manda o comando da célula aberta, e Esc desiste dela; as setas e as páginas rolam
    bool create();                                          // uma ficha nova, com um nome que ninguém usa, já aberta para escrever o nome certo
    bool remove(const std::string& card);
    bool open(const std::string& card, const std::string& field);  // abre a célula para escrever; no campo de sim ou não, troca direto
    bool commit();                                          // falso se o comando foi recusado: a célula continua aberta, e o motivo está em `message`
    void undo(), redo();
    void followed(const std::string& what, bool back);      // quem usa desfez, ou refez, por fora: fecha a célula e diz no rodapé o que foi; vazio, não havia o quê
    bool save(const std::string& folder);                   // as fichas que mudaram; falso se foi recusado, com o motivo em `message`
    // Por que há mudança que não foi para o disco; vazio, está tudo gravado. Só `save` o muda: Esc e o toque noutra célula apagam `message`, e não isto.
    const std::string& unsaved() const { return pending; }

private:
    bool run(const std::string& command, const Arguments& with);
    void reveal(const std::string& card);                   // rola até a ficha aparecer
    Editor& editor;
    Rect area, adding, foot;
    std::vector<Type> listed;
    std::vector<Column> heads;
    std::vector<Row> lines;
    std::vector<Cell> shown;
    std::string chosen, open_card, open_field, buffer, pending;
    int top = 0, left = 0, count = 0, fit = 0;              // `left`: a primeira coluna de campo que aparece; `fit`: quantas linhas cabem
};

// Desenha a tabela como `place` a deixou. O pincel não corta o que passar do miolo: por isso só vai o que cabe.
void draw_cards(Brush&, const CardTable&);
}  // namespace atelie
