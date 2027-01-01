// SPDX-License-Identifier: MIT
// Mostra modelos: um .glb, um .gltf, uma cena 3D, ou as mil colunas feitas aqui.
//   modelos [arquivo]                                  abre a janela
//   modelos --sem-janela <foto.png> [arquivo]          guarda a imagem, e diz quanto custou, com e sem as versões de longe
//   modelos --ensaio <foto.png> [arquivo]              abre a janela, guarda como ela aparece e fecha
//   modelos --sem-janela --provas <pasta>              a foto e o tempo de dois lugares das colunas, para ferramentas/comparar.py
//   modelos --sem-janela --inteiras <foto.png> [...]   a foto sem as versões de longe
//   modelos --sem-janela --todas <foto.png> [...]      a foto sem pular as cópias que não aparecem: tem de sair igual
//   modelos --sem-janela --tapadas <foto.png> [...]    a foto com o processador escolhendo, e as cópias tapadas também desenhadas: tem de sair igual
//   modelos --sem-janela --versoes <foto.png> [...]    a foto com cada versão de uma cor
#include <chrono>
#include <cstdio>
#include <string>

#include "atelie/brush_renderer.h"
#include "atelie/library.h"
#include "atelie/model.h"
#include "atelie/models.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "ruins.h"
#include "shaders/View.srt.h"

using namespace atelie;

static constexpr TinyImageFormat Light = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static constexpr float Degree = 3.14159265f / 180;
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

