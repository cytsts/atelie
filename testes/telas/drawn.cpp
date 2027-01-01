// SPDX-License-Identifier: MIT
// As telas do jogo na placa de vídeo, conferidas na foto: o recorte fica limpo, cada coisa aparece onde a conta diz, e o que rola não vaza da caixa.
// Sem janela, confere no tamanho de --tela. Com janela, conta o que foi acionado, para `window.py`, que usa o mouse e o teclado.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "atelie/brush_renderer.h"
#include "atelie/program.h"
#include "atelie/screen_keys.h"
#include "atelie/screen_view.h"
#include "seen.h"

using namespace atelie;

namespace {
class Drawn : public Program {
public:
    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("falta a letra");
        on_gpu.open(renderer, brush);
        GameScreen s;
        const auto put = [&](const char* id, const char* kind, const char* in, const ControlFields& with) { if (const std::string why = s.add(id, kind, in, with); !why.empty()) printf("ERRO: %s: %s\n", id, why.c_str()), errors++; };
        put("alto", "caixa", "", {{"ancora", "cima-esquerda"}, {"largura", 500}, {"moldura", false}}), put("nome", "texto", "alto", {{"texto", "Maçã e Limão"}, {"tamanho", "titulo"}});
        put("meio", "caixa", "", {{"largura", 900}}), put("partes", "abas", "meio", {});
        put("um", "aba", "partes", {{"texto", "Um"}}), put("fases", "lista", "um", {{"itens", Value::Texts{"Praia", "Gruta", "Morro", "Vila", "Farol", "Cais", "Mangue", "Recife"}}, {"linhas", 3}});
        put("dois", "aba", "partes", {{"texto", "Dois"}}), put("volume", "deslizante", "dois", {{"texto", "Volume"}, {"valor", 50}}), put("mudo", "ligar", "dois", {{"texto", "Mudo"}});
        for (const char* id : {"ir", "ver", "ler", "sair"}) put(id, "botao", "meio", {{"texto", id}});
        screens.put("t", s), screens.open("t");
        return true;
    }
    void close() override { on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(); }
    void remove_shaders() override { on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(); }
    void remove_pipelines() override { on_gpu.remove_pipelines(); }
    void update(float dt) override {
        if ((waited += dt) > 200) quit();                   // se o teste morrer, o programa não fica aberto
        fit();
        for (const ScreenEvent& e : screens.update(keys.read(screens, dt, Vec2{Mouse::x(), Mouse::y()}))) printf("acionou %s %s\n", e.control.c_str(), e.value.write().c_str());
        screens.arrange();
        std::string now = "lugares";
        for (const auto& p : screens.shown()[0].spots) if (p.seen.w > 0) now += " " + p.id + " " + std::to_string(int((p.seen.x + p.seen.w / 2) * brush.scale)) + " " + std::to_string(int((p.seen.y + p.seen.h / 2) * brush.scale));
        if (waited > .3f && now != said) puts((said = now).c_str());
        if (const Vec2 m{Mouse::x(), Mouse::y()}; m.x != mouse_was.x || m.y != mouse_was.y) mouse_was = m, printf("mouse %.0f %.0f\n", double(m.x), double(m.y));
        if (keyboard.pressed(K_F10)) quit();
        seen.end_of_frame();
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        fit(), brush.rect(hex(0x806040), 0, 0, brush.width, brush.height);
        draw_screens(brush, screens);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        on_gpu.draw(cmd, frame, brush, width(), height());
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
        return image;
    }
    int check(const std::vector<std::string>&) override {
        const ScreenTheme& t = screens.theme;
        fit(), screens.update({});
        const auto shot = shoot();
        const Area a = safe_area();
        const auto dark = [&](size_t i) { const Color c = mix(hex(0x806040), t.veil, .6f); return near(shot, i, c); };
        long dirty = 0, drawn = 0;
        for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) {
            const size_t i = (size_t(y) * size_t(width()) + size_t(x)) * 3;
            (a.has({float(x) + .5f, float(y) + .5f}) ? drawn : dirty) += !dark(i);
        }
        expect(dirty == 0 && drawn > 1000, "sob o recorte só há o fundo escurecido (" + std::to_string(dirty) + " ponto(s) desenhado(s) ali)");
        int buttons = look(shot);
        const auto* title = screens.shown()[0].find("nome");
        long light = 0;
        for (float y = title->seen.y; y < title->seen.y + title->seen.h; y += 1 / brush.scale) for (float x = title->seen.x; x < title->seen.x + title->seen.w; x += 1 / brush.scale) light += near(shot, at(x, y), t.text);
        expect(light > 30, "o título tem letras, com " + std::to_string(light) + " pontos cheios");
        // Anda com a lista e com a caixa: fora do espaço de cada uma, a foto não muda.
        screens.update({.confirm = true}), screens.update({});   // o foco à vista, para ele também ser cortado
        const auto list = *screens.shown()[0].find("fases");
        if (list.seen.h > list.row * 2) {
            const Vec2 middle{list.view.x + list.view.w / 2, list.view.y + list.view.h / 2};
            screens.update({.mouse = middle}), rolls("a lista rola com a roda", list.view, [&] { screens.update({.mouse = middle, .wheel = 1.4f}); });
        }
        const auto box = *screens.shown()[0].find("meio");
        if (box.rolls()) rolls("a caixa rola com as setas", box.view, [&] { for (int i = 0; i < 12; i++) screens.update({.y = 1}), screens.update({}); });
        boards();
        screens.close("mesa"), screens.update({});
        buttons += look(shoot());                           // na janela pequena, só depois de rolar é que há botão à vista
        expect(buttons > 0, "viu " + std::to_string(buttons) + " botões");
        printf("%dx%d, caixa que rola: %s, %d erro(s)\n", width(), height(), box.rolls() ? "sim" : "não", errors);
        return errors;
    }

