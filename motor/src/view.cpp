// SPDX-License-Identifier: MIT
#include "atelie/view.h"

#include <cstring>

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "view/shaders/View.srt.h"

namespace atelie {

void View::open(Renderer* r) {
    renderer = r;
    for (auto*& n : numbers) n = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(ViewNumbers), nullptr, true, "céu");
}
void View::close() { for (auto*& n : numbers) release(n); }

void View::add_shaders() {
    for (int k = 0; k < 2; k++) { ShaderLoadDesc s = {}; s.mVert.pFileName = "view.vert", s.mFrag.pFileName = k ? "view-final.frag" : "view-sky.frag", addShader(renderer, &s, &shaders[k]); }
    DescriptorSetDesc d = SRT_SET_DESC(ViewData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &descriptors);
}
void View::remove_shaders() { removeDescriptorSet(renderer, descriptors); for (auto* s : shaders) removeShader(renderer, s); }

void View::add_pipelines(RenderTarget* light, TinyImageFormat depth, TinyImageFormat ready) {
    RasterizerStateDesc two_sided = {};
    two_sided.mCullMode = CULL_MODE_NONE;
    DepthStateDesc behind = {};
    behind.mDepthTest = true, behind.mDepthFunc = CMP_GEQUAL;  // o céu só entra onde nada foi desenhado
    for (int k = 0; k < 2; k++) {
        TinyImageFormat to = k ? ready : light->mFormat;
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(ViewData, PerFrame), NULL, NULL);
        auto& g = p.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &to, g.mSampleCount = k ? SAMPLE_COUNT_1 : SAMPLE_COUNT_4, g.mDepthStencilFormat = k ? TinyImageFormat_UNDEFINED : depth;
        g.pDepthState = k ? nullptr : &behind, g.pRasterizerState = &two_sided, g.pShaderProgram = shaders[k];
        addPipeline(renderer, &p, &pipelines[k]);
    }
    for (uint32_t f = 0; f < FramesInFlight; f++) {
        DescriptorData d[2] = {};
        d[0].mIndex = SRT_RES_IDX(ViewData, PerFrame, gView), d[0].ppBuffers = &numbers[f], d[1].mIndex = SRT_RES_IDX(ViewData, PerFrame, gLight), d[1].ppTextures = &light->pTexture;
        updateDescriptorSet(renderer, f, descriptors, 2, d);
    }
}
void View::remove_pipelines() { for (auto* p : pipelines) removePipeline(renderer, p); }

void View::look(int frame, const Camera& camera, const Daylight& day, float width, float height) {
    ViewNumbers n = {};
    // Os mesmos eixos de `sight`, em hidden.h: olhando reto para cima ou para baixo, a direita é o x.
    const Vec3 right = normalize(std::fabs(camera.front.z) > .9999f ? Vec3{1, 0, 0} : cross(camera.front, {0, 0, 1})), up = cross(right, camera.front);
    const float wide = std::tan(camera.lens * (3.14159265f / 180) / 2);
    n.front = as4(camera.front, exposure), n.right = as4(right * wide, 0), n.up = as4(up * (wide * height / width), 0), n.toSun = as4(normalize(day.to_sun), 0);
    n.sun = as4(day.sun, 0), n.sky = as4(day.sky, 0), n.ground = as4(day.ground, 0), n.haze = as4(day.haze, 0);
    memcpy(numbers[frame]->pCpuMappedAddress, &n, sizeof n);
}
void View::cover(Cmd* cmd, int frame, int which) { cmdBindPipeline(cmd, pipelines[which]), cmdBindDescriptorSet(cmd, uint32_t(frame), descriptors), cmdDraw(cmd, 3, 0); }
void View::sky(Cmd* cmd, int frame) { cover(cmd, frame, 0); }
void View::film(Cmd* cmd, int frame) { cover(cmd, frame, 1); }

}  // namespace atelie
