// SPDX-License-Identifier: MIT
#include "stage.h"

#include <iterator>

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Scene.srt.h"

namespace scenes {
static constexpr float Pi = 3.14159265f, Near = .08f, Deep = 700;       // Deep: metade da profundidade das sombras, em metros
// O que cada nível tem. No celular a luz do sol, a sombra dele e a cor são as mesmas; o que sai é o que enfeita.
static constexpr Effect Shadows{"sombras", Level::Phone}, Reflection{"reflexo", Level::Medium}, Ground{"fundo", Level::Phone}, Darkness{"cantos", Level::Medium}, View_{"cena", Level::Phone}, Halo{"brilho", Level::Medium}, Screen{"tela", Level::Phone};
static constexpr PerLevel<int> Tile{1024, 2048, 2048};         // lado de cada uma das quatro faixas de sombra, em pontos
static constexpr PerLevel<float> Meadow{.3f, .7f, 1};          // quanto do capim nasce
static constexpr float Reach[4] = {13, 40, 125, 480};
static constexpr TinyImageFormat Hdr = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, One = TinyImageFormat_R8_UNORM, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static float bright(Vec3 c) { return c.x * .2126f + c.y * .7152f + c.z * .0722f; }
static float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

// Quatro ruídos numa imagem que se repete sem emenda: nuvem, grão, células e riscos.
static Texture* make_noise(Renderer* renderer) {
    constexpr int N = 512;
    const auto cell = [](int x, int y, int period, uint32_t which) { Dice d(uint32_t(((x % period) + period) % period) * 7919u + uint32_t(((y % period) + period) % period) * 104729u + which * 1299709u); d.next(); return d; };
    const auto soft = [&](float u, float v, int px, int py, uint32_t which) {
        const float x = u * float(px), y = v * float(py), fx = std::floor(x), fy = std::floor(y), a = x - fx, b = y - fy;
        const auto corner = [&](int i, int j) { const int cx = (int(fx) + i) % px, cy = (int(fy) + j) % py; Dice d(uint32_t(cx) * 7919u + uint32_t(cy) * 104729u + which * 1299709u); d.next(); const float t = d.next() * 2 * Pi; return std::cos(t) * (a - float(i)) + std::sin(t) * (b - float(j)); };
        const float s = a * a * a * (a * (a * 6 - 15) + 10), t = b * b * b * (b * (b * 6 - 15) + 10), low = corner(0, 0) + (corner(1, 0) - corner(0, 0)) * s, high = corner(0, 1) + (corner(1, 1) - corner(0, 1)) * s;
        return (low + (high - low) * t) * 1.41f;
    };
    std::vector<uint8_t> all(N * N * 4);
    parallel(N, [&](size_t from, size_t to) {
        for (size_t y = from; y < to; y++) for (int x = 0; x < N; x++) {
            const float u = (float(x) + .5f) / N, v = (float(y) + .5f) / N;
            float cloud = 0, grain = 0, lines = 0, size = .56f, near = 9;
            for (int o = 0; o < 6; o++, size *= .52f) cloud += soft(u, v, 5 << o, 5 << o, uint32_t(o)) * size;
            for (int o = 0; o < 2; o++) grain += soft(u, v, 90 << o, 90 << o, uint32_t(10 + o)) * (o ? .4f : .6f);
            for (int o = 0; o < 4; o++) lines += soft(u, v, 24 << o, 2 << o, uint32_t(20 + o)) * (.55f / float(1 + o));
            constexpr int Cells = 26;
            const float cx = u * Cells, cy = v * Cells;
            for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { const int kx = int(cx) + i, ky = int(cy) + j; Dice d = cell(kx, ky, Cells, 31); const float dx = float(kx) + d.next() - cx, dy = float(ky) + d.next() - cy; near = std::min(near, dx * dx + dy * dy); }
            const float values[4] = {.5f + cloud * .72f, .5f + grain * .8f, 1 - std::sqrt(near) * .95f, .5f + lines * .7f};
            for (int c = 0; c < 4; c++) all[(y * N + size_t(x)) * 4 + size_t(c)] = uint8_t(std::clamp(values[c], 0.f, 1.f) * 255 + .5f);
        }
    }, 8);
    size_t before = 0;
    uint32_t levels = 1;
    for (int n = N / 2; n; n /= 2, levels++) {
        const size_t start = all.size();
        all.resize(start + size_t(n) * size_t(n) * 4);
        for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) for (int c = 0; c < 4; c++) {
            const auto from = [&](int i, int j) { return int(all[before + size_t(((y * 2 + j) * n * 2 + x * 2 + i) * 4 + c)]); };
            all[start + size_t((y * n + x) * 4 + c)] = uint8_t((from(0, 0) + from(1, 0) + from(0, 1) + from(1, 1) + 2) / 4);
        }
        before = start;
    }
    return make_texture(renderer, Ready, N, N, levels, 1, all.data());
}

