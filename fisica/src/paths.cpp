// SPDX-License-Identifier: MIT
// A grade de chão por trás de atelie/paths.h. Só fala com o mundo pelas perguntas dele: raio, forma parada e forma andando.
#include "atelie/paths.h"

#include <queue>

namespace atelie {
namespace {

constexpr uint8_t None = 255;                               // sem vizinho daquele lado
constexpr uint32_t Nowhere = ~0u;
constexpr size_t Most = 64;                                 // andares numa coluna
constexpr double MostColumns = 4e6;                         // colunas numa grade: é o que segura a memória e o tempo de olhar tudo
constexpr int MostTries = 4096;                             // superfícies que o raio de uma coluna atravessa antes de desistir
constexpr size_t Kept = 64;                                 // mudanças lembradas; caminho mais velho que elas é dado como inválido
constexpr float Gap = .01f, Slack = .01f;                   // quanto o raio desce depois de bater, e a folga das contas de altura
constexpr int Dx[8]{1, 1, 0, -1, -1, -1, 0, 1}, Dy[8]{0, 1, 1, 1, 0, -1, -1, -1};  // o vizinho de cada lado; o de volta é `lado ^ 4`
constexpr int Side[3][3]{{5, 6, 7}, {4, 0, 0}, {3, 2, 1}};  // o lado de quem anda (x, y), cada um de -1 a 1: Side[y + 1][x + 1]

struct Floor {                                              // um lugar de chão em que quem anda cabe em pé
    float z, dx, dy;                                        // a altura no meio da célula, e quanto o chão sobe por metro em x e em y
    uint8_t to[8];                                          // o andar do vizinho a que se chega andando
    float at(float x, float y) const { return z + dx * x + dy * y; }  // a altura a essa distância do meio
};
struct Spot { Vec3 at; uint32_t column; uint8_t layer; };   // um ponto do chão, e o lugar da grade em que ele está
struct Change { uint64_t stamp; Vec3 low, high; };

bool finite(Vec3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
// Feito com o dobro das casas e só depois encurtado: o último bit do cosseno muda de um sistema para outro, e assim não chega ao resultado.
float cosine(float degrees) { return float(std::cos(double(degrees) * M_PI / 180)); }

// Quantas colunas cabem de `from` a `to`: arredonda para cima, e nunca menos que uma. Em double, para o teto ser conferido antes de virar inteiro.
double cells(float from, float to, float detail) { return std::max(1., std::ceil(double((to - from) / detail - 1e-4f))); }
int count(float from, float to, float detail) { return int(cells(from, to, detail)); }

// Quanto a cápsula sobe do chão: passa por cima do degrau, e não raspa na rampa mais inclinada.
float raise(const Walker& w, Vec3 low, Vec3 high, float detail) {
    using Bad = std::invalid_argument;
    if (!finite(low) || !finite(high) || !(high.x > low.x) || !(high.y > low.y) || !(high.z > low.z)) throw Bad("caminhos: a caixa vai de `low` a `high`, com `high` maior nos três eixos");
    if (!std::isfinite(detail) || !(detail > 0)) throw Bad("caminhos: o detalhe é maior que zero");
    // Com os lados já arredondados, como a grade os usa: a faixa comprida e mais estreita que o detalhe tem pouca área e muita coluna.
    if (!(cells(low.x, high.x, detail) * cells(low.y, high.y, detail) <= MostColumns)) throw Bad("caminhos: área grande demais para esse detalhe; são no máximo quatro milhões de células");
    if (!std::isfinite(w.height) || !(w.radius > 0) || !(w.step >= 0) || !(w.slope > 0) || !(w.slope < 90)) throw Bad("caminhos: raio maior que zero, degrau de zero para cima e rampa entre 0 e 90 graus");
    const float lift = std::max(w.step, w.radius * (1 / cosine(w.slope) - 1)) + 2 * Slack;
    if (!(w.height - lift > w.radius * 2 + Slack)) throw Bad("caminhos: a altura de quem anda, menos o degrau, passa de dois raios");
    return lift;
}

// O segmento de `a` a `b` passa pela caixa?
bool crosses(Vec3 a, Vec3 b, Vec3 low, Vec3 high) {
    float from = 0, to = 1;
    for (int k = 0; k < 3; k++) {
        const float way = b[k] - a[k];
        if (std::fabs(way) < 1e-9f) { if (a[k] < low[k] || a[k] > high[k]) return false; continue; }
        const float near = (low[k] - a[k]) / way, far = (high[k] - a[k]) / way;
        from = std::max(from, std::min(near, far)), to = std::min(to, std::max(near, far));
    }
    return from <= to;
}

}  // namespace

struct Paths::Inner {
    const World& world;
    const Vec3 low, high;
    const Walker who;
    const float cell;
    const Groups groups;
    const float lift, flat, middle;                         // quanto a cápsula sobe; o chão mais inclinado, pelo z de para onde ele olha; e o meio dela acima do chão
    const int columns, rows;
    const Shape body;
    std::vector<std::vector<Floor>> floors;                 // por coluna, de cima para baixo
    std::vector<uint32_t> first, home;                      // o número do primeiro andar de cada coluna, e a coluna de cada número
    std::vector<Change> changes;
    uint64_t stamp = 1, forgotten = 0;

