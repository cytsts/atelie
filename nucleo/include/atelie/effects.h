// SPDX-License-Identifier: MIT
// Movimentos e efeitos em 2D, chamados do script: a peça desliza, a carta vira, a tela escurece, treme e muda de tom, chove, sobe poeira e um golpe
// passa por cima da cena. Aqui se fazem as contas, em passo fixo e sem placa de vídeo; o que aparece vira imagem na lista de `Sprites`, que o
// motor desenha. O jogo não depende do efeito: desligado, o valor final chega logo e o aviso sai do mesmo jeito. Guia em docs/movimentos-e-efeitos.md.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "atelie/frames.h"
#include "atelie/image.h"
#include "atelie/script.h"

namespace atelie {
enum class Curve : uint8_t { Straight, SlowStart, SlowEnd, Spring };  // no script: reta, comeco-suave, fim-suave e mola, que passa do ponto e volta
float bend(Curve, float part);                              // de 0 a 1, quanto do caminho já foi feito; no começo é 0 e no fim é 1, exatos

// Para usar: `start` ao abrir a cena; a cada passo do jogo, `before`, os avisos e os scripts, e `after`; a cada quadro, `aim` antes de montar a lista
// de imagens e `draw` depois. `offer` põe as funções na lista do script.
class Effects {
public:
    static constexpr size_t MostMoves = 1000, MostDust = 512, MostDrops = 2000;
    static constexpr float Swing = 4;                       // a tela inteira vai de um extremo ao outro em 1/4 de segundo, no mínimo: nunca pisca mais de duas vezes por segundo
    struct Switch { std::string name, about; bool moves; bool on = true; };  // `moves`: também para no modo de movimento reduzido
    struct Notice { std::string event; std::vector<Value> with; };  // para `Script::send`: o nome que o script pediu e, se há, a peça; ou `aviso`, com o nome que o quadro marcado do golpe dá
    struct Strip { const FrameSheet* sheet = nullptr; int image = -1; };  // a folha de um golpe, e o número da imagem dela em `Sprite::image`

    explicit Effects(uint64_t seed = 1);
    Effects(const Effects&) = delete;                      // as funções do script apontam para este

    // ---- as opções ----
    std::vector<Switch> switches;                           // um por efeito, com o nome da função do script. A tela de opções lê daqui e muda `on` a qualquer hora
    bool reduced = false;                                   // movimento reduzido: o que anda, gira ou treme chega logo, e fica só o que aparece e some
    bool turn(std::string_view name, bool on);              // o mesmo, pelo nome; falso se não há

    // ---- o jogo ----
    std::function<Strip(const std::string&)> strips;        // quem acha a folha que o script pediu em `golpe`; sem folha, o script recebe o erro
    void offer(std::vector<ScriptFunction>&);               // pode ser antes de `start`
    void start(Editor&);                                    // cena nova: tudo para. O que escurecia a tela só sai dela no primeiro passo, para não clarear entre duas cenas; e o escuro e o tom pedidos já, com zero segundos, aparecem antes dele
    void forget();                                          // outro jogo: o escuro e o tom que o anterior deixou na tela saem já. Antes de `start`
    void idle(float seconds);                               // um quadro em que o jogo espera: nada anda e nenhum aviso sai, mas na tela o escuro e o tom vão até o fim do movimento que vale
    std::vector<Notice> before(float seconds);              // anda os movimentos e diz o que acabou, na ordem; mande tudo aos scripts
    void after(float seconds);                              // anda o que só se vê: chuva, poeira e o escuro da tela
    void aim(Camera2D&) const;                              // treme a câmera
    void draw(Sprites&, const Camera2D&, int width, int height, int art);  // muda o tom do que está na lista e põe o resto por cima; `art` é o número de `picture()`
    static Pixels picture();                                // a imagem da chuva, da poeira e do escuro: suba uma vez, com `Filter::Linear`

    // ---- o escuro, para quem troca de cena ----
    const Value::Numbers& cover() const { return veil; }    // vermelho, verde, azul, e quanto da tela o script tem coberto agora
    bool veil_moving() const { for (const Move& m : moves) if (m.kind == Veil && !m.lost) return true; return false; }  // há um `escurecer` em andamento, ou à espera da vez: o de cima ainda vai mudar

