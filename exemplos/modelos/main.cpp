// SPDX-License-Identifier: MIT
// Mostra modelos: um .glb, um .gltf, uma cena 3D com os materiais que cada peça escolheu, as mil colunas feitas aqui, um boneco que anda numa rampa, ou a peça que o Blender ao lado entrega pela memória.
//   modelos [arquivo]                                  abre a janela
//   modelos --sem-janela <foto.png> [arquivo]          guarda a imagem, e diz quanto custou, com e sem as versões de longe
//   modelos --ensaio <foto.png> [arquivo]              abre a janela, guarda como ela aparece e fecha
//   modelos --sem-janela --provas <pasta>              a foto e o tempo de dois lugares das colunas, para ferramentas/comparar.py
//   modelos --sem-janela --inteiras <foto.png> [...]   a foto sem as versões de longe
//   modelos --sem-janela --todas <foto.png> [...]      a foto sem pular as cópias que não aparecem: tem de sair igual
//   modelos --sem-janela --tapadas <foto.png> [...]    a foto com o processador escolhendo, e as cópias tapadas também desenhadas: tem de sair igual
//   modelos --sem-janela --versoes <foto.png> [...]    a foto com cada versão de uma cor
//   modelos --boneco                                   o boneco: um segundo parado, e passa a andar, com os pés assentados na rampa
//   modelos --animar <arquivo>                         o modelo com ossos, tocando o primeiro movimento que veio com ele
//   modelos --sem-janela --boneco --tempo=1.2 <foto>   a foto de um instante, em segundos; serve também com --animar
//   ... --boneco --sem-pe                              sem assentar os pés: um afunda na rampa e o outro fica no ar
//   ... --boneco --na-conta                            a pele dobrada pelo processador, e não pela placa: a foto tem de sair igual
//   modelos --ao-lado <espera.py> <ferramenta>         a peça que a ferramenta faz no Blender ao lado, com as medidas padrão, sem arquivo no meio;
//                                                      a ferramenta é um .ferramenta.toml, ou um script .py que não pede medidas. Sem janela, diz os tempos
#include <chrono>
#include <cstdio>
#include <string>

#include "atelie/brush_renderer.h"
#include "atelie/library.h"
#include "atelie/material.h"
#include "atelie/model.h"
#include "atelie/models.h"
#include "atelie/program.h"
#include "atelie/proof.h"
#include "atelie/sidecar.h"
#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "ruins.h"
#include "walker.h"
#include "shaders/View.srt.h"

using namespace atelie;

static constexpr TinyImageFormat Light = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static constexpr float Degree = 3.14159265f / 180;
static double now_ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

class Viewer : public Program {
public:
    std::string file, rehearsal, bridge;                    // bridge: o script de espera do programa ao lado; com ele, `file` é a ferramenta que faz a peça
    bool proofs = false, walker = false, animate = false, feet = true, by_hand = false, frozen = false;  // frozen: a foto de um instante, sem o tempo andar
    float instant = 0;                                      // o instante da foto, em segundos
    Models models;