    Inner(const World& w, Vec3 from, Vec3 to, const Walker& walker, float detail, Groups g)
        : world(w), low(from), high(to), who(walker), cell(detail), groups(g), lift(raise(walker, from, to, detail)), flat(cosine(walker.slope)),
          middle((walker.height + lift) / 2), columns(count(from.x, to.x, detail)), rows(count(from.y, to.y, detail)), body(Shape::capsule(walker.radius, walker.height - lift)),
          floors(size_t(columns) * size_t(rows)) {}

    size_t index(int c, int r) const { return size_t(r) * size_t(columns) + size_t(c); }
    float x(int c) const { return low.x + (float(c) + .5f) * cell; }
    float y(int r) const { return low.y + (float(r) + .5f) * cell; }
    int column(float at) const { return int(std::clamp(std::floor((at - low.x) / cell), -4.f, float(columns) + 4)); }  // fora da grade, o número diz de que lado
    int row(float at) const { return int(std::clamp(std::floor((at - low.y) / cell), -4.f, float(rows) + 4)); }
    Spot spot(uint32_t number) const {
        const uint32_t c = home[number], layer = number - first[c];
        return {{x(int(c) % columns), y(int(c) / columns), floors[c][layer].z}, c, uint8_t(layer)};
    }

    // Os andares de uma coluna: o raio desce do alto, e em cada chão que acha pergunta se quem anda cabe ali em pé.
    void look(int c, int r) {
        auto& all = floors[index(c, r)];
        all.clear();
        float z = high.z, roof = INFINITY;                  // `roof`: o último chão aceito, que é o teto de quem está embaixo
        for (int tries = 0; z > low.z && tries < MostTries; tries++) {
            const auto hit = world.ray({x(c), y(r), z}, {0, 0, low.z - z}, groups);
            if (!hit) break;
            if (hit->far < 1e-4f) { z -= who.height / 2; continue; }  // começou dentro de um corpo maciço: desce até sair. Menos que a altura, para não pular um vão em que se cabe
            z = hit->at.z - Gap;
            if (hit->normal.z < flat || hit->at.z > roof - who.height || all.size() >= Most) continue;
            if (!world.touching(body, {{}, {x(c), y(r), hit->at.z + middle}}, groups).empty()) continue;
            all.push_back({hit->at.z, -hit->normal.x / hit->normal.z, -hit->normal.y / hit->normal.z, {None, None, None, None, None, None, None, None}});
            roof = hit->at.z;
        }
    }

