// SPDX-License-Identifier: MIT
#include <array>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>

#include "atelie/image.h"
#include "atelie/model.h"
#include "atelie/summary.h"

#define CGLTF_IMPLEMENTATION
#include "cgltf.h"

namespace atelie {

bool Box::add(Vec3 p) {
    if (!(std::fabs(p.x) + std::fabs(p.y) + std::fabs(p.z) < 1e9f)) return false;
    for (int i = 0; i < 3; i++) from[i] = std::min(from[i], p[i]), to[i] = std::max(to[i], p[i]);
    return true;
}

static Affine affine(const float* m) { return {{m[0], m[1], m[2]}, {m[4], m[5], m[6]}, {m[8], m[9], m[10]}, {m[12], m[13], m[14]}}; }
static Vec3 upright(Vec3 p) { return {p.x, -p.z, p.y}; }    // no glTF, y é para cima

static const cgltf_accessor* find(const cgltf_primitive& p, cgltf_attribute_type type, int set = 0) {
    for (size_t i = 0; i < p.attributes_count; i++) if (p.attributes[i].type == type && p.attributes[i].index == set) return p.attributes[i].data;
    return nullptr;
}
static std::vector<float> floats(const cgltf_accessor& a, size_t each) {
    std::vector<float> out(a.count * each);
    if (cgltf_num_components(a.type) != each || cgltf_accessor_unpack_floats(&a, out.data(), out.size()) != out.size()) out.clear();
    return out;
}
static std::vector<Vec3> points(const cgltf_accessor& a) {
    const auto raw = floats(a, 3);
    std::vector<Vec3> out(raw.size() / 3);
    for (size_t i = 0; i < out.size(); i++) out[i] = {raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]};
    return out;
}

// Onde os ossos põem cada vértice.
static void pose(std::vector<Vec3>& all, const cgltf_primitive& p, const std::vector<Affine>& bones) {
    std::vector<Vec3> moved(all.size());
    std::vector<float> total(all.size());
    for (int set = 0;; set++) {
        const auto *joints = find(p, cgltf_attribute_type_joints, set), *weights = find(p, cgltf_attribute_type_weights, set);
        if (!joints || !weights) break;
        const auto share = floats(*weights, 4);
        for (size_t i = 0; i < std::min({all.size(), share.size() / 4, size_t(joints->count)}); i++) {
            cgltf_uint which[4] = {};
            cgltf_accessor_read_uint(joints, i, which, 4);
            for (size_t k = 0; k < 4; k++) if (const float w = share[i * 4 + k]; w > 0 && which[k] < bones.size()) moved[i] += bones[which[k]].apply(all[i]) * w, total[i] += w;
        }
    }
    for (size_t i = 0; i < all.size(); i++) if (total[i] > 0) all[i] = moved[i] * (1 / total[i]);
}

struct Skin { size_t triangles = 0, vertices = 0, contours = 0, crowded = 0; };

