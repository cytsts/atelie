// SPDX-License-Identifier: MIT
#include "atelie/sprite_renderer.h"

#include <cstddef>
#include <cstring>

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Sprites.srt.h"

namespace atelie {
void SpriteRenderer::open(Renderer* r, Queue* q) {
    renderer = r, queue = q;
    for (auto*& s : sizes) s = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(SpritesSizes), nullptr, true, "tela das imagens");
}
void SpriteRenderer::close() {
    for (auto*& t : images) release(t);
    for (int f = 0; f < FramesInFlight; f++) release(sizes[f]), release(quads[f]), room[f] = 0;
    images.clear(), sheets.clear(), bytes = 0;
}

// ---- o que sobe uma vez ----
int SpriteRenderer::add(const Pixels& from, Filter filter) {
    if (from.width < 1 || from.height < 1 || (from.channels != 3 && from.channels != 4) || from.data.size() != size_t(from.width) * size_t(from.height) * size_t(from.channels)) return -1;
    // A cor vezes o alfa: assim a leitura alisada não traz para a beira a cor de um ponto que nem aparece.
    size_t w = size_t(from.width), h = size_t(from.height);
    std::vector<uint8_t> all(w * h * 4);
    for (size_t i = 0; i < w * h; i++) {
        const uint8_t* p = &from.data[i * size_t(from.channels)];
        const unsigned a = from.channels == 4 ? p[3] : 255;
        for (size_t k = 0; k < 3; k++) all[i * 4 + k] = uint8_t((p[k] * a + 127) / 255);
        all[i * 4 + 3] = uint8_t(a);
    }
    // A alisada leva as versões menores, para não faiscar quando o zoom é menor que um. A de pixel art é lida sempre inteira.
    uint32_t levels = 1;
    for (size_t at = 0; filter == Filter::Linear && (w > 1 || h > 1); levels++) {
        const size_t nw = std::max<size_t>(w / 2, 1), nh = std::max<size_t>(h / 2, 1), to = all.size();
        all.resize(to + nw * nh * 4);
        for (size_t y = 0; y < nh; y++) for (size_t x = 0; x < nw; x++) for (size_t k = 0; k < 4; k++) {
            const size_t x1 = std::min(2 * x + 1, w - 1), y1 = std::min(2 * y + 1, h - 1);
            const auto get = [&](size_t px, size_t py) { return unsigned(all[at + (py * w + px) * 4 + k]); };
            all[to + (y * nw + x) * 4 + k] = uint8_t((get(2 * x, 2 * y) + get(x1, 2 * y) + get(2 * x, y1) + get(x1, y1) + 2) / 4);
        }
        at = to, w = nw, h = nh;
    }
    images.push_back(make_texture(renderer, TinyImageFormat_R8G8B8A8_UNORM, uint32_t(from.width), uint32_t(from.height), levels, 1, all.data()));
    sheets.push_back({from.width, from.height, filter}), bytes += all.size();
    if (shaders[0]) describe();
    return int(sheets.size()) - 1;
}
int SpriteRenderer::add_file(const std::string& file, Filter filter) {
    const auto b = load_file(file);
    return b.empty() ? -1 : add(decode_image(b.data(), b.size(), 4), filter);
}

bool SpriteRenderer::change(int at, const std::string& file) {
    const size_t k = size_t(at), last = sheets.size();
    if (k >= last || add_file(file, sheets[k].filter) < 0) return false;
    waitQueueIdle(queue), release(images[k]);
    const Filter filter = sheets[k].filter;
    size_t old = size_t(sheets[k].width) * size_t(sheets[k].height) * 4;
    for (int w = sheets[k].width, h = sheets[k].height; filter == Filter::Linear && (w > 1 || h > 1);) w = std::max(w / 2, 1), h = std::max(h / 2, 1), old += size_t(w) * size_t(h) * 4;
    images[k] = images[last], sheets[k] = sheets[last], images.pop_back(), sheets.pop_back(), bytes -= old;
    if (shaders[0]) describe();
    return true;
}

