// SPDX-License-Identifier: MIT
#include "atelie/brush_renderer.h"

#include <cstring>

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Brush.srt.h"

namespace atelie {
void BrushRenderer::open(Renderer* p, const Brush& brush) {
    renderer = p;
    sheet = make_buffer(DESCRIPTOR_TYPE_BUFFER, brush.sheet.size() * 4, nullptr, true, "folha das telas", 4);
    for (int f = 0; f < FramesInFlight; f++) {
        quads[f] = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, size_t(Brush::MaxQuads) * sizeof(Brush::Quad), nullptr, true, "telas");
        sizes[f] = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(BrushSizes), nullptr, true, "medidas das telas");
    }
}
void BrushRenderer::close() { release(sheet); for (int f = 0; f < FramesInFlight; f++) release(quads[f]), release(sizes[f]); }
void BrushRenderer::add_shaders() {
    ShaderLoadDesc s = {};
    s.mVert.pFileName = "atelie-brush.vert", s.mFrag.pFileName = "atelie-brush.frag", addShader(renderer, &s, &shader);
    DescriptorSetDesc d = SRT_SET_DESC(BrushData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &descriptors);
    for (uint32_t f = 0; f < FramesInFlight; f++) {
        DescriptorData q[2] = {};
        q[0].mIndex = SRT_RES_IDX(BrushData, PerFrame, gSizes), q[0].ppBuffers = &sizes[f], q[1].mIndex = SRT_RES_IDX(BrushData, PerFrame, gSheet), q[1].ppBuffers = &sheet;
        updateDescriptorSet(renderer, f, descriptors, 2, q);
    }
}
void BrushRenderer::remove_shaders() {
    if (descriptors) removeDescriptorSet(renderer, descriptors), descriptors = nullptr;
    if (shader) removeShader(renderer, shader), shader = nullptr;
}
void BrushRenderer::add_pipelines(TinyImageFormat target_format) {
    VertexLayout l = {};
    vertex_source(l, sizeof(Brush::Quad), true);
    for (uint32_t i = 0; i < 4; i++) vertex_field(l, ShaderSemantic(SEMANTIC_TEXCOORD0 + i), TinyImageFormat_R32G32B32A32_SFLOAT, 0, 16 * i);
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    BlendStateDesc blend = alpha_blend();
    PipelineDesc p = {};
    p.mType = PIPELINE_TYPE_GRAPHICS;
    PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(BrushData, PerFrame), NULL, NULL);
    auto& g = p.mGraphicsDesc;
    g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &target_format, g.mSampleCount = SAMPLE_COUNT_1, g.mDepthStencilFormat = TinyImageFormat_UNDEFINED;
    g.pRasterizerState = &two_sided, g.pBlendState = &blend, g.pShaderProgram = shader, g.pVertexLayout = &l;
    addPipeline(renderer, &p, &pipeline);
}
void BrushRenderer::remove_pipelines() { if (pipeline) removePipeline(renderer, pipeline), pipeline = nullptr; }
void BrushRenderer::draw(Cmd* cmd, int f, Brush& p, int width, int height) {
    if (p.quads.empty()) return;
    if (p.dirty_to > p.dirty_from) {
        const size_t row = size_t(Brush::SheetSide) * 4, from = size_t(p.dirty_from) * row;
        memcpy(static_cast<uint8_t*>(sheet->pCpuMappedAddress) + from, reinterpret_cast<const uint8_t*>(p.sheet.data()) + from, size_t(p.dirty_to - p.dirty_from) * row);
        p.dirty_from = 1 << 30, p.dirty_to = 0;
    }
    BrushSizes m = {};
    m.screen = float4(float(width), float(height), 1 / float(width), 1 / float(height));
    memcpy(sizes[f]->pCpuMappedAddress, &m, sizeof m);
    const uint32_t n = uint32_t(p.quads.size()), stride = sizeof(Brush::Quad);
    memcpy(quads[f]->pCpuMappedAddress, p.quads.data(), size_t(n) * stride);
    cmdBindPipeline(cmd, pipeline), cmdBindDescriptorSet(cmd, uint32_t(f), descriptors), cmdBindVertexBuffer(cmd, 1, &quads[f], &stride, nullptr), cmdDrawInstanced(cmd, 6, 0, n, 0);
}
}  // namespace atelie
