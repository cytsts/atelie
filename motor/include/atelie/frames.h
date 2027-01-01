// SPDX-License-Identifier: MIT
// Animação em quadros: uma folha de quadros vira animações com nome, cada quadro com o seu tempo, e um quadro marcado avisa quando é alcançado.
// Quem manda é o tempo, nunca o número de quadros desenhados: a animação dura o mesmo a 30, 60 ou 144 quadros por segundo. Aqui só se fazem
// contas, sem placa de vídeo; o arquivo em texto é de `frames_file.h`, no núcleo. Guia em docs/animacao-em-quadros.md.
#pragma once
#include <string>
#include <string_view>
#include <vector>

#include "atelie/sprites.h"

namespace atelie {
struct FrameGrid {                                          // a grade da folha, com as medidas de `cell`, em pontos da folha
    int columns = 1, w = 0, h = 0;                          // quantos quadros por linha, e o tamanho de cada um
    int margin = 0, gap = 0;                                // a beira da folha, e o espaço entre dois vizinhos
    bool operator==(const FrameGrid&) const = default;
};

struct FrameClip {                                          // uma animação, como "anda", "para" e "pula"
    struct Frame {
        int cell = -1;                                      // o número do quadro na grade; negativo: vale `region`
        Region region;                                      // um pedaço qualquer, para a folha que não é em grade
        float seconds = .1f;                                // quanto tempo este quadro fica na tela
        std::string cue;                                    // o aviso dado quando o quadro é alcançado, como "passo"; vazio: nenhum
        bool operator==(const Frame&) const = default;
    };
    std::string name;
    std::vector<Frame> frames;
    bool loop = true;                                       // repete; falso: para no último quadro
    float seconds() const;                                  // quanto dura uma volta
    bool operator==(const FrameClip&) const = default;
};

struct FrameSheet {
    std::string heading;                                    // os comentários do topo do arquivo, como o da licença
    std::string image;                                      // o arquivo da folha; quem o abre é o jogo
    FrameGrid grid;
    std::vector<FrameClip> clips;

    // Uma animação com quadros da grade, todos com o mesmo tempo. O que devolve vale até a próxima chamada: é por ele que se muda o tempo de
    // um quadro ou se põe um aviso.
    FrameClip& add(std::string name, const std::vector<int>& cells, float seconds = .1f, bool loop = true);
    int find(std::string_view name) const;                  // -1 se não há animação com esse nome
    Region region(const FrameClip::Frame&) const;           // o pedaço da folha que o quadro mostra
    bool operator==(const FrameSheet&) const = default;
};

// Toca uma animação da folha. Os nomes são os da animação com ossos, em `animation.h`: `play`, `advance`, `speed` e `loop`.
class FramePlayer {
public:
    const FrameSheet* sheet = nullptr;                      // tem de durar mais do que quem a toca; trocada, o próximo `play` começa do zero
    float speed = 1;                                        // 2 toca no dobro da velocidade; zero ou menos, fica parado
    bool paused = false;
    std::vector<std::string> cues;                          // os avisos do último `advance`, na ordem em que foram alcançados

    // Troca de animação, e começa do primeiro quadro. Pedir a que já toca não muda nada, a não ser com `restart`. Falso se a folha não tem
    // esse nome: segue a de antes.
    bool play(std::string_view name, bool restart = false);
    // Anda o tempo. Cada quadro marcado que foi alcançado no caminho entra em `cues`, uma vez por passagem, mesmo que o passo pule vários
    // quadros de uma vez. Parado no fim, em pausa ou sem tempo para andar, não avisa de novo.
    void advance(float seconds);
    const FrameClip* clip() const;                          // a que toca; nulo se nenhuma
    int frame() const;                                      // o lugar do quadro de agora na animação, contado do zero
    Region region() const;                                  // o pedaço da folha a mostrar agora: é o `Sprite::region`
    float time() const;                                     // segundos desde o começo desta volta
    bool ended() const;                                     // a que não repete chegou ao fim

private:
    const FrameSheet* played = nullptr;                     // a folha em que `playing` vale
    int playing = -1, at = 0;
    double into = 0;                                        // segundos já passados dentro do quadro `at`
    bool fresh = false;                                     // o quadro de agora ainda não deu o aviso dele
};
}  // namespace atelie