void Stage::open(Renderer* r, Queue* queue, const Quality& q, const World& w) {
    renderer = r, quality = &q, world = &w, sky_hour = -1;
    vertices = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, w.shape.v.size() * sizeof(Vertex), w.shape.v.data(), false, "pontos");
    indices = make_buffer(DESCRIPTOR_TYPE_INDEX_BUFFER, w.shape.i.size() * 4, w.shape.i.data(), false, "índices");
    std::vector<Place> all;
    for (auto& m : w.meadows) all.insert(all.end(), m.places.begin(), m.places.end());
    sown = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, all.size() * sizeof(Place), all.empty() ? nullptr : all.data(), false, "capim");
    size_t places = 0;
    for (auto& g : w.groups) places += g.places.size();
    for (int f = 0; f < FramesInFlight; f++) {
        frames[f] = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(Frame), nullptr, true, "quadro");
        skies[f] = make_buffer(DESCRIPTOR_TYPE_BUFFER, sky.table.size() * sizeof(Vec4), nullptr, true, "céu", sizeof(Vec4));
        chosen[f] = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, places * 6 * sizeof(Place), nullptr, true, "cópias à vista");
    }
    for (uint32_t k = 0; k < std::size(passes); k++) { Pass p = {}; p.a = float4(float(k), 0.f, 0.f, 0.f); passes[k] = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof p, &p, false, "passe"); }
    noise = make_noise(renderer), clock.open(renderer, queue, q);
}
void Stage::close() {
    clock.close(), release(noise), release(vertices), release(indices), release(sown);
    for (auto*& p : passes) release(p);
    for (int f = 0; f < FramesInFlight; f++) release(frames[f]), release(skies[f]), release(chosen[f]);
}
void Stage::add_shaders() {
    static const char* const names[Recipes][2] = {{"scene-depth.vert", nullptr}, {"scene-depth.vert", nullptr}, {"scene-mesh.vert", "scene-mesh.frag"}, {"scene-mesh.vert", "scene-mirror.frag"}, {"scene-screen.vert", "scene-sky.frag"},
        {"scene-screen.vert", "scene-sky.frag"}, {"scene-water.vert", "scene-water.frag"}, {"scene-screen.vert", "scene-corners.frag"}, {"scene-screen.vert", "scene-glow.frag"}, {"scene-screen.vert", "scene-final.frag"}};
    for (int k = 0; k < Recipes; k++) { ShaderLoadDesc s = {}; s.mVert.pFileName = names[k][0], s.mFrag.pFileName = names[k][1], addShader(renderer, &s, &shaders[k]); }
    DescriptorSetDesc a = SRT_SET_DESC(Scene, PerFrame, FramesInFlight, 0), b = SRT_SET_DESC(Scene, PerBatch, uint32_t(std::size(passes)), 0);
    addDescriptorSet(renderer, &a, &per_frame), addDescriptorSet(renderer, &b, &per_pass);
    for (uint32_t k = 0; k < std::size(passes); k++) { DescriptorData d = {}; d.mIndex = SRT_RES_IDX(Scene, PerBatch, gPass), d.ppBuffers = &passes[k], updateDescriptorSet(renderer, k, per_pass, 1, &d); }
}
void Stage::remove_shaders() {
    if (per_frame) removeDescriptorSet(renderer, per_frame), removeDescriptorSet(renderer, per_pass), per_frame = per_pass = nullptr;
    for (auto*& s : shaders) if (s) removeShader(renderer, s), s = nullptr;
}
void Stage::add_targets(int w, int h) {
    const auto part = [&](const Effect& e, int size) { return quality->has(e) ? size : 1; };  // o que este nível não tem fica com um ponto só, que ninguém lê
    const int tile = quality->pick(Tile);
    shadow = make_target(renderer, Far, tile * 2, tile * 2, "sombras");
    depth = make_target(renderer, Far, w, h, "fundo"), color = make_target(renderer, Hdr, w, h, "cor", SAMPLE_COUNT_4), color_depth = make_target(renderer, Far, w, h, "fundo da cor", SAMPLE_COUNT_4);
    mirror = make_target(renderer, Hdr, part(Reflection, w / 2), part(Reflection, h / 2), "reflexo"), mirror_depth = make_target(renderer, Far, part(Reflection, w / 2), part(Reflection, h / 2), "fundo do reflexo"), image = make_target(renderer, Ready, w, h, "imagem pronta");
    for (auto*& c : corners) c = make_target(renderer, One, part(Darkness, w), part(Darkness, h), "cantos");
    for (auto*& g : glow) g = make_target(renderer, Hdr, part(Halo, w / 4), part(Halo, h / 4), "brilho");
}
void Stage::remove_targets() { for (RenderTarget** t : {&shadow, &depth, &color, &color_depth, &mirror, &mirror_depth, &image, &corners[0], &corners[1], &glow[0], &glow[1]}) release(renderer, *t); }