// Costura os vértices que estão no mesmo lugar, e conta as beiradas que só têm uma face. As que se encostam são um contorno só.
static Skin sew(const cgltf_mesh& mesh) {
    Skin out;
    std::map<std::array<float, 3>, uint32_t> same;
    std::vector<uint64_t> edges;
    for (size_t k = 0; k < mesh.primitives_count; k++) {
        const cgltf_primitive& p = mesh.primitives[k];
        const auto* at = find(p, cgltf_attribute_type_position);
        if (!at) continue;
        const auto all = points(*at);
        out.vertices += all.size();
        std::vector<uint32_t> seam(all.size());
        for (size_t i = 0; i < all.size(); i++) seam[i] = same.try_emplace({all[i].x + 0, all[i].y + 0, all[i].z + 0}, uint32_t(same.size())).first->second;  // o +0 junta o zero negativo
        const size_t n = p.indices ? p.indices->count : all.size();
        const auto corner = [&](size_t i) { return seam[p.indices ? cgltf_accessor_read_index(p.indices, i) : i]; };
        const auto face = [&](uint32_t a, uint32_t b, uint32_t c) {
            out.triangles++;
            if (a == b || b == c || c == a) return;         // sem área: quem encosta nela encosta no outro lado
            for (const auto& [from, to] : {std::pair{a, b}, {b, c}, {c, a}}) edges.push_back(uint64_t(std::min(from, to)) << 32 | std::max(from, to));
        };
        if (p.type == cgltf_primitive_type_triangles) for (size_t i = 0; i + 2 < n; i += 3) face(corner(i), corner(i + 1), corner(i + 2));
        if (p.type == cgltf_primitive_type_triangle_strip) for (size_t i = 0; i + 2 < n; i++) face(corner(i), corner(i + 1), corner(i + 2));
        if (p.type == cgltf_primitive_type_triangle_fan) for (size_t i = 1; i + 1 < n; i++) face(corner(0), corner(i), corner(i + 1));
    }
    std::sort(edges.begin(), edges.end());
    std::vector<uint32_t> group(same.size()), open;
    for (uint32_t i = 0; i < group.size(); i++) group[i] = i;
    const auto root = [&](uint32_t i) { while (group[i] != i) i = group[i] = group[group[i]]; return i; };
    for (size_t i = 0, j = 0; i < edges.size(); i = j) {
        while (j < edges.size() && edges[j] == edges[i]) j++;
        if (j - i > 2) out.crowded++;
        if (j - i > 1) continue;
        open.push_back(uint32_t(edges[i]));
        group[root(uint32_t(edges[i] >> 32))] = root(uint32_t(edges[i]));
    }
    for (uint32_t& i : open) i = root(i);
    std::sort(open.begin(), open.end());
    out.contours = size_t(std::unique(open.begin(), open.end()) - open.begin());
    return out;
}

static std::string plain(const char* text) {                // o texto como o JSON do arquivo o diz
    std::string t = text ? text : "";
    t.resize(t.empty() ? 0 : cgltf_decode_string(t.data()));
    return t;
}
// Um texto dos `extras`, que cada programa escreve como quer: o Sketchfab põe ali autor, licença e origem.
static std::string extra(const cgltf_extras& e, std::string_view key) {
    const std::string_view all = e.data ? e.data : "";
    const size_t at = all.find("\"" + std::string(key) + "\"");
    size_t from = at == all.npos ? at : all.find_first_not_of(" \t\r\n:", at + key.size() + 2);
    if (from == all.npos || all[from] != '"') return {};
    size_t to = ++from;
    while (to < all.size() && all[to] != '"') to += all[to] == '\\' ? 2 : 1;
    return to < all.size() ? plain(std::string(all.substr(from, to - from)).c_str()) : std::string();
}

constexpr cgltf_size Much = 1 << 27, Full = cgltf_size(1) << 31;  // quantos números numa lista, e quantos bytes de uma vez
static std::string beside(const char* uri) {                // o nome do arquivo, com %20 virando espaço; vazio se ele não está na pasta do modelo, ou abaixo dela
    std::string name = uri ? uri : "";
    name.resize(name.empty() ? 0 : cgltf_decode_uri(name.data()));
    return name.starts_with("/") || name.find("..") != name.npos || name.find_first_of(std::string_view(":\\\0", 3)) != name.npos ? "" : name;
}