private:
    // Os botões inteiros à vista estão onde a conta diz; devolve quantos.
    int look(const std::vector<unsigned char>& shot) {
        bool right = true;
        int seen_now = 0;
        for (const auto& p : spots()) if (p.kind == Control::Button && p.seen.h > p.all.h - 1) seen_now++, right = right && near(shot, at(p.all.x + 8 * screens.unit(), p.all.y + p.all.h / 2), screens.theme.control);
        expect(right, "cada botão à vista aparece no lugar que a conta diz (" + std::to_string(seen_now) + ")");
        return seen_now;
    }
    // Um tabuleiro de três por três com uma peça por cima, e uma mão que não cabe: cada cor aparece onde a conta diz.
    void boards() {
        const Color colors[] = {hex(0xC02020), hex(0x20C020), hex(0x2020C0)};
        std::vector<uint8_t> dots;
        for (int i = 0; i < 48 * 16; i++) { const Color& c = colors[i % 48 / 16]; for (const float v : {c.r, c.g, c.b, 1.f}) dots.push_back(uint8_t(v * 255 + .5f)); }
        brush.set_picture(50, 48, 16, std::move(dots));
        screens.figure = [](const std::string& name) { return name == "folha.png" ? std::optional(ScreenPicture{50, {}}) : std::nullopt; };
        GameScreen s;
        const auto cut = [](int i) { return Value::Numbers{double(i) * 16, 0, 16, 16}; };
        const auto put = [&](const std::string& id, const char* kind, const char* in, const ControlFields& with) { if (const std::string why = s.add(id, kind, in, with); !why.empty()) expect(false, id + ": " + why); };
        put("c", "caixa", "", {{"largura", 1000}}), put("mesa", "grade", "c", {}), put("mao", "fileira", "c", {});
        for (int i = 1; i <= 9; i++) put("casa" + std::to_string(i), "botao-figura", "mesa", {{"figura", "folha.png"}, {"recorte", cut(0)}});
        put("peca", "imagem", "mesa", {{"casa", 5}, {"figura", "folha.png"}, {"recorte", cut(1)}, {"largura", 50}, {"altura", 100}});
        for (int i = 0; i < 12; i++) put("carta" + std::to_string(i), "botao-figura", "mao", {{"figura", "folha.png"}, {"recorte", cut(i % 3)}, {"largura", 150}, {"altura", 210}});
        s.change("casa9", "escolhido", true), s.change("carta4", "ativo", false);
        screens.put("mesa", s), screens.open("mesa"), screens.update({});
        const auto spot = [&](const std::string& id) { return screens.shown().back().find(id)->all; };
        const auto shot = shoot();
        bool cells = true, cards = true, seams = true;
        for (int i = 1; i <= 9; i++) { const auto r = spot("casa" + std::to_string(i)); cells = cells && near(shot, at(r.x + r.w * .15f, r.y + r.h * .5f), colors[0]); }
        for (int i = 0; i < 12; i++) { const auto r = spot("carta" + std::to_string(i)); cards = cards && near(shot, at(r.x + std::min(r.w, spot("carta1").x - spot("carta0").x) * .5f, r.y + r.h * .5f), i == 4 ? mix(hex(0), colors[1], .45f) : colors[i % 3]); }
        const auto a = spot("casa4"), b = spot("casa6");    // da beira da primeira à peça, e dela à última, nenhum ponto é do fundo
        for (float x = a.x + 2 / brush.scale + 4 * screens.unit(); x < b.x + b.w - 2 / brush.scale; x += 1 / brush.scale) { const size_t i = at(x, a.y + a.h * .8f); seams = seams && (near(shot, i, colors[0]) || near(shot, i, colors[1])); }
        const auto p = spot("casa5"), last = spot("casa9");
        expect(cells && seams, "as nove casas aparecem onde a conta diz, sem risco entre elas");
        expect(near(shot, at(p.x + p.w / 2, p.y + p.h / 2), colors[1]), "a peça fica por cima da casa");
        expect(cards, "de cada carta da mão se vê a beira, e a desligada é escura, sem mostrar a de baixo");
        expect(near(shot, at(last.x + last.w / 2, last.y + 2 * screens.unit()), screens.theme.chosen), "a escolhida tem a marca");
        screens.find("mesa")->change("peca", "recorte", cut(2)), screens.find("mesa")->change("peca", "casa", 1);
        const auto after = shoot();
        expect(near(after, at(p.x + p.w / 2, p.y + p.h / 2), colors[0]) && near(after, at(spot("casa1").x + p.w / 2, spot("casa1").y + p.h / 2), colors[2]), "a peça muda de casa e de figura sem refazer a tela");
    }
    // Faz rolar, e fora do espaço de quem rolou a foto não pode mudar. A folga é a do anel do foco; a barrinha fica na margem da direita.
    void rolls(const char* what, const atelie::Region& view, const std::function<void()>& move) {
        const auto before = shoot();
        move(), screens.arrange();
        const auto after = shoot();
        const float ring = 5 * screens.unit(), side = screens.theme.pad * screens.unit();
        long out = 0, in = 0;
        for (int y = 0; y < height(); y++) for (int x = 0; x < width(); x++) {
            const size_t i = (size_t(y) * size_t(width()) + size_t(x)) * 3;
            if (after[i] == before[i] && after[i + 1] == before[i + 1] && after[i + 2] == before[i + 2]) continue;
            const float ux = float(x) / brush.scale, uy = float(y) / brush.scale;
            (uy >= view.y - ring && uy < view.y + view.h + ring && ux >= view.x - ring && ux < view.x + view.w + side ? in : out)++;
        }
        expect(out == 0 && in > 200, std::string(what) + ", sem vazar (" + std::to_string(in) + " ponto(s) mudaram dentro, e " + std::to_string(out) + " fora)");
    }
    void expect(bool ok, const std::string& what) { printf("%s %s\n", ok ? "certo:" : "ERRO:", what.c_str()), errors += !ok; }
    const std::vector<Screens::Spot>& spots() const { return screens.shown()[0].spots; }
    std::vector<unsigned char> shoot() { render(), render(); return photo(); }
    size_t at(float x, float y) const { return (size_t(y * brush.scale) * size_t(width()) + size_t(x * brush.scale)) * 3; }
    static bool near(const std::vector<unsigned char>& p, size_t i, Color c) { return std::abs(p[i] - c.r * 255) < 3 && std::abs(p[i + 1] - c.g * 255) < 3 && std::abs(p[i + 2] - c.b * 255) < 3; }
    void fit() { const Area a = safe_area(); brush.begin(width(), height()), screens.space = screen_space(brush, {a.x, a.y, a.width, a.height}, actions.mm); }

    Screens screens;
    ScreenKeys keys{actions};
    Brush brush;
    BrushRenderer on_gpu;
    RenderTarget* image = nullptr;
    std::string said;
    Seen seen;
    Vec2 mouse_was;
    float waited = 0;
    int errors = 0;
};
}  // namespace

int main(int argc, char** argv) {
    Options o;
    o.name = "atelie-screens", o.width = 900, o.height = 600;
    const auto rest = read_options(argc, argv, o);
    static Drawn d;
    return run(argc, argv, d, o, rest);
}
