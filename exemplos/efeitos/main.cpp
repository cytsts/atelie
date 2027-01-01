// SPDX-License-Identifier: MIT
// Um de cada movimento e efeito 2D, chamados de um script: efeitos.lua, ao lado deste arquivo.
//   efeitos                                    abre a janela
//   efeitos --sem-janela [--no-segundo 1.2] <foto.png>   guarda a imagem daquele momento, sem janela nem teclado
//   efeitos --sem-janela --medir               diz quanto cada efeito custa
//   efeitos --sem-janela --provas <pasta>      uma foto com cada efeito no meio, e o tempo, para ferramentas/comparar.py
//   efeitos --ensaio <foto.png>                abre a janela, guarda como ela aparece e fecha
// Com --desligados nenhum efeito funciona; com --sem chuva, só ela não; e com --reduzido vale o movimento reduzido.
#include <chrono>
#include <cstdio>
#include <string>

#include "art.h"
#include "atelie/brush_renderer.h"
#include "atelie/effects.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "atelie/sprite_renderer.h"

using namespace atelie;
static constexpr float Tall = 180, Step = 1 / 60.f;         // quantos pontos da cena cabem na altura da tela, e quanto dura um passo
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Quando cada efeito está no meio, pelo roteiro do script.
struct Middle { const char* name; float second; };
static constexpr Middle Middles[] = {{"deslizar", .8f}, {"golpe", 1.14f}, {"poeira", 1.25f}, {"tremer", 1.2f}, {"rodar", 2.7f}, {"crescer", 2.8f}, {"virar", 4.15f}, {"colorir", 6.15f}, {"opacidade", 6.3f}, {"tom", 8.3f}, {"chuva", 11}, {"escurecer", 13.45f}};
// O que se mede: o efeito andando, e sempre no pior caso que um jogo teria.
struct Load { const char *what, *script; };
static constexpr Load Loads[] = {
    {"deslizar: cem peças", "for i = 1, 100 do deslizar(criar{nome = 'p', em = {i, 0}}, {0, i - 50}, 60) end"},
    {"rodar: cem peças", "for i = 1, 100 do rodar(criar{nome = 'p', em = {i, 0}}, 360, 60) end"},
    {"crescer: cem peças", "for i = 1, 100 do crescer(criar{nome = 'p', em = {i, 0}}, 2, 60) end"},
    {"colorir: cem peças", "for i = 1, 100 do colorir(criar{nome = 'p', em = {i, 0}}, {1, 0, 0}, 60) end"},
    {"opacidade: cem peças", "for i = 1, 100 do opacidade(criar{nome = 'p', em = {i, 0}}, 0.2, 60) end"},
    {"virar: cem cartas", "for i = 1, 100 do virar(criar{nome = 'p', em = {i, 0}}, {24, 32, 24, 32}, 60) end"},
    {"escurecer", "escurecer(0.5, 0)"}, {"tom", "tom({0.35, 0.4, 0.8}, 0)"}, {"tremer", "tremer(5, 60)"}, {"chuva no máximo", "chuva(1, 0)"},
    {"poeira no teto", "function passo() poeira({0, 40}, 200) end"}, {"golpe: dez juntos", "function passo(s) t = (t or 1) + s if t > 0.25 then t = 0 for i = 1, 10 do golpe('corte', {i * 20 - 100, 0}) end end end"},
};

static constexpr Effect Shown{"cena e efeitos", Level::Phone};

