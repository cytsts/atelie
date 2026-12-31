// SPDX-License-Identifier: MIT
#include <array>
#include <map>
#include <memory>

#include "atelie/image.h"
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

constexpr cgltf_size Much = 1 << 27;
static std::string unreadable(const cgltf_data& d) {
    const std::string_view known[] = {"KHR_mesh_quantization", "KHR_lights_punctual", "KHR_texture_transform", "KHR_texture_basisu", "EXT_texture_webp"};
    for (size_t i = 0; i < d.extensions_required_count; i++) {
        const std::string_view name = d.extensions_required[i];
        if (!name.starts_with("KHR_materials_") && std::find(std::begin(known), std::end(known), name) == std::end(known)) return "o modelo só se lê com " + std::string(name) + ", que o Ateliê ainda não tem: exporte de novo sem isso";
    }
    for (size_t i = 0; i < d.buffers_count; i++) {
        const std::string_view uri = d.buffers[i].uri ? d.buffers[i].uri : "";
        if (!uri.starts_with("data:") && (uri.starts_with("/") || uri.find("..") != uri.npos || uri.find(':') != uri.npos || uri.find('%') != uri.npos || uri.find('\\') != uri.npos))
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

std::optional<Model> measure(const std::string& path, std::string& why) {
    const auto file = load_file(path);
    if (file.empty()) return why = "não consegui ler, ou está vazio", std::nullopt;
    cgltf_options options{};
    cgltf_data* raw = nullptr;
    if (cgltf_parse(&options, file.data(), file.size(), &raw) != cgltf_result_success) return why = "não é um glTF 2.0 inteiro", std::nullopt;
    const std::unique_ptr<cgltf_data, void (*)(cgltf_data*)> data(raw, cgltf_free);
    if (why = unreadable(*data); !why.empty()) return std::nullopt;
    if (cgltf_load_buffers(&options, raw, path.c_str()) != cgltf_result_success) return why = "faltam os dados do modelo, que ficam num arquivo ao lado", std::nullopt;
    for (size_t i = 0; i < data->buffers_count; i++) if (!data->buffers[i].data) return why = "faltam os dados do modelo", std::nullopt;
    if (cgltf_validate(raw) != cgltf_result_success) return why = "o modelo aponta para dados que não existem: exporte de novo", std::nullopt;

    Model out;
    std::vector<Affine> world(data->nodes_count);
    std::vector<const cgltf_node*> order;                   // os pais antes dos filhos
    for (size_t i = 0; i < data->nodes_count; i++) if (!data->nodes[i].parent) order.push_back(&data->nodes[i]);
    for (size_t i = 0; i < order.size(); i++) {
        float local[16];
        cgltf_node_transform_local(order[i], local);
        world[size_t(order[i] - data->nodes)] = order[i]->parent ? world[size_t(order[i]->parent - data->nodes)] * affine(local) : affine(local);
        order.insert(order.end(), order[i]->children, order[i]->children + order[i]->children_count);
    }
    const cgltf_scene* scene = data->scene ? data->scene : data->scenes_count ? data->scenes : nullptr;
    if (scene) order.assign(scene->nodes, scene->nodes + scene->nodes_count);
    else std::erase_if(order, [](const cgltf_node* n) { return n->parent; });

    std::map<const cgltf_mesh*, Skin> sewn;
    size_t drawn = 0;                                       // a mesma lista pode ser pedida muitas vezes
    for (size_t i = 0; i < order.size(); i++) {
        const cgltf_node& node = *order[i];
        order.insert(order.end(), node.children, node.children + node.children_count);
        if (!node.mesh) continue;
        for (size_t k = 0; k < node.mesh->primitives_count; k++) {
            const cgltf_primitive& p = node.mesh->primitives[k];
            const auto* at = find(p, cgltf_attribute_type_position);
            if ((drawn += (at ? at->count : 0) + (p.indices ? p.indices->count : 0)) > Much) return why = "o modelo é grande demais", std::nullopt;
        }
        std::vector<Affine> bones;
        for (size_t k = 0; node.skin && k < node.skin->joints_count; k++) {
            float back[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
            if (node.skin->inverse_bind_matrices) cgltf_accessor_read_float(node.skin->inverse_bind_matrices, k, back, 16);
            bones.push_back(world[size_t(node.skin->joints[k] - data->nodes)] * affine(back));
        }
        for (size_t k = 0; k < node.mesh->primitives_count; k++) {
            const auto* at = find(node.mesh->primitives[k], cgltf_attribute_type_position);
            if (!at) continue;
            auto all = points(*at);
            if (all.size() != at->count) return why = "há no modelo uma posição sem três números", std::nullopt;
            if (node.skin) pose(all, node.mesh->primitives[k], bones);
            for (const Vec3 p : all) {
                if (!out.box.add(upright(node.skin ? p : world[size_t(&node - data->nodes)].apply(p)))) return why = "há no modelo uma posição que não é número, ou longe demais", std::nullopt;
            }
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

}  // namespace atelie
