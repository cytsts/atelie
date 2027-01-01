// SPDX-License-Identifier: MIT
#include "atelie/scene_view.h"

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Sight.srt.h"

namespace atelie {
static constexpr TinyImageFormat Light = TinyImageFormat_R16G16B16A16_SFLOAT, Far = TinyImageFormat_D32_SFLOAT, Ready = TinyImageFormat_R8G8B8A8_UNORM;
static constexpr auto Read = RESOURCE_STATE_SHADER_RESOURCE, Paint = RESOURCE_STATE_RENDER_TARGET, Sink = RESOURCE_STATE_DEPTH_WRITE;
static constexpr float Degree = 3.14159265f / 180, Exposure = .18f;
static const Daylight Day{.to_sun = {-.45f, -.7f, .85f}, .sun = {8, 7.6f, 6.9f}, .sky = {1.5f, 1.7f, 2.1f}, .ground = {.75f, .7f, .62f}, .haze = {1.7f, 1.85f, 2}, .haze_per_metre = .004f};

// Uma caixa de um metro, com o meio na origem: a peça sem malha é ela, esticada até a medida.
static Mesh unit_box(Vec4 color, float rough) {
    Mesh m;
    m.materials.push_back({.name = "caixa", .color = color, .rough = rough, .metal = 0});
    m.levels.emplace_back();
    for (int face = 0; face < 6; face++) {
        const int a = face / 2, u = (a + 1) % 3, v = (a + 2) % 3;
        const float side = face % 2 ? -.5f : .5f;
        const uint32_t first = uint32_t(m.points.size());
        for (const auto& [s, t] : {std::pair{-.5f, -.5f}, {.5f, -.5f}, {.5f, .5f}, {-.5f, .5f}}) {
            Point p;
            p.p[a] = side, p.p[u] = s, p.p[v] = t, p.n[a] = int8_t(side > 0 ? 127 : -127), p.uv = {s + .5f, t + .5f};
            m.points.push_back(p);
        }
        for (const int i : {0, 1, 2, 0, 2, 3}) m.indices.push_back(first + uint32_t(side > 0 ? i : 3 - i));  // o lado de fora é o que se vê
    }
    m.levels[0].parts.push_back({0, 0, uint32_t(m.indices.size())});
    finish(m), add_levels(m);
    return m;
}
// O chão: um quadrado grande com a grade pintada. A imagem cobre dois passos, com a linha mais forte de dois em dois.
static Mesh floor(float step) {
    constexpr int N = 256;
    constexpr float Half = 400;
    Pixels image{N, N, 4, std::vector<uint8_t>(size_t(N) * N * 4, 255)};
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
        const auto line = [](int v) { const int cell = v % (N / 2); return v < 3 || v >= N - 3 ? 2 : cell < 2 || cell >= N / 2 - 2 ? 1 : 0; };
        const int strong = std::max(line(x), line(y));
        const uint8_t tone = strong == 2 ? 92 : strong == 1 ? 124 : 158;
        for (int k = 0; k < 3; k++) image.data[(size_t(y) * N + size_t(x)) * 4 + size_t(k)] = uint8_t(tone - (k == 2 ? 6 : 0));
    }
    Mesh m;
    m.images.push_back(std::move(image));
    m.materials.push_back({.name = "chão", .rough = .95f, .metal = 0, .color_image = 0});
    m.levels.emplace_back();
    for (const auto& [x, y] : {std::pair{-Half, -Half}, {Half, -Half}, {Half, Half}, {-Half, Half}}) {
        Point p;
        p.p = {x, y, -.01f}, p.n[2] = 127, p.uv = {x / (2 * step), y / (2 * step)};  // um centímetro abaixo do zero: o piso que se puser ali não briga com ele
        m.points.push_back(p);
    }
    m.indices = {0, 1, 2, 0, 2, 3};
    m.levels[0].parts.push_back({0, 0, 6});
    finish(m), add_levels(m);
    return m;
}