    // ---- para conferir ----
    size_t moving() const { return moves.size(); }
    size_t dust() const { return motes.size(); }

private:
    enum Kind : uint8_t { Slide, Turn, Grow, Tint, Fade, Flip, Veil, Tone, Shake, Rain, Dust, Strike };  // na ordem de `switches`
    using Numbers = Value::Numbers;
    struct Move {
        int id = 0, after = 0;                              // `after`: espera este acabar
        Kind kind = Slide;
        Curve curve = Curve::SlowEnd;
        std::string piece, event, file;                     // `file` e `cut`: a imagem do outro lado da carta
        Numbers from, to, cut;
        double seconds = 0, passed = 0, speed = 1;
        bool begun = false, done = false, swapped = false;
        bool lost = false;                                  // outro ficou com o mesmo valor: este só conta o tempo, e avisa
        Strip strip;
        FramePlayer player;
        float scale = 1;
        Vec2 at;                                            // onde o golpe está; se a peça some, fica no último lugar
    };
    struct Card { int flip = 0; Numbers size, shown; double wide = 1; };  // uma carta virando: quem a vira, o tamanho dela de frente, o que foi escrito e quanto da largura se vê
    struct Mote { Vec2 at, speed; float age, life, size; Color color; };
    struct Drop { float x, y, speed, length; };

    bool plays(Kind k) const { return switches[k].on && !(reduced && switches[k].moves); }
    Move* find(int id);
    int add(Move);
    void begin(Move&), show(Move&, float part);
    void write(const Move&, const char* field, Value);
    bool claim(const Move&, const std::string& what);      // ninguém pedido depois deste já mexeu nisto: o valor é dele
    void paint(const Move&, Card&), sync();                 // o tamanho vezes a largura; e o tamanho novo, se o script o mudou no meio da virada
    void swap(Move&), settle(const Move&);                  // a carta mostra o outro lado; e as viradas de antes desta, que ainda não trocaram, trocam
    Numbers read(const std::string& piece, const char* field, Numbers otherwise) const;
    std::optional<Vec2> place(const std::string& piece) const;
    std::vector<Move*> chain(int id);                       // este e os que esperam por ele; zero: todos
    void cancel(int id), hurry(int id, double times);
    void raise(Vec2 at, int count, Color);
    int current(Kind) const;                                // o movimento que vale no escuro ou no tom
    Numbers wanted(Kind, int& ahead, bool waiting = false) const;  // e o que a tela quer mostrar dele
    void chase(double most, const Numbers& to_veil, const Numbers& to_tone);  // o que se vê segue o que se pediu, no máximo este tanto
    void at_once(const Move&, Numbers& seen) const;         // pedido para já, antes do primeiro passo de uma cena: a tela abre com ele
    float chance();                                         // de 0 a 1, do sorteio daqui: não mexe no do jogo

    Editor* editor = nullptr;
    std::vector<Move> moves;                                // na ordem em que foram pedidos
    std::map<std::pair<std::string, std::string>, std::set<int>> newest;  // da peça e do valor, os pedidos que já mexeram nele: o último é o que fica, comece quando começar. Cancelado, sai daqui, e vale o de antes
    std::map<std::string, Card> cards;                      // pelo número da peça
    std::vector<Mote> motes;
    std::vector<Drop> drops;
    uint64_t seed, luck;
    int last = 0;
    Numbers veil, tone;                                     // o valor que o script pediu: vermelho, verde, azul e quanto; e o tom
    Numbers seen_veil, seen_tone;                           // e o que está na tela, que o segue sem piscar
    int veil_ahead = 0, tone_ahead = 0;                     // o movimento que a tela acabou antes da cena, enquanto o jogo esperava
    Vec2 shaking;
    double rain = 0, raining = 0;                           // quanto, e há quantos segundos
    bool fresh = true;                                      // a cena ainda não deu o primeiro passo, nem um quadro de espera
    double calm = 1;                                        // há quantos segundos a tela não mudou de uma vez
};
}  // namespace atelie