static std::string unreadable(const cgltf_data& d) {
    const std::string_view known[] = {"KHR_mesh_quantization", "KHR_lights_punctual", "KHR_texture_transform", "KHR_texture_basisu", "EXT_texture_webp", "EXT_meshopt_compression"};
    for (size_t i = 0; i < d.extensions_required_count; i++) {
        const std::string_view name = d.extensions_required[i];
        if (!name.starts_with("KHR_materials_") && std::find(std::begin(known), std::end(known), name) == std::end(known)) return "o modelo só se lê com " + std::string(name) + ", que o Ateliê ainda não tem: exporte de novo sem isso";
    }
    for (size_t i = 0; i < d.buffers_count; i++) {
        const std::string_view uri = d.buffers[i].uri ? d.buffers[i].uri : "";
        if (!uri.empty() && !uri.starts_with("data:") && beside(d.buffers[i].uri).empty())
            return "os dados do modelo estão em " + std::string(uri) + ": ponha na mesma pasta dele, com nome simples";
    }
    // Números que dariam a volta nas contas do cgltf, ou pediriam memória sem haver dado nenhum no arquivo.
    constexpr cgltf_size Far = cgltf_size(1) << 40;
    for (size_t i = 0; i < d.accessors_count; i++) {
        const cgltf_accessor& a = d.accessors[i];
        if (a.count > (a.buffer_view ? Much : Much >> 7) || a.stride > 65536 || a.offset > Far || a.sparse.count > Much || a.sparse.indices_byte_offset > Far || a.sparse.values_byte_offset > Far) return "há no modelo uma lista grande demais";
    }
    for (size_t i = 0; i < d.nodes_count; i++) if (d.nodes[i].has_mesh_gpu_instancing) return "o modelo tem cópias por EXT_mesh_gpu_instancing, que o Ateliê ainda não lê: exporte de novo sem isso";
    return {};
}

struct File {                                               // o leitor aponta para os bytes do .glb, e para o que abrimos dele: tudo vive junto
    std::vector<uint8_t> bytes;
    std::vector<std::vector<uint8_t>> opened;
    std::vector<cgltf_buffer> buffers;
    std::unique_ptr<cgltf_data, void (*)(cgltf_data*)> data{nullptr, cgltf_free};
};

// Troca cada lista comprimida pela aberta. O resto do programa não precisa saber que ela veio assim.
static bool unpack(File& f) {
    cgltf_data& d = *f.data;
    f.buffers.resize(d.buffer_views_count), f.opened.resize(d.buffer_views_count);
    size_t all = 0;                                         // as listas podem apontar todas para os mesmos bytes
    for (size_t i = 0; i < d.buffer_views_count; i++) if (cgltf_buffer_view& v = d.buffer_views[i]; v.has_meshopt_compression) {
        const cgltf_meshopt_compression& m = v.meshopt_compression;
        if (!m.buffer->data || v.size > Full || (all += v.size) > Full || m.offset > m.buffer->size) return false;
        f.opened[i].resize(v.size);
        const Squeeze kind = m.mode == cgltf_meshopt_compression_mode_triangles ? Squeeze::Triangles : m.mode == cgltf_meshopt_compression_mode_indices ? Squeeze::Indices : Squeeze::Points;
        if (!unsqueeze(f.opened[i].data(), m.count, m.stride, static_cast<const uint8_t*>(m.buffer->data) + m.offset, m.size, kind, Filter(m.filter))) return false;
        f.buffers[i].data = f.opened[i].data(), f.buffers[i].size = v.size;
        v.buffer = &f.buffers[i], v.offset = 0, v.has_meshopt_compression = false;
    }
    return true;
}

static File open(const std::string& path, std::string& why) {  // conferido, com todos os dados; `data` nulo se não deu
    File f{load_file(path)};
    if (f.bytes.empty()) return why = "não consegui ler, ou está vazio", File();
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse(&options, f.bytes.data(), f.bytes.size(), &raw) != cgltf_result_success) return why = "não é um glTF 2.0 inteiro", File();
    f.data.reset(raw);
    if (why = unreadable(*raw); !why.empty()) return File();
    if (cgltf_load_buffers(&options, raw, path.c_str()) != cgltf_result_success) return why = "faltam os dados do modelo, que ficam num arquivo ao lado", File();
    // Antes de abrir o comprimido, confere as medidas dele; depois, também o que saiu.
    if (cgltf_validate(raw) != cgltf_result_success) return why = "o modelo aponta para dados que não existem: exporte de novo", File();
    if (!unpack(f)) return why = "a parte comprimida do modelo está estragada: exporte de novo", File();
    for (size_t i = 0; i < raw->buffer_views_count; i++) if (!raw->buffer_views[i].buffer->data) return why = "faltam os dados do modelo", File();
    if (cgltf_validate(raw) != cgltf_result_success) return why = "o modelo aponta para dados que não existem: exporte de novo", File();
    return f;
}

