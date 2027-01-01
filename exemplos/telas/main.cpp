// SPDX-License-Identifier: MIT
// As telas de um jogo pequeno: começo, opções com abas, placar, pausa e uma mesa com tabuleiro e cartas, descritas em texto e ligadas por um script. O jogo atrás é só colher limões.
//   telas                                             abre a janela
//   telas --sem-janela <foto.png> [tela] [aba]        guarda a imagem com a tela aberta: inicio, opcoes, placar, pausa ou mesa
//   telas --sem-janela --provas <pasta>               a foto e o tempo de cada tela, para ferramentas/comparar.py
//   telas --ensaio <foto.png> [tela] [aba]            abre a janela, guarda como ela aparece e fecha
//   com --tela 450x900 e --recorte 0,60,0,30          vê-se como fica noutro tamanho, e com um recorte de câmera em cima
#include <cmath>
#include <cstdio>

#include "atelie/brush_renderer.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "atelie/screen_keys.h"
#include "atelie/screen_script.h"
#include "atelie/screen_view.h"

using namespace atelie;

namespace {
// A arte da mesa, feita de contas: a casa, o xis, a bola e a carta, numa folha de 480 por 128. Num jogo, é um arquivo da pasta do projeto.
std::vector<uint8_t> table_art() {
    std::vector<uint8_t> o;
    for (int y = 0; y < 128; y++) for (int x = 0; x < 480; x++) {
        Color c = with(hex(0), 0);
        const auto lay = [&](Color with_color, float outside) { const float a = std::clamp(.5f - outside, 0.f, 1.f), all = a + c.a * (1 - a); if (all > 0) c = with(mix(c, with_color, a / all), all); };  // `outside`: pontos até a beira da forma
        const auto slab = [&](float w, float h, float round, float u, float v) { const float dx = std::fabs(u - w / 2) - w / 2 + round, dy = std::fabs(v - h / 2) - h / 2 + round; return std::hypot(std::max(dx, 0.f), std::max(dy, 0.f)) + std::min(std::max(dx, dy), 0.f) - round; };
        const float u = float(x % 128) + .5f, v = float(y) + .5f, a = u - 64, b = v - 64;
        if (x < 128) lay(hex(0x7A5632), -1), lay(hex(0xD8B483), slab(122, 122, 8, u - 3, v - 3));
        else if (x < 256) lay(hex(0xB3362B), std::max(std::min(std::fabs(a - b), std::fabs(a + b)) * .7071f - 9, std::max(std::fabs(a), std::fabs(b)) - 40));
        else if (x < 384) lay(hex(0x23608F), std::fabs(std::hypot(a, b) - 36) - 9);
        else lay(hex(0x3A3F4C), slab(96, 128, 10, u, v)), lay(hex(0x5E7FA8), slab(91, 123, 8, u - 2.5f, v - 2.5f)), lay(hex(0x42618A), slab(76, 108, 4, u - 10, v - 10));
        for (const float k : {c.r, c.g, c.b, c.a}) o.push_back(uint8_t(k * 255 + .5f));
    }
    return o;
}

class Lemons : public Program {
public:
    std::string rehearsal, which, tab;
    bool proofs = false;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, brush), clock.open(renderer, queue, quality);
        brush.set_picture(1, 480, 128, table_art());
        screens.figure = [](const std::string& name) { return name == "arte/mesa.png" ? std::optional(ScreenPicture{1, {}}) : std::nullopt; };
        for (const std::string& wrong : screens.load("arquivos")) return fail(wrong);
        auto list = script_functions(editor);
        for (auto& f : screen_functions(screens)) list.push_back(std::move(f));
        script = lua_script(std::move(list));
        script->open("telas.lua"), script->send(Script::Start);
        actions.bind(Pick, {Source::tap()}), actions.bind(Pause, {K_ESCAPE, K_P, GPAD_START}), actions.bind(Fullscreen, {K_F11});
        if (!which.empty() && !show(which)) return fail("não há uma tela chamada " + which);
        return !script->error() || fail(script->error()->say());
    }
    void close() override { clock.close(), on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        if (actions.pressed(Fullscreen)) toggle_fullscreen(), screens.find("opcoes")->change("cheia", "ligado", !screens.find("opcoes")->find("cheia")->yes("ligado"));
        // O jogo pergunta antes de as telas andarem: a mesma batida de Esc não fecha a pausa e a abre de novo.
        if (!screens.grabs()) {
            now += dt;
            if (actions.pressed(Pause)) screens.open("pausa");
            else if (actions.pressed(Pick)) script->send("colheu");
        }
        fit();
        const auto events = screens.update(keys.read(screens, dt, Vec2{Mouse::x(), Mouse::y()}));
        for (const ScreenEvent& e : events) if (e.control == "sair") quit(); else if (e.control == "cheia") toggle_fullscreen();
        if (!send(*script, events)) fprintf(stderr, "%s\n", script->error()->say().c_str()), quit();
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        fit(), paint(), draw_screens(brush, screens), clock.begin(cmd, frame);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        clock.measure(cmd, Effect{"pincel", Level::Phone}, [&] { on_gpu.draw(cmd, frame, brush, width(), height()); });
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), clock.end(cmd);
        return image;
    }
    int check(const std::vector<std::string>& requests) override {
        if (requests.empty()) return 1;
        if (proofs) return prove(*this, clock, {{"telas-inicio", [this] { show("inicio"); }}, {"telas-opcoes", [this] { show("opcoes"); }}, {"telas-placar", [this] { show("placar"); }}, {"telas-mesa", [this] { show("mesa"); }}}, requests[0]);
        for (int i = 0; i < 3; i++) render();
        return save_photo(requests[0]) ? 0 : 1;
    }

