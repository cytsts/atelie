// SPDX-License-Identifier: MIT
// Montar a cena com o ponteiro: escolher uma peça, movê-la e girá-la pelas alças ou por número, alinhada na grade e grudada nos pontos de encaixe.
// Também criar uma peça onde o ponteiro aponta no chão, duplicar e apagar a escolhida, e dar a lista das peças em árvore.
// Toda mudança passa pelos comandos do núcleo, e por isso se desfaz. Aqui não há janela nem placa de vídeo: entra onde o ponteiro está, sai a cena.
// Guia em docs/montar.md.
//     Arrange arrange(scene, "meu-jogo", "fases/rua.cena.toml", read);
//     arrange.tap(x, y, view);                                // um clique escolhe
//     if (arrange.drag(held, from, at, view)) unsaved = true;  // a cada quadro; verdadeiro quando a cena mudou
//     arrange.set("giro", 2, "90"), arrange.undo();
//     arrange.create(0, x, y, view), arrange.duplicate(), arrange.erase();  // cada um é um passo do mesmo desfazer
#pragma once
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "atelie/commands.h"
#include "atelie/handles.h"
#include "atelie/shapes.h"
#include "atelie/sight.h"
#include "atelie/snap.h"

namespace atelie {
class Arrange {
public:
    using Read = Shapes::Read;

    // `folder` é a pasta do projeto e `file` o caminho da cena a partir dela, para as peças prontas. Sem `read`, peça com malha aparece como caixa.
    // `cards` são as fichas do jogo: a vista não as mostra, mas elas mudam pelos mesmos comandos e se desfazem na mesma fila.
    explicit Arrange(Scene scene = {}, std::string folder = {}, std::string file = {}, Read read = {}, Cards cards = {});
    Arrange(const Arrange&) = delete;                       // os comandos guardam o endereço da biblioteca daqui
    Arrange& operator=(const Arrange&) = delete;

    const Scene& scene() const { return editor.scene(); }   // a que se grava
    Editor& commands() { return editor; }                   // para outro painel da janela, como a tabela das fichas, que não mexe na cena. Desfazer é só por `undo`, daqui: a vista precisa acompanhar
    const Scene& shown() const { return whole; }            // a inteira, com as peças prontas abertas e o arrasto que ainda não foi solto
    const std::vector<Target>& targets() const { return seen; }  // o que se vê e se escolhe: uma caixa ou uma malha por peça
    Shapes& shapes() { return models; }                     // os modelos já lidos, para quem mostra outra cena da mesma pasta
    std::string owner(const std::string& id) const { return id.substr(0, id.find('/')); }  // de quem é o que se clicou: a peça pronta inteira
    Flaws flaws;                                            // o que não deu para abrir ou ler, para mostrar a quem usa

    Viewpoint sight;
    bool look_at(const std::string& piece = {});            // põe a peça inteira na vista; sem dizer qual, a cena toda. Falso se não há o que olhar
    std::string chosen;                                     // o número da peça escolhida; vazio se nenhuma
    Grid grid;                                              // o passo que a cena diz
    void set_flat_step(double step);                        // o passo da cena 2D que não diz o dela, em pontos: quem sabe o tamanho do azulejo é a vista
    float reach = .5f;                                      // de quão perto, em metros, um ponto de encaixe puxa a peça
    float slop = 4;                                         // o ponteiro anda isto, na unidade da vista, antes de o arrasto valer: um clique não mexe em nada

    // ---- o ponteiro, na unidade da vista ----
    bool tap(float x, float y, Rect view);                  // escolhe a peça sob o ponteiro, ou nenhuma; verdadeiro se a escolha mudou
    // A cada quadro, com o arrasto como vem de `Actions::drag`. Quem começa numa alça leva a peça; quem começa fora gira a câmera, ou anda com ela se
    // `pan`. Com `loose`, a peça não para na grade nem gruda. Ao soltar, o lugar novo vira um comando só. Verdadeiro no quadro em que a cena mudou.
    bool drag(bool held, Vec2 from, Vec2 at, Rect view, bool pan = false, bool loose = false);
    void cancel();                                          // larga o arrasto, e a peça ou a câmera volta para onde estava
    Grip holding() const { return mode == Mode::Carrying ? grip : Grip::None; }
    bool carrying() const { return mode == Mode::Carrying; }
    std::optional<Handles> handles(Rect view) const;        // as da peça escolhida
    const std::optional<Join>& joined() const { return stuck; }  // durante o arrasto: em que ponto de encaixe a peça está grudada
    std::string refused;                                    // por que o último arrasto, ao ser solto, não entrou na cena; vazio se entrou

