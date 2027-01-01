// SPDX-License-Identifier: MIT
#include "atelie/models.h"

#include <cstring>

#include "atelie/compress.h"
#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Models.srt.h"

namespace atelie {
enum Which { ColorImage, CutImage, RoughImage, MetalImage, NormalImage, GlowImage, WhichImages };
enum Sides { One, Mirrored, Both };

struct Models::Instance { Vec4 x, y, z, how; };             // como a sombra lê uma cópia
static constexpr size_t BoneBytes = 3 * sizeof(Vec4);       // um osso na placa: as três linhas de onde ele põe a pele
static constexpr int MaxLevels = 8, Buckets = MaxLevels * 2;  // de cada modelo: cada versão, direita e espelhada

void Models::open(Renderer* r, Queue* q) {
    renderer = r, queue = q;
    const uint8_t all[4] = {255, 255, 255, 255}, level[4] = {128, 128, 255, 255};
    white = make_texture(renderer, TinyImageFormat_R8G8B8A8_UNORM, 1, 1, 1, 1, all), flat = make_texture(renderer, TinyImageFormat_R8G8B8A8_UNORM, 1, 1, 1, 1, level);
    for (auto*& f : frames) f = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(ModelsFrame), nullptr, true, "quadro dos modelos");
    for (int f = 0; f < FramesInFlight; f++) grow_bones(f, 8);  // cresce quando aparece quem precise
}
void Models::grow_bones(int f, size_t joints) {             // a placa já acabou o último quadro de mesmo número: pode trocar
    weight.copies -= bone_room[f] * BoneBytes, release(bones[f]);
    bone_room[f] = joints, weight.copies += joints * BoneBytes;
    bones[f] = make_buffer(DESCRIPTOR_TYPE_BUFFER, joints * BoneBytes, nullptr, true, "ossos das cópias", sizeof(Vec4));
    if (!per_frame) return;
    DescriptorData q = {};
    q.mIndex = SRT_RES_IDX(ModelsData, PerFrame, gBones), q.ppBuffers = &bones[f], updateDescriptorSet(renderer, uint32_t(f), per_frame, 1, &q);
}
void Models::close() {
    for (auto& m : models) release(m.points), release(m.indices), release(m.pulls);
    for (auto& l : looks) release(l.numbers);
    for (auto*& t : images) release(t);
    release(white), release(flat);
    for (int f = 0; f < FramesInFlight; f++) release(frames[f]), release(chosen[f]), release(bones[f]), room[f] = bone_room[f] = 0;
    models.clear(), looks.clear(), images.clear(), weight = {};
}