class Stage : public Program {
public:
    std::string rehearsal;
    std::vector<std::string> without;
    bool proofs = false, measures = false, off = false, calm = false;
    float second = 1.14f;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, queue), words.open(renderer, brush), clock.open(renderer, queue, quality);
        things = on_gpu.add(paint_things(), Filter::Point), cut = on_gpu.add(paint_cut(), Filter::Point), art = on_gpu.add(Effects::picture(), Filter::Linear);
        blow.grid = {.columns = 5, .w = 32, .h = 32};
        blow.add("corte", {0, 1, 2, 3, 4}, .06f, false).frames[1].cue = "acertou";
        effects.strips = [this](const std::string& name) { return name == "corte" ? Effects::Strip{&blow, cut} : Effects::Strip{}; };
        effects.reduced = calm;
        for (auto& s : effects.switches) s.on = !off;
        for (const std::string& name : without) if (!effects.turn(name, false)) return fail("Não há o efeito " + name + ".");
        const auto bytes = load_file("efeitos.lua");
        tale.assign(bytes.begin(), bytes.end());
        if (tale.empty()) return fail("Falta o script efeitos.lua ao lado do programa.");
        begin(tale);
        if (script->error()) return fail(script->error()->say());
        if (!proofs && !measures && (!has_window() || !rehearsal.empty())) go_to(second);
        actions.bind(Up, {K_UPARROW, K_W, GPAD_UP}), actions.bind(Down, {K_DOWNARROW, K_S, GPAD_DOWN}), actions.bind(Change, {K_ENTER, K_SPACE, GPAD_A});
        actions.bind(Calm, {K_M, GPAD_X}), actions.bind(Hurry, {K_P, GPAD_Y}), actions.bind(Again, {K_R}), actions.bind(Fullscreen, {K_F11}), actions.bind(Quit, {K_ESCAPE, GPAD_START});
        return true;
    }
    void close() override { clock.close(), words.close(), on_gpu.close(); }
    void add_shaders() override { on_gpu.add_shaders(), words.add_shaders(); }
    void remove_shaders() override { words.remove_shaders(), on_gpu.remove_shaders(); }
    void add_targets(int w, int h) override { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, image); }
    void add_pipelines() override { on_gpu.add_pipelines(), words.add_pipelines(); }
    void remove_pipelines() override { words.remove_pipelines(), on_gpu.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        if (actions.pressed(Quit)) quit();
        if (actions.pressed(Fullscreen)) toggle_fullscreen();
        const int count = int(effects.switches.size());
        chosen = (chosen + count + int(actions.pressed(Down)) - int(actions.pressed(Up))) % count;
        if (actions.pressed(Change)) { auto& s = effects.switches[size_t(chosen)]; s.on = !s.on; }
        if (actions.pressed(Calm)) effects.reduced = !effects.reduced;
        if (actions.pressed(Hurry)) script->send("apressar_tudo");
        if (actions.pressed(Again)) begin(tale);
        for (left = std::min(left + dt, .25f); left >= Step; left -= Step) step();
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        const double start = now_ms();
        show(), sprites.arrange(camera, on_gpu.sheets, scene_width(), scene_height());
        clock.begin(cmd, frame);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        clock.measure(cmd, Shown, [&] { on_gpu.draw(cmd, frame, sprites, scene_width(), scene_height()); });
        drawing = now_ms() - start;
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), clock.end(cmd);
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override {        // as letras, no tamanho da tela: não borram com a cena menor
        brush.begin(width(), height());
        if (has_window() && rehearsal.empty()) paint_words();
        words.draw(cmd, frame, brush, width(), height());
    }
    int check(const std::vector<std::string>& requests) override {
        if (measures) return measure();
        if (requests.empty()) return 1;
        if (!proofs) return render(), save_photo(requests[0]) ? 0 : 1;
        std::vector<Proof> all;
        for (const Middle& m : Middles) all.push_back({std::string("efeitos-") + m.name, [this, &m] { begin(tale), go_to(m.second); }});
        return prove(*this, clock, all, requests[0]);
    }

