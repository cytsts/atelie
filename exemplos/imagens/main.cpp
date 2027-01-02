// SPDX-License-Identifier: MIT
// Uma cena 2D: pixel art em camadas, com paralaxe, vista por uma câmera que não borra nem treme. E dez mil imagens, para medir.
//   imagens                                      abre a janela
//   imagens --sem-janela <foto.png>              guarda a imagem, sem janela nem teclado
//   imagens --sem-janela --dez-mil <foto.png>    com dez mil imagens em cinco camadas: guarda a imagem e diz quanto custou
//   imagens --sem-janela --provas <pasta>        a foto e o tempo das duas, para ferramentas/comparar.py
//   imagens --ensaio <foto.png>                  abre a janela, guarda como ela aparece e fecha
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>

#include "art.h"
#include "atelie/brush_renderer.h"
#include "atelie/frames.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "atelie/sprite_renderer.h"

using namespace atelie;
static constexpr float Tall = 180, Ground = 56;             // quantos pontos da cena cabem na altura da tela, e onde fica o chão
static constexpr Effect Pictures{"imagens", Level::Phone};
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

class Village : public Program {
public:
    std::string rehearsal;
    bool proofs = false, many = false;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, queue), words.open(renderer, brush), clock.open(renderer, queue, quality);
        // Pixel art com filtro de ponto; o que é liso, com o linear.
        sheet = on_gpu.add(paint_sheet(), Filter::Point), sky = on_gpu.add(paint_sky(), Filter::Linear), hills = on_gpu.add(paint_hills(), Filter::Linear), glow = on_gpu.add(paint_glow(), Filter::Linear);
        // De trás para a frente. A camada 0, que já existe, é o chão; quanto mais longe, menos acompanha a câmera.
        sprites.layers[0].name = "chão";
        heaven = sprites.add_layer({.name = "céu", .order = -4, .parallax = {0, 0}});
        ranges = sprites.add_layer({.name = "serras", .order = -3, .parallax = {.15f, 0}});
        mounts = sprites.add_layer({.name = "morros", .order = -2, .parallax = {.35f, 0}, .offset = {90, 0}});
        woods = sprites.add_layer({.name = "árvores", .order = -1, .parallax = {.6f, 1}});
        people = sprites.add_layer({.name = "gente", .order = 1});
        front = sprites.add_layer({.name = "frente", .order = 2, .parallax = {1.4f, 1}});
        // As animações do herói, tiradas da grade da folha. Andando, dois quadros avisam "passo"; parado, ele pisca de vez em quando.
        moves.grid = {.columns = 8, .w = 16, .h = 16};
        FrameClip& walk = moves.add("anda", {HeroWalks, HeroStands, HeroStrides, HeroStands}, .12f);
        walk.frames[0].cue = walk.frames[2].cue = "passo";
        moves.add("para", {HeroStands, HeroBlinks}, 2.5f).frames[1].seconds = .15f;
        body.sheet = &moves, body.play("para");
        actions.bind(Left, {K_A, K_LEFTARROW, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)});
        actions.bind(Right, {K_D, K_RIGHTARROW, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)});
        actions.bind(Nearer, {K_W, K_UPARROW, GPAD_UP}), actions.bind(Farther, {K_S, K_DOWNARROW, GPAD_DOWN});
        actions.bind(TurnLeft, {K_Q, GPAD_L1}), actions.bind(TurnRight, {K_E, GPAD_R1});
        actions.bind(Snap, {K_Z, GPAD_X}), actions.bind(Many, {K_T, GPAD_Y}), actions.bind(Reset, {K_R}), actions.bind(Fullscreen, {K_F11}), actions.bind(Quit, {K_ESCAPE, GPAD_START});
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
        if (actions.pressed(Snap)) camera.snap = !camera.snap;
        if (actions.pressed(Many)) many = !many;
        if (actions.pressed(Reset)) hero = 0, nearer = 0, camera.turn = 0, camera.snap = true, body.play("para", true);
        nearer = std::clamp(nearer + int(actions.pressed(Nearer)) - int(actions.pressed(Farther)), -4, 8);
        camera.turn += (actions.value(TurnRight) - actions.value(TurnLeft)) * 40 * dt;
        const float walk = actions.value(Right) - actions.value(Left);
        if (walk != 0) faces_left = walk < 0;
        hero += walk * 70 * dt, now += dt, dust_age += dt;
        body.play(walk != 0 ? "anda" : "para"), body.advance(dt);  // quem manda é o tempo: anda igual com qualquer número de quadros por segundo
        for (const std::string& cue : body.cues) if (cue == "passo") dust_at = hero, dust_age = 0;  // cada passo levanta um pouco de poeira
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        const double start = now_ms();
        stage(), sprites.arrange(camera, on_gpu.sheets, scene_width(), scene_height());
        clock.begin(cmd, frame);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        clock.measure(cmd, Pictures, [&] { on_gpu.draw(cmd, frame, sprites, scene_width(), scene_height()); });
        arranging = now_ms() - start;
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), clock.end(cmd);
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override {        // as letras, no tamanho da tela: não borram com a cena menor
        brush.begin(width(), height());
        if (has_window() && rehearsal.empty()) paint_words();
        words.draw(cmd, frame, brush, width(), height());
    }
    int check(const std::vector<std::string>& requests) override {
        if (requests.empty()) return 1;
        if (proofs) return prove(*this, clock, {{"imagens-vila", [this] { many = false; }}, {"imagens-dez-mil", [this] { many = true; }}}, requests[0]);
        double cpu = 1e9, gpu = 1e9;
        for (int i = 0; i < 40; i++) { render(); if (i > 3) cpu = std::min(cpu, arranging), gpu = std::min(gpu, clock.total()); }
        printf("%zu imagens à vista em %zu camadas, %zu desenhos: %.3f ms no processador, %.3f ms na placa\n", sprites.count.seen, sprites.layers.size(), sprites.count.draws, cpu, gpu);
        return save_photo(requests[0]) ? 0 : 1;
    }