    // Liga cada andar daqui ao do vizinho do lado `d`, se a altura combina e a cápsula passa de um meio ao outro.
    void link(int c, int r, int d) {
        auto &here = floors[index(c, r)], &there = floors[index(c + Dx[d], r + Dy[d])];
        const float dx = float(Dx[d]) * cell, dy = float(Dy[d]) * cell;
        for (size_t i = 0; i < here.size(); i++) {
            Floor& a = here[i];
            uint8_t j = None;
            float least = INFINITY;
            for (size_t k = 0; k < there.size(); k++) {
                // Segue o chão de cada um até o meio do outro. Liga se um chega a menos de um degrau do outro, ou se os dois se cruzam no meio: é o pé de uma rampa.
                const float up = there[k].z - a.z, ahead = a.dx * dx + a.dy * dy - up, behind = there[k].dx * dx + there[k].dy * dy - up;
                if ((ahead * behind <= 0 || std::min(std::fabs(ahead), std::fabs(behind)) <= who.step + Slack) && std::fabs(up) < least) least = std::fabs(up), j = uint8_t(k);
            }
            if (j == None || there[j].to[d ^ 4] != None) continue;
            if (d & 1) {                                    // na diagonal só com chão dos dois lados da quina: não se corta o canto de um buraco
                const int side = Dx[d] > 0 ? 0 : 4;
                const uint8_t beside = a.to[side], ahead = a.to[2];
                if (beside == None || ahead == None || floors[index(c + Dx[d], r)][beside].to[2] != j || floors[index(c, r + 1)][ahead].to[side] != j) continue;
            }
            if (world.sweep(body, {{}, {x(c), y(r), a.z + middle}}, {dx, dy, there[j].z - a.z}, groups)) continue;
            a.to[d] = j, there[j].to[d ^ 4] = uint8_t(i);
        }
    }

    // Olha de novo as colunas em que a caixa pode ter mudado alguma coisa, e refaz as ligações delas e das vizinhas.
    void redo(Vec3 from, Vec3 to) {
        if (!finite(from) || !finite(to)) return;
        const float reach = who.radius + cell * 1.5f;       // quem está a essa distância ainda encosta na caixa ao andar para o vizinho
        const int c0 = std::max(column(from.x - reach), 0), c1 = std::min(column(to.x + reach), columns - 1), r0 = std::max(row(from.y - reach), 0), r1 = std::min(row(to.y + reach), rows - 1);
        if (c0 > c1 || r0 > r1) return;
        for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) look(c, r);
        const int C0 = std::max(c0 - 1, 0), C1 = std::min(c1 + 1, columns - 1), R0 = std::max(r0 - 1, 0), R1 = std::min(r1 + 1, rows - 1);  // com uma volta a mais: o andar do vizinho pode ter mudado de número
        const auto inside = [&](int c, int r) { return c >= C0 && c <= C1 && r >= R0 && r <= R1; };
        for (int r = R0; r <= R1; r++) for (int c = C0; c <= C1; c++) for (Floor& f : floors[index(c, r)]) for (int d = 0; d < 8; d++) if (inside(c + Dx[d], r + Dy[d])) f.to[d] = None;
        for (const int first_side : {0, 1}) for (int r = R0; r <= R1; r++) for (int c = C0; c <= C1; c++) for (const int d : {first_side, first_side + 2}) {  // as retas antes das diagonais, que dependem delas
            if (inside(c + Dx[d], r + Dy[d])) link(c, r, d);
        }
        first.assign(floors.size() + 1, 0), home.clear();
        for (size_t i = 0; i < floors.size(); i++) first[i + 1] = first[i] + uint32_t(floors[i].size()), home.insert(home.end(), floors[i].size(), uint32_t(i));
    }