private:
    enum { Up, Down, Change, Calm, Hurry, Again, Fullscreen, Quit };

    void begin(const std::string& text) {
        Scene flat;
        flat.flat = true;
        editor = Editor(flat), editor.keep = 1;             // num jogo rodando não há o que desfazer
        effects.start(editor);
        auto list = script_functions(editor, [this](const std::string& line) { said = line; });
        effects.offer(list);
        script = lua_script(list);
        script->load(text, "efeitos.lua"), script->send(Script::Start);
    }
    void step() {
        for (const auto& n : effects.before(Step)) script->send(n.event, n.with);
        script->send(Script::Step, {Step});
        effects.after(Step);
        if (script->error()) said = script->error()->say();
    }
    void go_to(float when) { for (int i = 0; i < int(std::lround(when / Step)); i++) step(); }

    // A cena: o céu, o chão e cada peça com os campos que os movimentos mudam.
    void show() {
        camera.zoom = Camera2D::fit(scene_height(), Tall), camera.at = {};
        effects.aim(camera);
        sprites.list.clear();
        const float half = float(scene_width()) / camera.zoom / 2 + 32;
        for (float x = -std::ceil(half / 32) * 32; x < half; x += 32) {
            sprites.list.push_back({.image = things, .region = Sky, .at = {x, 56 - 224}, .size = {32, 224}, .anchor = {0, 0}});
            for (int row = 0; row < 3; row++) sprites.list.push_back({.image = things, .region = row ? atelie::Region{Ground.x, 8, 32, 24} : Ground, .at = {x, 56 + float(row) * 32}, .size = {32, 32}, .anchor = {0, 0}});
        }
        const auto numbers = [](const Piece& p, const char* field, Value::Numbers otherwise) { const Value* v = p.find(field); const auto* n = v ? v->as<Value::Numbers>() : nullptr; return n ? *n : otherwise; };
        for (const auto& [id, p] : editor.scene().pieces) {
            const Affine a = editor.scene().place(id);
            const auto cut_out = numbers(p, "imagem.pedaco", {0, 32, 24, 32}), color = numbers(p, "imagem.cor", {1, 1, 1});
            const atelie::Region r{float(cut_out[0]), float(cut_out[1]), float(cut_out[2]), float(cut_out[3])};
            sprites.list.push_back({.image = things, .region = r, .at = {a.at.x, a.at.y}, .size = {r.w * length(a.x), r.h * length(a.y)}, .turn = float(p.number("lugar.giro")),
                                    .color = {float(color[0]), float(color[1]), float(color[2]), float(p.number("imagem.opacidade", 1))}, .order = 1});
        }
        effects.draw(sprites, camera, scene_width(), scene_height(), art);
    }
    // O menor tempo de muitos quadros, menos o da mesma cena com os efeitos desligados: peças iguais, só que paradas no fim.
    int measure() {
        struct Cost { double step = 1e9, draw = 1e9, gpu = 1e9; };
        const auto cost = [&](const char* text, bool on) {
            for (auto& s : effects.switches) s.on = on;
            begin(text);
            Cost c;
            for (int i = 0; i < 120; i++) {
                const double start = now_ms();
                step();
                const double stepped = now_ms() - start;
                render();
                if (i >= 20) c.step = std::min(c.step, stepped), c.draw = std::min(c.draw, drawing), c.gpu = std::min(c.gpu, clock.total());
            }
            return c;
        };
        for (const Load& l : Loads) {
            const Cost with = cost(l.script, true), without = cost(std::string(l.what).starts_with("escurecer") || std::string(l.what).starts_with("tom") ? "" : l.script, false);
            if (script->error()) return printf("%s\n", script->error()->say().c_str()), 1;
            printf("%s | %.3f ms por passo, %.3f ms a desenhar, %.3f ms na placa\n", l.what, std::max(0., with.step - without.step), std::max(0., with.draw - without.draw), std::max(0., with.gpu - without.gpu));
        }
        return 0;
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        brush.text(said, ink, 36, 28, 30, Face::Body, Align::Left, true);
        float y = 90;
        for (size_t i = 0; i < effects.switches.size(); i++, y += 32) {
            const auto& s = effects.switches[i];
            const bool runs = s.on && !(effects.reduced && s.moves);
            brush.text((int(i) == chosen ? "> " : "   ") + s.name + (s.on ? runs ? ": ligado" : ": parado pelo movimento reduzido" : ": desligado"), with(ink, runs ? .95f : .5f), 36, y, 22, Face::Body, Align::Left, true);
        }
        brush.floating_phrase("[W] [S] escolher  [Enter] liga e desliga  [M] movimento reduzido  [P] apressar  [R] do começo  [F11] tela cheia  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    Editor editor;
    Effects effects;
    std::unique_ptr<Script> script;
    FrameSheet blow;
    std::string tale, said;
    Sprites sprites;
    SpriteRenderer on_gpu;
    Camera2D camera;
    Brush brush;
    BrushRenderer words;
    GpuClock clock;
    RenderTarget* image = nullptr;
    int things = 0, cut = 0, art = 0, chosen = 0;
    float left = 0, waited = 0;
    double drawing = 0;
    bool asked = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Movimentos e efeitos", options.width = 1600, options.height = 900;
    const auto requests = read_options(argc, argv, options);
    static Stage stage;
    std::vector<std::string> photo;
    bool rehearsal = false;
    for (size_t i = 0; i < requests.size(); i++) {
        const std::string& r = requests[i];
        if (r == "--ensaio") rehearsal = true;
        else if (r == "--provas") stage.proofs = true;
        else if (r == "--medir") stage.measures = true;
        else if (r == "--desligados") stage.off = true;
        else if (r == "--reduzido") stage.calm = true;
        else if (r == "--sem" && i + 1 < requests.size()) stage.without.push_back(requests[++i]);
        else if (r == "--no-segundo" && i + 1 < requests.size()) stage.second = std::strtof(requests[++i].c_str(), nullptr);
        else if (photo.empty()) photo.push_back(std::filesystem::absolute(r).string());
    }
    if (rehearsal && !photo.empty()) stage.rehearsal = photo[0];
    return run(argc, argv, stage, options, photo);
}