    // ---- criar, duplicar e apagar: cada um é um passo do desfazer, e devolve por que não deu ----
    // O que se pode criar: com `file`, uma peça pronta do projeto; com `size`, uma caixa dessa medida, em metros; sem nenhum dos dois, uma peça vazia.
    struct Offer { std::string label, file; Vec3 size; bool ends = false; };  // `ends`: com um ponto de encaixe em cada ponta de x
    const std::vector<Offer>& offers() const { return offered; }  // as formas simples e, depois, as cenas da pasta do projeto que podem entrar nesta
    std::optional<Vec3> ground(float x, float y, Rect view) const;  // onde o ponteiro aponta no chão, já na grade; vazio se ali é céu, ou longe demais
    std::string create(size_t offer, float x, float y, Rect view);  // põe ali uma peça nova, com um nome que nenhuma outra tem, e a escolhe
    std::string create(size_t offer, Vec3 spot);            // o mesmo, num lugar já sabido: é como a cena 2D cria
    std::string duplicate();                                // outra igual à escolhida, com o que está nela, um passo da grade ao lado; a nova fica escolhida
    std::string erase();                                    // tira a escolhida, com tudo o que está nela

    // ---- a lista das peças ----
    struct Row { std::string id; int depth = 0; };          // `depth`: quantos pais ela tem
    std::vector<Row> rows() const;                          // as peças desta cena em árvore: cada uma seguida das que estão nela, por ordem de nome
    std::string label(const std::string& id) const;         // como a peça aparece na lista: o nome, ou o número fixo se ela não tem nome
    bool choose(const std::string& id);                     // pela lista; verdadeiro se a escolha mudou

    // ---- por número, e desfazer ----
    std::array<double, 3> numbers(std::string_view field) const;  // "em" ou "giro" da peça escolhida; na cena 2D, o giro vem no terceiro
    std::array<double, 3> numbers(const Piece&, std::string_view field) const;
    // Um número só, como se escreve: "2,5" ou "2.5". Devolve por que não deu. Texto vazio mantém o valor que havia, e não vira passo.
    std::string set(std::string_view field, int axis, std::string_view text);
    Answer run(const std::vector<std::string>& lines);      // qualquer comando do núcleo; a vista acompanha, e o arrasto em curso é largado
    // A escolha acompanha: se a peça escolhida deixa de existir, nada fica escolhido. Em `what` vem o que foi desfeito ou refeito, da cena ou das fichas.
    bool undo(std::string* what = nullptr), redo(std::string* what = nullptr);
    size_t undoable() const { return editor.undoable(); }   // quantos passos há para desfazer; o teto é o do núcleo, `Editor::keep`
    size_t redoable() const { return editor.redoable(); }
    bool save(const std::string& path, Flaws& why) const { return editor.scene().save(path, why); }
    int changes = 0;                                        // quantas vezes a cena mudou, contando desfazer e refazer: para saber se há o que gravar

private:
    void refresh(), place_all(), find_offers(const std::string& folder);
    Value place_value(const std::array<double, 3>&) const;  // o lugar como a cena o escreve: dois números na 2D, três na 3D
    std::string fresh_name(std::string like) const;
    Answer apply(const std::vector<std::string>& lines);
    bool drop(), step(bool back, std::string* what);

    Library library;
    Editor editor;
    std::string file;
    Shapes models;
    Scene whole;
    std::vector<Offer> offered;
    std::vector<Target> seen;
    enum class Mode { Idle, Looking, Carrying, Ignored } mode = Mode::Idle;
    Grip grip = Grip::None;
    bool moved = false;
    double flat_step = 0;
    Vec2 last;
    Viewpoint sight_before;
    Handles held;
    std::array<double, 3> at_before{}, turn_before{};
    std::optional<Join> stuck;
};
}  // namespace atelie
