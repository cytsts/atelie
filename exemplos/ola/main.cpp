// SPDX-License-Identifier: MIT
// O primeiro programa com o motor: uma paisagem com dia e noite, desenhada só com o pincel das telas.
//   ola                                      abre a janela
//   ola --sem-janela <foto.png> [hora]       guarda a imagem, sem janela nem teclado
//   ola --sem-janela --provas <pasta>        a foto e o tempo de duas horas, para ferramentas/comparar.py
//   ola --ensaio <foto.png> [hora]           abre a janela, guarda como ela aparece e fecha
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "atelie/brush_renderer.h"
#include "atelie/program.h"
#include "atelie/proof.h"

using namespace atelie;

struct Sky { float hour; Color top, horizon, ground; };
static const Sky Day[] = {
    {0, hex(0x070B1E), hex(0x1B2547), hex(0x0B1220)},    {4.8f, hex(0x101736), hex(0x3A3560), hex(0x121A2C)},
    {6.2f, hex(0x4A6FA5), hex(0xF6B187), hex(0x2C3B3A)}, {9, hex(0x4A9BD9), hex(0xCFE8F2), hex(0x2F6B45)},
    {15.5f, hex(0x3F8FD2), hex(0xD8EAF0), hex(0x2F6B45)}, {17.8f, hex(0x3B4C8A), hex(0xFF9E5E), hex(0x2A3440)},
    {19, hex(0x1B2150), hex(0xB4577A), hex(0x171C30)},   {20.5f, hex(0x0A0F28), hex(0x2A2B57), hex(0x0D1424)},
    {24, hex(0x070B1E), hex(0x1B2547), hex(0x0B1220)}};
static Sky sky_at(float hour) {
    int i = 0;
    while (Day[i + 1].hour < hour) i++;
    const Sky &a = Day[i], &b = Day[i + 1];
    const float t = (hour - a.hour) / (b.hour - a.hour);
    return {hour, mix(a.top, b.top, t), mix(a.horizon, b.horizon, t), mix(a.ground, b.ground, t)};
}
static float chance(int i, int which) { const float s = std::sin(float(i) * 127.1f + float(which) * 311.7f) * 43758.547f; return s - std::floor(s); }        // de 0 a 1, sempre a mesma para o mesmo número

// Quatro serras, da mais longe para a mais perto.
struct Range { float base, tall, wide, speed, haze, step; };
static constexpr Range Ranges[] = {{610, 90, 520, .15f, .72f, 0}, {700, 52, 440, .35f, .5f, 95}, {800, 45, 460, .65f, .26f, 210}, {930, 38, 620, 1, 0, 150}};
static float ground_at(const Range& r, float x) { return r.base - r.tall * (std::sin(x / r.wide * 2) + .5f * std::sin(x / r.wide * 5.3f + r.base) + .2f * std::sin(x / r.wide * 11 + 2)); }

static constexpr Effect Painting{"pincel", Level::Phone};

class Landscape : public Program {
public:
    std::string rehearsal;
    float hour = 18.1f;
    bool proofs = false;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"}) || !letters.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, brush), words.open(renderer, letters), gpu_clock.open(renderer, queue, quality);
        // Cada coisa que se pode fazer, no teclado, no controle e no dedo; o mouse apertado vale como dedo.
        actions.bind(Left, {K_A, K_LEFTARROW, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)});
        actions.bind(Right, {K_D, K_RIGHTARROW, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)});
        actions.bind(Later, {K_W, K_UPARROW, GPAD_UP, Source::stick(GPAD_LY, 1), Source::pull(Way::Up)});
        actions.bind(Earlier, {K_S, K_DOWNARROW, GPAD_DOWN, Source::stick(GPAD_LY, -1), Source::pull(Way::Down)});
        actions.bind(Release, {K_SPACE, GPAD_A, Source::tap()});
        actions.bind(Fullscreen, {K_F11}), actions.bind(Quit, {K_ESCAPE, GPAD_START});
        return true;
    }
    void close() override { gpu_clock.close(), words.close(), on_gpu.close(); }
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
        speed += ((actions.value(Right) - actions.value(Left)) * 420 - speed) * std::min(dt * 6, 1.f);
        const float turn = actions.value(Later) - actions.value(Earlier);
        camera += speed * dt, now += dt, hour = std::fmod(hour + dt * (turn != 0 ? turn * 4 : .12f) + 24, 24.f);
        if (actions.pressed(Release)) {
            const Vec2 where = actions.place(Release).value_or(Vec2{float(width()) * (.3f + .4f * chance(int(lanterns.size()), 3)), float(height()) * .8f});
            lanterns.push_back({where.x * brush.width / float(width()), where.y * brush.height / float(height()), now});
        }
        for (auto& l : lanterns) l.y -= 46 * dt, l.x += (std::sin((now - l.born) * .8f + l.born) * 16 + 10) * dt - speed * dt * .5f;
        std::erase_if(lanterns, [](const Lantern& l) { return l.y < -80; });
    }
    RenderTarget* draw(Cmd* cmd, int frame) override {
        brush.begin(scene_width(), scene_height()), paint(), gpu_clock.begin(cmd, frame);
        transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
        gpu_clock.measure(cmd, Painting, [&] { on_gpu.draw(cmd, frame, brush, scene_width(), scene_height()); });
        unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}}), gpu_clock.end(cmd);
        return image;
    }
    void draw_on_top(Cmd* cmd, int frame) override {        // as letras, no tamanho da tela: não borram com a cena menor
        letters.begin(width(), height()), paint_words();
        words.draw(cmd, frame, letters, width(), height());
    }
    int check(const std::vector<std::string>& requests) override {
        if (proofs) {
            const std::vector<Proof> list = {{"ola-dia", [this] { hour = 12; }}, {"ola-anoitecer", [this] { hour = 18.1f; }}};
            return requests.empty() ? 1 : prove(*this, gpu_clock, list, requests[0]);
        }
        for (int i = 0; i < 3; i++) render();
        return !requests.empty() && save_photo(requests[0]) ? 0 : 1;
    }