void Stage::add_pipelines() {
    VertexLayout l = {};
    vertex_source(l, sizeof(Vertex)), vertex_source(l, sizeof(Place), true);
    vertex_field(l, SEMANTIC_POSITION, TinyImageFormat_R32G32B32_SFLOAT, 0, 0), vertex_field(l, SEMANTIC_NORMAL, TinyImageFormat_R32G32B32_SFLOAT, 0, 12), vertex_field(l, SEMANTIC_TEXCOORD0, TinyImageFormat_R32G32_SFLOAT, 0, 24);
    vertex_field(l, SEMANTIC_TEXCOORD1, TinyImageFormat_R8G8B8A8_UNORM, 0, 32), vertex_field(l, SEMANTIC_TEXCOORD2, TinyImageFormat_R8G8B8A8_UNORM, 0, 36);
    vertex_field(l, SEMANTIC_TEXCOORD3, TinyImageFormat_R32G32B32A32_SFLOAT, 1, 0), vertex_field(l, SEMANTIC_TEXCOORD4, TinyImageFormat_R32G32B32A32_SFLOAT, 1, 16);
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    DepthStateDesc write = {}, only_read = {};
    write.mDepthTest = write.mDepthWrite = true, write.mDepthFunc = CMP_GEQUAL, only_read.mDepthTest = true, only_read.mDepthFunc = CMP_GEQUAL;
    BlendStateDesc over = alpha_blend();
    over.mSrcFactors[0] = BC_ONE;                           // a cor da água já vem vezes a presença dela
    const auto make = [&](Recipe k, bool mesh, TinyImageFormat to, bool with_depth, DepthStateDesc* d, SampleCount samples = SAMPLE_COUNT_1, BlendStateDesc* blend = nullptr) {
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(Scene, PerFrame), SRT_LAYOUT_DESC(Scene, PerBatch), NULL);
        auto& g = p.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = to != TinyImageFormat_UNDEFINED, g.pColorFormats = &to, g.mSampleCount = samples, g.mDepthStencilFormat = with_depth ? Far : TinyImageFormat_UNDEFINED;
        g.pDepthState = d, g.pRasterizerState = &two_sided, g.pBlendState = blend, g.pShaderProgram = shaders[k], g.pVertexLayout = mesh ? &l : nullptr;
        addPipeline(renderer, &p, &pipelines[k]);
    };
    make(Shadow, true, TinyImageFormat_UNDEFINED, true, &write), make(Depth, true, TinyImageFormat_UNDEFINED, true, &write);
    make(Mesh, true, Hdr, true, &write, SAMPLE_COUNT_4), make(MirrorMesh, true, Hdr, true, &write), make(Sky_, false, Hdr, true, &only_read, SAMPLE_COUNT_4), make(MirrorSky, false, Hdr, true, &only_read);
    make(Water, false, Hdr, true, &only_read, SAMPLE_COUNT_4, &over), make(Corners, false, One, false, nullptr), make(Glow, false, Hdr, false, nullptr), make(Final, false, Ready, false, nullptr);

    for (uint32_t f = 0; f < FramesInFlight; f++) {
        const std::pair<uint32_t, Texture*> seen[] = {{SRT_RES_IDX(Scene, PerFrame, gNoise), noise}, {SRT_RES_IDX(Scene, PerFrame, gShadow), shadow->pTexture}, {SRT_RES_IDX(Scene, PerFrame, gDepth), depth->pTexture},
            {SRT_RES_IDX(Scene, PerFrame, gCorners), corners[0]->pTexture}, {SRT_RES_IDX(Scene, PerFrame, gCornersSoft), corners[1]->pTexture}, {SRT_RES_IDX(Scene, PerFrame, gMirror), mirror->pTexture},
            {SRT_RES_IDX(Scene, PerFrame, gColor), color->pTexture}, {SRT_RES_IDX(Scene, PerFrame, gGlowA), glow[0]->pTexture}, {SRT_RES_IDX(Scene, PerFrame, gGlowB), glow[1]->pTexture}};
        DescriptorData d[2 + std::size(seen)] = {};
        d[0].mIndex = SRT_RES_IDX(Scene, PerFrame, gFrame), d[0].ppBuffers = &frames[f], d[1].mIndex = SRT_RES_IDX(Scene, PerFrame, gSky), d[1].ppBuffers = &skies[f];
        for (size_t k = 0; k < std::size(seen); k++) d[2 + k].mIndex = seen[k].first, d[2 + k].ppTextures = const_cast<Texture**>(&seen[k].second);
        updateDescriptorSet(renderer, f, per_frame, uint32_t(std::size(d)), d);
    }
}
void Stage::remove_pipelines() { for (auto*& p : pipelines) if (p) removePipeline(renderer, p), p = nullptr; }