// ---- o que sobe uma vez ----
static Pixels halved(const Pixels& p) {                     // para a imagem maior do que a placa ganha em ter
    Pixels o{p.width / 2, p.height / 2, p.channels, {}};
    o.data.resize(size_t(o.width) * size_t(o.height) * size_t(o.channels));
    const size_t c = size_t(p.channels), row = size_t(p.width) * c;
    parallel(size_t(o.height), [&](size_t from, size_t to) {
        for (size_t y = from; y < to; y++) for (size_t x = 0; x < size_t(o.width); x++) for (size_t k = 0; k < c; k++) {
            const uint8_t* at = &p.data[2 * y * row + 2 * x * c + k];
            o.data[(y * size_t(o.width) + x) * c + k] = uint8_t((at[0] + at[c] + at[row] + at[row + c] + 2) / 4);
        }
    }, 8);
    return o;
}
Texture* Models::image(const Pixels& from, int which) {
    constexpr int Biggest = 4096;
    if (std::max(from.width, from.height) > Biggest && std::min(from.width, from.height) > 1) return image(halved(from), which);
    const bool colored = which == ColorImage || which == GlowImage;
    const Packed p = colored ? pack_color(from) : which == NormalImage ? pack_normals(from) : pack_channel(from, which == CutImage ? 3 : which == RoughImage ? 1 : 2);
    weight.images += p.data.size();
    images.push_back(make_texture(renderer, colored ? TinyImageFormat_DXBC7_SRGB : which == NormalImage ? TinyImageFormat_DXBC5_UNORM : TinyImageFormat_DXBC4_UNORM, uint32_t(p.width), uint32_t(p.height), uint32_t(p.mips), 1, p.data.data()));
    return images.back();
}
void Models::add_look(const Mesh& mesh, const Material& m, std::map<std::pair<int, int>, Texture*>& ready) {
    const auto get = [&](int index, int which, Texture* otherwise) {
        if (index < 0 || size_t(index) >= mesh.images.size() || mesh.images[size_t(index)].data.empty()) return otherwise;
        const auto [at, fresh] = ready.try_emplace({index, which});
        if (fresh) at->second = image(mesh.images[size_t(index)], which);
        return at->second;
    };
    ModelsMaterial n = {};
    n.color = float4(m.color.x, m.color.y, m.color.z, m.color.w), n.glow = as4(m.glow, m.cut), n.surface = float4(m.rough, m.metal, m.bump, m.two_sided ? 1.f : 0.f);
    looks.push_back({make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof n, &n, false, "material"),
                     {get(m.color_image, ColorImage, white), m.cut > 0 ? get(m.color_image, CutImage, white) : white, get(m.surface_image, RoughImage, white), get(m.surface_image, MetalImage, white), get(m.normal_image, NormalImage, flat), get(m.glow_image, GlowImage, white)},
                     m.cut > 0, m.two_sided});
}
int Models::add(const Mesh& mesh) {
    Model m = {};
    m.small = mesh.points.size() <= 65536;
    const std::vector<uint16_t> half(m.small ? mesh.indices.begin() : mesh.indices.end(), mesh.indices.end());
    const size_t points = mesh.points.size() * sizeof(Point), faces = mesh.indices.size() * (m.small ? 2 : 4);
    m.points = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, points, mesh.points.data(), false, "pontos do modelo");
    m.indices = make_buffer(DESCRIPTOR_TYPE_INDEX_BUFFER, faces, m.small ? static_cast<const void*>(half.data()) : mesh.indices.data(), false, "faces do modelo");
    if (!mesh.pulls.empty() && mesh.pulls.size() == mesh.points.size()) {  // com ossos: a pose precisa trazer até o último que puxa algum ponto
        for (const Pull& p : mesh.pulls) for (int k = 0; k < 4; k++) if (p.share[k]) m.joints = std::max(m.joints, uint32_t(p.joint[k]) + 1);
        m.pulls = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, mesh.pulls.size() * sizeof(Pull), mesh.pulls.data(), false, "ossos de cada ponto");
        weight.points += mesh.pulls.size() * sizeof(Pull);
    }
    weight.points += points, weight.faces += faces;
    m.levels.assign(mesh.levels.begin(), mesh.levels.begin() + std::min<long>(long(mesh.levels.size()), MaxLevels));
    m.first_look = int(looks.size()), m.middle = mesh.middle, m.radius = mesh.radius;
    std::map<std::pair<int, int>, Texture*> ready;
    for (const Material& l : mesh.materials) add_look(mesh, l, ready);
    models.push_back(std::move(m));
    if (shaders[0][0]) describe();
    return int(models.size()) - 1;
}