void SceneView::open(Renderer* r, Queue* q) {
    renderer = r;
    models.open(r, q);
    for (auto*& n : numbers) n = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(SightNumbers), nullptr, true, "vista do editor");
    box = models.add(unit_box({.62f, .56f, .47f, 1}, .85f)), mark = models.add(unit_box({.85f, .55f, .2f, 1}, .6f));
}
void SceneView::close() { live.stop(), models.close(); for (auto*& n : numbers) release(n); known.clear(), grounds.clear(), synced = nullptr; }
void SceneView::add_shaders() {
    models.add_shaders();
    for (int k = 0; k < 2; k++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "editor-sight.vert", s.mFrag.pFileName = k ? "editor-sight-final.frag" : "editor-sight-back.frag", addShader(renderer, &s, &shaders[k]); }
    DescriptorSetDesc d = SRT_SET_DESC(SightData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &descriptors);
}
void SceneView::remove_shaders() { removeDescriptorSet(renderer, descriptors); for (auto* s : shaders) removeShader(renderer, s); models.remove_shaders(); }
void SceneView::add_targets(int w, int h) { width = w, height = h, light = make_target(renderer, Light, w, h, "luz da vista", SAMPLE_COUNT_4), depth = make_target(renderer, Far, w, h, "fundo da vista", SAMPLE_COUNT_4); }
void SceneView::remove_targets() { release(renderer, light), release(renderer, depth); }
void SceneView::add_pipelines() {
    models.add_pipelines(Light, Far, SAMPLE_COUNT_4);
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    DepthStateDesc behind = {};
    behind.mDepthTest = true, behind.mDepthFunc = CMP_GEQUAL;
    for (int k = 0; k < 2; k++) {
        TinyImageFormat to = k ? Ready : Light;
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(SightData, PerFrame), NULL, NULL);
        auto& g = p.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &to, g.mSampleCount = k ? SAMPLE_COUNT_1 : SAMPLE_COUNT_4, g.mDepthStencilFormat = k ? TinyImageFormat_UNDEFINED : Far;
        g.pDepthState = k ? nullptr : &behind, g.pRasterizerState = &two_sided, g.pShaderProgram = shaders[k];
        addPipeline(renderer, &p, &pipelines[k]);
    }
    for (uint32_t f = 0; f < FramesInFlight; f++) {
        DescriptorData d[2] = {};
        d[0].mIndex = SRT_RES_IDX(SightData, PerFrame, gSight), d[0].ppBuffers = &numbers[f], d[1].mIndex = SRT_RES_IDX(SightData, PerFrame, gLight), d[1].ppTextures = &light->pTexture;
        updateDescriptorSet(renderer, f, descriptors, 2, d);
    }
}
void SceneView::remove_pipelines() { for (auto* p : pipelines) removePipeline(renderer, p); models.remove_pipelines(); }

void SceneView::sync(const Shapes& from, const std::vector<Target>& targets, double grid) {
    if (synced != &from) known.clear(), synced = &from;           // outra cena: as malhas dela são outras
    for (const Target& t : targets) if (t.mesh && !known.contains(t.mesh)) {
        Mesh with_levels = *t.mesh;
        add_levels(with_levels), known.emplace(t.mesh, models.add(with_levels));
    }
    const double step = grid > 0 ? grid : .5;
    const auto [at, fresh] = grounds.try_emplace(step, -1);
    if (fresh) at->second = models.add(floor(float(step)));
    ground = at->second;
    live.update(models);
}
void SceneView::draw(Cmd* cmd, int f, const std::vector<Target>& targets, const Viewpoint& s, Rect px) {
    copies.clear();
    if (ground >= 0) copies.push_back({ground, {}});
    for (const Target& t : targets) {
        if (const auto k = t.mesh ? known.find(t.mesh) : known.end(); k != known.end()) { copies.push_back({k->second, t.place}); continue; }
        const Vec3 size = t.high - t.low;
        copies.push_back({t.marker ? mark : box, t.place * Affine{{size.x, 0, 0}, {0, size.y, 0}, {0, 0, size.z}, (t.low + t.high) * .5f}});
    }
    const float wide = std::tan(s.lens * Degree / 2);
    SightNumbers n = {};
    n.front = as4(s.front(), Exposure), n.right = as4(s.right() * wide, 0), n.up = as4(s.up() * (wide * px.h / px.w), 0), n.sky = as4(Day.sky, 0), n.ground = as4(Day.ground * .9f, 0), n.haze = as4(Day.haze, 0);
    memcpy(numbers[f]->pCpuMappedAddress, &n, sizeof n);
    transition(cmd, {{light, Read, Paint}, {depth, Read, Sink}}), bind_targets(cmd, {light}, LOAD_ACTION_CLEAR, depth, LOAD_ACTION_CLEAR);
    cmdSetViewport(cmd, px.x, px.y, px.w, px.h, 0, 1), cmdSetScissor(cmd, uint32_t(px.x), uint32_t(px.y), uint32_t(px.w), uint32_t(px.h));
    models.draw(cmd, f, {s.eye(), s.front(), s.lens, s.near}, Day, copies, px.w, px.h);
    cmdBindPipeline(cmd, pipelines[0]), cmdBindDescriptorSet(cmd, uint32_t(f), descriptors), cmdDraw(cmd, 3, 0);
    unbind_targets(cmd), transition(cmd, {{light, Paint, Read}, {depth, Sink, Read}});
}
void SceneView::show(Cmd* cmd, int f, Rect px) {
    cmdSetViewport(cmd, px.x, px.y, px.w, px.h, 0, 1), cmdSetScissor(cmd, uint32_t(px.x), uint32_t(px.y), uint32_t(px.w), uint32_t(px.h));
    cmdBindPipeline(cmd, pipelines[1]), cmdBindDescriptorSet(cmd, uint32_t(f), descriptors), cmdDraw(cmd, 3, 0);
    cmdSetViewport(cmd, 0, 0, float(width), float(height), 0, 1), cmdSetScissor(cmd, 0, 0, uint32_t(width), uint32_t(height));
}
}  // namespace atelie
