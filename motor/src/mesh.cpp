// SPDX-License-Identifier: MIT
#include "atelie/mesh.h"

#include <cstring>
#include <map>
#include <tuple>

#include "meshoptimizer.h"

namespace atelie {

size_t Mesh::Level::triangles() const {
    size_t all = 0;
    for (const Part& p : parts) all += p.count / 3;
    return all;
}

void finish(Mesh& m) {
    for (auto& level : m.levels) for (auto& part : level.parts) if (part.material < 0 || size_t(part.material) >= m.materials.size()) {  // sem material, ou com um que não existe: um liso, no fim
        part.material = int(m.materials.size());
        m.materials.emplace_back();
    }
    std::vector<unsigned> where(m.points.size());
    const size_t left = meshopt_generateVertexRemap(where.data(), m.indices.data(), m.indices.size(), m.points.data(), m.points.size(), sizeof(Point));
    std::vector<Point> points(left);
    meshopt_remapVertexBuffer(points.data(), m.points.data(), m.points.size(), sizeof(Point), where.data());
    meshopt_remapIndexBuffer(m.indices.data(), m.indices.data(), m.indices.size(), where.data());
    for (const auto& level : m.levels) for (const auto& part : level.parts) {
        uint32_t* const at = m.indices.data() + part.first;
        meshopt_optimizeVertexCache(at, at, part.count, left);
        meshopt_optimizeOverdraw(at, at, part.count, &points[0].p.x, left, sizeof(Point), 1.05f);
    }
    m.points.resize(left);
    m.points.resize(meshopt_optimizeVertexFetch(m.points.data(), m.indices.data(), m.indices.size(), points.data(), left, sizeof(Point)));
    Vec3 low{INFINITY, INFINITY, INFINITY}, high = -low;
    for (const Point& q : m.points) for (int i = 0; i < 3; i++) low[i] = std::min(low[i], q.p[i]), high[i] = std::max(high[i], q.p[i]);
    m.middle = (low + high) * .5f, m.radius = 0;
    for (const Point& q : m.points) m.radius = std::max(m.radius, length(q.p - m.middle));
}

void add_levels(Mesh& m) {
    constexpr size_t Most = 8, Least = 32;                  // versões, e triângulos da mais leve
    // Onde dois materiais se encostam, os pontos ficam: cada um encolhe sozinho, e mexer ali abriria uma fresta.
    std::map<std::tuple<float, float, float>, int> owner;
    const auto place = [&](uint32_t i) { const Vec3 p = m.points[i].p; return std::tuple{p.x, p.y, p.z}; };
    for (const auto& part : m.levels[0].parts) for (uint32_t i = 0; i < part.count; i++) {
        const auto [at, fresh] = owner.try_emplace(place(m.indices[part.first + i]), part.material);
        if (!fresh && at->second != part.material) at->second = -1;
    }
    std::vector<unsigned char> stays(m.points.size());
    for (uint32_t i = 0; i < m.points.size(); i++) if (const auto at = owner.find(place(i)); at != owner.end()) stays[i] = at->second == -1;

    std::vector<float> looks(m.points.size() * 5);          // a dobra e a imagem também contam na hora de escolher o que tirar
    for (size_t i = 0; i < m.points.size(); i++) {
        for (size_t k = 0; k < 3; k++) looks[i * 5 + k] = float(m.points[i].n[k]) / 127;
        looks[i * 5 + 3] = m.points[i].uv.x, looks[i * 5 + 4] = m.points[i].uv.y;
    }
    const float weights[5] = {.5f, .5f, .5f, .5f, .5f};
    while (m.levels.size() < Most && m.levels.back().triangles() > Least) {
        const Mesh::Level last = m.levels.back();
        Mesh::Level next;
        std::vector<std::vector<uint32_t>> fewer(last.parts.size());
        std::vector<float> errors(last.parts.size());
        parallel(last.parts.size(), [&](size_t from, size_t to) {  // cada parte só olha os pontos dela: num modelo de quarenta materiais, é o que mais conta
            for (size_t i = from; i < to; i++) {
                const auto& part = last.parts[i];
                fewer[i].resize(part.count);
                fewer[i].resize(meshopt_simplifyWithAttributes(fewer[i].data(), m.indices.data() + part.first, part.count, &m.points[0].p.x, m.points.size(), sizeof(Point), looks.data(), 5 * sizeof(float), weights, 5, stays.data(),
                                                               part.count / 6 * 3, m.radius * .1f, meshopt_SimplifyErrorAbsolute | meshopt_SimplifyPrune | meshopt_SimplifySparse, &errors[i]));
                meshopt_optimizeVertexCache(fewer[i].data(), fewer[i].data(), fewer[i].size(), m.points.size());
            }
        }, 1);
        for (size_t i = 0; i < fewer.size(); i++) {
            next.error = std::max(next.error, errors[i]);
            if (fewer[i].empty()) continue;
            next.parts.push_back({last.parts[i].material, uint32_t(m.indices.size()), uint32_t(fewer[i].size())});
            m.indices.insert(m.indices.end(), fewer[i].begin(), fewer[i].end());
        }
        if (next.parts.empty() || next.triangles() * 5 > last.triangles() * 4) {  // tirou pouco: não paga a troca
            m.indices.resize(last.parts.back().first + last.parts.back().count);
            break;
        }
        next.error += last.error;                           // cada uma sai da anterior, e os afastamentos se somam
        m.levels.push_back(std::move(next));
    }
}

bool unsqueeze(void* to, size_t count, size_t stride, const uint8_t* from, size_t bytes, Squeeze kind, Filter filter) {
    if (kind == Squeeze::Triangles) return count % 3 == 0 && (stride == 2 || stride == 4) && !meshopt_decodeIndexBuffer(to, count, stride, from, bytes);
    if (kind == Squeeze::Indices) return (stride == 2 || stride == 4) && !meshopt_decodeIndexSequence(to, count, stride, from, bytes);
    if (!stride || stride % 4 || stride > 256 || (filter == Filter::Octahedral && stride > 8) || (filter == Filter::Quaternion && stride != 8)) return false;
    if (meshopt_decodeVertexBuffer(to, count, stride, from, bytes)) return false;
    if (filter == Filter::Octahedral) meshopt_decodeFilterOct(to, count, stride);
    if (filter == Filter::Quaternion) meshopt_decodeFilterQuat(to, count, stride);
    if (filter == Filter::Exponential) meshopt_decodeFilterExp(to, count, stride);
    return true;
}

}  // namespace atelie
