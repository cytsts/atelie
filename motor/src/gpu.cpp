// SPDX-License-Identifier: MIT
#include "atelie/gpu.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "atelie/compress.h"
#include "atelie/image.h"

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Resources/ResourceLoader/ThirdParty/OpenSource/tinyimageformat/tinyimageformat_query.h"
#include "Common_3/Utilities/RingBuffer.h"

// Só o motor as declara, no carregador de recursos dele: copiam uma textura dentro da nossa lista de comandos.
extern "C" {
struct SubresourceDataDesc { uint64_t mSrcOffset; uint32_t mMipLevel, mArrayLayer, mRowPitch, mSlicePitch; };
void cmdCopySubresource(Cmd* pCmd, Buffer* pDstBuffer, Texture* pTexture, const struct SubresourceDataDesc* pSubresourceDesc);
}

namespace atelie {
Buffer* make_buffer(DescriptorType kind, size_t size, const void* data, bool mapped, const char* name, uint32_t step) {
    BufferLoadDesc d = {};
    Buffer* b = nullptr;
    d.mDesc.mDescriptors = kind, d.mDesc.mMemoryUsage = mapped ? RESOURCE_MEMORY_USAGE_CPU_TO_GPU : RESOURCE_MEMORY_USAGE_GPU_ONLY;
    d.mDesc.mFlags = mapped ? BUFFER_CREATION_FLAG_PERSISTENT_MAP_BIT : BUFFER_CREATION_FLAG_NONE;
    d.mDesc.mSize = std::max<size_t>(size, 16), d.mDesc.pName = name, d.pData = data, d.ppBuffer = &b;
    if (step) d.mDesc.mStructStride = step, d.mDesc.mElementCount = size / step;
    SyncToken t = {};
    addResource(&d, &t), waitForToken(&t);
    return b;
}
void release(Buffer*& b) { if (b) removeResource(b), b = nullptr; }
void release(Texture*& t) { if (t) removeResource(t), t = nullptr; }

void write_texture(Texture* t, TinyImageFormat format, uint32_t w, uint32_t h, uint32_t levels, uint32_t layers, const void* data) {
    const uint32_t block = TinyImageFormat_BitSizeOfBlock(format) / 8, step = TinyImageFormat_WidthOfBlock(format);  // o passo é 4 nos formatos comprimidos e 1 nos outros
    const auto* p = static_cast<const uint8_t*>(data);
    for (uint32_t layer = 0; layer < layers; layer++) for (uint32_t n = 0; n < levels; n++) {
        TextureUpdateDesc u = {};
        u.pTexture = t, u.mBaseMipLevel = n, u.mMipLevels = 1, u.mBaseArrayLayer = layer, u.mLayerCount = 1, u.mCurrentState = RESOURCE_STATE_SHADER_RESOURCE;
        beginUpdateResource(&u);
        TextureSubresourceUpdate s = u.getSubresourceUpdateDesc(n, layer);
        const uint32_t mw = std::max(1u, w >> n), mh = std::max(1u, h >> n);
        const size_t row = size_t((mw + step - 1) / step) * block;
        for (uint32_t y = 0; y < (mh + step - 1) / step; y++, p += row) memcpy(s.pMappedData + y * s.mDstRowStride, p, row);
        endUpdateResource(&u);
    }
    waitForAllResourceLoads();
}
Texture* make_texture(Renderer* renderer, TinyImageFormat format, uint32_t w, uint32_t h, uint32_t levels, uint32_t layers, const void* data) {
    TextureDesc d = {};
    d.mWidth = w, d.mHeight = h, d.mDepth = 1, d.mArraySize = layers, d.mMipLevels = levels, d.mSampleCount = SAMPLE_COUNT_1;
    d.mFormat = format, d.mDescriptors = DESCRIPTOR_TYPE_TEXTURE, d.mStartState = RESOURCE_STATE_SHADER_RESOURCE, d.mFlags = TEXTURE_CREATION_FLAG_FORCE_2D;  // com altura 1, o motor faria uma linha, e a sombra leria preto
    Texture* t = nullptr;
    TextureLoadDesc c = {};
    c.pDesc = &d, c.ppTexture = &t;
    SyncToken token = {};
    addResource(&c, &token), waitForToken(&token);
    write_texture(t, format, w, h, levels, layers, data);
    // Sobe já e espera, para devolver a memória de passagem: sem isto, a de todas as imagens ficava presa até o primeiro quadro.
    FlushResourceUpdateDesc fl = {};
    flushResourceUpdates(&fl), waitForFences(renderer, 1, &fl.pOutFence);
    return t;
}
Texture* open_image(Renderer* renderer, const std::string& file, size_t* bytes) {
    static const TinyImageFormat from[] = {TinyImageFormat_DXBC7_SRGB, TinyImageFormat_DXBC7_UNORM, TinyImageFormat_DXBC5_UNORM, TinyImageFormat_DXBC4_UNORM};
    const auto b = load_file(file);
    ImageHeader h;
    if (b.size() < sizeof h) return nullptr;
    memcpy(&h, b.data(), sizeof h);
    if (!h.fits(b.size() - sizeof h)) return nullptr;
    if (bytes) *bytes += h.bytes;
    return make_texture(renderer, from[h.format], h.width, h.height, h.mips, h.layers, b.data() + sizeof h);
}

RenderTarget* make_target(Renderer* renderer, TinyImageFormat format, int w, int h, const char* name, SampleCount samples) {
    RenderTargetDesc t = {};
    t.mWidth = uint32_t(std::max(w, 1)), t.mHeight = uint32_t(std::max(h, 1)), t.mDepth = t.mArraySize = t.mMipLevels = 1, t.mSampleCount = samples;
    t.mFormat = format, t.mStartState = RESOURCE_STATE_SHADER_RESOURCE, t.mDescriptors = DESCRIPTOR_TYPE_TEXTURE, t.pName = name;
    RenderTarget* r = nullptr;
    addRenderTarget(renderer, &t, &r);
    return r;
}
void release(Renderer* renderer, RenderTarget*& t) { if (t) removeRenderTarget(renderer, t), t = nullptr; }
void transition(Cmd* cmd, std::initializer_list<RenderTargetBarrier> barriers) {
    RenderTargetBarrier b[8];
    uint32_t n = 0;
    for (auto& q : barriers) {
        if (n == 8) cmdResourceBarrier(cmd, 0, nullptr, 0, nullptr, n, b), n = 0;
        b[n++] = q;
    }
    if (n) cmdResourceBarrier(cmd, 0, nullptr, 0, nullptr, n, b);
}
void bind_targets(Cmd* cmd, std::initializer_list<RenderTarget*> colors, LoadActionType a, RenderTarget* depth, LoadActionType depth_action) {
    BindRenderTargetsDesc b = {};
    for (auto* c : colors) b.mRenderTargets[b.mRenderTargetCount++] = {c, a};
    if (depth) b.mDepthStencil = {depth, depth_action};
    cmdBindRenderTargets(cmd, &b);
    const RenderTarget* t = colors.size() ? *colors.begin() : depth;
    cmdSetViewport(cmd, 0, 0, float(t->mWidth), float(t->mHeight), 0, 1), cmdSetScissor(cmd, 0, 0, t->mWidth, t->mHeight);
}

void run_once(Renderer* renderer, Queue* queue, const std::function<void(Cmd*)>& work) {
    GpuCmdRingDesc cd = {};
    cd.pQueue = queue, cd.mPoolCount = 1, cd.mCmdPerPoolCount = 1, cd.mAddSyncPrimitives = true;
    GpuCmdRing ring = {};
    initGpuCmdRing(renderer, &cd, &ring);
    GpuCmdRingElement e = getNextGpuCmdRingElement(&ring, true, 1);
    resetCmdPool(renderer, e.pCmdPool), beginCmd(e.pCmds[0]), work(e.pCmds[0]), endCmd(e.pCmds[0]);
    FlushResourceUpdateDesc fl = {};
    flushResourceUpdates(&fl);
    QueueSubmitDesc q = {};
    q.mCmdCount = 1, q.ppCmds = e.pCmds, q.pSignalFence = e.pFence, q.mWaitSemaphoreCount = 1, q.ppWaitSemaphores = &fl.pOutSubmittedSemaphore;
    queueSubmit(queue, &q), waitQueueIdle(queue), exitGpuCmdRing(renderer, &ring);
}
std::vector<uint8_t> read_target(Renderer* renderer, Queue* queue, RenderTarget* t, ResourceState state) {
    const bool blue_first = t->mFormat == TinyImageFormat_B8G8R8A8_UNORM || t->mFormat == TinyImageFormat_B8G8R8A8_SRGB;
    if (!blue_first && t->mFormat != TinyImageFormat_R8G8B8A8_UNORM && t->mFormat != TinyImageFormat_R8G8B8A8_SRGB) return {};
    const uint32_t w = t->mWidth, h = t->mHeight, step = std::max(1u, renderer->pGpu->mUploadBufferTextureRowAlignment), row = (w * 4 + step - 1) / step * step;
    BufferLoadDesc bd = {};
    Buffer* b = nullptr;
    bd.mDesc.mDescriptors = DESCRIPTOR_TYPE_BUFFER_RAW, bd.mDesc.mMemoryUsage = RESOURCE_MEMORY_USAGE_GPU_TO_CPU, bd.mDesc.mFlags = BUFFER_CREATION_FLAG_PERSISTENT_MAP_BIT;
    bd.mDesc.mStartState = RESOURCE_STATE_COPY_DEST, bd.mDesc.mSize = uint64_t(row) * h, bd.ppBuffer = &b;
    SyncToken token = {};
    addResource(&bd, &token), waitForToken(&token), waitQueueIdle(queue);
    run_once(renderer, queue, [&](Cmd* cmd) {
        transition(cmd, {{t, state, RESOURCE_STATE_COPY_SOURCE}});
        SubresourceDataDesc s = {0, 0, 0, row, row * h};
        cmdCopySubresource(cmd, b, t->pTexture, &s);
        transition(cmd, {{t, RESOURCE_STATE_COPY_SOURCE, state}});
    });
    std::vector<uint8_t> o(size_t(w) * h * 3);
    const auto* p = static_cast<const uint8_t*>(b->pCpuMappedAddress);
    for (size_t y = 0; y < h; y++) for (size_t x = 0; x < w; x++) {
        const uint8_t* from = p + y * row + x * 4;
        uint8_t* to = &o[(y * w + x) * 3];
        to[0] = from[blue_first ? 2 : 0], to[1] = from[1], to[2] = from[blue_first ? 0 : 2];
    }
    removeResource(b);
    return o;
}

void vertex_source(VertexLayout& l, uint32_t step, bool per_instance) { auto& b = l.mBindings[l.mBindingCount++]; b.mStride = step, b.mRate = per_instance ? VERTEX_BINDING_RATE_INSTANCE : VERTEX_BINDING_RATE_VERTEX; }
void vertex_field(VertexLayout& l, ShaderSemantic s, TinyImageFormat f, uint32_t from, uint32_t where) { auto& a = l.mAttribs[l.mAttribCount]; a.mSemantic = s, a.mFormat = f, a.mBinding = from, a.mOffset = where, a.mLocation = l.mAttribCount++; }
BlendStateDesc alpha_blend() {
    BlendStateDesc b = {};
    b.mSrcFactors[0] = BC_SRC_ALPHA, b.mDstFactors[0] = BC_ONE_MINUS_SRC_ALPHA, b.mSrcAlphaFactors[0] = BC_ZERO, b.mDstAlphaFactors[0] = BC_ONE;
    b.mColorWriteMasks[0] = COLOR_MASK_ALL, b.mRenderTargetMask = BLEND_STATE_TARGET_0;
    return b;
}
void fill(mat4& m, const float (&l)[4][4]) {
    float v[16];
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) v[4 * j + i] = l[i][j];
    memcpy(static_cast<void*>(&m), v, sizeof v);
}