private:
    enum { Pick, Pause, Fullscreen };
    bool show(const std::string& name) {                    // só ela, ou ela por cima do placar
        while (screens.close()) {}
        if (name == "pausa") screens.open("placar");
        return screens.open(name).empty() && (tab.empty() || screens.find(name)->change("partes", "escolhida", tab).empty());
    }
    void fit() {
        const Area a = safe_area();
        brush.begin(width(), height()), screens.space = screen_space(brush, {a.x, a.y, a.width, a.height}, rehearsal.empty() ? actions.mm : 96 / 25.4f);  // o ensaio tem a medida de quando não há janela, para a foto sair igual em qualquer monitor
    }
    void paint() {                                          // o jogo: o mar, a praia e o limoeiro
        const float w = brush.width, h = brush.height, x = w * .5f, y = h * .62f, u = std::min(w, h) / 1080;
        brush.rect(hex(0x8FD3E8), 0, 0, w, h), brush.fade(hex(0x2D83B5), 0, 0, w, h * .55f, true, false);
        brush.rect(hex(0x2B8FA8), 0, h * .55f, w, h * .45f), brush.symbol(Symbol::Disc, hex(0xE9D49A), x - 620 * u, y - 30 * u, 1240 * u, 420 * u);
        brush.rect(hex(0x6B4A2F), x - 22 * u, y - 300 * u, 44 * u, 420 * u);
        for (int i = 0; i < 7; i++) brush.symbol(Symbol::Disc, mix(hex(0x2F7A3B), hex(0x4FA04C), float(i % 3) / 2), x + (float(i % 4) * 110 - 290) * u, y - (380 + float(i / 4) * 130 + float(i % 2) * 40) * u, 260 * u, 230 * u);
        for (int i = 0; i < 9; i++) brush.symbol(Symbol::Disc, hex(0xF6D935), x + (std::sin(float(i) * 2.1f) * 230 - 16) * u, y + (std::cos(float(i) * 1.3f) * 100 - 330 + std::sin(now * 2 + float(i)) * 4) * u, 34 * u, 40 * u);
    }

    Editor editor;
    Screens screens;
    ScreenKeys keys{actions};
    std::unique_ptr<Script> script;
    Brush brush;
    BrushRenderer on_gpu;
    GpuClock clock;
    RenderTarget* image = nullptr;
    float now = 0, waited = 0;
    bool asked = false;
};
}  // namespace

int main(int argc, char** argv) {
    Options options;
    options.name = "Telas do jogo", options.width = 1600, options.height = 900;
    auto requests = read_options(argc, argv, options);
    static Lemons lemons;
    bool rehearsal = false;
    if (!requests.empty() && (requests[0] == "--ensaio" || requests[0] == "--provas")) (requests[0] == "--provas" ? lemons.proofs : rehearsal) = true, requests.erase(requests.begin());
    if (requests.size() > 1) lemons.which = requests[1];
    if (requests.size() > 2) lemons.tab = requests[2];
    if (!requests.empty()) requests[0] = std::filesystem::absolute(requests[0]).string();
    if (rehearsal && !requests.empty()) lemons.rehearsal = requests[0];
    return run(argc, argv, lemons, options, requests);
}