// ---- o quadro ----
void Stage::aim(const View& v, Frame& f) {
    const float yaw = v.yaw * Pi / 180, pitch = v.pitch * Pi / 180, aspect = float(image->mWidth) / float(image->mHeight);
    eye.p = v.eye, eye.front = {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
    eye.right = normalize(cross(eye.front, {0, 0, 1})), eye.up = cross(eye.right, eye.front), eye.wide = std::tan(v.lens * Pi / 360), eye.tall = eye.wide / aspect;
    const auto row = [](Vec3 a, float d, float (&to)[4]) { to[0] = a.x, to[1] = a.y, to[2] = a.z, to[3] = d; };
    float m[4][4] = {};
    row(eye.right * (1 / eye.wide), -dot(eye.right, eye.p) / eye.wide, m[0]), row(eye.up * (1 / eye.tall), -dot(eye.up, eye.p) / eye.tall, m[1]), m[2][3] = Near, row(eye.front, -dot(eye.front, eye.p), m[3]);
    fill(f.view[0], m);
    for (int k : {0, 1, 3}) m[k][2] = -m[k][2];             // o reflexo é o mundo de cabeça para baixo, visto da mesma câmera
    fill(f.view[1], m);

    const Vec3 s = sky.to_light, side = normalize(cross({0, 0, 1}, s)), high = cross(s, side);
    float before = 0;
    for (int b = 0; b < 4; b++) {
        const float to = Reach[b], open = eye.wide * eye.wide + eye.tall * eye.tall, mid = std::min(to, (before + to) / 2 * (1 + open));
        const float half = std::ceil(std::sqrt(std::max((to - mid) * (to - mid) + to * to * open, (mid - before) * (mid - before) + before * before * open)) * 4) / 4, texel = 2 * half / float(quality->pick(Tile));
        Vec3 c = eye.p + eye.front * mid;                   // anda de ponto em ponto do mapa, para a sombra não tremer
        c = side * (std::floor(dot(c, side) / texel) * texel) + high * (std::floor(dot(c, high) / texel) * texel) + s * dot(c, s);
        bands[b] = {c, half}, before = to;
        float o[4][4] = {};
        row(side * (1 / half), -dot(side, c) / half, o[0]), row(high * (1 / half), -dot(high, c) / half, o[1]), row(s * (.5f / Deep), .5f - dot(s, c) * .5f / Deep, o[2]), o[3][3] = 1;
        fill(f.view[2 + b], o);
    }
    const auto four = [](const float* p) { return float4(p[0], p[1], p[2], p[3]); };
    const float halves[4] = {bands[0].half, bands[1].half, bands[2].half, bands[3].half};
    f.eye = as4(eye.p, Near), f.front = as4(eye.front, eye.tall), f.right = as4(eye.right, aspect), f.up = as4(eye.up, 0), f.bands = four(halves), f.reach = four(Reach);
    f.screen = float4(float(image->mWidth), float(image->mHeight), 1 / float(image->mWidth), 1 / float(image->mHeight));

    f.level = float4(quality->has(Darkness) ? 1.f : 0.f, quality->has(Reflection) ? 1.f : 0.f, quality->has(Halo) ? .06f : 0.f, float(quality->pick(Tile)));

    const Tuning& t = tuning;
    const Vec3 light = sky.light * t.sun;
    const auto from_sky = [&](Vec3 n) { return sky.on(n) * t.sky; };
    const Vec3 open = from_sky({0, 0, 1}), direct = light * (std::max(sky.to_light.z, .12f) / Pi);
    const float day = bright(open) + bright(direct), lit = 1 - smooth(.10f, .75f, day);
    const Vec3 at = inverse(world->room).apply(eye.p);
    indoors = std::fabs(at.x) < world->room_half.x && std::fabs(at.y) < world->room_half.y && at.z > 0 && at.z < world->room_half.z;
    const auto& lamps = indoors ? world->room_lamps : world->lamps;
    // a luz que entra na sala e se espalha: cerca de 100 m² de parede, piso e teto, que devolvem pouco mais da metade
    Vec3 inside;
    float opening = 0;
    for (auto& a : world->room_lamps) {
        if (a.when != Lamp::FromSky) { inside += a.color * ((a.when == Lamp::AllDay ? 1 : lit) * 4 * .013f * t.lamps); continue; }
        const float sun = std::max(0.f, -dot(a.facing, sky.to_light)) * a.color.x;
        inside += from_sky(-a.facing) * (a.color.x * .0095f) + light * (sun * .0040f), opening += a.color.x;
    }
    f.toLight = as4(sky.to_light, lit), f.roomLight = as4(inside, opening);
    f.light = as4(light, t.exposure * (indoors ? 1.05f / std::pow(bright(inside) * 3.4f + .02f, .80f) : 1.0f / std::pow(day * .8f + bright(open) * .9f + .065f, .80f)));
    for (int k = 0; k < 9; k++) f.around[k] = as4(sky.around[k] * t.sky, 0);
    f.air = float4(.00105f * t.fog, .011f, t.clouds, sky.night), f.now = float4(v.now, t.wind, sky.from, indoors ? 1.f : 0.f);
    const Vec3 turn = world->room.r.rotate({1, 0, 0});
    f.room = as4(world->room.t, turn.y), f.roomHalf = as4(world->room_half, turn.x);
    for (size_t k = 0; k < 8; k++) {
        if (k >= lamps.size()) { f.lamp[k] = float4(0.f, 0.f, 0.f, 0.f); continue; }
        const Lamp& a = lamps[k];
        const Vec3 color = a.when == Lamp::FromSky ? (from_sky(-a.facing) + light * .012f) * (a.color.x * 1.5f) : a.color * ((a.when == Lamp::AllDay ? 1 : lit) * t.lamps);
        f.lamp[k] = as4(a.p, a.reach), f.lampColor[k] = as4(color, a.size), f.lampFacing[k] = as4(a.facing, 0);
    }
}
void Stage::choose(int frame) {                             // o que cada vista vê, e em que versão
    batches.clear();
    Place* to = static_cast<Place*>(chosen[frame]->pCpuMappedAddress);
    uint32_t n = 0;
    const Vec3 s = sky.to_light, side = normalize(cross({0, 0, 1}, s)), high = cross(s, side);
    const float slant_x = std::sqrt(1 + eye.wide * eye.wide), slant_y = std::sqrt(1 + eye.tall * eye.tall);
    std::vector<Place> lists[3];
    for (uint32_t view = 0; view < 6; view++) for (auto& g : world->groups) {
        if (view >= 2 && int(view) - 2 < g.first_shadow) continue;
        if ((view == 1 && !g.mirrored) || (g.from_outside && indoors)) continue;
        for (auto& q : lists) q.clear();
        const float radius = g.near.radius;
        for (auto& p : g.places) {
            const float c = std::cos(p.turn), k = std::sin(p.turn), r = radius * p.size * std::max(1.f, p.tall);
            const Vec3 m = p.p + Vec3{g.near.middle.x * c - g.near.middle.y * k, g.near.middle.x * k + g.near.middle.y * c, g.near.middle.z * p.tall} * p.size;
            const float away = length(m - eye.p);
            if (view >= 2) { const Band& b = bands[view - 2]; const Vec3 d = m - b.middle; if (std::fabs(dot(d, side)) > b.half + r || std::fabs(dot(d, high)) > b.half + r) continue; }
            else {
                const Vec3 d = (view ? Vec3{m.x, m.y, -m.z} : m) - eye.p;
                const float z = dot(d, eye.front);
                if (z < -r || std::fabs(dot(d, eye.right)) > z * eye.wide + r * slant_x || std::fabs(dot(d, eye.up)) > z * eye.tall + r * slant_y) continue;
            }
            const int far = away < g.until_near ? 0 : away < g.until_middle ? 1 : 2;
            lists[view == 1 || view >= 4 ? std::min(2, far + 1) : far].push_back(p);
        }
        const Model* const models[3] = {&g.near, &g.middle, &g.far};
        for (int k = 0; k < 3; k++) if (!lists[k].empty()) {
            memcpy(to + n, lists[k].data(), lists[k].size() * sizeof(Place));
            batches.push_back({view, models[k]->first, models[k]->count, n, uint32_t(lists[k].size())}), n += uint32_t(lists[k].size());
        }
    }
}
void Stage::draw_batches(Cmd* cmd, int frame, uint32_t view) {
    Buffer* b[2] = {vertices, chosen[frame]};
    const uint32_t steps[2] = {sizeof(Vertex), sizeof(Place)};
    cmdBindVertexBuffer(cmd, 2, b, steps, nullptr), cmdBindIndexBuffer(cmd, indices, INDEX_TYPE_UINT32, 0);
    for (auto& q : batches) if (q.view == view) cmdDrawIndexedInstanced(cmd, q.indices, q.first_index, q.count, 0, q.first), triangles += size_t(q.indices / 3) * q.count;
}
void Stage::draw_meadows(Cmd* cmd) {
    Buffer* b[2] = {vertices, sown};
    const uint32_t steps[2] = {sizeof(Vertex), sizeof(Place)};
    cmdBindVertexBuffer(cmd, 2, b, steps, nullptr), cmdBindIndexBuffer(cmd, indices, INDEX_TYPE_UINT32, 0);
    uint32_t before = 0;
    for (auto& m : world->meadows) {
        for (auto& c : m.cells) {
            const Vec3 d = c.middle - eye.p;
            const float z = dot(d, eye.front), away = std::max(0.f, length(d) - 6.4f), r = 7.5f;
            if (away > m.reach || z < -r || std::fabs(dot(d, eye.right)) > z * eye.wide + r * 1.3f) continue;
            const uint32_t count = uint32_t(float(c.count) * quality->pick(Meadow) * (1 - .72f * smooth(.18f, .8f, away / m.reach)));             // de longe, menos moitas
            if (count) cmdDrawIndexedInstanced(cmd, m.blade.count, m.blade.first, count, 0, before + c.first), triangles += size_t(m.blade.count / 3) * count;
        }
        before += uint32_t(m.places.size());
    }
}
void Stage::screen_pass(Cmd* cmd, int, Recipe k, uint32_t mode, RenderTarget* to) {
    transition(cmd, {{to, Read, Paint}}), bind_targets(cmd, {to}, LOAD_ACTION_DONTCARE);
    cmdBindPipeline(cmd, pipelines[k]), cmdBindDescriptorSet(cmd, mode, per_pass), cmdDraw(cmd, 3, 0);
    unbind_targets(cmd), transition(cmd, {{to, Paint, Read}});
}
RenderTarget* Stage::draw(Cmd* cmd, int f, const View& v) {
    if (std::fabs(v.hour - sky_hour) > .004f) sky.compute(v.hour), sky_hour = v.hour;
    memcpy(skies[f]->pCpuMappedAddress, sky.table.data(), sky.table.size() * sizeof(Vec4));
    Frame data = {};
    aim(v, data), memcpy(frames[f]->pCpuMappedAddress, &data, sizeof data), choose(f), triangles = 0;

    clock.begin(cmd, f);
    const auto use = [&](Recipe k, uint32_t pass) { cmdBindPipeline(cmd, pipelines[k]), cmdBindDescriptorSet(cmd, uint32_t(f), per_frame), cmdBindDescriptorSet(cmd, pass, per_pass); };
    clock.measure(cmd, Shadows, [&] {
        const uint32_t tile = uint32_t(quality->pick(Tile));
        transition(cmd, {{shadow, Read, Sink}}), bind_targets(cmd, {}, LOAD_ACTION_DONTCARE, shadow, LOAD_ACTION_CLEAR);
        for (uint32_t b = 0; b < 4; b++) {
            const uint32_t x = (b & 1) * tile, y = (b >> 1) * tile;
            cmdSetViewport(cmd, float(x), float(y), float(tile), float(tile), 0, 1), cmdSetScissor(cmd, x, y, tile, tile), use(Shadow, 2 + b), draw_batches(cmd, f, 2 + b);
        }
        unbind_targets(cmd), transition(cmd, {{shadow, Sink, Read}});
    });
    clock.measure(cmd, Reflection, [&] {
        transition(cmd, {{mirror, Read, Paint}, {mirror_depth, Read, Sink}}), bind_targets(cmd, {mirror}, LOAD_ACTION_CLEAR, mirror_depth, LOAD_ACTION_CLEAR);
        use(MirrorMesh, 1), draw_batches(cmd, f, 1), use(MirrorSky, 1), cmdDraw(cmd, 3, 0);
        unbind_targets(cmd), transition(cmd, {{mirror, Paint, Read}, {mirror_depth, Sink, Read}});
    });
    clock.measure(cmd, Ground, [&] {
        transition(cmd, {{depth, Read, Sink}}), bind_targets(cmd, {}, LOAD_ACTION_DONTCARE, depth, LOAD_ACTION_CLEAR), use(Depth, 0), draw_batches(cmd, f, 0);
        unbind_targets(cmd), transition(cmd, {{depth, Sink, Read}});
    });
    clock.measure(cmd, Darkness, [&] { screen_pass(cmd, f, Corners, 0, corners[0]), screen_pass(cmd, f, Corners, 1, corners[1]); });
    clock.measure(cmd, View_, [&] {
        transition(cmd, {{color, Read, Paint}, {color_depth, Read, Sink}}), bind_targets(cmd, {color}, LOAD_ACTION_CLEAR, color_depth, LOAD_ACTION_CLEAR);
        use(Mesh, 0), draw_batches(cmd, f, 0), draw_meadows(cmd), use(Sky_, 0), cmdDraw(cmd, 3, 0), use(Water, 0), cmdDraw(cmd, 6, 0);
        unbind_targets(cmd), transition(cmd, {{color, Paint, Read}, {color_depth, Sink, Read}});
    });
    clock.measure(cmd, Halo, [&] { for (uint32_t k = 0; k < 3; k++) screen_pass(cmd, f, Glow, k, glow[k % 2]); });
    clock.measure(cmd, Screen, [&] {
        transition(cmd, {{image, Read, Paint}}), bind_targets(cmd, {image}, LOAD_ACTION_DONTCARE), use(Final, 0), cmdDraw(cmd, 3, 0);
        unbind_targets(cmd), transition(cmd, {{image, Paint, Read}});
    });
    clock.end(cmd);
    return image;
}
}  // namespace scenes