void GpuClock::open(Renderer* p, Queue* q, const Quality& k, uint32_t max_passes) {
    renderer = p, queue = q, quality = &k, limit = max_passes;
    QueryPoolDesc d = {};
    d.pName = "relógio", d.mType = QUERY_TYPE_TIMESTAMP, d.mQueryCount = limit;
    for (auto*& m : queries) initQueryPool(renderer, &d, &m);
}
void GpuClock::close() {
    for (auto*& m : queries) if (m) exitQueryPool(renderer, m), m = nullptr;
    for (auto& n : names) n.clear();
    times.clear();
}
void GpuClock::begin(Cmd* cmd, int frame) {
    f = frame;
    if (!names[f].empty()) {
        double per_second = 1;
        getTimestampFrequency(queue, &per_second), times.clear();
        for (size_t i = 0; i < names[f].size(); i++) {
            QueryData q = {};
            getQueryData(renderer, queries[f], uint32_t(i), &q);
            times.push_back({names[f][i], q.mValid ? double(q.mEndTimestamp - q.mBeginTimestamp) / per_second * 1000 : 0});
        }
    }
    names[f].clear(), cmdResetQuery(cmd, queries[f], 0, limit);
}
int GpuClock::open_pass(Cmd* cmd, const char* name) {
    if (names[f].size() >= limit) return -1;                // o que passa da conta se desenha igual, sem medir
    QueryDesc q = {uint32_t(names[f].size())};
    names[f].push_back(name), cmdBeginQuery(cmd, queries[f], &q);
    return int(q.mIndex);
}
void GpuClock::close_pass(Cmd* cmd, int i) { if (i >= 0) { QueryDesc q = {uint32_t(i)}; cmdEndQuery(cmd, queries[f], &q); } }
void GpuClock::end(Cmd* cmd) { if (!names[f].empty()) cmdResolveQuery(cmd, queries[f], 0, uint32_t(names[f].size())); }
double GpuClock::total() const { double s = 0; for (auto& t : times) s += t.ms; return s; }
}  // namespace atelie