    bool open() override {
        if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
        on_gpu.open(renderer, brush), clock.open(renderer, queue), models.open(renderer, queue);
        for (auto*& n : numbers) n = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(ViewNumbers), nullptr, true, "céu");
        const double start = now_ms();
        std::string why;
        if (walker) load_walker();
        else if (!bridge.empty()) { if (!load_beside(why)) return fail(file + ": " + why); }
        else if (file.empty()) load_ruins();
        else if (!load_file(why)) return fail(file + ": " + why);
        loading = now_ms() - start;
        return true;
    }
    void close() override { beside.reset(), models.close(), clock.close(), on_gpu.close(); for (auto*& n : numbers) release(n); }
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
        if (keyboard.pressed(K_P)) feet = !feet;
        for (size_t i = 0; i < std::min<size_t>(actor.figure.clips.size(), 9); i++) if (actor.copy >= 0 && keyboard.pressed(InputEnum(K_1 + i))) actor.mixer.play(actor.figure.clips[i], .4f);
        tick(std::min(dt, .1f)), pose_actor();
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
        if (beside) {                                       // a primeira entrega foi ao abrir; mais nove, uma atrás da outra, para ver quanto leva com o programa já quente
            tell("primeira entrega", delivered);
            std::vector<Delivered> rounds;
            std::string why;
            for (int i = 0; i < 9; i++) {
                if (!deliver(why)) return printf("%s\n", why.c_str()), 1;
                render(), rounds.push_back(delivered);
            }
            std::sort(rounds.begin(), rounds.end(), [](const Delivered& a, const Delivered& b) { return a.all() < b.all(); });
            tell("entrega do meio de nove", rounds[4]), printf("da mais rápida à mais lenta: de %.1f a %.1f ms\n", rounds.front().all(), rounds.back().all());
        }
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
        if (actor.copy >= 0) {
            printf("%zu ossos, %zu movimentos, aos %.2f s:", actor.figure.skeleton.bones.size(), actor.figure.clips.size(), actor.clock);
            for (const Playing& p : actor.mixer.playing) printf(" %s com peso %.2f", p.clip->name.c_str(), p.weight);
            printf("\n");
            for (const Leg& l : actor.legs) printf("sola a %.1f mm do chão\n", away(l) * 1000);
        }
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
    // ---- a peça que o programa ao lado entrega pela memória ----
    struct Delivered {                                      // de uma entrega: os milissegundos de cada trecho, do pedido enviado à peça pronta para desenhar
        double asking = 0, reading = 0, uploading = 0;      // no programa ao lado, com a ida e a volta; ler e conferir o bloco; subir para a placa
        size_t triangles = 0;
        std::string said;
        double all() const { return asking + reading + uploading; }
    } delivered;
    static void tell(const char* which, const Delivered& d) {
        printf("%s: %zu triângulos prontos para desenhar em %.1f ms: %.1f no programa ao lado, %.1f para ler e conferir, %.1f para subir à placa\n", which, d.triangles, d.all(), d.asking, d.reading, d.uploading);
        if (!d.said.empty()) printf("    e o script disse: %s%s", d.said.c_str(), d.said.ends_with("\n") ? "" : "\n");
    }
    // Pede a peça e a sobe para a placa, no lugar da que havia. Nenhum arquivo no caminho: o bloco de memória vira malha, e a malha vai para a placa.
    bool deliver(std::string& why) {
        const double start = now_ms();
        const SidecarReply reply = beside->run_file(script, measures);
        const double answered = now_ms();
        if (!reply.ok()) return why = reply.say(), false;
        if (reply.pieces.empty()) return why = "o script rodou e não entregou nenhuma peça: falta chamar entregar(objeto)", false;
        copies.clear(), delivered = {};
        for (const Mesh& m : reply.pieces) copies.push_back({models.add(m), {}}), sizes.push_back({m.middle, m.radius}), delivered.triangles += m.indices.size() / 3;
        delivered.asking = answered - start - reply.reading * 1000, delivered.reading = reply.reading * 1000, delivered.uploading = now_ms() - answered, delivered.said = reply.output;
        return true;
    }
    bool load_beside(std::string& why) {
        script = file;
        if (file.ends_with(".ferramenta.toml")) {           // as medidas padrão do contrato, e o script que ele diz, ao lado dele
            Flaws flaws;
            const auto tool = Tool::load(file, flaws);
            const auto filled = tool ? tool->fill({}, flaws) : std::nullopt;
            if (!filled) return why = flaws.empty() ? "não consegui ler o contrato" : flaws[0].say(), false;
            script = file.substr(0, file.rfind('/') + 1) + tool->script, measures = *filled;
        }
        const auto setup = blender_setup(bridge, why);
        if (!setup) return false;
        beside.emplace(*setup);
        const double start = now_ms();
        if (why = beside->start(); !why.empty()) return false;  // subir o programa não entra no tempo da peça: ele fica de pé entre um pedido e outro
        printf("%s %s ao lado, processo %d, de pé em %.2f s\n", setup->name.c_str(), beside->version().c_str(), beside->pid(), (now_ms() - start) / 1000);
        if (!deliver(why)) return false;
        return look_at_all(), true;
    }

    // ---- quem se mexe: o boneco, ou o personagem de um arquivo ----
    static constexpr float Tick = 1 / 60.f;
    struct Actor { Figure figure; std::vector<Leg> legs; Mixer mixer; Pose pose; std::vector<Affine> bones; Rigid at; int copy = -1; float clock = 0; } actor;
    static Affine affine(const Rigid& r) { return {r.r.rotate({1, 0, 0}), r.r.rotate({0, 1, 0}), r.r.rotate({0, 0, 1}), r.t}; }
    void add_actor() {                                      // com `actor.figure` e `actor.at` já postos
        actor.copy = int(copies.size());
        actor.mixer.play(actor.figure.clips[0]);
        if (!by_hand) copies.push_back({models.add(actor.figure.mesh), affine(actor.at)});
        for (float left = frozen ? instant : 0; left > 0; left -= Tick) tick(std::min(left, Tick));  // para a foto, o tempo anda de uma vez até o instante pedido
        pose_actor();
    }
    void tick(float seconds) {
        if (actor.copy < 0) return;
        if (walker && actor.clock < 1 && actor.clock + seconds >= 1) actor.mixer.play(actor.figure.clips[1], .4f);  // depois de um segundo parado, passa a andar
        actor.clock += seconds, actor.mixer.advance(seconds);
        if (walker && !frozen && actor.clock > 1) {    // na janela, dá voltas na rampa: ora sobe, ora desce, ora vai de lado
            const float turn = (actor.clock - 1) * .45f, wide = 1.6f;
            actor.at = {axis_angle({0, 0, 1}, turn + 90 * Degree), {wide * std::cos(turn) - wide, wide * std::sin(turn), 0}};
            actor.at.t.z = walker_ground(actor.at.t.x, actor.at.t.y).height;
        }
    }
    void pose_actor() {
        if (actor.copy < 0) return;
        actor.pose = actor.mixer.pose(actor.figure.skeleton);
        if (feet && !actor.legs.empty()) plant(actor.figure.skeleton, actor.pose, actor.legs, actor.at, walker_ground);
        actor.bones = skin(actor.figure.skeleton, actor.pose);
        if (by_hand && size_t(actor.copy) == copies.size()) copies.push_back({models.add(posed(actor.figure.mesh, actor.bones)), affine(actor.at)});  // dobrada aqui, uma vez, e desenhada como malha comum
        if (!by_hand) copies[size_t(actor.copy)].at = affine(actor.at), copies[size_t(actor.copy)].bones = actor.bones.data();
    }
    float away(const Leg& l) const {                        // quanto a sola está acima do chão, em metros; negativo se afundou
        const Affine foot = place(actor.figure.skeleton, actor.pose)[size_t(l.foot)];
        const Vec3 sole = actor.at.apply(foot.at - foot.z * l.sole);
        return sole.z - walker_ground(sole.x, sole.y).height;
    }
    void load_walker() {
        Walker w = build_walker();
        finish(w.ground), finish(w.figure.mesh);
        copies.push_back({models.add(w.ground), {}});
        actor.figure = std::move(w.figure), actor.legs = w.legs;
        actor.at = {axis_angle({0, 0, 1}, 35 * Degree), {0, 0, walker_ground(0, 0).height}};
        add_actor();
        day = {.to_sun = {-.55f, -.6f, .58f}, .sun = {11, 10, 8.6f}, .sky = {.5f, .8f, 1.4f}, .ground = {.42f, .4f, .3f}, .haze = {1.3f, 1.4f, 1.5f}};
        camera.eye = {2.4f, -3.2f, 1.5f}, camera.lens = 55, yaw = -37, pitch = -9;
    }
    bool load_file(std::string& why) {
        const size_t slash = file.rfind('/');
        const std::string folder = slash == file.npos ? "." : file.substr(0, slash), name = slash == file.npos ? file : file.substr(slash + 1);
        std::map<std::string, int> known;                   // o modelo com os materiais que a peça escolheu: cada combinação sobe uma vez
        const auto get = [&](const std::string& path, const Piece* piece = nullptr) {
            const auto [at, fresh] = known.try_emplace(path + "\n" + (piece ? dressing(*piece) : ""), -1);
            if (!fresh) return at->second;
            auto m = load_mesh(folder + "/" + path, why);
            if (m && piece && !dress(*m, *piece, folder, why)) m.reset();
            if (m) add_levels(*m), at->second = models.add(*m), sizes.push_back({m->middle, m->radius});
            return at->second;
        };
        if (animate) {
            auto figure = load_figure(file, why);
            if (!figure) return false;
            if (figure->clips.empty() || figure->mesh.pulls.empty()) return why = "este modelo não tem ossos com movimento", false;
            sizes.push_back({figure->mesh.middle, figure->mesh.radius * 1.5f});  // com folga, para a pose caber na vista
            actor.figure = std::move(*figure), add_actor();
        } else if (name.ends_with(".glb") || name.ends_with(".gltf")) { if (get(name) < 0) return false; copies.push_back({0, {}}); }
        else {
            Library library(folder);
            const Scene* scene = library.find(name, why);
            if (!scene) return false;
            if (scene->flat) return why = "esta cena é 2D, e aqui se mostram as 3D", false;
            Flaws flaws;
            const Scene all = library.whole(*scene, name, flaws);
            for (const auto& [id, piece] : all.pieces) if (const std::string mesh = piece.text("malha.arquivo"); !mesh.empty()) { const int m = get(mesh, &piece); if (m < 0) return why = id + ", " + mesh + ": " + why, false; copies.push_back({m, all.place(id)}); }
            if (copies.empty()) return why = "nenhuma peça tem malha.arquivo", false;
        }
        return look_at_all(), true;
    }
    void look_at_all() {                                    // a câmera de onde se vê tudo o que há, de cima e de lado
        Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
        for (const Copy& c : copies) {
            const auto& [middle, radius] = sizes[size_t(c.model)];
            const float r = radius * std::max({length(c.at.x), length(c.at.y), length(c.at.z)});
            for (int k = 0; k < 3; k++) low[k] = std::min(low[k], c.at.apply(middle)[k] - r), high[k] = std::max(high[k], c.at.apply(middle)[k] + r);
        }
        const float radius = length(high - low) / 2 / std::sqrt(3.f);
        yaw = -30, pitch = -14, camera.lens = 45, camera.near = radius * .01f, camera.eye = (low + high) * .5f - facing() * (radius / std::sin(std::atan(std::tan(camera.lens * Degree / 2) * float(height()) / float(width())))), pace = radius;
    }
    void paint_words() {
        const Color ink = hex(0xFFF8E7);
        char text[200];
        snprintf(text, sizeof text, "%zu cópias, %zu à vista    %.2f milhões de triângulos, de %.1f    %.1f ms na placa    %.0f MB", copies.size(), models.count.copies, double(models.count.triangles) / 1e6, double(models.count.whole) / 1e6, clock.total(), mb(models.weight.all()));
        brush.text(text, with(ink, .95f), 36, 28, 24, Face::Body, Align::Left, true);
        const std::string covered = !models.cannot_hide.empty() ? "As cópias tapadas também são desenhadas: " + models.cannot_hide : models.hide_covered ? "[T] desenhar também as cópias tapadas" : "As cópias tapadas também são desenhadas  [T] voltar";
        brush.text(covered, with(ink, .8f), 36, 60, 20, Face::Body, Align::Left, true);
        if (actor.copy >= 0) {
            std::string playing = walker ? "[P] pés no chão: " + std::string(feet ? "sim" : "não") + "    " : "";
            for (const Playing& p : actor.mixer.playing) { snprintf(text, sizeof text, "%s %.0f%%  ", p.clip->name.c_str(), double(p.weight) * 100); playing += text; }
            brush.text(playing + "   [1] a [9] trocar de movimento", with(ink, .95f), 36, 90, 22, Face::Body, Align::Left, true);
        }
        brush.floating_phrase(models.slack > 0 ? "[W] [A] [S] [D] andar  [Q] [E] descer e subir  [Shift] correr  [Botão esquerdo] olhar com o mouse  [V] versões em cores  [L] sem as versões de longe  [H] esconder  [Esc] sair" : "Sem as versões de longe: cada cópia inteira  [L] voltar  [V] versões em cores  [Esc] sair", ink, brush.width / 2, brush.height - 52, 20);
    }

    Camera camera;
    Daylight day{.to_sun = {-.5f, -.7f, .8f}, .haze = {1.5f, 1.6f, 1.7f}};
    std::vector<Copy> copies;
    std::vector<std::pair<Vec3, float>> sizes;
    std::optional<Sidecar> beside;                          // o programa ao lado, de pé enquanto a janela estiver aberta
    std::string script;                                     // o que ele roda a cada entrega, e com que medidas
    Values measures;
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
    bool rehearsal = false, bridge = false;
    for (auto& r : requests) {
        if (bridge) viewer.bridge = std::filesystem::absolute(r).string(), bridge = false;
        else if (r == "--ao-lado") bridge = true;
        else if (r == "--ensaio") rehearsal = true;
        else if (r == "--provas") viewer.proofs = true;
        else if (r == "--inteiras") viewer.models.slack = 0;
        else if (r == "--todas") viewer.models.skip_unseen = false;
        else if (r == "--tapadas") viewer.models.hide_covered = false;
        else if (r == "--versoes") viewer.models.show_levels = true;
        else if (r == "--boneco") viewer.walker = true;
        else if (r == "--animar") viewer.animate = true;
        else if (r == "--sem-pe") viewer.feet = false;
        else if (r == "--na-conta") viewer.by_hand = true;
        else if (r.starts_with("--tempo=")) viewer.instant = std::max(0.f, float(std::atof(r.c_str() + 8)));
        else if ((options.headless || rehearsal) && photo.empty()) photo.push_back(std::filesystem::absolute(r).string());
        else viewer.file = std::filesystem::absolute(r).string();
    }
    if (rehearsal && !photo.empty()) viewer.rehearsal = photo[0];
    viewer.frozen = options.headless || rehearsal;
    return run(argc, argv, viewer, options, photo);
}