    // O chão mais perto do ponto: o da célula dele, bem embaixo, ou o meio de uma vizinha. Chão acima do pé por mais que um degrau não serve.
    std::optional<Spot> near(Vec3 p) const {
        if (!finite(p)) return {};
        const int c = column(p.x), r = row(p.y);
        std::optional<Spot> best;
        float least = INFINITY;
        for (int v = std::max(r - 2, 0); v <= std::min(r + 2, rows - 1); v++) for (int u = std::max(c - 2, 0); u <= std::min(c + 2, columns - 1); u++) {
            const auto& all = floors[index(u, v)];
            const bool own = u == c && v == r;
            const float px = own ? p.x : x(u), py = own ? p.y : y(v);
            for (size_t i = 0; i < all.size(); i++) {
                const Vec3 q{px, py, all[i].at(px - x(u), py - y(v))}, d = q - p;
                if (q.z <= p.z + who.step + Slack && dot(d, d) < least) least = dot(d, d), best = Spot{q, uint32_t(index(u, v)), uint8_t(i)};
            }
        }
        return best;
    }

    // Dá para ir em linha reta de um ao outro? Há chão ligado embaixo da reta inteira, sem subir nem descer mais que meio degrau fora dela, e a cápsula passa.
    bool clear(const Spot& a, const Spot& b) const {
        const Vec3 way = b.at - a.at;
        const float run = std::hypot(way.x, way.y);
        const int sx = way.x > 0 ? 1 : -1, sy = way.y > 0 ? 1 : -1;
        int c = int(a.column) % columns, r = int(a.column) / columns;
        uint8_t layer = a.layer;
        // Em que parte da reta ela cruza a próxima borda de célula, em x e em y.
        float tx = way.x != 0 ? (low.x + float(c + (sx > 0)) * cell - a.at.x) / way.x : INFINITY, ty = way.y != 0 ? (low.y + float(r + (sy > 0)) * cell - a.at.y) / way.y : INFINITY;
        const float dtx = way.x != 0 ? cell / std::fabs(way.x) : INFINITY, dty = way.y != 0 ? cell / std::fabs(way.y) : INFINITY;
        const auto level = [&](float t) {
            const Vec3 p = a.at + way * t;
            return std::fabs(floors[index(c, r)][layer].at(p.x - x(c), p.y - y(r)) - p.z) <= lift / 2;
        };
        const int bc = int(b.column) % columns, br = int(b.column) / columns;
        for (int left = columns + rows + 2; c != bc || r != br; left--) {
            const float t = std::min(tx, ty);
            int ux = bc - c, uy = br - r;                   // a reta acabou na borda da célula: o fim está na vizinha, e é para lá o último passo
            if (t <= 1 - 1e-4f) {
                const bool corner = std::fabs(tx - ty) * run < 1e-3f;  // pela quina, vai direto na diagonal
                ux = corner || tx < ty ? sx : 0, uy = corner || !(tx < ty) ? sy : 0;
            }
            if (left <= 0 || std::abs(ux) > 1 || std::abs(uy) > 1 || !level(std::min(t, 1.f))) return false;
            if (layer = floors[index(c, r)][layer].to[Side[uy + 1][ux + 1]]; layer == None) return false;
            c += ux, r += uy;
            if (ux) tx += dtx;
            if (uy) ty += dty;
            if (!level(std::min(t, 1.f))) return false;
        }
        return layer == b.layer && !world.sweep(body, {{}, a.at + Vec3{0, 0, middle}}, way, groups);
    }
};

Paths::Paths(const World& world, Vec3 low, Vec3 high, const Walker& who, float detail, Groups groups) : inner(std::make_unique<Inner>(world, low, high, who, detail, groups)) { inner->redo(low, high); }
Paths::~Paths() = default;

void Paths::changed(Vec3 low, Vec3 high) {
    Inner& g = *inner;
    if (!finite(low) || !finite(high)) throw std::invalid_argument("caminhos: a caixa da mudança vai de `low` a `high`, e os dois são números");
    g.redo(low, high);
    if (g.changes.size() == Kept) g.forgotten = g.changes.front().stamp, g.changes.erase(g.changes.begin());
    // Guarda a caixa já crescida: quem passa a um raio dela, ou com a cabeça nela, também é atingido.
    const Vec3 around{g.who.radius + g.cell, g.who.radius + g.cell, 0};
    g.changes.push_back({++g.stamp, low - around - Vec3{0, 0, g.who.height}, high + around + Vec3{0, 0, g.who.step}});
}

bool Paths::valid(const Path& path) const {
    const Inner& g = *inner;
    if (path.points.empty() || path.made > g.stamp || path.made < g.forgotten) return false;
    for (const Change& change : g.changes) {
        if (change.stamp <= path.made) continue;
        for (size_t i = 0; i < path.points.size(); i++) if (crosses(path.points[i], path.points[std::min(i + 1, path.points.size() - 1)], change.low, change.high)) return false;
    }
    return true;
}

std::optional<Vec3> Paths::floor(Vec3 near) const { const auto spot = inner->near(near); return spot ? std::optional(spot->at) : std::nullopt; }
size_t Paths::size() const { return inner->home.size(); }

std::optional<Path> Paths::find(Vec3 from, Vec3 to) const {
    const Inner& g = *inner;
    const auto a = g.near(from), b = g.near(to);
    if (!a || !b) return {};
    const uint32_t start = g.first[a->column] + a->layer, goal = g.first[b->column] + b->layer;
    const Vec3 end = g.spot(goal).at;

    // A*: o mais barato primeiro, contando o que já andou mais a reta até o fim; no empate, o de menor número, para a resposta ser sempre a mesma.
    using Open = std::pair<float, uint32_t>;
    std::priority_queue<Open, std::vector<Open>, std::greater<>> open;
    std::vector<float> cost(g.home.size(), INFINITY);
    std::vector<uint32_t> back(g.home.size(), Nowhere);
    std::vector<bool> done(g.home.size());
    cost[start] = 0, open.emplace(0.f, start);
    while (!open.empty()) {
        const uint32_t number = open.top().second;
        open.pop();
        if (number == goal) break;
        if (done[number]) continue;
        done[number] = true;
        const Spot s = g.spot(number);
        const Floor& f = g.floors[s.column][s.layer];
        for (int d = 0; d < 8; d++) {
            if (f.to[d] == None) continue;
            const uint32_t next = g.first[size_t(int(s.column) + Dx[d] + Dy[d] * g.columns)] + f.to[d];
            const Vec3 there = g.spot(next).at;
            const float with = cost[number] + length(there - s.at);
            if (with < cost[next]) cost[next] = with, back[next] = number, open.emplace(with + length(end - there), next);
        }
    }
    if (cost[goal] == INFINITY) return {};

    std::vector<Spot> raw{*b};                              // de trás para a frente: o fim, o meio de cada célula e o começo
    for (uint32_t number = goal; number != Nowhere; number = back[number]) raw.push_back(g.spot(number));
    raw.push_back(*a);
    std::reverse(raw.begin(), raw.end());

    Path path;                                              // alisa: fica só o canto de onde já não se vê o ponto seguinte
    path.made = g.stamp, path.points.push_back(raw[0].at);
    for (size_t anchor = 0, i = 2; i < raw.size(); i++) if (!g.clear(raw[anchor], raw[i])) path.points.push_back(raw[i - 1].at), anchor = i - 1;
    path.points.push_back(raw.back().at);
    const auto same = [](Vec3 p, Vec3 q) { return length(p - q) < 1e-5f; };
    path.points.erase(std::unique(path.points.begin(), path.points.end(), same), path.points.end());
    for (size_t i = 1; i < path.points.size(); i++) path.length += length(path.points[i] - path.points[i - 1]);
    return path;
}

}  // namespace atelie