// ---- receitas ----
void Models::add_shaders() {
    for (int boned = 0; boned < 2; boned++) for (int cut = 0; cut < 2; cut++) { ShaderLoadDesc s = {}; s.mVert.pFileName = boned ? "atelie-models-boned.vert" : "atelie-models.vert", s.mFrag.pFileName = cut ? "atelie-models-cut.frag" : "atelie-models.frag", addShader(renderer, &s, &shaders[boned][cut]); }
    DescriptorSetDesc d = SRT_SET_DESC(ModelsData, PerFrame, FramesInFlight, 0);
    addDescriptorSet(renderer, &d, &per_frame);
    for (uint32_t f = 0; f < FramesInFlight; f++) {
        DescriptorData q[2] = {};
        q[0].mIndex = SRT_RES_IDX(ModelsData, PerFrame, gModels), q[0].ppBuffers = &frames[f], q[1].mIndex = SRT_RES_IDX(ModelsData, PerFrame, gBones), q[1].ppBuffers = &bones[f];
        updateDescriptorSet(renderer, f, per_frame, 2, q);
    }
    describe();
}
void Models::describe() {
    if (per_look) waitQueueIdle(queue), removeDescriptorSet(renderer, per_look), per_look = nullptr;
    if (looks.empty()) return;
    DescriptorSetDesc d = SRT_SET_DESC(ModelsData, PerBatch, uint32_t(looks.size()), 0);
    addDescriptorSet(renderer, &d, &per_look);
    for (uint32_t k = 0; k < looks.size(); k++) {
        const uint32_t at[WhichImages] = {SRT_RES_IDX(ModelsData, PerBatch, gColorImage), SRT_RES_IDX(ModelsData, PerBatch, gCutImage), SRT_RES_IDX(ModelsData, PerBatch, gRoughImage),
                                          SRT_RES_IDX(ModelsData, PerBatch, gMetalImage), SRT_RES_IDX(ModelsData, PerBatch, gNormalImage), SRT_RES_IDX(ModelsData, PerBatch, gGlowImage)};
        DescriptorData q[1 + WhichImages] = {};
        q[0].mIndex = SRT_RES_IDX(ModelsData, PerBatch, gMaterial), q[0].ppBuffers = &looks[k].numbers;
        for (int i = 0; i < WhichImages; i++) q[1 + i].mIndex = at[i], q[1 + i].ppTextures = &looks[k].images[i];
        updateDescriptorSet(renderer, k, per_look, 1 + WhichImages, q);
    }
}
void Models::remove_shaders() {
    if (per_frame) removeDescriptorSet(renderer, per_frame), per_frame = nullptr;
    if (per_look) removeDescriptorSet(renderer, per_look), per_look = nullptr;
    for (auto& row : shaders) for (auto*& s : row) if (s) removeShader(renderer, s), s = nullptr;
}
void Models::add_pipelines(TinyImageFormat color, TinyImageFormat depth, SampleCount samples) {
    VertexLayout layouts[2] = {};                           // sem ossos, e com eles: mais uma lista, de quem puxa cada ponto
    for (int boned = 0; boned < 2; boned++) {
        VertexLayout& l = layouts[boned];
        vertex_source(l, sizeof(Point)), vertex_source(l, sizeof(Instance), true);
        vertex_field(l, SEMANTIC_POSITION, TinyImageFormat_R32G32B32_SFLOAT, 0, offsetof(Point, p)), vertex_field(l, SEMANTIC_NORMAL, TinyImageFormat_R8G8B8A8_SNORM, 0, offsetof(Point, n));
        vertex_field(l, SEMANTIC_TEXCOORD0, TinyImageFormat_R32G32_SFLOAT, 0, offsetof(Point, uv)), vertex_field(l, SEMANTIC_TEXCOORD1, TinyImageFormat_R8G8B8A8_UNORM, 0, offsetof(Point, color));
        for (uint32_t i = 0; i < 4; i++) vertex_field(l, ShaderSemantic(SEMANTIC_TEXCOORD2 + i), TinyImageFormat_R32G32B32A32_SFLOAT, 1, 16 * i);
        if (boned) vertex_source(l, sizeof(Pull)), vertex_field(l, SEMANTIC_TEXCOORD6, TinyImageFormat_R16G16B16A16_UINT, 2, offsetof(Pull, joint)), vertex_field(l, SEMANTIC_TEXCOORD7, TinyImageFormat_R8G8B8A8_UNORM, 2, offsetof(Pull, share));
    }
    DepthStateDesc nearer = {};
    nearer.mDepthTest = nearer.mDepthWrite = true, nearer.mDepthFunc = CMP_GEQUAL;
    for (int boned = 0; boned < 2; boned++) for (int cut = 0; cut < 2; cut++) for (int sides = One; sides <= Both; sides++) {
        RasterizerStateDesc r = {};
        r.mCullMode = sides == Both ? CULL_MODE_NONE : CULL_MODE_BACK, r.mFrontFace = sides == Mirrored ? FRONT_FACE_CW : FRONT_FACE_CCW;
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_GRAPHICS;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(ModelsData, PerFrame), SRT_LAYOUT_DESC(ModelsData, PerBatch), NULL);
        auto& g = p.mGraphicsDesc;
        g.mPrimitiveTopo = PRIMITIVE_TOPO_TRI_LIST, g.mRenderTargetCount = 1, g.pColorFormats = &color, g.mSampleCount = samples, g.mDepthStencilFormat = depth;
        g.pDepthState = &nearer, g.pRasterizerState = &r, g.pShaderProgram = shaders[boned][cut], g.pVertexLayout = &layouts[boned];
        addPipeline(renderer, &p, &pipelines[boned][cut][sides]);
    }
}
void Models::remove_pipelines() { for (auto& kind : pipelines) for (auto& row : kind) for (auto*& p : row) if (p) removePipeline(renderer, p), p = nullptr; }