private:
    enum { Left, Right, Nearer, Farther, TurnLeft, TurnRight, Snap, Many, Reset, Fullscreen, Quit };

    // Monta a lista do quadro. Tudo aqui é medido em pontos da cena, com y para baixo; o chão fica em y = 56.
    void stage() {
        camera.zoom = std::max(1.f, Camera2D::fit(scene_height(), Tall) + float(nearer)), camera.at = {hero, 0}, camera.points_per_metre = 16;  // um azulejo vale um metro
        const float half = float(scene_width()) / camera.zoom / 2 + 16, reach = camera.whole() && camera.snap ? half : half * 1.5f + Tall;      // girada, a câmera vê mais para os lados
        sprites.list.clear();
        const auto put = [&](int layer, Sprite s) { s.layer = layer, sprites.list.push_back(s); };
        // De `first` a `last`, os números dos que aparecem numa camada em que eles se repetem a cada `step` pontos.
        const auto each = [&](int layer, float step, auto&& place) {
            const Layer& l = sprites.layers[size_t(layer)];
            const float middle = camera.at.x * l.parallax.x - l.offset.x;
            for (int k = int(std::floor((middle - reach) / step)); float(k) * step < middle + reach; k++) place(k);
        };
        put(heaven, {.image = sky, .size = {half * 3 + Tall, Tall * 2}});
        put(heaven, {.image = glow, .at = {-60, 28}, .size = {150, 150}, .color = hex(0xFFD9A0, .8f)});        // o sol baixo
        each(ranges, 256, [&](int k) { put(ranges, {.image = hills, .at = {float(k) * 256, Ground + 4}, .anchor = {0, 1}, .color = hex(0x6B4E7E)}); });
        each(mounts, 256, [&](int k) { put(mounts, {.image = hills, .at = {float(k) * 256, Ground + 4}, .size = {256, 40}, .anchor = {0, 1}, .color = hex(0x3D3558), .flip_x = true}); });
        each(woods, 44, [&](int k) { if (chance(k, 1) > .3f) put(woods, {.image = sheet, .region = Pine, .at = {float(k) * 44 + chance(k, 2) * 20, Ground}, .anchor = {.5f, 1}, .color = hex(0x8A93B8)}); });
        each(0, 16, [&](int k) {
            for (int row = 0; row < 4; row++) put(0, {.image = sheet, .region = cell(row ? Dirt : Grass, 8, 16, 16), .at = {float(k) * 16, Ground + float(row) * 16}, .anchor = {0, 0}});
            const int slab = int(std::floor(float(k) / 4));
            if ((slab % 3 + 3) % 3 == 1) {                  // a cada doze azulejos, uma laje de quatro pedras com uma moeda em cima
                put(0, {.image = sheet, .region = cell(Stone, 8, 16, 16), .at = {float(k) * 16, Ground - 48}, .anchor = {0, 0}});
                if (k - slab * 4 == 1) put(people, {.image = sheet, .region = cell(Coin, 8, 16, 16), .at = {float(k) * 16 + 16, Ground - 60 + std::sin(now * 3 + float(k)) * 3}});
            }
        });
        if (dust_age < DustLasts) put(people, {.image = glow, .at = {dust_at, Ground - 1}, .size = {8 + dust_age * 40, 5 + dust_age * 20}, .color = hex(0xE8D8B0, .7f * (1 - dust_age / DustLasts))});
        // O pedaço da folha quem diz é a animação, em `update`.
        put(people, {.image = sheet, .region = body.region(), .at = {hero, Ground}, .anchor = {.5f, 1}, .flip_x = faces_left});
        each(front, 30, [&](int k) {                        // vaga-lumes, na frente de tudo
            const float pulse = .5f + .5f * std::sin(now * (1 + chance(k, 6)) + float(k));
            put(front, {.image = glow, .at = {float(k) * 30 + chance(k, 4) * 20, 20 - chance(k, 5) * 70 + std::sin(now * .7f + float(k)) * 4}, .size = {10, 10}, .color = hex(0xE8FF9A, .35f + .5f * pulse)});
        });
        if (many) scatter(half - 16);
    }
    // Dez mil, em cinco camadas e de duas folhas, todas dentro da tela quando a câmera está parada no começo. O sorteio é feito uma vez só.
    struct Mote { Vec2 at; float spin; Color color; };
    void scatter(float half) {
        const int where[5] = {ranges, woods, 0, people, front};
        const int kinds[3] = {Coin, Leaf, Star};
        if (motes.empty()) for (int i = 0; i < 10000; i++) motes.push_back({{chance(i, 11) * 2 - 1, chance(i, 12) * 2 - 1}, chance(i, 13) * 2 - 1, mix(hex(0xFFFFFF), hex(0xFF7A59), chance(i, 14))});
        for (int i = 0; i < 10000; i++) {
            const Mote& m = motes[size_t(i)];
            const Vec2 at{m.at.x * half, m.at.y * (Tall / 2 - 8)};
            if (i % 4) sprites.list.push_back({.image = sheet, .layer = where[i % 5], .region = cell(kinds[i % 3], 8, 16, 16), .at = at, .size = {8, 8}, .turn = m.spin * (40 + now * 90), .color = m.color});
            else sprites.list.push_back({.image = glow, .layer = where[i % 5], .at = at, .size = {12, 12}, .color = hex(0x9AD8FF, .6f)});
        }
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        char text[200];
        snprintf(text, sizeof text, "%zu imagens à vista, %zu desenhos    %.2f ms no processador, %.2f ms na placa    zoom %.0f%s", sprites.count.seen, sprites.count.draws, arranging, clock.total(), double(camera.zoom), camera.snap ? "" : "    sem encaixe");
        brush.text(text, with(ink, .95f), 36, 28, 24, Face::Body, Align::Left, true);
        brush.floating_phrase("[A] [D] andar  [W] [S] zoom  [Q] [E] girar a câmera  [Z] encaixe  [T] dez mil imagens  [R] voltar  [F11] tela cheia  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    static constexpr float DustLasts = .3f;                 // segundos

    Sprites sprites;
    SpriteRenderer on_gpu;
    FrameSheet moves;
    FramePlayer body;
    std::vector<Mote> motes;
    Camera2D camera;
    Brush brush;
    BrushRenderer words;
    GpuClock clock;
    RenderTarget* image = nullptr;
    int sheet = 0, sky = 0, hills = 0, glow = 0, heaven = 0, ranges = 0, mounts = 0, woods = 0, people = 0, front = 0, nearer = 0;
    float hero = 0, now = 0, waited = 0, dust_at = 0, dust_age = DustLasts;
    double arranging = 0;
    bool faces_left = false, asked = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Imagens 2D", options.width = 1600, options.height = 900;
    const auto requests = read_options(argc, argv, options);
    static Village village;
    std::vector<std::string> photo;
    bool rehearsal = false;
    for (auto& r : requests) {
        if (r == "--ensaio") rehearsal = true;
        else if (r == "--provas") village.proofs = true;
        else if (r == "--dez-mil") village.many = true;
        else if (photo.empty()) photo.push_back(std::filesystem::absolute(r).string());
    }
    if (rehearsal && !photo.empty()) village.rehearsal = photo[0];
    return run(argc, argv, village, options, photo);
}