struct Seen { const cgltf_node* node; Affine at; std::vector<Affine> bones; };  // uma malha que aparece na cena do arquivo, e onde

static std::vector<Seen> seen(const cgltf_data& data, std::string& why) {  // vazio, com o motivo, se é demais
    std::vector<Affine> world(data.nodes_count);
    std::vector<const cgltf_node*> order;                   // os pais antes dos filhos
    for (size_t i = 0; i < data.nodes_count; i++) if (!data.nodes[i].parent) order.push_back(&data.nodes[i]);
    for (size_t i = 0; i < order.size(); i++) {
        float local[16];
        cgltf_node_transform_local(order[i], local);
        world[size_t(order[i] - data.nodes)] = order[i]->parent ? world[size_t(order[i]->parent - data.nodes)] * affine(local) : affine(local);
        order.insert(order.end(), order[i]->children, order[i]->children + order[i]->children_count);
    }
    const cgltf_scene* scene = data.scene ? data.scene : data.scenes_count ? data.scenes : nullptr;
    if (scene) order.assign(scene->nodes, scene->nodes + scene->nodes_count);
    else std::erase_if(order, [](const cgltf_node* n) { return n->parent; });
    std::vector<Seen> out;
    size_t drawn = 0;                                       // a mesma lista pode ser pedida muitas vezes
    for (size_t i = 0; i < order.size(); i++) {
        const cgltf_node& node = *order[i];
        order.insert(order.end(), node.children, node.children + node.children_count);
        if (order.size() > data.nodes_count) return why = "o modelo repete a mesma peça na cena", std::vector<Seen>();
        if (!node.mesh) continue;
        for (size_t k = 0; k < node.mesh->primitives_count; k++) {
            const cgltf_primitive& p = node.mesh->primitives[k];
            const auto* at = find(p, cgltf_attribute_type_position);
            if ((drawn += (at ? at->count : 0) + (p.indices ? p.indices->count : 0)) > Much) return why = "o modelo é grande demais", std::vector<Seen>();
        }
        if (node.skin && node.skin->inverse_bind_matrices && node.skin->inverse_bind_matrices->count < node.skin->joints_count) return why = "o modelo tem mais ossos do que lugares de osso", std::vector<Seen>();
        Seen s{&node, node.skin ? Affine{} : world[size_t(&node - data.nodes)], {}};
        for (size_t k = 0; node.skin && k < node.skin->joints_count; k++) {
            float back[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            if (node.skin->inverse_bind_matrices) cgltf_accessor_read_float(node.skin->inverse_bind_matrices, k, back, 16);
            s.bones.push_back(world[size_t(node.skin->joints[k] - data.nodes)] * affine(back));
        }
        out.push_back(std::move(s));
    }
    return out;
}

// Os pontos de um trecho, onde ele aparece, já com z para cima. Vazio, com o motivo, se não servem.
static std::vector<Vec3> placed(const cgltf_primitive& p, const cgltf_accessor& at, const Seen& s, std::string& why) {
    auto all = points(at);
    if (all.size() != at.count) return why = "há no modelo uma posição sem três números", std::vector<Vec3>();
    if (!s.bones.empty()) pose(all, p, s.bones);
    Box box;
    for (Vec3& q : all) if (q = upright(s.at.apply(q)); !box.add(q)) return why = "há no modelo uma posição que não é número, ou longe demais", std::vector<Vec3>();
    return all;
}

std::optional<Model> measure(const std::string& path, std::string& why) {
    const File file = open(path, why);
    if (!file.data) return std::nullopt;
    const cgltf_data* const data = file.data.get();
    Model out;
    std::map<const cgltf_mesh*, Skin> sewn;
    const auto all_seen = seen(*data, why);
    if (!why.empty()) return std::nullopt;
    for (const Seen& s : all_seen) {
        const cgltf_node& node = *s.node;
        for (size_t k = 0; k < node.mesh->primitives_count; k++) if (const auto* at = find(node.mesh->primitives[k], cgltf_attribute_type_position)) {
            const auto all = placed(node.mesh->primitives[k], *at, s, why);
            if (!why.empty()) return std::nullopt;
            for (const Vec3 q : all) (void)out.box.add(q);  // já conferidos
        }
        const auto [skin, fresh] = sewn.try_emplace(node.mesh);
        if (fresh) skin->second = sew(*node.mesh);
        out.meshes++, out.triangles += skin->second.triangles, out.vertices += skin->second.vertices, out.contours += skin->second.contours, out.crowded += skin->second.crowded;
    }
    out.images = data->images_count;
    for (size_t i = 0; i < data->skins_count; i++) out.bones += data->skins[i].joints_count;
    for (size_t i = 0; i < data->materials_count; i++) out.materials.push_back(plain(data->materials[i].name));
    for (size_t i = 0; i < data->animations_count; i++) {
        float end = 0;
        for (size_t k = 0; k < data->animations[i].samplers_count; k++) {
            const cgltf_accessor* times = data->animations[i].samplers[k].input;
            float last = 0;
            if (times->count && cgltf_accessor_read_float(times, times->count - 1, &last, 1) && std::isfinite(last)) end = std::max(end, last);
        }
        out.animations.push_back(plain(data->animations[i].name)), out.seconds.push_back(end);
    }
    const cgltf_extras& e = data->asset.extras;
    out.about = extra(e, "title"), out.author = extra(e, "author"), out.license = extra(e, "license"), out.origin = extra(e, "source"), out.program = plain(data->asset.generator);
    if (out.author.empty()) out.author = plain(data->asset.copyright);
    return out;
}

// ---- a malha para desenhar ----
struct Packed { std::vector<uint8_t> own; const uint8_t* data = nullptr; size_t size = 0; };  // o PNG ou JPEG, ainda fechado; `own` vazio se ele está no .glb
static Packed packed(const cgltf_image& i, const std::string& folder) {
    if (i.buffer_view) return {{}, static_cast<const uint8_t*>(i.buffer_view->buffer->data) + i.buffer_view->offset, i.buffer_view->size};
    Packed out;
    const std::string_view uri = i.uri ? i.uri : "";
    if (const size_t comma = uri.find(";base64,"); uri.starts_with("data:") && comma != uri.npos) {
        const std::string_view text = uri.substr(comma + 8);
        void* bytes = nullptr;
        cgltf_options options{};
        const size_t size = text.size() / 4 * 3 - (text.size() > 1 && text[text.size() - 1] == '=') - (text.size() > 1 && text[text.size() - 2] == '=');
        if (text.size() < 4 || cgltf_load_buffer_base64(&options, size, text.data(), &bytes) != cgltf_result_success) return out;
        out.own.assign(static_cast<uint8_t*>(bytes), static_cast<uint8_t*>(bytes) + size), free(bytes);
    } else if (const std::string name = beside(i.uri); !name.empty()) out.own = load_file(folder + name);
    out.data = out.own.data(), out.size = out.own.size();
    return out;
}

struct Fit { Vec2 at{0, 0}, across{1, 0}, down{0, 1}; int set = 0; };  // como a imagem assenta na malha: KHR_texture_transform
static Fit fit(const cgltf_material* m) {                   // o material tem um lugar só para todas as imagens: o da primeira que houver
    if (m) for (const auto* v : {&m->pbr_metallic_roughness.base_color_texture, &m->pbr_metallic_roughness.metallic_roughness_texture, &m->normal_texture, &m->emissive_texture}) if (v->texture) {
        if (!v->has_transform) return {.set = v->texcoord};
        const auto& t = v->transform;
        const float c = std::cos(t.rotation), s = std::sin(t.rotation);
        return {{t.offset[0], t.offset[1]}, {c * t.scale[0], -s * t.scale[0]}, {s * t.scale[1], c * t.scale[1]}, t.has_texcoord ? t.texcoord : v->texcoord};
    }
    return {};
}
static Material material(const cgltf_data& data, const cgltf_material& m) {
    const auto image = [&](const cgltf_texture_view& v) { return v.texture && v.texture->image ? int(v.texture->image - data.images) : -1; };
    Material out;
    out.name = plain(m.name), out.two_sided = m.double_sided;
    if (m.has_pbr_metallic_roughness) {
        const auto& p = m.pbr_metallic_roughness;
        out.color = {p.base_color_factor[0], p.base_color_factor[1], p.base_color_factor[2], p.base_color_factor[3]}, out.rough = p.roughness_factor, out.metal = p.metallic_factor;
        out.color_image = image(p.base_color_texture), out.surface_image = image(p.metallic_roughness_texture);
    }
    const float strength = m.has_emissive_strength ? m.emissive_strength.emissive_strength : 1;
    out.glow = Vec3{m.emissive_factor[0], m.emissive_factor[1], m.emissive_factor[2]} * strength, out.glow_image = image(m.emissive_texture);
    out.normal_image = image(m.normal_texture), out.bump = m.normal_texture.scale;
    if (m.alpha_mode != cgltf_alpha_mode_opaque) out.cut = m.alpha_mode == cgltf_alpha_mode_mask ? std::max(m.alpha_cutoff, .004f) : .5f;  // vidro ainda não: vira recorte
    return out;
}

std::optional<Mesh> load_mesh(const std::string& path, std::string& why) {
    const File file = open(path, why);
    if (!file.data) return std::nullopt;
    const cgltf_data* const data = file.data.get();
    for (size_t i = 0; i < data->textures_count; i++) if (const auto& t = data->textures[i]; !t.image && (t.has_basisu || t.has_webp))
        return why = std::string("o modelo só tem imagem ") + (t.has_basisu ? "KTX2" : "WebP") + ", que o Ateliê ainda não abre: exporte com PNG ou JPEG", std::nullopt;
    Mesh out;
    std::map<int, std::vector<uint32_t>> faces;             // por material; -1 é quem não tem
    const auto all_seen = seen(*data, why);
    if (!why.empty()) return std::nullopt;
    for (const Seen& s : all_seen) for (size_t k = 0; k < s.node->mesh->primitives_count; k++) {
        const cgltf_primitive& p = s.node->mesh->primitives[k];
        const auto* at = find(p, cgltf_attribute_type_position);
        if (!at) continue;
        const auto all = placed(p, *at, s, why);
        if (!why.empty()) return std::nullopt;
        const auto [corner_at, across, down, set] = fit(p.material);
        const auto *normal = find(p, cgltf_attribute_type_normal), *uv = find(p, cgltf_attribute_type_texcoord, set), *color = find(p, cgltf_attribute_type_color);
        auto normals = normal ? points(*normal) : std::vector<Vec3>();
        if (auto turns = s.bones; !turns.empty()) { for (Affine& b : turns) b.at = {}; pose(normals, p, turns); }  // o rumo gira, e não anda
        const auto uvs = uv ? floats(*uv, 2) : std::vector<float>();
        const size_t channels = color ? cgltf_num_components(color->type) : 0;
        const auto colors = channels == 3 || channels == 4 ? floats(*color, channels) : std::vector<float>();

        // A normal de uma peça esticada não gira como a peça: usa os eixos cruzados.
        const Vec3 nx = cross(s.at.y, s.at.z), ny = cross(s.at.z, s.at.x), nz = cross(s.at.x, s.at.y);
        const bool mirrored = dot(s.at.x, nx) < 0;          // peça espelhada: as faces viram do avesso
        const auto point = [&](size_t i, Vec3 n) {
            Point q{.p = all[i]};
            const float l = length(n);
            for (size_t c = 0; c < 3; c++) q.n[c] = int8_t(std::lround(n[int(c)] / (l > 0 ? l : 1) * 127));
            if (i * 2 + 1 < uvs.size()) { const float u = uvs[i * 2], v = uvs[i * 2 + 1]; q.uv = {corner_at.x + across.x * u + down.x * v, corner_at.y + across.y * u + down.y * v}; }
            for (size_t c = 0; c < channels && (i + 1) * channels <= colors.size(); c++) q.color[c] = uint8_t(std::lround(std::clamp(colors[i * channels + c], 0.f, 1.f) * 255));
            return q;
        };
        auto& to = faces[p.material ? int(p.material - data->materials) : -1];
        const size_t count = p.indices ? p.indices->count : all.size(), first = out.points.size();
        const auto corner = [&](size_t i) { return p.indices ? cgltf_accessor_read_index(p.indices, i) : i; };
        const bool given = normals.size() == all.size();
        if (given) for (size_t i = 0; i < all.size(); i++) { const Vec3 n = normals[i]; out.points.push_back(point(i, upright(nx * n.x + ny * n.y + nz * n.z) * (mirrored ? -1.f : 1.f))); }
        const auto face = [&](size_t a, size_t b, size_t c) {
            if (mirrored) std::swap(b, c);
            if (given) return void(to.insert(to.end(), {uint32_t(first + a), uint32_t(first + b), uint32_t(first + c)}));
            const Vec3 n = cross(all[b] - all[a], all[c] - all[a]);  // sem normal no arquivo, cada face é chata
            for (const size_t i : {a, b, c}) to.push_back(uint32_t(out.points.size())), out.points.push_back(point(i, n));
        };
        if (p.type == cgltf_primitive_type_triangles) for (size_t i = 0; i + 2 < count; i += 3) face(corner(i), corner(i + 1), corner(i + 2));
        if (p.type == cgltf_primitive_type_triangle_strip) for (size_t i = 0; i + 2 < count; i++) face(corner(i), corner(i + 1 + i % 2), corner(i + 2 - i % 2));
        if (p.type == cgltf_primitive_type_triangle_fan) for (size_t i = 1; i + 1 < count; i++) face(corner(0), corner(i), corner(i + 1));
    }
    for (size_t i = 0; i < data->materials_count; i++) out.materials.push_back(material(*data, data->materials[i]));
    out.levels.emplace_back();
    for (auto& [which, list] : faces) if (!list.empty()) {
        if (which < 0) out.materials.push_back({.name = "sem material"});
        out.levels[0].parts.push_back({which < 0 ? int(out.materials.size()) - 1 : which, uint32_t(out.indices.size()), uint32_t(list.size())});
        out.indices.insert(out.indices.end(), list.begin(), list.end());
    }
    if (out.indices.empty()) return why = "o modelo não tem nenhuma face", std::nullopt;
    const size_t slash = path.rfind('/');
    std::vector<Packed> closed;
    size_t open = 0;
    for (size_t i = 0; i < data->images_count; i++) {       // quanto pedem, antes de abrir a primeira
        const Packed& k = closed.emplace_back(packed(data->images[i], slash == path.npos ? "" : path.substr(0, slash + 1)));
        const Pixels size = image_size(k.data, k.size);
        if ((open += k.own.size() + size_t(size.width) * size_t(size.height) * 4) > Full * 2) return why = "as imagens do modelo, abertas, passam de 4 GB: use imagens menores", std::nullopt;
    }
    out.images.resize(closed.size());
    parallel(closed.size(), [&](size_t from, size_t to) { for (size_t i = from; i < to; i++) out.images[i] = decode_image(closed[i].data, closed[i].size, 4); }, 1);
    finish(out);
    return out;
}

}  // namespace atelie