class Viewer : public Program {
public:
    std::string file, rehearsal;
    bool proofs = false;
    Models models;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, brush), clock.open(renderer, queue), models.open(renderer, queue);
        for (auto*& n : numbers) n = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(ViewNumbers), nullptr, true, "céu");
        const double start = now_ms();
        std::string why;
        if (file.empty()) load_ruins();
        else if (!load_file(why)) return fail(file + ": " + why);
        loading = now_ms() - start;
        return true;
    }
    void close() override { models.close(), clock.close(), on_gpu.close(); for (auto*& n : numbers) release(n); }
    void add_shaders() override {
        models.add_shaders(), on_gpu.add_shaders();
        for (int k = 0; k < 2; k++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "view.vert", s.mFrag.pFileName = k ? "view-final.frag" : "view-sky.frag", addShader(renderer, &s, &shaders[k]); }
        DescriptorSetDesc d = SRT_SET_DESC(ViewData, PerFrame, FramesInFlight, 0);
        addDescriptorSet(renderer, &d, &descriptors);
    }
    void remove_shaders() override { removeDescriptorSet(renderer, descriptors); for (auto* s : shaders) removeShader(renderer, s); on_gpu.remove_shaders(), models.remove_shaders(); }
    void add_targets(int w, int h) override { light = make_target(renderer, Light, w, h, "luz", SAMPLE_COUNT_4), depth = make_target(renderer, Far, w, h, "fundo", SAMPLE_COUNT_4), image = make_target(renderer, Ready, w, h, "imagem pronta"); }
    void remove_targets() override { release(renderer, light), release(renderer, depth), release(renderer, image); }
    void add_pipelines() override {
        models.add_pipelines(Light, Far, SAMPLE_COUNT_4), on_gpu.add_pipelines(Ready);
        RasterizerStateDesc two_sided = {};
        two_sided.mCullMode = CULL_MODE_NONE;
        DepthStateDesc behind = {};
        behind.mDepthTest = true, behind.mDepthFunc = CMP_GEQUAL;
        for (int k = 0; k < 2; k++) {
            TinyImageFormat to = k ? Ready : Light;
            PipelineDesc p = {};
            p.mType = PIPELINE_TYPE_GRAPHICS;
            PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(ViewData, PerFrame), NULL, NULL);
            auto& g = p.mGraphicsDesc;
            g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &to, g.mSampleCount = k ? SAMPLE_COUNT_1 : SAMPLE_COUNT_4, g.mDepthStencilFormat = k ? TinyImageFormat_UNDEFINED : Far;
            g.pDepthState = k ? nullptr : &behind, g.pRasterizerState = &two_sided, g.pShaderProgram = shaders[k];
            addPipeline(renderer, &p, &pipelines[k]);
        }
        for (uint32_t f = 0; f < FramesInFlight; f++) {
            DescriptorData d[2] = {};
            d[0].mIndex = SRT_RES_IDX(ViewData, PerFrame, gView), d[0].ppBuffers = &numbers[f], d[1].mIndex = SRT_RES_IDX(ViewData, PerFrame, gLight), d[1].ppTextures = &light->pTexture;
            updateDescriptorSet(renderer, f, descriptors, 2, d);
        }
    }
    void remove_pipelines() override { for (auto* p : pipelines) removePipeline(renderer, p); on_gpu.remove_pipelines(), models.remove_pipelines(); }

    void update(float dt) override {
        if (!rehearsal.empty()) {                           // o ensaio fica parado, para a foto sair igual à que não tem janela
            if ((waited += dt) > 1 && !asked) photograph_window(rehearsal), asked = true;
            if (waited > 1.5f) quit();
            return;
        }
        if (keyboard.pressed(K_ESCAPE)) { if (mouse.captured) capture_mouse(false); else quit(); }
        if (keyboard.pressed(K_F11)) toggle_fullscreen();
        if (keyboard.pressed(K_H)) words = !words;
        if (keyboard.pressed(K_V)) models.show_levels = !models.show_levels;
        if (keyboard.pressed(K_L)) models.slack = models.slack > 0 ? 0 : 1;
        if (keyboard.pressed(K_T)) models.hide_covered = !models.hide_covered;
        if (keyboard.pressed(MOUSE_1) && !mouse.captured) capture_mouse(true);
        if (mouse.captured) yaw -= mouse.moved_x * .09f, pitch = std::clamp(pitch - mouse.moved_y * .09f, -89.f, 89.f);
        const auto held = [&](InputEnum a, InputEnum b) { return float(keyboard.down(a) || keyboard.down(b)); };
        const Vec3 front = facing(), right = normalize(cross(front, {0, 0, 1}));
        const Vec3 want = front * (held(K_W, K_UPARROW) - held(K_S, K_DOWNARROW)) + right * (held(K_D, K_RIGHTARROW) - held(K_A, K_LEFTARROW)) + Vec3{0, 0, held(K_E, K_SPACE) - held(K_Q, K_Q)};
        camera.eye += want * (std::min(dt, .1f) * pace * (held(K_LSHIFT, K_LSHIFT) > 0 ? 5.f : 1.f));
    }
    RenderTarget* draw(Cmd* cmd, int f) override {
        camera.front = facing();
        ViewNumbers n = {};
        const Vec3 right = normalize(cross(camera.front, {0, 0, 1})), up = cross(right, camera.front);
        const float wide = std::tan(camera.lens * Degree / 2), w = float(width()), h = float(height());
        n.front = as4(camera.front, exposure), n.right = as4(right * wide, 0), n.up = as4(up * (wide * h / w), 0), n.toSun = as4(normalize(day.to_sun), 0);
        n.sun = as4(day.sun, 0), n.sky = as4(day.sky, 0), n.ground = as4(day.ground, 0), n.haze = as4(day.haze, 0);
        memcpy(numbers[f]->pCpuMappedAddress, &n, sizeof n);
        const auto cover = [&](int k) { cmdBindPipeline(cmd, pipelines[k]), cmdBindDescriptorSet(cmd, uint32_t(f), descriptors), cmdDraw(cmd, 3, 0); };

        clock.begin(cmd, f);
        clock.measure(cmd, "modelos", [&] {
            transition(cmd, {{light, Read, Paint}, {depth, Read, Sink}});
            const double start = now_ms();
            models.draw(cmd, f, camera, day, copies, light, depth), choosing = now_ms() - start;  // limpa as telas e as deixa presas
            cover(0);
            unbind_targets(cmd), transition(cmd, {{light, Paint, Read}, {depth, Sink, Read}});
        });
        clock.measure(cmd, "tela", [&] {
            transition(cmd, {{image, Read, Paint}}), bind_targets(cmd, {image}, LOAD_ACTION_DONTCARE), cover(1);
            brush.begin(width(), height());
            if (has_window() && words && rehearsal.empty()) paint_words();
            on_gpu.draw(cmd, f, brush, width(), height());
            unbind_targets(cmd), transition(cmd, {{image, Paint, Read}});
        });
        clock.end(cmd);
        return image;
    }
    int check(const std::vector<std::string>& requests) override {
        if (requests.empty()) return 1;
        if (proofs) {
            const Camera side{{-9.5f, -3, 3.4f}};
            return prove(*this, clock, {{"colunas", [this] { stand(); }}, {"de-lado", [this, side] { camera = side, yaw = 38, pitch = -3; }}}, requests[0]);
        }
        const float kept = models.slack;
        printf("%zu cópias, %.0f ms para fazer ou ler. Na placa: %.1f MB de pontos, %.1f de faces, %.1f de imagens\n", copies.size(), loading, mb(models.weight.points), mb(models.weight.faces), mb(models.weight.images));
        for (float s : {kept > 0 ? 0.f : 1.f, kept}) {      // a última é a da foto
            models.slack = s;
            double least = 1e9, choose = 1e9;
            for (int i = 0; i < 12; i++) { render(); if (i > 3) least = std::min(least, clock.total()), choose = std::min(choose, choosing); }
            models.recount();
            printf("%-24s %6.2f ms na placa, %5.2f ms para escolher, %zu à vista, %.2f milhões de triângulos, %zu desenhos\n", s > 0 ? "com as versões de longe" : "sem elas", least, choose, models.count.copies, double(models.count.triangles) / 1e6, models.count.draws);
        }
        printf("%.1f MB de cópias\n", mb(models.weight.copies));
        if (!models.cannot_hide.empty()) printf("O processador escolhe as cópias, e as tapadas também são desenhadas: %s\n", models.cannot_hide.c_str());
        return save_photo(requests[0]) ? 0 : 1;
    }

