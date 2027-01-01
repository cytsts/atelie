// SPDX-License-Identifier: MIT
// A física 2D de uma cena: cada peça com `corpo.tipo` ganha um corpo, o mapa de azulejos vira chão, e o script manda neles. A cena fica em pontos e
// a física em metros: aqui se troca um pelo outro. Guia em docs/fisica-na-cena.md.
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

#include "atelie/game.h"
#include "atelie/physics2d.h"

namespace atelie {
namespace {
enum Kind { Fixed = 1, Driven = 2, Free = 4, Hero = 8, Map = 16 };  // o mapa não se escreve em `corpo.tipo`: é a peça que tem um
constexpr const char* Kinds[] = {"parado", "levado", "solto", "personagem"};
constexpr const char* Forms[] = {"caixa", "bola", "capsula", "rampa"};
enum Form { Box, Ball, Capsule, Ramp };
constexpr float Jump = 2;                                   // em metros: o levado que muda para mais longe que isto num passo só aparece lá, sem empurrar ninguém pelo caminho
constexpr float Edge = 1e6f;                                // em pontos: o alcance da cena, para cada lado
constexpr size_t MostRamps = 5000;                          // nos mapas de uma cena: cada azulejo de rampa é um corpo, e um mapa inteiro deles travaria o jogo
constexpr float Least = .1f;                                // em metros: a carta que vira fica de lado, e o corpo dela não estreita mais que isto. O que já é menor fica como é
constexpr float Close = 4;                                  // em metros: no mapa que dá a volta, a esta distância de quem anda a volta seguinte ganha chão; e o perde ao dobro dela, para quem vai e vem na emenda não o refazer
constexpr float Near = .02f;                                // em metros: a esta distância, o personagem encosta

struct Known { Rule rule; int where; };                     // um campo, e em que tipos ele vale
const std::vector<Known>& fields() {
    static const std::vector<Known> all = {
        {{"corpo.tipo", "parado, levado, solto ou personagem", Rule::Text, 0, 40}, Fixed | Driven | Free | Hero},
        {{"corpo.forma", "caixa, bola, capsula ou rampa", Rule::Text, 0, 40}, Fixed | Driven | Free},
        {{"corpo.medida", "[largura, altura], em pontos; sem ela, a da imagem", Rule::Any, .01, 1e6}, Fixed | Driven | Free | Hero},
        {{"corpo.sensor", "não segura ninguém, e avisa quem entra e quem sai", Rule::Yes}, Fixed | Driven | Free},
        {{"corpo.um_lado", "segura só quem vem por cima; num mapa, a lista dos terrenos assim", Rule::Any, 0, 200}, Fixed | Driven | Free | Map},
        {{"corpo.rampa", "a lista dos terrenos do mapa que sobem para a direita", Rule::Any, 0, 200}, Map},
        {{"corpo.rampa_esquerda", "a lista dos terrenos do mapa que sobem para a esquerda", Rule::Any, 0, 200}, Map},
        {{"corpo.atrito", "de 0 a 1", Rule::Number, 0, 1}, Fixed | Driven | Free | Map},
        {{"corpo.quique", "de 0 a 1", Rule::Number, 0, 1}, Fixed | Driven | Free | Map},
        {{"corpo.amortecimento", "quanto perde de velocidade e de giro por segundo", Rule::Number, 0, 1000}, Free},
        {{"corpo.grupo", "de 0 a 15", Rule::Whole, 0, 15}, Fixed | Driven | Free | Hero | Map},
        {{"corpo.encontra", "a lista dos grupos em que ele bate", Rule::Any, 0, 15}, Fixed | Driven | Free | Hero | Map},
        {{"personagem.velocidade", "o mais que anda, em pontos por segundo", Rule::Number, 0, 1e5}, Hero},
        {{"personagem.pulo", "a altura do pulo, em pontos", Rule::Number, 0, 1e5}, Hero},
        {{"personagem.pulos", "quantos pulos antes de voltar ao chão: 2 é o pulo duplo", Rule::Whole, 1, 100}, Hero},
        {{"personagem.inclinacao", "a rampa mais íngreme que sobe, em graus", Rule::Number, 1, 89}, Hero},
    };
    return all;
}
const Rule Gravity{"fisica.gravidade", "quanto a queda acelera, em pontos por segundo ao quadrado; 0 num jogo visto de cima", Rule::Number, 0, 1e5};

// Os campos de uma peça, cada um com o limite dele. O que não serve avisa, com a peça e o motivo, e fica como se faltasse.
struct Fields {
    Game& game;
    const std::string& id;
    const Piece& p;
    void wrong(std::string_view field, const std::string& why) const { game.trouble(game.playing() + ": " + id + ", " + std::string(field) + ": " + why); }
    const Value* find(std::string_view name) const {
        const Value* v = p.find(name);
        if (!v) return nullptr;
        const auto known = std::find_if(fields().begin(), fields().end(), [&](const Known& k) { return k.rule.name == name; });
        const std::string why = fits(known->rule, *v);
        if (!why.empty()) wrong(name, why);
        return why.empty() ? v : nullptr;
    }
    float number(std::string_view name, float otherwise) const { const Value* v = find(name); return v ? float(*v->as<double>()) : otherwise; }
    bool yes(std::string_view name) const {
        const Value* v = find(name);
        if (v && !v->as<bool>()) wrong(name, "é true ou false");
        return v && v->as<bool>() && *v->as<bool>();
    }
    template <size_t N> int one_of(std::string_view name, const char* const (&all)[N], int otherwise) const {  // qual deles é; -1 se não é nenhum
        const Value* v = find(name);
        if (!v) return p.find(name) ? -1 : otherwise;
        std::string list;
        for (size_t i = 0; i < N; i++) {
            if (*v->as<std::string>() == all[i]) return int(i);
            list += std::string(i == 0 ? "" : i + 1 == N ? " ou " : ", ") + all[i];
        }
        wrong(name, "é " + list + ", e não " + *v->as<std::string>());
        return -1;
    }
    Groups meets() const {
        const Value* v = find("corpo.encontra");
        const auto* list = v ? v->as<Value::Numbers>() : nullptr;
        if (v && !list) wrong("corpo.encontra", "é uma lista de grupos, como [0, 2]");
        if (!list) return Everyone;
        unsigned all = 0;
        for (const double x : *list) all |= 1u << int(x);
        return Groups(all);
    }
    std::vector<std::string> terrains(std::string_view name, const TileMap& map) const {
        const Value* v = find(name);
        if (!v) return {};
        const auto* list = v->as<Value::Texts>();
        if (!list) return wrong(name, "numa peça com mapa, é a lista dos terrenos, como [\"ponte\"]"), std::vector<std::string>{};
        std::vector<std::string> out;
        for (const std::string& t : *list) if (map.terrains.contains(t)) out.push_back(t); else wrong(name, "o mapa não tem o terreno " + t);
        return out;
    }
    void check(int kind) const {                            // campo que não há, ou que não vale neste tipo
        for (const char* part : {"corpo.", "personagem."}) for (auto i = p.fields.lower_bound(part); i != p.fields.end() && i->first.starts_with(part); ++i) {
            const auto known = std::find_if(fields().begin(), fields().end(), [&](const Known& k) { return k.rule.name == i->first; });
            if (known == fields().end()) wrong(i->first, "o jogo não conhece este campo");
            else if (!(known->where & kind)) wrong(i->first, kind == Map ? "não vale numa peça com mapa" : known->where == Map ? "só vale numa peça com mapa.arquivo" : "não vale no " + std::string(Kinds[kind == Fixed ? 0 : kind == Driven ? 1 : kind == Free ? 2 : 3]));
        }
    }
};

struct Want {                                               // o corpo que a cena pede, já conferido e em metros. Mudou alguma coisa daqui, o corpo é feito de novo
    Kind kind = Fixed;
    Form form = Box;
    float w = 0, h = 0;
    bool left = false, sensor = false, one_way = false;     // `left`: a rampa sobe para a esquerda
    float friction = .5f, bounce = 0, drag = 0;
    int group = 0;
    Groups meets = Everyone;
    bool operator==(const Want&) const = default;
    Put2D put(const Place2D& at) const {
        const Motion motion = kind == Driven ? Motion::Driven : kind == Free ? Motion::Free : Motion::Fixed;
        return {.at = at, .motion = motion, .friction = friction, .bounce = bounce, .drag = drag, .spin_drag = drag, .group = group, .meets = meets, .one_way = one_way, .sensor = sensor};
    }
};
struct One {                                                // uma peça com corpo
    Want want;
    Piece piece;                                            // como a cena a tinha da última vez: igual, e no mesmo lugar, não há o que refazer
    Body body;                                              // nenhum: o mundo não o aceitou, ou ela saiu do alcance da cena
    std::unique_ptr<Character2D> hero;                      // se for personagem
    Affine seen;                                            // onde a cena a tinha da última vez: está em outro lugar, alguém a mudou
    Place2D was;                                            // o mesmo do corpo
    Vec2 arm;                                               // do lugar da peça ao meio do corpo, em metros, sem o giro
    float flip = 1, spare = 0;                              // o giro na cena é `flip` vezes o do corpo, mais `spare`: muda com o pai e com o espelho
    // O que o script pediu ao personagem para este passo, e o que se guarda do pulo.
    float way = 0;
    bool press = false, hold = false, drop = false, was_down = false;  // pediu o pulo agora; segue segurando o botão; quer descer; o botão estava apertado no passo passado
    int jumps = 1, left = 0;                                // quantos pulos ele tem, e quantos ainda dá no ar
    float late = 0, since = 0;                              // quanto falta para não poder mais pular da beira de que saiu, e há quanto tempo pediu o pulo
};
struct Tag { std::string piece; int group; Groups meets; bool one_way, hero; };  // de quem é um corpo
Tag tag(const std::string& id, const Want& w) { return {id, w.group, w.meets, w.one_way, w.kind == Hero}; }
float slim(const Want& w) { return std::min(w.w, w.h * .98f) / 2; }  // o raio da cápsula, sempre mais alta que larga: num quadrado, falta um fio de cada lado
struct Ground {                                             // um mapa da cena, como foi posto no mundo
    std::string piece;
    const TileMap* map;
    Vec2 at;
    Want want;
    std::array<std::vector<std::string>, 3> terrains;       // os de um lado só, os que sobem para a direita e os que sobem para a esquerda
    bool operator==(const Ground& o) const { return piece == o.piece && map == o.map && at.x == o.at.x && at.y == o.at.y && want == o.want && terrains == o.terrains; }
};
struct Blocks {                                             // o que um mapa põe no mundo, em lugares da grade: uma vez para cada volta que se usa
    std::vector<Cells> solid, shelf;                        // `shelf`: as plataformas
    std::vector<std::array<int, 3>> ramps;                  // o lugar, e se sobe para a esquerda
};
using Lap = std::array<int, 3>;                             // qual dos mapas, e quantas voltas adiante dele, em x e em y
bool same(const Affine& a, const Affine& b) { return a.at.x == b.at.x && a.at.y == b.at.y && a.x.x == b.x.x && a.x.y == b.x.y && a.y.x == b.y.x && a.y.y == b.y.y; }
bool mirrored(const Affine& a) { return a.x.x * a.y.y - a.x.y * a.y.x < 0; }
Vec2 turned(Vec2 v, float degrees) {
    if (degrees == 0 || (v.x == 0 && v.y == 0)) return v;
    const float a = degrees * 3.14159265f / 180, c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
std::optional<Vec2> two(const Value& v) { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 2 ? std::optional(Vec2{float((*n)[0]), float((*n)[1])}) : std::nullopt; }
bool within(Vec2 points) { return std::fabs(points.x) <= Edge && std::fabs(points.y) <= Edge; }  // falso também para o que não é número
bool has_part(const Piece& p, std::string_view part) { const auto i = p.fields.lower_bound(part); return i != p.fields.end() && i->first.starts_with(part); }

class Physics : public Module {
public:
    void offer(Game&, std::vector<ScriptFunction>&) override;
    void open(Game& game) override {
        metre = game.project.points_per_metre, gravity = 9.81f;
        const auto read = [&](const std::string& where, const auto& all) {
            for (auto i = all.lower_bound("fisica."); i != all.end() && i->first.starts_with("fisica."); ++i) {
                const std::string why = i->first == Gravity.name ? fits(Gravity, i->second) : "o jogo não conhece este campo";
                if (why.empty()) gravity = float(*i->second.template as<double>()) / metre; else game.trouble(where + ", " + i->first + ": " + why);
            }
        };
        read("projeto.toml", game.project.fields), read(game.playing() + ": cena", game.scene().self.fields);  // a cena manda mais
        try { world.emplace(Vec2{0, gravity}); } catch (const std::exception& e) { return game.trouble(std::string("física: ") + e.what()); }
        // Uma mudança só para todas, e não duas por peça. Os scripts já têm a lista deles, e não veem este comando.
        game.editor().teach(Command{"fisica", "A física escreve onde ficaram as peças que ela mexeu.", {}, [this](Change& c, const Arguments&) {
            for (const Move& m : moves) {
                Piece& p = c.edit(*m.id);
                for (const char* field : {"lugar.em", "lugar.giro"}) if (const Value* v = m.one->piece.find(field)) p.fields.insert_or_assign(field, *v);
            }
            return std::string();
        }});
        lay(game), sync(game), turn(game);
    }
    void step(Game& game, float seconds) override {
        if (!world) return;
        lay(game), sync(game), turn(game);
        world->step(seconds);
        for (auto& [id, o] : ones) if (o.hero) walk(o, seconds);
        write(game), notice(game);
    }
    void close(Game&) override { ones.clear(), grounds.clear(), blocks.clear(), ground.clear(), tags.clear(), touching.clear(), near.clear(), told.clear(), seen.reset(), world.reset(); }

private:
    using Pair = std::tuple<Body, Body, bool>;              // dois corpos que se encostam; se um é sensor, é o primeiro
    using Told = std::tuple<std::string, std::string, bool>;  // de quem ouve, a outra, e se ela está nele, que é um sensor
    void lay(Game&);
    void put(Game&, const Lap&);
    void turn(Game&);
    void sync(Game&);
    std::optional<Want> wanted(const Fields&, Vec2 times, bool mirror, Vec2& anchor) const;
    void make(const Fields&, One&, const Place2D&, Vec2 speed);
    void remove(One&);
    void forget(Body b) { tags.erase(b), std::erase_if(touching, [&](const Pair& t) { return std::get<0>(t) == b || std::get<1>(t) == b; }) && (changed = true); }
    void walk(One&, float seconds);
    void write(Game&);
    void notice(Game&);

    struct Move { One* one; const std::string* id; };
    std::vector<Move> moves;                                // as que mexeram neste passo, com o lugar novo em `One::piece`
    std::optional<World2D> world;
    float metre = 1, gravity = 0;                           // quantos pontos valem um metro; em m/s²
    std::map<std::string, One, std::less<>> ones;
    std::vector<Ground> grounds;
    std::vector<Blocks> blocks;                             // de cada um de `grounds`, na mesma ordem
    std::map<Lap, std::vector<Body>> ground;                // os corpos dos mapas
    std::map<Body, Tag> tags;
    std::set<Pair> touching, near;                          // `near`: o que o personagem encosta. Ele não é solto, e o mundo não avisa do que é parado ou levado
    std::map<Told, size_t> told;                            // o que foi ouvido começar e ainda não acabar, e o número do script que ouviu
    size_t begun = 0;                                       // o último script que havia começado no aviso passado
    bool changed = false, carried = false;                  // `carried`: há corpo com pai, que anda junto com ele sem que ninguém mexa na cena
    std::optional<size_t> seen;                             // em que mudança da cena os corpos ficaram em dia
};

// ---- da cena para os corpos ----
// O chão. Segura por todos os lados o lugar fechado dos quatro, como o de `solido`; só por cima, o que fecha em cima e deixa algum lado aberto; e, como a peça diz, os terrenos dela. O fundo de paralaxe não segura.
void Physics::lay(Game& game) {
    std::vector<Ground> now;
    for (const Game::Ground& g : game.grounds()) {
        const auto p = game.scene().pieces.find(g.piece);
        if (p == game.scene().pieces.end()) continue;
        const Fields f{game, g.piece, p->second};
        f.check(Map);
        const Cells& b = g.bounds;
        const auto w = float(g.map->tiles.width), h = float(g.map->tiles.height);
        if (!b.empty() && (!within({g.at.x + float(b.x0) * w, g.at.y + float(b.y0) * h}) || !within({g.at.x + float(b.x1 + 1) * w, g.at.y + float(b.y1 + 1) * h}))) { f.wrong("lugar.em", "o mapa passa de um milhão de pontos do começo da cena, e não segura ninguém"); continue; }
        Ground one{g.piece, g.map, g.at, {.kind = Map}, {f.terrains("corpo.um_lado", *g.map), f.terrains("corpo.rampa", *g.map), f.terrains("corpo.rampa_esquerda", *g.map)}};
        one.want.friction = f.number("corpo.atrito", .5f), one.want.bounce = f.number("corpo.quique", 0), one.want.group = int(f.number("corpo.grupo", 0));
        one.want.meets = f.meets();
        now.push_back(std::move(one));
    }
    if (now == grounds) return;
    for (const auto& [lap, all] : ground) for (const Body b : all) world->remove(b), forget(b);
    ground.clear(), blocks.clear(), grounds = std::move(now);
    size_t ramps = 0;
    for (const Ground& g : grounds) {
        const TileMap& map = *g.map;
        constexpr unsigned Listed = 16;                     // além dos quatro lados de `TileRules::shut`
        const auto list_of = [&](int tile) {                // em qual das listas da peça está o terreno dele; 3 se em nenhuma
            const Terrain* t = map.terrain_of(tile);
            size_t list = 0;
            while (list < 3 && !std::any_of(g.terrains[list].begin(), g.terrains[list].end(), [&](const std::string& id) { return &map.terrains.at(id) == t; })) list++;
            return list;
        };
        const auto says = [&](int tile) { const size_t list = list_of(tile); return list == 3 ? unsigned(map.rules_of(tile).shut) : list == 0 ? Listed : 0u; };
        Blocks& all = blocks.emplace_back();
        all.solid = map.blocks(says, [](unsigned v) { return (v & 15) == 15; });
        all.shelf = map.blocks(says, [](unsigned v) { return (v & 15) != 15 && v & (1 | Listed); });  // o que fecha em cima, e não dos quatro lados, é uma plataforma, como o terreno que a peça diz
        for (const size_t list : {1, 2}) {
            if (g.terrains[list].empty()) continue;
            for (const Cells& c : map.blocks([&](int tile) { return list_of(tile) == list ? 1u : 0u; }, [](unsigned v) { return v == 1; })) for (int y = c.y0; y <= c.y1; y++) for (int x = c.x0; x <= c.x1; x++) {
                if (++ramps > MostRamps) { game.trouble(game.playing() + ": " + g.piece + ", mapa.arquivo: passou de " + std::to_string(MostRamps) + " azulejos de rampa, e os outros não seguram ninguém"); break; }
                all.ramps.push_back({x, y, list == 2});
            }
        }
        put(game, {int(blocks.size()) - 1, 0, 0});
    }
}
void Physics::put(Game& game, const Lap& lap) {
    const Ground& g = grounds[size_t(lap[0])];
    const Blocks& all = blocks[size_t(lap[0])];
    const Tileset& tiles = g.map->tiles;
    const Cells& area = g.map->area;
    const float w = float(tiles.width) / metre, h = float(tiles.height) / metre;
    const Vec2 origin{g.at.x / metre + float(lap[1]) * float(area.x1 - area.x0 + 1) * w, g.at.y / metre + float(lap[2]) * float(area.y1 - area.y0 + 1) * h};
    std::vector<Body>& bodies = ground[lap];
    const auto keep = [&](const std::vector<Body>& some, bool one_way) { for (const Body b : some) bodies.push_back(b), tags[b] = {g.piece, g.want.group, g.want.meets, one_way, false}; };
    try {
        Put2D like = g.want.put({});
        keep(add_blocks(*world, all.solid, tiles, metre, origin, like), false);
        like.one_way = true;
        keep(add_blocks(*world, all.shelf, tiles, metre, origin, like), true);
        like.one_way = false;
        for (const auto& [x, y, left] : all.ramps) like.at = {{origin.x + (float(x) + .5f) * w, origin.y + (float(y) + .5f) * h}}, keep({world->add(Shape2D::ramp({w, h}, left), like)}, false);
    } catch (const std::exception& e) { game.trouble(game.playing() + ": " + g.piece + ", mapa.arquivo: " + e.what()); }
}
// O mapa que dá a volta não tem fim, e quem anda nele não volta: o chão se repete onde há alguém que cai ou que anda, e sai de onde não há mais. A volta do começo fica sempre.
void Physics::turn(Game& game) {
    std::set<Lap> used;
    for (size_t n = 0; n < grounds.size(); n++) {
        const TileMap& map = *grounds[n].map;
        used.insert({int(n), 0, 0});
        if (map.area.empty() || (!map.loops_x && !map.loops_y)) continue;
        const float w = float(map.tiles.width) / metre, h = float(map.tiles.height) / metre;
        for (const auto& [id, o] : ones) {
            if (!o.body || (o.want.kind != Free && o.want.kind != Hero)) continue;
            const float size = std::max(o.want.w, o.want.h) / 2;
            const Vec2 speed = o.hero ? o.hero->speed() : world->speed(o.body);
            const auto reach = [&](bool loops, float at, float fast, float from, int cells, float cell, float room) {  // de que volta a que volta ela alcança
                const float span = float(cells) * cell, far = std::min(room, std::max(span, 1.f)) + size + std::fabs(fast) * Game::Step;  // e o que ela anda neste passo
                return loops ? std::array{int(std::floor((at - far - from) / span)), int(std::floor((at + far - from) / span))} : std::array{0, 0};
            };
            for (const float room : {Close, 2 * Close}) {
                const auto across = reach(map.loops_x, o.was.at.x, speed.x, grounds[n].at.x / metre + float(map.area.x0) * w, map.area.x1 - map.area.x0 + 1, w, room);
                const auto down = reach(map.loops_y, o.was.at.y, speed.y, grounds[n].at.y / metre + float(map.area.y0) * h, map.area.y1 - map.area.y0 + 1, h, room);
                for (int y = down[0]; y <= down[1]; y++) for (int x = across[0]; x <= across[1]; x++) if (const Lap lap{int(n), x, y}; room == Close || ground.contains(lap)) used.insert(lap);
            }
        }
    }
    for (auto i = ground.begin(); i != ground.end();) {
        if (used.contains(i->first)) { ++i; continue; }
        for (const Body b : i->second) world->remove(b), forget(b);
        i = ground.erase(i);
    }
    for (const Lap& lap : used) if (!ground.contains(lap)) put(game, lap);
}
// O que a peça pede. `times` é quantas vezes ela está maior, com os pais; `anchor` sai com o ponto da forma que fica no lugar da peça.
std::optional<Want> Physics::wanted(const Fields& f, Vec2 times, bool mirror, Vec2& anchor) const {
    Want w;
    if (!f.p.find("corpo.tipo")) return f.wrong("corpo.tipo", "falta: é parado, levado, solto ou personagem"), std::nullopt;
    const int kind = f.one_of("corpo.tipo", Kinds, 0);
    if (kind < 0) return {};
    w.kind = Kind(1 << kind);
    f.check(w.kind);
    const int form = w.kind == Hero ? Capsule : f.one_of("corpo.forma", Forms, Box);
    w.form = Form(std::max(form, 0));
    const Game::Figure figure = f.game.figure(f.id, f.p);
    Vec2 size = figure.size;
    anchor = figure.anchor;
    if (const Value* v = f.find("corpo.medida")) { if (const auto given = two(*v)) size = *given; else f.wrong("corpo.medida", "é uma lista de 2 números, [largura, altura]"); }
    if (!(size.x > 0) || !(size.y > 0)) return f.wrong("corpo.medida", "falta: sem imagem, não há de onde tirar o tamanho"), std::nullopt;
    w.w = size.x * times.x / metre, w.h = size.y * times.y / metre;
    const float w_least = std::min(size.x / metre, Least), h_least = std::min(size.y / metre, Least);
    if (w.h >= h_least) w.w = std::max(w.w, w_least); else if (w.w >= w_least) w.h = std::max(w.h, h_least);  // pequeno dos dois lados, é a peça que sumiu: fica sem corpo, e avisa
    if (!within({w.w * metre, w.h * metre})) return f.wrong("corpo.medida", "com a escala, passa de um milhão de pontos"), std::nullopt;
    w.left = w.form == Ramp && mirror != f.p.yes("imagem.espelhada");  // como a imagem aparece
    w.group = int(f.number("corpo.grupo", 0)), w.meets = f.meets();
    if (w.kind == Hero) return w;
    w.sensor = f.yes("corpo.sensor"), w.one_way = f.yes("corpo.um_lado");
    w.friction = f.number("corpo.atrito", .5f), w.bounce = f.number("corpo.quique", 0);
    if (w.kind == Free) w.drag = f.number("corpo.amortecimento", 0);
    return w;
}
void Physics::make(const Fields& f, One& o, const Place2D& at, Vec2 speed) {
    const Want& w = o.want;
    try {
        if (w.kind == Hero) {
            o.hero = std::make_unique<Character2D>(*world, at.at, slim(w), w.h, w.group, w.meets);
            o.hero->speed(speed), o.body = o.hero->body();
        } else {
            Put2D put = w.put(at);
            put.speed = speed;
            o.body = world->add(w.form == Box ? Shape2D::box({w.w, w.h}) : w.form == Ball ? Shape2D::ball(std::min(w.w, w.h) / 2) : w.form == Capsule ? Shape2D::capsule(slim(w), w.h) : Shape2D::ramp({w.w, w.h}, w.left), put);
        }
        tags[o.body] = tag(f.id, w);
    } catch (const std::exception& e) { f.wrong("corpo.tipo", std::string("não deu para fazer o corpo: ") + e.what()); }
}
void Physics::remove(One& o) {
    if (!o.body) return;
    forget(o.body);
    if (o.hero) o.hero.reset(); else world->remove(o.body);
    o.body = {};
}
// Põe os corpos em dia com a cena: os que nasceram, os que saíram e os que alguém mudou. Chamada também no meio de um script, quando ele pergunta de um
// corpo: a peça que ele acabou de criar já tem o dela.
void Physics::sync(Game& game) {
    if (seen == game.editor().changes()) return;
    seen = game.editor().changes();
    const Scene& scene = game.scene();
    for (auto i = ones.begin(); i != ones.end();) {
        const auto p = scene.pieces.find(i->first);
        if (p != scene.pieces.end() && has_part(p->second, "corpo.") && !p->second.find("mapa.arquivo")) ++i;
        else remove(i->second), i = ones.erase(i);
    }
    carried = false;
    for (const auto& [id, p] : scene.pieces) {
        if ((!has_part(p, "corpo.") && !has_part(p, "personagem.")) || p.find("mapa.arquivo")) continue;
        const Affine at = scene.place(id);
        carried |= !p.parent.empty();
        const auto old = ones.find(id);
        if (old != ones.end() && same(old->second.seen, at) && old->second.piece == p) continue;
        const Fields f{game, id, p};
        const Vec2 times{length(at.x), length(at.y)};
        const bool mirror = mirrored(at);
        Vec2 anchor;
        auto want = wanted(f, times, mirror, anchor);
        if (want && !within({at.at.x, at.at.y})) { f.wrong("lugar.em", "fica a mais de um milhão de pontos do começo da cena, e a peça fica sem corpo"), want.reset(); }
        if (!want) { if (old != ones.end()) remove(old->second), ones.erase(old); continue; }
        One& o = old == ones.end() ? ones[id] : old->second;
        if (old != ones.end() && std::fabs(want->w - o.want.w) < 1e-4f && std::fabs(want->h - o.want.h) < 1e-4f) want->w = o.want.w, want->h = o.want.h;  // girar muda a escala na última casa: não é outro corpo
        if (want->kind == Hero) o.jumps = int(f.number("personagem.pulos", 1));

        // O lugar e o giro do corpo, como a imagem aparece.
        const Vec3 side = mirror ? -at.x : at.x;
        const float own = float(p.number("lugar.giro")), turn = want->kind == Hero ? 0 : p.parent.empty() && !p.find("lugar.escala") ? own : std::atan2(side.y, side.x) * 180 / 3.14159265f;
        const Vec2 arm{(.5f - anchor.x) * want->w * (mirror ? -1.f : 1.f), (.5f - anchor.y) * want->h}, far = turned(arm, turn);
        const Place2D to{{at.at.x / metre + far.x, at.at.y / metre + far.y}, turn};
        const bool moved = old != ones.end() && !same(o.seen, at), shifted = old != ones.end() && (arm.x != o.arm.x || arm.y != o.arm.y);
        const Value *em = p.find("lugar.em"), *before = o.piece.find("lugar.em");
        const bool sent = !em || !before ? em != before : *em != *before;                       // alguém o pôs em outro lugar; sem isto, quem andou foi o pai, ou a imagem em volta do apoio
        o.piece = p;
        o.flip = p.parent.empty() || !mirrored(scene.place(p.parent)) ? 1.f : -1.f, o.spare = own - o.flip * turn, o.arm = arm, o.seen = at;
        if (o.hero && want->kind == Hero) {                 // segue como estava, e só quem o põe em outro lugar o para
            const Vec2 from = o.hero->at();
            const bool there = std::hypot(to.at.x - from.x, to.at.y - from.y) <= 1e-4f + 1e-6f * (std::fabs(to.at.x) + std::fabs(to.at.y));  // de metros a pontos e de volta, a última casa muda
            if (*want != o.want || !there) {
                const Body was = o.body;
                o.want = *want, o.was = {there ? from : to.at};
                try { o.hero->reshape(o.was.at, slim(o.want), o.want.h, o.want.group, o.want.meets); } catch (const std::exception& e) { f.wrong("corpo.tipo", std::string("não deu para fazer o corpo: ") + e.what()), remove(o); }
                if (o.hero && sent && !there) o.hero->at(to.at);
                if (o.hero && o.hero->body() != was) forget(was), o.body = o.hero->body(), tags[o.body] = tag(id, o.want);
            }
        } else if (old == ones.end() || *want != o.want) {
            const Vec2 speed = o.hero ? o.hero->speed() : o.want.kind == Free && o.body ? world->speed(o.body) : Vec2{};
            remove(o), o.want = *want, o.was = to;
            make(f, o, to, speed);
        } else if (moved || shifted) {
            if (!o.body) make(f, o, to, {});                // tinha saído do alcance, e alguém a trouxe de volta
            else if (const Vec2 from = world->place(o.body).at; o.want.kind == Driven && std::hypot(to.at.x - from.x, to.at.y - from.y) < Jump) world->drive(o.body, to);
            else world->place(o.body, to);
            o.was = to;
        }
        if (o.hero) {
            Skills& s = o.hero->skills;
            const Skills usual;
            s.speed = f.number("personagem.velocidade", usual.speed * metre) / metre, s.jump = f.number("personagem.pulo", usual.jump * metre) / metre, s.steep = f.number("personagem.inclinacao", usual.steep);
        }
    }
}

// ---- andar ----
// O script pede o pulo uma vez, e o botão fica apertado por ele até o alto: quem quer pulo que se corta no meio diz `pular(eu, false)`.
void Physics::walk(One& o, float seconds) {
    Character2D& hero = *o.hero;
    const Vec2 v = hero.speed();
    o.late = hero.grounded() ? hero.skills.late : o.late - seconds;
    if (hero.grounded()) o.left = o.jumps - 1;
    bool press = o.press, again = false;
    if (press && !hero.grounded() && o.left > 0 && !(o.late > 0 && v.y >= 0)) o.left--, hero.speed({v.x, -std::sqrt(2 * gravity * hero.skills.jump)});  // no ar
    else if (press && o.was_down) press = false, again = v.y >= 0;  // o botão ainda estava apertado: solta neste passo, e aperta no outro. Subindo, não há o que pular
    const bool down = press || (o.hold && !again);
    hero.step({.way = o.way, .jump = down, .drop = o.drop}, seconds);
    o.since = press ? 0 : o.since + seconds, o.was_down = down;
    if (o.hold && !again && o.since > hero.skills.early && (hero.grounded() || hero.speed().y >= 0)) o.hold = false;
    o.way = 0, o.drop = false, o.press = again;
}

// ---- dos corpos para a cena ----
void Physics::write(Game& game) {
    moves.clear();
    const Scene& scene = game.scene();
    for (auto& [id, o] : ones) {
        if (!o.body || (o.want.kind != Free && o.want.kind != Hero)) continue;
        const Place2D now = o.hero ? Place2D{o.hero->at()} : world->place(o.body);
        if (now.at.x == o.was.at.x && now.at.y == o.was.at.y && now.turn == o.was.turn) continue;
        const Vec2 far = turned(o.arm, now.turn);
        Vec2 at{(now.at.x - far.x) * metre, (now.at.y - far.y) * metre};
        if (const std::string& parent = scene.pieces.at(id).parent; !parent.empty()) {  // a cena guarda o lugar a partir do pai
            const Affine up = scene.place(parent);
            const float x = at.x - up.at.x, y = at.y - up.at.y, size = up.x.x * up.y.y - up.x.y * up.y.x;
            if (size == 0) continue;
            at = {(x * up.y.y - y * up.y.x) / size, (y * up.x.x - x * up.x.y) / size};
        }
        const double turn = double(o.flip * now.turn + o.spare);
        const bool turns = now.turn != o.was.turn;
        o.was = now;
        if (!within(at)) { remove(o), Fields{game, id, scene.pieces.at(id)}.wrong("lugar.em", "ela saiu do alcance da cena, que é de um milhão de pontos, e ficou sem corpo"); continue; }
        o.piece.fields.insert_or_assign("lugar.em", Value::Numbers{double(at.x), double(at.y)});
        if (turns) o.piece.fields.insert_or_assign("lugar.giro", std::fabs(turn) > 36000 ? std::fmod(turn, 360) : turn);
        moves.push_back({&o, &id});
    }
    if (moves.empty()) return;
    if (const Answer a = game.editor().run("fisica", {}); !a.ok) game.trouble(game.playing() + ": " + a.said);
    const Scene& after = game.scene();
    for (const Move& m : moves) m.one->seen = after.place(*m.id);
    if (carried && !moves.empty()) seen.reset(); else seen = game.editor().changes();
}
void Physics::notice(Game& game) {
    for (const Touch& t : world->touches()) {
        const auto a = tags.find(t.a), b = tags.find(t.b);
        if (!t.sensor && ((a != tags.end() && a->second.hero) || (b != tags.end() && b->second.hero))) continue;
        const Pair one = t.sensor || t.a < t.b ? Pair{t.a, t.b, t.sensor} : Pair{t.b, t.a, false};
        if (!t.began) changed |= touching.erase(one) > 0;
        else if (a != tags.end() && b != tags.end()) changed |= touching.insert(one).second;
    }
    std::set<Pair> now;
    for (const auto& [id, o] : ones) {
        if (!o.hero) continue;
        for (const Body b : world->touching(Shape2D::capsule(slim(o.want) + Near, o.want.h + 2 * Near), {o.hero->at()}, o.want.meets)) {
            const auto t = tags.find(b);
            if (b == o.body || t == tags.end() || !(t->second.meets >> o.want.group & 1) || (t->second.one_way && o.hero->ground() != b)) continue;  // a de um lado só conta para quem pisa nela
            now.insert(o.body < b ? Pair{o.body, b, false} : Pair{b, o.body, false});
        }
    }
    if (now != near) near = std::move(now), changed = true;
    if (!std::exchange(changed, false) && begun == game.begun()) return;  // o script que começou depois ainda não ouviu quem já encostava
    begun = game.begun();
    const auto hears = [&](const std::string& id) { const auto p = game.scene().pieces.find(id); return p != game.scene().pieces.end() && !p->second.text("script.arquivo").empty(); };
    std::set<Told> all;                                     // por peça: passar de um pedaço do mapa para o outro não é largar o mapa
    for (const auto* set : {&touching, &near}) for (const auto& [a, b, sensor] : *set) {
        const std::string &first = tags.at(a).piece, &second = tags.at(b).piece;
        if (first == second) continue;
        if (hears(first)) all.insert({first, second, sensor});
        if (!sensor && hears(second)) all.insert({second, first, false});
    }
    // Cada aviso pode mudar a cena, e até o script de quem ia ouvir o próximo: pergunta-se na hora de entregar. Ouve o fim só quem ouviu o começo, e o script que
    // começou depois ouve o começo de tudo o que encosta: o que os avisos daqui mudarem fica para o passo que vem.
    std::vector<std::pair<Told, size_t>> gone;
    for (auto i = told.begin(); i != told.end();) if (all.contains(i->first) && game.hearer(std::get<0>(i->first)) == i->second) ++i; else gone.push_back(*i), i = told.erase(i);
    std::vector<Told> come;
    for (const Told& t : all) if (!told.contains(t)) come.push_back(t);
    for (const auto& [t, number] : gone) if (const auto& [who, other, inside] = t; game.hearer(who) == number) game.send(who, inside ? "saiu" : "largou", {other});
    for (const Told& t : come) {
        size_t number = game.send(std::get<0>(t), std::get<2>(t) ? "entrou" : "encostou", {std::get<1>(t)});
        if (!number) number = game.hearer(std::get<0>(t));  // o script que parou num erro não ouve mais nada, e não se insiste
        if (number) told[t] = number; else changed = true;  // ainda não há quem ouça: tenta de novo no passo que vem
    }
}

// ---- o que os scripts ganham ----
void Physics::offer(Game& game, std::vector<ScriptFunction>& list) {
    for (const Known& k : fields()) game.editor().teach(k.rule);
    game.editor().teach(Gravity);
    using Does = std::function<ScriptReply(One&, const Arguments&)>;
    const auto no = [](const std::string& why) { return ScriptReply{std::nullopt, why}; };
    const auto add = [&](const char* name, const char* about, std::vector<Rule> with, const char* gives, bool hero, Does does) {
        with.insert(with.begin(), Rule{"peca", "a peça", Rule::OnePiece});
        list.push_back({name, about, std::move(with), gives, [this, &game, no, hero, does = std::move(does)](const Arguments& given) {
            const std::string& id = *given.find("peca")->second.as<std::string>();
            if (world) sync(game);
            const auto i = ones.find(id);
            if (i == ones.end() || !i->second.body) return no("peca: " + id + " não tem corpo: é o corpo.tipo que dá um");
            if (hero && !i->second.hero) return no("peca: " + id + " não é personagem: é preciso corpo.tipo = \"personagem\"");
            return does(i->second, given);
        }});
    };
    const auto vector = [](const Arguments& with, const char* name) { return two(with.find(name)->second); };
    const auto gives = [](Value v) { return ScriptReply{std::move(v), ""}; };
    const auto pair = [this](Vec2 v) { return Value(Value::Numbers{double(v.x * metre), double(v.y * metre)}); };
    const std::string Two = ": são dois números, como {1, -2}";

    add("andar", "Faz o personagem andar neste passo.", {{"lado", "de -1, para a esquerda, a 1", Rule::Number, -1, 1}}, "", true, [](One& o, const Arguments& with) { o.way = float(*with.find("lado")->second.as<double>()); return ScriptReply{}; });
    add("pular", "Faz o personagem pular, se ele pode. Chame uma vez a cada pulo.", {{"segura", "false corta a subida do pulo que já começou", Rule::Yes, 0, 0, false}}, "", true, [](One& o, const Arguments& with) {
        const auto keeps = with.find("segura");
        o.hold = keeps == with.end() || *keeps->second.as<bool>(), o.press |= o.hold;
        return ScriptReply{};
    });
    add("descer", "Faz o personagem descer da plataforma de um lado só em que está.", {}, "", true, [](One& o, const Arguments&) { o.drop = true; return ScriptReply{}; });
    add("arrancar", "Dá um arranco no personagem: por esse tempo ele vai nessa velocidade, sem cair.", {{"velocidade", "{x, y}, em pontos por segundo", Rule::Any}, {"segundos", "quanto dura", Rule::Number, 0, 60}}, "", true, [=, this](One& o, const Arguments& with) {
        const auto v = vector(with, "velocidade");
        if (!v) return no("velocidade" + Two);
        o.hero->dash({v->x / metre, v->y / metre}, float(*with.find("segundos")->second.as<double>()));
        return ScriptReply{};
    });
    add("voar", "Neste passo o personagem vai nessa velocidade, sem peso: escada, água, voo. Chame a cada passo.", {{"velocidade", "{x, y}, em pontos por segundo", Rule::Any}}, "", true, [=, this](One& o, const Arguments& with) {
        const auto v = vector(with, "velocidade");
        if (!v) return no("velocidade" + Two);
        o.hero->dash({v->x / metre, v->y / metre}, Game::Step);  // um arranco que dura o passo
        return ScriptReply{};
    });
    add("no_chao", "Diz se o personagem está pisando em alguma coisa.", {}, "sim ou não", true, [=](One& o, const Arguments&) { return gives(o.hero->grounded()); });
    add("na_parede", "Diz se o personagem empurra uma parede.", {}, "-1 à esquerda, 1 à direita, 0 nenhuma", true, [=](One& o, const Arguments&) { return gives(o.hero->wall()); });
    add("pisa", "Diz em que peça o personagem pisa.", {}, "o número dela, ou nada", true, [=, this](One& o, const Arguments&) { const auto t = tags.find(o.hero->ground()); return t == tags.end() ? ScriptReply{} : gives(t->second.piece); });
    add("velocidade", "Diz a velocidade de uma peça com corpo.", {}, "{x, y}, em pontos por segundo", false, [=, this](One& o, const Arguments&) { return gives(pair(o.hero ? o.hero->speed() : world->speed(o.body))); });
    add("lancar", "Dá uma velocidade a uma peça solta ou a um personagem, no lugar da que ela tinha.", {{"velocidade", "{x, y}, em pontos por segundo", Rule::Any}}, "", false, [=, this](One& o, const Arguments& with) {
        const auto v = vector(with, "velocidade");
        if (!v) return no("velocidade" + Two);
        const Vec2 metres{v->x / metre, v->y / metre};
        if (o.hero) o.hero->speed(metres);
        else if (o.want.kind == Free) world->speed(o.body, metres);
        else return no("peca: só a solta e o personagem se lançam");
        return ScriptReply{};
    });
    add("empurrar", "Dá uma pancada numa peça solta: a pesada sai mais devagar.", {{"impulso", "{x, y}, em quilos vezes pontos por segundo", Rule::Any, -1e9, 1e9}}, "", false, [=, this](One& o, const Arguments& with) {
        const auto v = vector(with, "impulso");
        if (!v) return no("impulso" + Two);
        if (o.want.kind != Free) return no(o.hero ? "peca: é um personagem: use lancar ou arrancar" : "peca: só a solta se empurra");
        world->push(o.body, {v->x / metre, v->y / metre});
        return ScriptReply{};
    });
    add("encostadas", "Diz as peças que encostam nesta; de um sensor, as que estão nele.", {}, "a lista dos números", false, [=, this, &game](One& o, const Arguments&) {
        const std::string& id = tags.at(o.body).piece;
        std::set<std::string> who;
        for (const auto* set : {&touching, &near}) for (const auto& [a, b, sensor] : *set) {
            const auto first = tags.find(a), second = tags.find(b);  // um dos dois pode ter saído neste passo
            if (first == tags.end() || second == tags.end() || first->second.piece == second->second.piece) continue;
            if (first->second.piece == id) who.insert(second->second.piece); else if (second->second.piece == id) who.insert(first->second.piece);
        }
        return gives(Value::Texts(who.begin(), who.end()));
    });
    const auto ray = [&](const char* name, const char* about, const char* what, std::function<Value(const Hit2D&)> answer) {
        list.push_back({name, about, {{"de", "de onde sai, {x, y} na cena. O corpo em que ele começa não conta", Rule::Any}, {"por", "para onde vai, e até onde: {x, y}", Rule::Any}}, what, [=, this, &game](const Arguments& with) {
            const auto from = vector(with, "de"), way = vector(with, "por");
            if (!from || !way) return no((from ? "por" : "de") + Two);
            if (!world) return ScriptReply{};
            sync(game);
            const auto hit = world->ray({from->x / metre, from->y / metre}, {way->x / metre, way->y / metre});
            return hit && tags.contains(hit->body) ? gives(answer(*hit)) : ScriptReply{};
        }});
    };
    ray("raio", "Procura a primeira peça com corpo num segmento de reta. Não vê sensor.", "o número dela, ou nada", [this](const Hit2D& hit) { return Value(tags.at(hit.body).piece); });
    ray("raio_ate", "Diz onde o mesmo raio bate.", "{x, y, distância}, em pontos, ou nada", [this](const Hit2D& hit) { return Value(Value::Numbers{double(hit.at.x * metre), double(hit.at.y * metre), double(hit.far * metre)}); });
}
}  // namespace

std::unique_ptr<Module> physics() { return std::make_unique<Physics>(); }
}  // namespace atelie