// ---- o quadro ----
void Models::draw(Cmd* cmd, int f, const Camera& camera, const Daylight& day, const std::vector<Copy>& copies, float width, float height) {
    count = {};
    const Vec3 front = normalize(camera.front), right = normalize(std::fabs(front.z) > .9999f ? Vec3{1, 0, 0} : cross(front, {0, 0, 1})), up = cross(right, front);
    const float wide = std::tan(camera.lens * 3.14159265f / 360), tall = wide * height / width, slant_x = std::sqrt(1 + wide * wide), slant_y = std::sqrt(1 + tall * tall);
    const float per_metre = width / (2 * wide);             // pontos da tela em um metro, a um metro de distância

    // Que versão cada cópia usa; -1 se ela não aparece.
    keys.resize(copies.size());
    parallel(copies.size(), [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) {
            const Copy& c = copies[i];
            keys[i] = -1;
            if (c.model < 0 || size_t(c.model) >= models.size()) continue;
            const Model& m = models[size_t(c.model)];
            const float size = std::sqrt(std::max({dot(c.at.x, c.at.x), dot(c.at.y, c.at.y), dot(c.at.z, c.at.z)}));
            Vec3 middle = m.middle;
            float r = m.radius;
            if (m.joints && c.bones) {                      // na pose, cada osso leva a bola da malha parada para um lugar: a bola nova guarda todas
                Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
                float grown = 0;
                for (uint32_t j = 0; j < m.joints; j++) {
                    const Affine& b = c.bones[j];
                    const Vec3 q = b.apply(m.middle);
                    for (int k = 0; k < 3; k++) low[k] = std::min(low[k], q[k]), high[k] = std::max(high[k], q[k]);
                    grown = std::max({grown, dot(b.x, b.x), dot(b.y, b.y), dot(b.z, b.z)});
                }
                middle = (low + high) * .5f, r = length(high - low) * .5f + m.radius * std::sqrt(grown);
            }
            r *= size;
            const Vec3 d = c.at.apply(middle) - camera.eye;
            const float z = dot(d, front);
            if (skip_unseen && (!(z > camera.near - r) || std::fabs(dot(d, right)) > z * wide + r * slant_x || std::fabs(dot(d, up)) > z * tall + r * slant_y)) continue;
            const float scale = per_metre / std::max(length(d) - r, camera.near);  // no ponto mais perto dela
            if (skip_unseen && 2 * r * scale < smallest) continue;
            int level = int(m.levels.size()) - 1;
            while (level > 0 && m.levels[size_t(level)].error * size * scale > slack) level--;
            keys[i] = c.model * Buckets + level * 2 + (dot(cross(c.at.x, c.at.y), c.at.z) < 0);
        }
    });
    std::vector<uint32_t> first(models.size() * Buckets + 1);
    for (int k : keys) if (k >= 0) first[size_t(k) + 1]++;
    for (size_t k = 1; k < first.size(); k++) first[k] += first[k - 1];
    count.copies = first.back();
    if (!count.copies) return;

    if (room[f] < count.copies) {                           // a placa já acabou o último quadro de mesmo número: pode trocar
        weight.copies -= room[f] * sizeof(Instance), release(chosen[f]);
        room[f] = std::max<size_t>(count.copies * 3 / 2, 256), weight.copies += room[f] * sizeof(Instance);
        chosen[f] = make_buffer(DESCRIPTOR_TYPE_VERTEX_BUFFER, room[f] * sizeof(Instance), nullptr, true, "cópias à vista");
    }
    size_t posed = 0;                                       // quantos ossos as cópias à vista trazem, todas juntas
    for (size_t i = 0; i < copies.size(); i++) if (keys[i] >= 0 && copies[i].bones) posed += models[size_t(copies[i].model)].joints;
    if (bone_room[f] < posed) grow_bones(f, posed * 3 / 2);
    auto* const to = static_cast<Instance*>(chosen[f]->pCpuMappedAddress);
    auto* const rows = static_cast<Vec4*>(bones[f]->pCpuMappedAddress);
    auto next = first;
    posed = 0;
    for (size_t i = 0; i < copies.size(); i++) if (keys[i] >= 0) {
        const Affine& a = copies[i].at;
        const uint32_t joints = copies[i].bones ? models[size_t(copies[i].model)].joints : 0;
        to[next[size_t(keys[i])]++] = {{a.x.x, a.x.y, a.x.z, a.at.x}, {a.y.x, a.y.y, a.y.z, a.at.y}, {a.z.x, a.z.y, a.z.z, a.at.z}, {float(keys[i] % Buckets / 2), joints ? float(posed) : -1.f, 0, 0}};
        for (uint32_t j = 0; j < joints; j++) {
            const Affine& b = copies[i].bones[j];
            Vec4* const row = rows + (posed + j) * 3;
            row[0] = {b.x.x, b.y.x, b.z.x, b.at.x}, row[1] = {b.x.y, b.y.y, b.z.y, b.at.y}, row[2] = {b.x.z, b.y.z, b.z.z, b.at.z};
        }
        posed += joints;
    }

    ModelsFrame now = {};
    const auto row = [](Vec3 a, float d, float (&out)[4]) { out[0] = a.x, out[1] = a.y, out[2] = a.z, out[3] = d; };
    float m[4][4] = {};
    row(right * (1 / wide), -dot(right, camera.eye) / wide, m[0]), row(up * (1 / tall), -dot(up, camera.eye) / tall, m[1]), m[2][3] = camera.near, row(front, -dot(front, camera.eye), m[3]);
    fill(now.view, m), now.eye = as4(camera.eye, show_levels ? 1.f : 0.f), now.toSun = as4(normalize(day.to_sun), 0), now.sun = as4(day.sun, 0), now.sky = as4(day.sky, 0), now.ground = as4(day.ground, 0), now.haze = as4(day.haze, day.haze_per_metre);
    memcpy(frames[f]->pCpuMappedAddress, &now, sizeof now);

    Pipeline* bound = nullptr;
    for (size_t k = 0; k < models.size(); k++) {
        if (first[k * Buckets] == first[(k + 1) * Buckets]) continue;
        const Model& model = models[k];
        Buffer* b[3] = {model.points, chosen[f], model.pulls};
        const uint32_t steps[3] = {sizeof(Point), sizeof(Instance), sizeof(Pull)};
        cmdBindVertexBuffer(cmd, model.pulls ? 3 : 2, b, steps, nullptr), cmdBindIndexBuffer(cmd, model.indices, model.small ? INDEX_TYPE_UINT16 : INDEX_TYPE_UINT32, 0);
        for (size_t at = 0; at < Buckets; at++) {
            const uint32_t from = first[k * Buckets + at], many = first[k * Buckets + at + 1] - from;
            if (!many) continue;
            for (const auto& part : model.levels[at / 2].parts) {
                const uint32_t which = uint32_t(model.first_look + part.material);
                Pipeline* const p = pipelines[model.pulls ? 1 : 0][looks[which].cut][looks[which].two_sided ? Both : at % 2 ? Mirrored : One];
                if (p != bound) cmdBindPipeline(cmd, p), cmdBindDescriptorSet(cmd, uint32_t(f), per_frame), bound = p;
                cmdBindDescriptorSet(cmd, which, per_look), cmdDrawIndexedInstanced(cmd, part.count, part.first, many, 0, from), count.draws++;
            }
            count.triangles += model.levels[at / 2].triangles() * many, count.whole += model.levels[0].triangles() * many;
        }
    }
}
}  // namespace atelie