private:
    static double mb(size_t bytes) { return double(bytes) / 1048576; }
    Vec3 facing() const { return {std::cos(pitch * Degree) * std::sin(yaw * Degree), std::cos(pitch * Degree) * std::cos(yaw * Degree), std::sin(pitch * Degree)}; }
    void stand() { camera.eye = {.6f, -7, 1.65f}, camera.lens = 64, yaw = -3, pitch = 7; }
    void load_ruins() {
        const Ruins r = build_ruins();
        std::vector<Mesh> ready = r.meshes;
        parallel(ready.size(), [&](size_t from, size_t to) { for (size_t i = from; i < to; i++) finish(ready[i]), add_levels(ready[i]); }, 1);
        for (const Mesh& m : ready) models.add(m);
        for (const auto& p : r.places) { const float c = std::cos(p.turn * Degree), s = std::sin(p.turn * Degree); copies.push_back({p.mesh, {{c, s, 0}, {-s, c, 0}, {0, 0, p.tall}, {p.x, p.y, 0}}}); }
        day = {.to_sun = {-.80f, -.22f, .40f}, .sun = {15, 11.4f, 7.4f}, .sky = {.26f, .52f, 1.15f}, .ground = {.50f, .38f, .27f}, .haze = {1.25f, 1.12f, 1.0f}, .haze_per_metre = .003f};
        stand();
    }
    bool load_file(std::string& why) {
        const size_t slash = file.rfind('/');
        const std::string folder = slash == file.npos ? "." : file.substr(0, slash), name = slash == file.npos ? file : file.substr(slash + 1);
        std::map<std::string, int> known;
        const auto get = [&](const std::string& path) {
            const auto [at, fresh] = known.try_emplace(path, -1);
            if (!fresh) return at->second;
            auto m = load_mesh(folder + "/" + path, why);
            if (m) add_levels(*m), at->second = models.add(*m), sizes.push_back({m->middle, m->radius});
            return at->second;
        };
        if (name.ends_with(".glb") || name.ends_with(".gltf")) { if (get(name) < 0) return false; copies.push_back({0, {}}); }
        else {
            Library library(folder);
            const Scene* scene = library.find(name, why);
            if (!scene) return false;
            if (scene->flat) return why = "esta cena é 2D, e aqui se mostram as 3D", false;
            Flaws flaws;
            const Scene all = library.whole(*scene, name, flaws);
            for (const auto& [id, piece] : all.pieces) if (const std::string mesh = piece.text("malha.arquivo"); !mesh.empty()) { const int m = get(mesh); if (m < 0) return why = mesh + ": " + why, false; copies.push_back({m, all.place(id)}); }
            if (copies.empty()) return why = "nenhuma peça tem malha.arquivo", false;
        }
        Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
        for (const Copy& c : copies) {
            const auto& [middle, radius] = sizes[size_t(c.model)];
            const float r = radius * std::max({length(c.at.x), length(c.at.y), length(c.at.z)});
            for (int k = 0; k < 3; k++) low[k] = std::min(low[k], c.at.apply(middle)[k] - r), high[k] = std::max(high[k], c.at.apply(middle)[k] + r);
        }
        const float radius = length(high - low) / 2 / std::sqrt(3.f);
        yaw = -30, pitch = -14, camera.lens = 45, camera.near = radius * .01f, camera.eye = (low + high) * .5f - facing() * (radius / std::sin(std::atan(std::tan(camera.lens * Degree / 2) * float(height()) / float(width())))), pace = radius;
        return true;
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        char text[200];
        snprintf(text, sizeof text, "%zu cópias, %zu à vista    %.2f milhões de triângulos, de %.1f    %.1f ms na placa    %.0f MB", copies.size(), models.count.copies, double(models.count.triangles) / 1e6, double(models.count.whole) / 1e6, clock.total(), mb(models.weight.all()));
        brush.text(text, with(ink, .95f), 36, 28, 24, Face::Body, Align::Left, true);
        const std::string covered = !models.cannot_hide.empty() ? "As cópias tapadas também são desenhadas: " + models.cannot_hide : models.hide_covered ? "[T] desenhar também as cópias tapadas" : "As cópias tapadas também são desenhadas  [T] voltar";
        brush.text(covered, with(ink, .8f), 36, 60, 20, Face::Body, Align::Left, true);
        brush.floating_phrase(models.slack > 0 ? "[W] [A] [S] [D] andar  [Q] [E] descer e subir  [Shift] correr  [Botão esquerdo] olhar com o mouse  [V] versões em cores  [L] sem as versões de longe  [H] esconder  [Esc] sair" : "Sem as versões de longe: cada cópia inteira  [L] voltar  [V] versões em cores  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    Camera camera;
    Daylight day{.to_sun = {-.5f, -.7f, .8f}, .haze = {1.5f, 1.6f, 1.7f}};
    std::vector<Copy> copies;
    std::vector<std::pair<Vec3, float>> sizes;
    float yaw = 0, pitch = 0, pace = 2.4f, exposure = .42f, waited = 0;
    double loading = 0, choosing = 0;
    bool words = true, asked = false;
    Brush brush;
    BrushRenderer on_gpu;
    GpuClock clock;
    Buffer* numbers[FramesInFlight] = {};
    RenderTarget *light = nullptr, *depth = nullptr, *image = nullptr;
    Shader* shaders[2] = {};
    Pipeline* pipelines[2] = {};
    DescriptorSet* descriptors = nullptr;
};

int main(int argc, char** argv) {
    Options options;
    options.name = "Modelos", options.width = 1600, options.height = 900;
    const auto requests = read_options(argc, argv, options);
    static Viewer viewer;
    std::vector<std::string> photo;
    bool rehearsal = false;
    for (auto& r : requests) {
        if (r == "--ensaio") rehearsal = true;
        else if (r == "--provas") viewer.proofs = true;
        else if (r == "--inteiras") viewer.models.slack = 0;
        else if (r == "--todas") viewer.models.skip_unseen = false;
        else if (r == "--tapadas") viewer.models.hide_covered = false;
        else if (r == "--versoes") viewer.models.show_levels = true;
        else if ((options.headless || rehearsal) && photo.empty()) photo.push_back(std::filesystem::absolute(r).string());
        else viewer.file = std::filesystem::absolute(r).string();
    }
    if (rehearsal && !photo.empty()) viewer.rehearsal = photo[0];
    return run(argc, argv, viewer, options, photo);
}
