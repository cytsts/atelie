// SPDX-License-Identifier: MIT
// O programa em volta do jogo: abre a placa de vídeo e a janela, chama o jogo a cada quadro e também roda sem janela, para
// provas e fotos. Quem usa herda de `Program`, diz o que desenhar e chama `run` no `main`. Exemplo em `exemplos/ola`.
#pragma once
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "atelie/actions.h"
#include "atelie/keyboard.h"
#include "atelie/mouse.h"
#include "atelie/quality.h"

struct Cmd; struct Queue; struct Renderer; struct RenderTarget; struct WindowDesc;
namespace atelie {
struct Options {
    std::string name = "atelie";                            // o título da janela e o nome do registro
    std::string no_gpu = "Este programa precisa de uma placa de vídeo com Vulkan 1.1 ou mais novo.";
    int width = 1920, height = 1080;
    bool headless = false;                                  // nem janela, nem tela, nem teclado: só `check`
    bool vsync = true;                                      // um quadro por vez que a tela mostra
    std::optional<Level> level;                             // o da primeira vez; sem ele, escolhe-se pela placa. `Program::quality` diz os tetos de cada um
    int cut_left = 0, cut_top = 0, cut_right = 0, cut_bottom = 0;  // quanto a tela perde em cada lado, em pontos: para ver no computador como fica com o recorte da câmera
    std::string record;                                     // com um caminho, grava nele tudo o que chega do teclado, do mouse, do controle e dos dedos
    int staging_mb = 64;                                    // a memória por onde as imagens sobem: tem de caber a maior delas, inteira
};

class Program {
public:
    virtual ~Program() = default;

    // ---- o que o jogo diz, na ordem em que é chamado ----
    virtual bool open() = 0;                                // `renderer` e `queue` já existem; falso não abre o programa
    virtual void add_shaders() {}
    virtual void add_targets(int /*largura*/, int /*altura*/) {}  // o tamanho da cena, que pode ser menor que a tela; de novo quando ele ou o nível muda
    virtual void add_pipelines() {}
    virtual void update(float /*segundos*/) {}              // com janela, uma vez por quadro, com `actions`, `keyboard` e `mouse` já lidos; sem ela, só em `replay`
    // Desenha um quadro e devolve a imagem pronta, em RESOURCE_STATE_SHADER_RESOURCE; a biblioteca a leva para a janela. As cores
    // têm de estar em sRGB, numa tela sem conversão (R8G8B8A8_UNORM). `frame` é 0 ou 1: a placa já acabou o último de mesmo número.
    virtual RenderTarget* draw(Cmd*, int frame) = 0;
    virtual void draw_on_top(Cmd*, int /*frame*/) {}        // por cima da cena já no tamanho da tela, `width()` por `height()`: botões e textos, que assim nunca borram
    virtual int check(const std::vector<std::string>& /*pedidos*/) { return 0; }  // sem janela; devolve quantos erros houve
    virtual void remove_pipelines() {}
    virtual void remove_targets() {}
    virtual void remove_shaders() {}
    virtual void close() {}
    virtual bool may_close() { return true; }               // a pessoa mandou fechar a janela: falso a mantém aberta, e quem recusou chama `quit` quando puder
    virtual void away(bool) {}                              // no celular, o programa saiu da frente (verdadeiro) ou voltou: `update` e `draw` já param sozinhos, e aqui se cala o som

    // ---- o que o jogo pode pedir ----
    void render();                                          // um quadro, já; é assim que `check` anda
    bool replay(const std::string& file);                   // em `check`: chama `update` com cada momento gravado, no tempo em que veio; falso, com aviso, se não der
    void quit();
    bool breathe();                                         // no meio de um `update` que demora, como o do jogo parado pelo depurador: a janela atende, e mostra de novo o que `draw` der. O tempo até aqui não conta para o próximo quadro. Falso: quem usa a fechou
    void toggle_fullscreen();                               // entra e sai dela
    bool fullscreen() const;
    void set_vsync(bool);                                   // um quadro por vez que a tela mostra; vale a partir do próximo quadro
    void capture_mouse(bool);
    void set_level(Level);                                  // em `open`, `update` ou `check`; vale a partir do próximo quadro, com telas e sombras refeitas
    std::vector<unsigned char> photo() const;               // a última imagem pronta, em RGB; espera a placa acabar
    bool save_photo(const std::string& png) const;
    void photograph_window(const std::string& png);         // o próximo quadro, como aparece nela; a pasta tem de existir
    bool fail(const std::string& why);                      // diz a quem usa por que não abriu; devolve falso, para `return fail(...)`
    bool has_window() const { return window; }
    int width() const, height() const;                      // a tela, onde ficam o mouse, os dedos e os botões
    int scene_width() const, scene_height() const;          // a cena, no nível de agora
    Area safe_area() const;                                 // a parte da tela sem o recorte da câmera nem as bordas de gesto: é a plataforma que diz. No Linux é a janela inteira, menos o que `Options` tirar

    bool off_record = false;                                // o próximo momento não vai para a gravação: quem o recebe não é o jogo. Mude em `update`

    Renderer* renderer = nullptr;
    Queue* queue = nullptr;
    WindowDesc* window = nullptr;                           // nulo sem janela
    Actions actions;                                        // o que o jogo pergunta: a ação, e não a tecla
    Keyboard keyboard;
    Mouse mouse;
    Quality quality;                                        // o nível de agora; os tetos podem mudar até `open` acabar
    // Milissegundos somados desde que abriu, para achar o que segura os quadros.
    struct Spent { double loop = 0, update = 0, wait = 0, draw = 0, present = 0, rest = 0; unsigned long long frames = 0; } spent;

private:
    friend class Shell;
    class Shell* shell = nullptr;
};

std::filesystem::path program_folder();
std::vector<std::string> read_options(int argc, char** argv, Options&);  // entende --sem-janela, --tela LARGURAxALTURA, --nivel celular|medio|alto, --recorte ESQUERDA,CIMA,DIREITA,BAIXO e --gravar ARQUIVO; devolve o resto, na ordem
int run(int argc, char** argv, Program&, const Options&, const std::vector<std::string>& requests = {});  // entra na pasta do programa: caminhos relativos se resolvem antes
}  // namespace atelie
