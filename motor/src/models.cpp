// SPDX-License-Identifier: MIT
#include "atelie/models.h"

#include <bit>
#include <cstring>

#include "Common_3/Resources/ResourceLoader/Interfaces/IResourceLoader.h"
#include "Common_3/Graphics/FSL/defaults.h"
#include "shaders/Hidden.srt.h"
#include "shaders/Models.srt.h"

namespace atelie {
enum Sides { One, Mirrored, Both };

struct Models::Instance { Vec4 x, y, z, how; };             // como a sombra lê uma cópia
static constexpr size_t BoneBytes = 3 * sizeof(Vec4);       // um osso na placa: as três linhas de onde ele põe a pele
static constexpr int MaxLevels = 8, Buckets = MaxLevels * 2;  // de cada modelo: cada versão, direita e espelhada. Hidden*.fsl contam com estes números

// O que a placa usa para escolher as cópias. Uma gaveta é um modelo, numa versão, direito ou espelhado; um desenho tira as cópias dele de uma.
struct Models::Hiding {
    enum { Choose, Place, Write, Base, BaseSamples, Half, Steps };
    enum { MaxPyramid = 16 };                               // níveis: dá para telas de até 32 mil pontos
    struct Order { int model, drawer, look; };              // um desenho: uma parte de uma versão de um modelo
    Shader* shaders[Steps] = {};
    Pipeline* pipelines[Steps] = {};
    DescriptorSet *per_pass = nullptr, *shared = nullptr, *per_level = nullptr;
    Buffer *numbers[FramesInFlight][2] = {}, *copies[FramesInFlight] = {}, *counted[FramesInFlight] = {};
    size_t copies_room[FramesInFlight] = {};
    bool told[FramesInFlight] = {};                         // `counted` tem a conta de um quadro feito com o plano de agora
    Buffer *kinds = nullptr, *drawers = nullptr, *tally = nullptr, *orders = nullptr, *keys = nullptr, *seen = nullptr, *chosen = nullptr;
    Texture* pyramid = nullptr;
    Pyramid shape;                                          // só as medidas; a imagem tem os lados na potência de dois seguinte
    uint32_t wide(int level) const { return std::max(std::bit_ceil(uint32_t(shape.width)) >> level, 1u); }
    uint32_t tall(int level) const { return std::max(std::bit_ceil(uint32_t(shape.height)) >> level, 1u); }
    std::vector<Order> plan;
    std::vector<uint8_t> used;                              // de cada modelo, se há cópia direita e se há espelhada: o que não há não se desenha
    size_t room = 0, planned = 0;                           // para quantas cópias há lugar, e para quantos modelos o plano foi feito
    int samples = 1, last = -1;                             // o último quadro em que a placa escolheu
    bool stale = true;                                      // as listas da placa têm de ser descritas de novo
    Count boned[FramesInFlight] = {};                       // as cópias de malha com ossos: quem as escolhe é o processador, no mesmo quadro
};

void Models::open(Renderer* r, Queue* q) {
    renderer = r, queue = q;
    const uint8_t all[4] = {255, 255, 255, 255}, level[4] = {128, 128, 255, 255};
    white = make_texture(renderer, TinyImageFormat_R8G8B8A8_UNORM, 1, 1, 1, 1, all), flat = make_texture(renderer, TinyImageFormat_R8G8B8A8_UNORM, 1, 1, 1, 1, level);
    for (auto*& f : frames) f = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(ModelsFrame), nullptr, true, "quadro dos modelos");
    hiding = new Hiding;
    for (auto& pair : hiding->numbers) for (auto*& n : pair) n = make_buffer(DESCRIPTOR_TYPE_UNIFORM_BUFFER, sizeof(HiddenFrame), nullptr, true, "quadro da escolha");
    VkPhysicalDeviceFeatures can = {};                      // o motor liga tudo o que a placa tem, mas não conta este
    vkGetPhysicalDeviceFeatures(renderer->pGpu->mVk.pGpu, &can);
    cannot_hide = can.drawIndirectFirstInstance ? "" : "a placa não começa um desenho indireto no meio da lista de cópias (drawIndirectFirstInstance)";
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
    for (auto& i : images) release(i.texture);
    for (auto& r : retired) release(r.texture);
    release(white), release(flat);
    for (int f = 0; f < FramesInFlight; f++) release(frames[f]), release(chosen[f]), release(bones[f]), room[f] = bone_room[f] = 0;
    if (Hiding* const h = hiding) {
        for (int f = 0; f < FramesInFlight; f++) release(h->numbers[f][0]), release(h->numbers[f][1]), release(h->copies[f]), release(h->counted[f]);
        release(h->kinds), release(h->drawers), release(h->tally), release(h->orders), release(h->keys), release(h->seen), release(h->chosen), release(h->pyramid);
        delete h, hiding = nullptr;
    }
    models.clear(), looks.clear(), images.clear(), retired.clear(), files.clear(), stale = 0, weight = {};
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
static bool colored(ImageUse use) { return use == ColorImage || use == GlowImage; }
Packed pack_image(const Pixels& from, ImageUse use) {
    constexpr int Biggest = 4096;
    if (std::max(from.width, from.height) > Biggest && std::min(from.width, from.height) > 1) return pack_image(halved(from), use);
    return colored(use) ? pack_color(from) : use == NormalImage ? pack_normals(from) : pack_channel(from, use == CutImage ? 3 : use == RoughImage ? 1 : 2);
}
Texture* Models::upload(const Packed& p, ImageUse use) {
    weight.images += p.data.size();
    return make_texture(renderer, colored(use) ? TinyImageFormat_DXBC7_SRGB : use == NormalImage ? TinyImageFormat_DXBC5_UNORM : TinyImageFormat_DXBC4_UNORM, uint32_t(p.width), uint32_t(p.height), uint32_t(p.mips), 1, p.data.data());
}
bool Models::repaint(const std::string& file, const std::vector<std::pair<ImageUse, Packed>>& ready) {
    if (stale == (1u << FramesInFlight) - 1) waitQueueIdle(queue), drop_retired();  // nada se desenhou desde a última troca, como na vista escondida: não há quadro que as solte
    bool any = false;
    for (const auto& [use, packed] : ready) {
        Texture* fresh = nullptr;                           // uma só, mesmo que o arquivo tenha subido com mais de um modelo
        for (size_t i = 0; i < images.size();) {
            Image& image = images[i];
            if (file.empty() || image.file != file || image.use != use) { i++; continue; }
            Texture* const old = image.texture;
            const bool first = !fresh;
            if (first) fresh = upload(packed, use);
            for (Look& l : looks) if (l.images[use] == old) l.images[use] = fresh;
            retired.push_back({old, (1u << FramesInFlight) - 1, image.bytes});
            if (first) image.texture = fresh, image.bytes = packed.data.size(), i++;
            else images.erase(images.begin() + long(i));
        }
        any |= fresh != nullptr;
    }
    if (any) stale = (1u << FramesInFlight) - 1;
    return any;
}
void Models::add_look(const Mesh& mesh, const Material& m, std::map<std::pair<int, int>, Texture*>& ready) {
    const auto get = [&](int index, ImageUse use, Texture* otherwise) {
        if (index < 0 || size_t(index) >= mesh.images.size()) return otherwise;
        const std::string file = size_t(index) < mesh.image_files.size() ? mesh.image_files[size_t(index)] : "";
        const bool opened = !mesh.images[size_t(index)].data.empty();
        if (!opened && file.empty()) return otherwise;
        const auto [at, fresh] = ready.try_emplace({index, use});
        if (fresh) {
            Pixels plain{4, 4, 4, std::vector<uint8_t>(64, 255)};  // a que não abriu fica como se não houvesse, mas numa textura só dela, que `repaint` troca quando a consertam
            if (use == NormalImage) for (size_t i = 0; i < 64; i++) if (i % 4 < 2) plain.data[i] = 128;
            const Packed p = pack_image(opened ? mesh.images[size_t(index)] : plain, use);
            images.push_back({at->second = upload(p, use), file, use, p.data.size()});
            if (!file.empty()) files[file] |= 1u << use;
        }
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
    m.first_look = int(looks.size()), m.middle = mesh.middle, m.radius = mesh.radius, m.box = box_of(mesh.points);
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
    static const char* const steps[Hiding::Steps] = {"atelie-hidden-choose.comp", "atelie-hidden-place.comp", "atelie-hidden-write.comp", "atelie-hidden-base.comp", "atelie-hidden-base-samples.comp", "atelie-hidden-half.comp"};
    for (int k = 0; k < Hiding::Steps; k++) { ShaderLoadDesc c = {}; c.mComp.pFileName = steps[k], addShader(renderer, &c, &hiding->shaders[k]); }
    DescriptorSetDesc per_pass = SRT_SET_DESC(HiddenData, PerFrame, FramesInFlight * 2, 0), shared = SRT_SET_DESC(HiddenData, PerBatch, 1, 0), per_level = SRT_SET_DESC(HiddenData, PerDraw, Hiding::MaxPyramid, 0);
    addDescriptorSet(renderer, &per_pass, &hiding->per_pass), addDescriptorSet(renderer, &shared, &hiding->shared), addDescriptorSet(renderer, &per_level, &hiding->per_level);
    hiding->stale = true;
}
void Models::drop_retired() {                               // com a placa parada; a lista que ainda as tem é refeita antes de se usar
    for (Retired& r : retired) weight.images -= r.bytes, release(r.texture);
    retired.clear();
}
void Models::describe() {
    if (per_look) waitQueueIdle(queue), removeDescriptorSet(renderer, per_look), per_look = nullptr;
    drop_retired(), stale = 0;                              // a lista nova não as tem
    if (looks.empty()) return;
    DescriptorSetDesc d = SRT_SET_DESC(ModelsData, PerBatch, uint32_t(looks.size() * FramesInFlight), 0);
    addDescriptorSet(renderer, &d, &per_look);
    for (int f = 0; f < FramesInFlight; f++) describe(f);
}
// No começo do quadro `f`, cuja lista a placa já largou: a do outro quadro, que ela ainda pode estar usando, fica para a vez dele.
void Models::refresh(int f) {
    if (!(stale >> f & 1)) return;
    describe(f), stale &= ~(1u << f);
    for (Retired& r : retired) if (!(r.waits &= ~(1u << f))) weight.images -= r.bytes, release(r.texture);
    std::erase_if(retired, [](const Retired& r) { return !r.texture; });
}
static uint32_t look_set(size_t look, int f) { return uint32_t(look * FramesInFlight) + uint32_t(f); }  // cada quadro tem a sua lista de cada material
void Models::describe(int f) {
    for (uint32_t k = 0; k < looks.size(); k++) {
        const uint32_t at[ImageUses] = {SRT_RES_IDX(ModelsData, PerBatch, gColorImage), SRT_RES_IDX(ModelsData, PerBatch, gCutImage), SRT_RES_IDX(ModelsData, PerBatch, gRoughImage),
                                          SRT_RES_IDX(ModelsData, PerBatch, gMetalImage), SRT_RES_IDX(ModelsData, PerBatch, gNormalImage), SRT_RES_IDX(ModelsData, PerBatch, gGlowImage)};
        DescriptorData q[1 + ImageUses] = {};
        q[0].mIndex = SRT_RES_IDX(ModelsData, PerBatch, gMaterial), q[0].ppBuffers = &looks[k].numbers;
        for (int i = 0; i < ImageUses; i++) q[1 + i].mIndex = at[i], q[1 + i].ppTextures = &looks[k].images[i];
        updateDescriptorSet(renderer, look_set(k, f), per_look, 1 + ImageUses, q);
    }
}
void Models::remove_shaders() {
    if (per_frame) removeDescriptorSet(renderer, per_frame), per_frame = nullptr;
    if (per_look) removeDescriptorSet(renderer, per_look), per_look = nullptr;
    for (auto& row : shaders) for (auto*& s : row) if (s) removeShader(renderer, s), s = nullptr;
    for (DescriptorSet** set : {&hiding->per_pass, &hiding->shared, &hiding->per_level}) if (*set) removeDescriptorSet(renderer, *set), *set = nullptr;
    for (auto*& s : hiding->shaders) if (s) removeShader(renderer, s), s = nullptr;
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
    for (int k = 0; k < Hiding::Steps; k++) {
        PipelineDesc p = {};
        p.mType = PIPELINE_TYPE_COMPUTE;
        PIPELINE_LAYOUT_DESC(p, NULL, SRT_LAYOUT_DESC(HiddenData, PerFrame), SRT_LAYOUT_DESC(HiddenData, PerBatch), SRT_LAYOUT_DESC(HiddenData, PerDraw));
        p.mComputeDesc.pShaderProgram = hiding->shaders[k];
        addPipeline(renderer, &p, &hiding->pipelines[k]);
    }
    hiding->samples = int(samples);
}
void Models::remove_pipelines() {
    for (auto& kind : pipelines) for (auto& row : kind) for (auto*& p : row) if (p) removePipeline(renderer, p), p = nullptr;
    for (auto*& p : hiding->pipelines) if (p) removePipeline(renderer, p), p = nullptr;
}

// ---- o quadro ----
void Models::light(int f, const Sight& s, const Camera& camera, const Daylight& day) {
    ModelsFrame now = {};
    const auto row = [](Vec3 a, float d, float (&out)[4]) { out[0] = a.x, out[1] = a.y, out[2] = a.z, out[3] = d; };
    float m[4][4] = {};
    row(s.right * (1 / s.wide), -dot(s.right, camera.eye) / s.wide, m[0]), row(s.up * (1 / s.tall), -dot(s.up, camera.eye) / s.tall, m[1]), m[2][3] = camera.near, row(s.front, -dot(s.front, camera.eye), m[3]);
    fill(now.view, m), now.eye = as4(camera.eye, show_levels ? 1.f : 0.f), now.toSun = as4(normalize(day.to_sun), 0), now.sun = as4(day.sun, 0), now.sky = as4(day.sky, 0), now.ground = as4(day.ground, 0), now.haze = as4(day.haze, day.haze_per_metre);
    memcpy(frames[f]->pCpuMappedAddress, &now, sizeof now);
}
void Models::draw(Cmd* cmd, int f, const Camera& camera, const Daylight& day, const std::vector<Copy>& copies, float width, float height) {
    hiding->last = -1, hiding->told[f] = false;
    const Sight s = sight(camera.eye, camera.front, camera.lens, camera.near, width, height);
    refresh(f), light(f, s, camera, day), count = pick(cmd, f, s, camera, copies, false, width);
}
// O processador escolhe e desenha, com as telas já presas. `only_boned`: só as cópias de malha com ossos, que a placa não escolhe: o que a pele
// dobrada ocupa não cabe na caixa da malha parada. Aqui cada uma é julgada pela bola que guarda a pose, e nenhuma é dada como tapada.
Models::Count Models::pick(Cmd* cmd, int f, const Sight& s, const Camera& camera, const std::vector<Copy>& copies, bool only_boned, float width) {
    Count drawn;
    const Vec3 front = s.front, right = s.right, up = s.up;
    const float wide = s.wide, tall = s.tall, slant_x = std::sqrt(1 + wide * wide), slant_y = std::sqrt(1 + tall * tall);
    const float per_metre = width / (2 * wide);             // pontos da tela em um metro, a um metro de distância

    // Que versão cada cópia usa; -1 se ela não aparece.
    keys.resize(copies.size());
    parallel(copies.size(), [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) {
            const Copy& c = copies[i];
            keys[i] = -1;
            if (c.model < 0 || size_t(c.model) >= models.size()) continue;
            const Model& m = models[size_t(c.model)];
            if (only_boned && !m.pulls) continue;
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
    drawn.copies = first.back();
    if (!drawn.copies) return drawn;

    if (room[f] < drawn.copies) {                           // a placa já acabou o último quadro de mesmo número: pode trocar
        weight.copies -= room[f] * sizeof(Instance), release(chosen[f]);
        room[f] = std::max<size_t>(drawn.copies * 3 / 2, 256), weight.copies += room[f] * sizeof(Instance);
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
                cmdBindDescriptorSet(cmd, look_set(which, f), per_look), cmdDrawIndexedInstanced(cmd, part.count, part.first, many, 0, from), drawn.draws++;
            }
            drawn.triangles += model.levels[at / 2].triangles() * many, drawn.whole += model.levels[0].triangles() * many;
        }
    }
    return drawn;
}

// ---- o quadro em que a placa escolhe ----
// Duas passadas, para nada sumir por um quadro quando a câmera vira. Primeiro vai o que se via no quadro anterior e ainda está no que se vê. Com
// o fundo que isso deixou se monta a pirâmide, e cada cópia é julgada contra ela: a que aparece e ainda não foi desenhada vai na segunda passada.
static Buffer* counted_buffer(size_t size) {                // a placa escreve, o processador lê
    BufferLoadDesc d = {};
    Buffer* b = nullptr;
    d.mDesc.mDescriptors = DESCRIPTOR_TYPE_RW_BUFFER, d.mDesc.mMemoryUsage = RESOURCE_MEMORY_USAGE_GPU_TO_CPU, d.mDesc.mFlags = BUFFER_CREATION_FLAG_PERSISTENT_MAP_BIT;
    d.mDesc.mStartState = RESOURCE_STATE_UNORDERED_ACCESS, d.mDesc.mSize = std::max<size_t>(size, 16), d.mDesc.mStructStride = 4, d.mDesc.mElementCount = d.mDesc.mSize / 4, d.mDesc.pName = "cópias contadas", d.ppBuffer = &b;
    SyncToken t = {};
    addResource(&d, &t), waitForToken(&t);
    memset(b->pCpuMappedAddress, 0, d.mDesc.mSize);
    return b;
}
void Models::arrange(size_t many, RenderTarget* depth) {
    Hiding& h = *hiding;
    const auto both = [](int a, int b) { return DescriptorType(a | b); };
    bool changed = h.stale;
    if (h.planned != models.size() || !h.kinds) {           // as gavetas e os desenhos, de novo a cada modelo que chega
        waitQueueIdle(queue), changed = true;
        release(h.kinds), release(h.drawers), release(h.tally), release(h.orders);
        std::vector<HiddenModel> kinds(models.size());
        std::vector<uint32_t> drawers, orders;
        h.plan.clear();
        for (size_t k = 0; k < models.size(); k++) {
            const Model& m = models[k];
            kinds[k].ball = as4(m.middle, m.radius), kinds[k].low = as4(m.box.low, float(m.levels.size())), kinds[k].high = as4(m.box.high, 0);
            float errors[MaxLevels] = {};
            for (size_t level = 0; level < m.levels.size(); level++) errors[level] = m.levels[level].error;
            kinds[k].errors = float4(errors[0], errors[1], errors[2], errors[3]), kinds[k].moreErrors = float4(errors[4], errors[5], errors[6], errors[7]);
            for (size_t level = 0; level < m.levels.size(); level++) for (int side = 0; side < 2; side++) for (const auto& part : m.levels[level].parts) {
                h.plan.push_back({int(k), int(k) * Buckets + int(level) * 2 + side, m.first_look + part.material});
                drawers.push_back(uint32_t(h.plan.back().drawer)), orders.insert(orders.end(), {part.count, 0, part.first, 0, 0});
            }
        }
        orders.insert(orders.end(), orders.begin(), orders.end());  // uma lista de ordens para cada passada
        const std::vector<uint32_t> zeros(models.size() * Buckets * 2 + 1);
        h.kinds = make_buffer(DESCRIPTOR_TYPE_BUFFER, kinds.size() * sizeof(HiddenModel), kinds.data(), false, "modelos, para escolher", sizeof(HiddenModel));
        h.drawers = make_buffer(DESCRIPTOR_TYPE_BUFFER, drawers.size() * 4, drawers.data(), false, "gaveta de cada desenho", 4);
        h.tally = make_buffer(DESCRIPTOR_TYPE_RW_BUFFER, zeros.size() * 4, zeros.data(), false, "cópias em cada gaveta", 4);
        h.orders = make_buffer(both(DESCRIPTOR_TYPE_RW_BUFFER, DESCRIPTOR_TYPE_INDIRECT_BUFFER), orders.size() * 4, orders.data(), false, "ordens de desenho", 4);
        for (int f = 0; f < FramesInFlight; f++) release(h.counted[f]), h.counted[f] = counted_buffer(models.size() * Buckets * 2 * 4), h.told[f] = false;
        h.planned = models.size();
    }
    if (many > h.room) {                                    // com lugar novo, ninguém se via antes: vai tudo na segunda passada, uma vez
        waitQueueIdle(queue), changed = true;
        release(h.keys), release(h.seen), release(h.chosen);
        weight.copies -= h.room * (sizeof(Instance) + 8), h.room = std::max<size_t>(many * 3 / 2, 256), weight.copies += h.room * (sizeof(Instance) + 8);
        const std::vector<uint32_t> zeros(h.room);
        h.keys = make_buffer(DESCRIPTOR_TYPE_RW_BUFFER, h.room * 4, zeros.data(), false, "gaveta de cada cópia", 4);
        h.seen = make_buffer(DESCRIPTOR_TYPE_RW_BUFFER, h.room * 4, zeros.data(), false, "cópias que se viam", 4);
        h.chosen = make_buffer(both(DESCRIPTOR_TYPE_RW_BUFFER, DESCRIPTOR_TYPE_VERTEX_BUFFER), h.room * sizeof(Instance), nullptr, false, "cópias escolhidas", sizeof(Instance));
    }
    const Pyramid shape = pyramid_for(int(depth->mWidth), int(depth->mHeight));
    if (changed || !h.pyramid || shape.width != h.shape.width || shape.height != h.shape.height) {
        waitQueueIdle(queue), changed = true;
        release(h.pyramid), h.shape = shape;
        TextureDesc d = {};
        d.mWidth = h.wide(0), d.mHeight = h.tall(0), d.mDepth = d.mArraySize = 1, d.mMipLevels = uint32_t(shape.levels.size()), d.mSampleCount = SAMPLE_COUNT_1;
        d.mFormat = TinyImageFormat_R32_SFLOAT, d.mDescriptors = both(DESCRIPTOR_TYPE_TEXTURE, DESCRIPTOR_TYPE_RW_TEXTURE), d.mStartState = RESOURCE_STATE_SHADER_RESOURCE, d.mFlags = TEXTURE_CREATION_FLAG_FORCE_2D, d.pName = "pirâmide de fundos";
        TextureLoadDesc c = {};
        c.pDesc = &d, c.ppTexture = &h.pyramid;
        SyncToken token = {};
        addResource(&c, &token), waitForToken(&token);
        for (uint32_t level = 0; level < d.mMipLevels; level++) {
            DescriptorData q[2] = {};
            q[0].mIndex = SRT_RES_IDX(HiddenData, PerDraw, gFrom), q[0].ppTextures = &h.pyramid, q[0].mUAVMipSlice = uint16_t(level ? level - 1 : 0);
            q[1].mIndex = SRT_RES_IDX(HiddenData, PerDraw, gTo), q[1].ppTextures = &h.pyramid, q[1].mUAVMipSlice = uint16_t(level);
            updateDescriptorSet(renderer, level, h.per_level, 2, q);
        }
    }
    if (!changed) return;
    Buffer** const buffers[] = {&h.kinds, &h.drawers, &h.keys, &h.seen, &h.tally, &h.orders, &h.chosen};
    const uint32_t where[] = {SRT_RES_IDX(HiddenData, PerBatch, gKinds), SRT_RES_IDX(HiddenData, PerBatch, gDrawers), SRT_RES_IDX(HiddenData, PerBatch, gKeys), SRT_RES_IDX(HiddenData, PerBatch, gSeen),
                              SRT_RES_IDX(HiddenData, PerBatch, gTally), SRT_RES_IDX(HiddenData, PerBatch, gOrders), SRT_RES_IDX(HiddenData, PerBatch, gChosen)};
    DescriptorData q[8] = {};
    for (int k = 0; k < 7; k++) q[k].mIndex = where[k], q[k].ppBuffers = buffers[k];
    q[7].mIndex = SRT_RES_IDX(HiddenData, PerBatch, gPyramid), q[7].ppTextures = &h.pyramid;
    updateDescriptorSet(renderer, 0, h.shared, 8, q), h.stale = false;
}
void Models::tell(int f) {
    const Hiding& h = *hiding;
    count = {};
    if (!h.told[f]) return;
    const auto* const counted = static_cast<const uint32_t*>(h.counted[f]->pCpuMappedAddress);
    const size_t drawers = h.planned * Buckets;
    for (size_t pass = 0; pass < 2; pass++) {
        for (size_t k = 0; k < drawers; k++) if (const size_t many = counted[pass * drawers + k]) {
            const auto& levels = models[k / Buckets].levels;
            count.copies += many, count.late += pass * many, count.triangles += levels[k % Buckets / 2].triangles() * many, count.whole += levels[0].triangles() * many;
        }
        for (const auto& order : h.plan) count.draws += counted[pass * drawers + size_t(order.drawer)] > 0;
    }
    const Count& boned = h.boned[f];
    count.copies += boned.copies, count.triangles += boned.triangles, count.whole += boned.whole, count.draws += boned.draws;
}
void Models::recount() { if (hiding->last >= 0) waitQueueIdle(queue), tell(hiding->last); }
void Models::paint(Cmd* cmd, int f, uint32_t pass) {
    const Hiding& h = *hiding;
    Pipeline* bound = nullptr;
    int model = -1;
    for (size_t k = 0; k < h.plan.size(); k++) {
        const auto& order = h.plan[k];
        if (!h.used[size_t(order.model) * 2 + size_t(order.drawer % 2)]) continue;
        if (order.model != model) {
            model = order.model;
            Buffer* b[2] = {models[size_t(model)].points, h.chosen};
            const uint32_t steps[2] = {sizeof(Point), sizeof(Instance)};
            cmdBindVertexBuffer(cmd, 2, b, steps, nullptr), cmdBindIndexBuffer(cmd, models[size_t(model)].indices, models[size_t(model)].small ? INDEX_TYPE_UINT16 : INDEX_TYPE_UINT32, 0);
        }
        const Look& look = looks[size_t(order.look)];
        Pipeline* const p = pipelines[0][look.cut][look.two_sided ? Both : order.drawer % 2 ? Mirrored : One];  // a malha com ossos não passa por aqui
        if (p != bound) cmdBindPipeline(cmd, p), cmdBindDescriptorSet(cmd, uint32_t(f), per_frame), bound = p;
        cmdBindDescriptorSet(cmd, look_set(size_t(order.look), f), per_look);
        cmdExecuteIndirect(cmd, INDIRECT_DRAW_INDEX, 1, h.orders, (uint64_t(pass) * h.plan.size() + k) * sizeof(IndirectDrawIndexArguments), nullptr, 0);
    }
}
void Models::draw(Cmd* cmd, int f, const Camera& camera, const Daylight& day, const std::vector<Copy>& copies, RenderTarget* color, RenderTarget* depth, LoadActionType start) {
    Hiding& h = *hiding;
    const float width = float(depth->mWidth), height = float(depth->mHeight);
    if (!hide_covered || !skip_unseen || !cannot_hide.empty() || copies.empty() || models.empty() || !h.pipelines[0]) {
        bind_targets(cmd, {color}, start, depth, start);
        return draw(cmd, f, camera, day, copies, width, height);
    }
    refresh(f);
    arrange(copies.size(), depth), tell(f);

    if (h.copies_room[f] < copies.size()) {                 // a placa já acabou o último quadro de mesmo número: pode trocar
        weight.copies -= h.copies_room[f] * sizeof(Instance), release(h.copies[f]);
        h.copies_room[f] = std::max<size_t>(copies.size() * 3 / 2, 256), weight.copies += h.copies_room[f] * sizeof(Instance);
        h.copies[f] = make_buffer(DESCRIPTOR_TYPE_BUFFER, h.copies_room[f] * sizeof(Instance), nullptr, true, "todas as cópias", sizeof(Instance));
    }
    auto* const to = static_cast<Instance*>(h.copies[f]->pCpuMappedAddress);
    h.used.assign(models.size() * 2, 0);
    bool boned = false;                                     // a cópia de malha com ossos fica na lista, para as outras não mudarem de lugar, e a placa a pula
    for (size_t i = 0; i < copies.size(); i++) {
        const Affine& a = copies[i].at;
        const bool exists = copies[i].model >= 0 && size_t(copies[i].model) < models.size(), known = exists && !models[size_t(copies[i].model)].pulls;
        boned |= exists && !known;
        to[i] = {{a.x.x, a.x.y, a.x.z, a.at.x}, {a.y.x, a.y.y, a.y.z, a.at.y}, {a.z.x, a.z.y, a.z.z, a.at.z}, {0, known ? float(copies[i].model) : -1.f, 0, 0}};
        if (known) h.used[size_t(copies[i].model) * 2 + (dot(cross(a.x, a.y), a.z) < 0)] = 1;
    }

    const Sight s = sight(camera.eye, camera.front, camera.lens, camera.near, width, height);
    light(f, s, camera, day);
    HiddenFrame n = {};
    n.eye = as4(s.eye, s.near), n.front = as4(s.front, s.wide), n.right = as4(s.right, s.tall), n.up = as4(s.up, width / (2 * s.wide));
    n.limits = float4(slack, smallest, std::sqrt(1 + s.wide * s.wide), std::sqrt(1 + s.tall * s.tall)), n.screen = float4(width, height, float(h.samples), 0.f);
    n.copies = uint32_t(copies.size()), n.drawers = uint32_t(models.size() * Buckets), n.draws = uint32_t(h.plan.size());
    n.pyramidWidth = uint32_t(h.shape.width), n.pyramidHeight = uint32_t(h.shape.height);
    for (uint32_t pass = 0; pass < 2; pass++) {
        n.pass = pass, memcpy(h.numbers[f][pass]->pCpuMappedAddress, &n, sizeof n);
        DescriptorData q[4] = {};
        q[0].mIndex = SRT_RES_IDX(HiddenData, PerFrame, gHidden), q[0].ppBuffers = &h.numbers[f][pass], q[1].mIndex = SRT_RES_IDX(HiddenData, PerFrame, gCopies), q[1].ppBuffers = &h.copies[f];
        q[2].mIndex = SRT_RES_IDX(HiddenData, PerFrame, gCounted), q[2].ppBuffers = &h.counted[f], q[3].mIndex = SRT_RES_IDX(HiddenData, PerFrame, gDepth), q[3].ppTextures = &depth->pTexture;
        updateDescriptorSet(renderer, uint32_t(f) * 2 + pass, h.per_pass, 4, q);
    }

    static constexpr auto Counting = RESOURCE_STATE_UNORDERED_ACCESS, Ordering = RESOURCE_STATE_INDIRECT_ARGUMENT, Feeding = RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
    const auto step = [&](int which, uint32_t pass, uint32_t x, uint32_t y, int level = -1) {
        cmdBindPipeline(cmd, h.pipelines[which]), cmdBindDescriptorSet(cmd, uint32_t(f) * 2 + pass, h.per_pass);
        if (level < 0) cmdBindDescriptorSet(cmd, 0, h.shared); else cmdBindDescriptorSet(cmd, uint32_t(level), h.per_level);
        cmdDispatch(cmd, x, y, 1);
    };
    const auto wait = [&](bool drew, bool draws) {          // o que um passo escreveu, o seguinte lê
        BufferBarrier b[] = {{h.keys, Counting, Counting}, {h.seen, Counting, Counting}, {h.tally, Counting, Counting}, {h.counted[f], Counting, Counting},
                             {h.orders, drew ? Ordering : Counting, draws ? Ordering : Counting}, {h.chosen, drew ? Feeding : Counting, draws ? Feeding : Counting}};
        cmdResourceBarrier(cmd, 6, b, 0, nullptr, 0, nullptr);
    };
    const auto choose = [&](uint32_t pass) {
        const uint32_t groups = uint32_t((copies.size() + 63) / 64);
        wait(true, false), step(Hiding::Choose, pass, groups, 1), wait(false, false), step(Hiding::Place, pass, 1, 1), wait(false, false), step(Hiding::Write, pass, groups, 1), wait(false, true);
    };
    choose(0);
    bind_targets(cmd, {color}, start, depth, start);
    h.boned[f] = boned ? pick(cmd, f, s, camera, copies, true, width) : Count{};  // antes da pirâmide: o que elas tapam também conta
    paint(cmd, f, 0), unbind_targets(cmd);

    RenderTargetBarrier far = {depth, RESOURCE_STATE_DEPTH_WRITE, RESOURCE_STATE_SHADER_RESOURCE};
    TextureBarrier built = {h.pyramid, RESOURCE_STATE_SHADER_RESOURCE, Counting};
    cmdResourceBarrier(cmd, 0, nullptr, 1, &built, 1, &far);
    step(h.samples > 1 ? Hiding::BaseSamples : Hiding::Base, 0, (h.wide(0) + 7) / 8, (h.tall(0) + 7) / 8, 0);
    for (int level = 1; level < int(h.shape.levels.size()); level++) {
        TextureBarrier below = {h.pyramid, Counting, Counting};
        cmdResourceBarrier(cmd, 0, nullptr, 1, &below, 0, nullptr);
        step(Hiding::Half, 0, (h.wide(level) + 7) / 8, (h.tall(level) + 7) / 8, level);
    }
    far = {depth, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_DEPTH_WRITE}, built = {h.pyramid, Counting, RESOURCE_STATE_SHADER_RESOURCE};
    cmdResourceBarrier(cmd, 0, nullptr, 1, &built, 1, &far);

    choose(1);
    bind_targets(cmd, {color}, LOAD_ACTION_LOAD, depth, LOAD_ACTION_LOAD), paint(cmd, f, 1);
    h.told[f] = true, h.last = f;
}
}  // namespace atelie