private:
    enum { Left, Right, Later, Earlier, Release, Fullscreen, Quit };
    struct Lantern { float x, y, born; };

    void paint() {
        const Sky sky = sky_at(hour);
        const float w = brush.width, h = brush.height;
        night = 1 - std::clamp((sky.horizon.r + sky.horizon.g + sky.horizon.b - .75f) / 1.1f, 0.f, 1.f);
        lamps = std::clamp(std::max(hour - 17.9f, 6.6f - hour) * 2, 0.f, 1.f);                  // as casas acendem ao anoitecer
        brush.rect(sky.horizon, 0, 0, w, h), brush.fade(sky.top, 0, 0, w, 760, true, false);
        paint_lights(sky);
        for (int i = 0; i < 7; i++) {                       // nuvens de três tamanhos; as de longe andam menos
            const float size = float(150 + 70 * (i % 3)), x = std::fmod((float(i) + chance(i, 1)) / 7 * (w + 400) + now * (5 + size / 40) - camera * size / 2600, w + 400);
            brush.symbol(Symbol::Cloud, with(mix(sky.horizon, hex(0xFFFFFF), .55f - night * .45f), .32f), (x < 0 ? x + w + 400 : x) - 300, 90 + chance(i, 2) * 270, size * 1.7f, size * .8f);
        }
        for (int i = 0; i < 4; i++) paint_range(i, sky);
        for (auto& l : lanterns) {
            const float flicker = 1 + .08f * std::sin((now + l.born) * 9);
            brush.symbol(Symbol::Glow, hex(0xFFB35C, .55f * flicker), l.x - 85, l.y - 85, 170, 170);
            brush.box(hex(0xFFC879), l.x - 13, l.y - 18, 26, 34, 8, true), brush.box(hex(0xFFF0C9), l.x - 6, l.y - 2, 12, 15, 5, true);
        }
    }
    void paint_lights(const Sky& sky) {
        const float w = brush.width;
        for (int i = 0; i < 170 && night > .3f; i++) {
            const float size = chance(i, 5) > .85f ? 3.f : 2.f, blink = .65f + .35f * std::sin(now * (1 + chance(i, 6) * 2) + float(i));
            brush.rect(with(hex(0xFFFFFF), (night - .3f) * 1.3f * blink * chance(i, 7)), chance(i, 3) * w, chance(i, 4) * 600, size, size);
        }
        const auto arc = [&](float from, float hours) { const float t = std::fmod(hour - from + 24, 24.f) / hours; return Vec2{w * (.12f + .76f * t), 700 - 370 * std::sin(t * 3.14159265f)}; };
        if (hour > 5 && hour < 19.4f) {
            const Vec2 sun = arc(5, 14);
            const Color c = mix(hex(0xFFF6DC), sky.horizon, std::clamp((sun.y - 380) / 500, 0.f, .45f));
            brush.symbol(Symbol::Glow, with(c, .55f), sun.x - 420, sun.y - 420, 840, 840), brush.symbol(Symbol::Disc, c, sun.x - 52, sun.y - 52, 104, 104);
        }
        if (hour > 19 || hour < 6) {
            const Vec2 moon = arc(18.5f, 12);
            brush.symbol(Symbol::Glow, hex(0xBFD0FF, .28f), moon.x - 260, moon.y - 260, 520, 520), brush.symbol(Symbol::Moon, hex(0xF2F0DE), moon.x - 46, moon.y - 46, 92, 92);
        }
    }
    void paint_range(int i, const Sky& sky) {
        const Range& r = Ranges[i];
        const Color earth = mix(sky.ground, sky.horizon, r.haze);
        const float from = camera * r.speed + float(i) * 900, w = brush.width;
        if (r.step > 0) for (int k = int(std::floor((from - 200) / r.step)); float(k) * r.step < from + w + 200; k++) {        // o que fica em pé vai antes da terra, que cobre o pé dele
            const float x = (float(k) + chance(k, i) * .7f) * r.step, y = ground_at(r, x);
            if (i == 2 && chance(k, 9) > .45f) paint_house(x - from, y, k, sky);
            else if (chance(k, 8) > .25f) paint_pine(x - from, y, (i == 1 ? 34.f : i == 2 ? 74.f : 150.f) * (1 + .25f * float(int(chance(k, 7) * 3))), mix(earth, hex(0x06130F), .35f));
        }
        const float dot = 1 / brush.scale, column = std::max(1.f, std::ceil(float(scene_width()) / 1920)) * dot;
        for (float x = 0; x < w; x += column) {             // o ponto de cima é meio transparente, para a serra não sair serrilhada
            const float y = ground_at(r, from + x) * brush.scale, top = std::floor(y);
            brush.rect(with(earth, 1 - (y - top)), x, top * dot, column, dot), brush.rect(earth, x, (top + 1) * dot, column, brush.height - top * dot);
        }
    }
    void paint_pine(float x, float y, float tall, Color c) {
        for (int k = 0; k < 3; k++) { const float wide = tall * (.34f + .13f * float(k)); brush.symbol(Symbol::Arrow, c, x - wide / 2, y - tall * (1 - .24f * float(k)), wide, tall * .56f); }
        brush.rect(c, x - tall * .03f, y - tall * .3f, tall * .06f, tall * .4f);
    }
    void paint_house(float x, float y, int k, const Sky& sky) {
        const float side = 84, left = x - side / 2, top = y - side * .88f;
        const Color wall = mix(mix(hex(0x8A5A44), sky.ground, .35f + night * .3f), sky.horizon, .12f), lit = mix(hex(0x33404A), hex(0xFFC46B), lamps);
        if (lamps > 0) brush.symbol(Symbol::Glow, hex(0xFFB35C, lamps * .4f), x - 100, y - 95, 200, 130);
        for (int s = 0; s < 6; s++) {                       // a fumaça da chaminé
            const float t = std::fmod(now * .16f + float(s) / 6 + chance(k, 4), 1.f), size = float(8 + 4 * int(t * 5));
            brush.symbol(Symbol::Disc, with(mix(sky.horizon, hex(0xFFFFFF), .3f), .3f * (1 - t)), left + side * .74f + t * 34 - size / 2, top - t * 90 - size / 2, size, size);
        }
        brush.rect(wall, left + side * .7f, top + side * .02f, side * .1f, side * .3f), brush.rect(lit, left + side * .4f, top + side * .62f, side * .2f, side * .33f);
        brush.symbol(Symbol::House, wall, left, top, side, side);
        for (float at : {.24f, .65f}) brush.rect(lit, left + side * at, top + side * .63f, side * .11f, side * .13f);
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        const int minutes = int(hour * 60);
        char clock[8];
        snprintf(clock, sizeof clock, "%02d:%02d", minutes / 60 % 24, minutes % 60);
        letters.text("Olá, Ateliê", ink, letters.width / 2, 70, 84, Face::Title, Align::Center, true), letters.text(clock, with(ink, .85f), letters.width / 2, 182, 30, Face::Body, Align::Center, true);
        letters.floating_phrase("[A] [D] ou arraste: andar  [W] [S] mudar a hora  [Espaço] [Botão esquerdo] soltar uma lanterna  [F11] tela cheia  [Esc] sair", ink, letters.width / 2, letters.height - 52, 22);
    }

    Brush brush, letters;
    BrushRenderer on_gpu, words;
    GpuClock gpu_clock;
    RenderTarget* image = nullptr;
    std::vector<Lantern> lanterns = {{610, 520, 0}, {780, 330, 1}, {1180, 470, 2}, {1290, 330, 3}};
    float camera = 0, speed = 0, now = 0, night = 0, lamps = 0, waited = 0;
    bool asked = false;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Olá, Ateliê", options.width = 1600, options.height = 900;
    auto requests = read_options(argc, argv, options);
    static Landscape landscape;
    if (!requests.empty() && requests[0] == "--ensaio") requests.erase(requests.begin()), landscape.rehearsal = "?";
    if (!requests.empty() && requests[0] == "--provas") requests.erase(requests.begin()), landscape.proofs = true;
    if (requests.size() > 1) landscape.hour = std::fmin(std::fmax(float(atof(requests[1].c_str())), 0.f), 23.99f);
    if (!requests.empty()) requests[0] = std::filesystem::absolute(requests[0]).string();
    if (!landscape.rehearsal.empty()) landscape.rehearsal = requests.empty() ? "" : requests[0];
    return run(argc, argv, landscape, options, requests);
}