// ---- receitas ----
void SpriteRenderer::add_shaders() {
    for (int point = 0; point < 2; point++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "atelie-sprites.vert", s.mFrag.pFileName = point ? "atelie-sprites-point.frag" : "atelie-sprites.frag", addShader(renderer, &s, &shaders[point]); }
    DescriptorSetDesc d = SRT_SET_DESC(SpritesData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &per_frame);
    for (uint32_t f = 0; f < FramesInFlight; f++) { DescriptorData q = {}; q.mIndex = SRT_RES_IDX(SpritesData, PerFrame, gScreen), q.ppBuffers = &sizes[f], updateDescriptorSet(renderer, f, per_frame, 1, &q); }
    describe();
}
void SpriteRenderer::describe() {
    if (per_image) waitQueueIdle(queue), removeDescriptorSet(renderer, per_image), per_image = nullptr;
    if (images.empty()) return;
    DescriptorSetDesc d = SRT_SET_DESC(SpritesData, PerBatch, uint32_t(images.size()), 0);
    addDescriptorSet(renderer, &d, &per_image);
    for (uint32_t k = 0; k < images.size(); k++) { DescriptorData q = {}; q.mIndex = SRT_RES_IDX(SpritesData, PerBatch, gImage), q.ppTextures = &images[k], updateDescriptorSet(renderer, k, per_image, 1, &q); }
}
void SpriteRenderer::remove_shaders() {
    if (per_frame) removeDescriptorSet(renderer, per_frame), per_frame = nullptr;
    if (per_image) removeDescriptorSet(renderer, per_image), per_image = nullptr;
    for (auto*& s : shaders) if (s) removeShader(renderer, s), s = nullptr;
}
void SpriteRenderer::add_pipelines(TinyImageFormat target_format) {
    using Quad = Sprites::Quad;
    VertexLayout l = {};
    vertex_source(l, sizeof(Quad), true);
    vertex_field(l, SEMANTIC_TEXCOORD0, TinyImageFormat_R32G32B32A32_SFLOAT, 0, offsetof(Quad, corners)), vertex_field(l, SEMANTIC_TEXCOORD1, TinyImageFormat_R32G32B32A32_SFLOAT, 0, offsetof(Quad, corners) + 16);
    vertex_field(l, SEMANTIC_TEXCOORD2, TinyImageFormat_R32G32B32A32_SFLOAT, 0, offsetof(Quad, on_sheet)), vertex_field(l, SEMANTIC_TEXCOORD3, TinyImageFormat_R32G32_SFLOAT, 0, offsetof(Quad, texel));
    vertex_field(l, SEMANTIC_TEXCOORD4, TinyImageFormat_R8G8B8A8_UNORM, 0, offsetof(Quad, color));
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    BlendStateDesc blend = alpha_blend();
    blend.mSrcFactors[0] = BC_ONE;                          // a cor já chega vezes o alfa
    for (int point = 0; point < 2; point++) {
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(SpritesData, PerFrame), SRT_LAYOUT_DESC(SpritesData, PerBatch), NULL);
        auto& g = p.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &target_format, g.mSampleCount = SAMPLE_COUNT_1, g.mDepthStencilFormat = TinyImageFormat_UNDEFINED;
        g.pRasterizerState = &two_sided, g.pBlendState = &blend, g.pShaderProgram = shaders[point], g.pVertexLayout = &l;
        addPipeline(renderer, &p, &pipelines[point]);
    }
}
void SpriteRenderer::remove_pipelines() { for (auto*& p : pipelines) if (p) removePipeline(renderer, p), p = nullptr; }

// ---- o quadro ----
void SpriteRenderer::draw(Cmd* cmd, int f, const Sprites& sprites, int width, int height) {
    const size_t n = sprites.quads.size();
    if (!n) return;
    if (room[f] < n) {                                      // a placa já acabou o último quadro de mesmo número: pode trocar
        release(quads[f]), room[f] = std::max<size_t>(n * 3 / 2, 1024);
        quads[f] = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, room[f] * sizeof(Sprites::Quad), nullptr, true, "imagens à vista");
    }
    SpritesSizes m = {};
    m.screen = float4(float(width), float(height), 1 / float(width), 1 / float(height));
    memcpy(sizes[f]->pCpuMappedAddress, &m, sizeof m), memcpy(quads[f]->pCpuMappedAddress, sprites.quads.data(), n * sizeof(Sprites::Quad));
    const uint32_t stride = sizeof(Sprites::Quad);
    Pipeline* bound = nullptr;
    cmdBindVertexBuffer(cmd, 1, &quads[f], &stride, nullptr);
    for (const auto& b : sprites.batches) {
        if (b.image < 0 || size_t(b.image) >= images.size()) continue;
        Pipeline* const p = pipelines[sheets[size_t(b.image)].filter == Filter::Point];
        if (p != bound) cmdBindPipeline(cmd, p), cmdBindDescriptorSet(cmd, uint32_t(f), per_frame), bound = p;
        cmdBindDescriptorSet(cmd, uint32_t(b.image), per_image), cmdDrawInstanced(cmd, 6, 0, b.count, b.first);
    }
}
}  // namespace atelie
