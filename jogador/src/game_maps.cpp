// SPDX-License-Identifier: MIT
#include "atelie/game_maps.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

#include "atelie/data.h"
#include "atelie/map_tree.h"

namespace atelie {
static const std::string* text(const Arguments& with, const char* name) { const auto i = with.find(name); return i == with.end() ? nullptr : i->second.as<std::string>(); }
static std::optional<std::array<double, 2>> two(const Value& v) { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 2 ? std::optional(std::array{(*n)[0], (*n)[1]}) : std::nullopt; }
static std::optional<std::array<int, 2>> cell(const Value& v) {
    const auto n = two(v);
    if (!n || (*n)[0] != std::floor((*n)[0]) || (*n)[1] != std::floor((*n)[1]) || std::fabs((*n)[0]) > MapReach || std::fabs((*n)[1]) > MapReach) return {};
    return std::array{int((*n)[0]), int((*n)[1])};
}
static Value pair(double x, double y) { return Value(Value::Numbers{x, y}); }

// ---- o mapa de agora ----
const Game::Ground* GameMaps::ground() {
    if (std::exchange(looked, true)) return held ? &*held : nullptr;
    const auto& all = game->grounds();
    std::string limit;
    for (const auto& [id, p] : game->scene().pieces) if (const std::string l = p.text("camera.limite"); !l.empty()) { limit = l; break; }
    const auto named = std::find_if(all.begin(), all.end(), [&](const Game::Ground& g) { return g.piece == limit; });
    held = named != all.end() ? std::optional(*named) : all.empty() ? std::nullopt : std::optional(all.front());
    return held ? &*held : nullptr;
}
std::string GameMaps::file() {
    const Game::Ground* g = ground();
    const auto p = g ? game->scene().pieces.find(g->piece) : game->scene().pieces.end();
    return p == game->scene().pieces.end() ? "" : p->second.text("mapa.arquivo");
}

// ---- da grade para os pontos, e de volta ----
std::string GameMaps::traveller(const std::string& asked) const {
    if (!asked.empty()) return asked;
    for (const auto& [id, p] : game->scene().pieces) if (const std::string who = p.text("camera.segue"); !who.empty()) return who;
    return "heroi";
}
std::array<double, 4> GameMaps::body(const std::string& piece) const {
    const Piece& p = game->scene().pieces.at(piece);
    const Affine at = game->scene().place(piece);
    const Game::Figure f = game->figure(piece, p);
    std::array<double, 2> size{double(f.size.x), double(f.size.y)};
    const Value *v = p.find("corpo.medida"), *own = p.find("evento.tamanho");
    if (const auto n = v ? two(*v) : std::nullopt) size = *n;  // onde há corpo, quem pisa é ele
    else if (const auto area = own ? two(*own) : std::nullopt) return {0, (*area)[1] / 2, (*area)[0], (*area)[1]};  // e este é em volta do lugar da peça, sem escala
    size[0] *= double(length(at.x)), size[1] *= double(length(at.y));
    return {(.5 - double(f.anchor.x)) * size[0], (1 - double(f.anchor.y)) * size[1], size[0], size[1]};
}
std::array<int, 2> GameMaps::cell_at(double x, double y) {
    const Game::Ground* g = ground();
    const auto one = [](double v, int size) { return int(std::clamp(std::floor(v / size), double(-MapReach), double(MapReach - 1))); };
    return {one(x - double(g->at.x), g->map->tiles.width), one(y - double(g->at.y), g->map->tiles.height)};
}
std::array<int, 2> GameMaps::cell_of(const std::string& piece) {
    const auto b = body(piece);
    const Vec3 at = game->scene().place(piece).at;
    return cell_at(double(at.x) + b[0], double(at.y) + b[1] - std::min(1., b[3] / 2));  // um ponto acima da sola: no chão, é o lugar de cima dele
}
Value GameMaps::spot(std::array<int, 2> c, const std::string& piece) {
    const Game::Ground* g = ground();
    const double w = g->map->tiles.width, h = g->map->tiles.height, x = double(g->at.x) + (c[0] + .5) * w, top = double(g->at.y) + c[1] * h;
    if (piece.empty()) return pair(x, top + h / 2);
    const auto b = body(piece);
    return pair(x - b[0], top + h - b[1]);
}

// ---- para quem move peças sem física ----
bool GameMaps::lets(const Area& from, const Area& to) {
    const Game::Ground* g = ground();
    if (!g || from.width <= 0) return true;
    const TileMap& m = *g->map;
    constexpr float In = .01f;                              // a beira de quem encosta ainda é do lugar dele
    const bool across = to.x != from.x, more = across ? to.x > from.x : to.y > from.y;
    const auto front = [&](const Area& a) { const auto c = cell_at(double(a.x + (more ? a.width - In : 0)), double(a.y + (more ? a.height - In : 0))); return c[across ? 0 : 1]; };
    const auto first = cell_at(double(from.x), double(from.y)), last = cell_at(double(from.x + from.width - In), double(from.y + from.height - In));
    const auto out = [&](int x, int y) { return m.wrap(x, y), !m.area.empty() && !m.area.has(x, y); };  // quem já está fora do mapa volta para ele
    const auto go = [&](int x, int y, int to_x, int to_y) { return out(x, y) || m.can_go(x, y, to_x, to_y); };
    const int step = more ? 1 : -1, side = across ? 1 : 0;
    for (int at = front(from), end = front(to); at != end; at += step) for (int i = first[size_t(side)]; i <= last[size_t(side)]; i++) {
        if (across ? !go(at, i, at + step, i) : !go(i, at, i, at + step)) return false;
        const int x = across ? at + step : i, y = across ? i : at + step, x2 = across ? x : x + 1, y2 = across ? y + 1 : y;
        if (i < last[size_t(side)] && !out(x2, y2) && !go(x, y, x2, y2)) return false;  // nem entra com um pé de cada lado de uma beira fechada
    }
    return true;
}
bool GameMaps::over_counter(const std::string& who, const std::string& other, int side) {
    const TileMap* m = here();
    if (!m || side < 0 || !game->scene().pieces.contains(who) || !game->scene().pieces.contains(other)) return false;
    constexpr int Step[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    const auto from = cell_of(who);
    auto there = cell_of(other);
    m->wrap(there[0], there[1]);
    return m->here(from[0] + Step[side][0], from[1] + Step[side][1]).counter && m->ahead(from[0], from[1], side) == there;
}

// ---- a viagem ----
std::string GameMaps::go(Trip t) {
    if (leaving) return "";                                 // a cena já vai trocar: o pedido de quem está saindo não vale
    const auto there = [&](const std::string& file) { std::error_code none; return game->inside(file) && std::filesystem::is_regular_file(game->path(file), none); };
    const Game::Ground* g = ground();
    const std::string map = file();
    if (!t.map.empty() && !there(t.map)) return "mapa: não há o arquivo " + t.map;
    if (t.scene.empty() && !t.map.empty() && t.map != map) if (const std::string own = scene_of_map(t.map); !own.empty() && there(own)) t.scene = own;
    if (!t.scene.empty() && !there(t.scene)) return "cena: não há o arquivo " + t.scene;
    if (!t.side.empty() && side_named(t.side) < 0) return "olha: é cima, direita, baixo ou esquerda, e não " + t.side;
    if (t.at && !t.at->as<std::string>() && !two(*t.at)) return "em: é uma peça, ou {x, y}, em pontos";
    if (!(t.seconds >= 0 && t.seconds <= 60)) return "segundos: vai de 0 a 60";
    if (t.scene == game->playing() && !t.again) t.scene.clear();
    if (t.scene.empty()) {
        if ((!t.map.empty() || t.cell) && !g) return "a cena não tem peça com mapa.arquivo";
        if (const std::string who = traveller(t.who); (t.cell || t.at) && !game->scene().pieces.contains(who)) return "quem: não há peça " + who;
    }
    const bool dark = trip.has_value();                     // mudou de destino no caminho: o escuro continua de onde está, e clareia também para quem pediu sem ele
    if (dark) t.seconds = std::max(t.seconds, trip->seconds);
    trip = std::move(t), game->still = true;
    if (!dark) { left = trip->seconds > 0 ? trip->seconds + 2 * double(Game::Step) : 0; if (left > 0) veil(1, trip->seconds); }
    return "";
}
void GameMaps::veil(double much, double seconds, int after, const Value::Numbers* color) {
    const auto f = known.find("escurecer");
    if (f == known.end()) return;
    Arguments with{{"quanto", much}, {"segundos", seconds}};
    if (after) with.emplace("depois", after);
    if (color) with.emplace("cor", Value(Value::Numbers(color->begin(), color->begin() + 3)));
    const ScriptReply r = f->second(with);
    veiled = r.gives && r.gives->as<double>() ? int(*r.gives->as<double>()) : 0;
}
void GameMaps::wait() { alone = Alone, heard = effects.veils; }
void GameMaps::clear_alone(double seconds) {
    if (alone <= 0) return;
    if (effects.veils != heard || (!effects.effects.veil_moving() && effects.effects.cover()[3] < 1)) { alone = 0; return; }  // alguém já cuida disso, ou não há o que clarear
    if (effects.effects.veil_moving() || (busy && busy())) return;
    if ((alone -= seconds) <= 1e-6) alone = 0, veil(0, Trip{}.seconds);
}
void GameMaps::arrive(Game& g) {
    const Trip t = *std::exchange(trip, {});
    g.still = false, leaving = false, inside = nullptr;
    const std::string who = traveller(t.who);
    const auto wrong = [&](const std::string& why) { g.trouble(g.playing() + ": ir: " + why); };
    looked = false;
    if (const Game::Ground* at = ground(); !t.map.empty()) {
        if (!at) wrong("a cena não tem peça com mapa.arquivo");
        else if (const std::string piece = at->piece; file() != t.map) {
            if (!g.tilemap(t.map)) return wrong("não deu para abrir " + t.map + (t.scene.empty() ? ", e tudo fica como estava" : ", e a cena fica com o mapa dela"));  // o motivo já está nos avisos
            else if (const Answer a = g.editor().run("mudar", {{"peca", piece}, {"campo", "mapa.arquivo"}, {"valor", t.map}}); !a.ok) wrong(a.said);
            g.lay_floors(), looked = false;
        }
    }
    const auto p = g.scene().pieces.find(who);
    if (t.cell || t.at) {
        std::optional<Value> to;
        if (p == g.scene().pieces.end()) wrong("não há peça " + who);
        else if (t.cell) { if (ground()) to = spot(*t.cell, who); else wrong("a cena não tem peça com mapa.arquivo"); }
        else if (const auto* other = t.at->as<std::string>(); !other) to = t.at;
        else if (g.scene().pieces.contains(*other)) { const Vec3 at = g.scene().place(*other).at; to = pair(double(at.x), double(at.y)); }
        else wrong("não há peça " + *other);
        if (const std::string& parent = p == g.scene().pieces.end() ? std::string() : p->second.parent; to && !parent.empty()) {  // a cena guarda o lugar a partir da peça que a leva
            const Affine up = g.scene().place(parent);
            const auto at = *two(*to);
            const double x = at[0] - double(up.at.x), y = at[1] - double(up.at.y), ax = double(up.x.x), ay = double(up.x.y), bx = double(up.y.x), by = double(up.y.y), size = ax * by - ay * bx;
            if (size == 0) to.reset(), wrong(who + " fica dentro de uma peça sem tamanho"); else to = pair((x * by - y * bx) / size, (y * ax - x * ay) / size);
        }
        if (to) if (const Answer a = g.editor().run("mover", {{"peca", who}, {"em", *to}}); !a.ok) wrong(a.said);
    }
    if (const TileMap* m = here(); m && g.scene().pieces.contains(who)) { const auto c = cell_of(who); inside = m->passage_at(c[0], c[1]), walker = who; }
    news = std::vector<Value>{Value(who), Value(t.side), Value(file())};
    if (landed) landed(who, t.side);
}
void GameMaps::open(Game& g) {
    looked = false, news.reset(), alone = 0;
    const auto color = std::exchange(dark, {});
    if (!trip) { inside = nullptr; return; }
    if (trip->scene != g.playing()) { trip.reset(), leaving = false, g.still = false; return; }  // outro pediu outra cena no mesmo passo: o lugar não é desta
    const double seconds = trip->seconds;
    arrive(g);
    if (seconds > 0) veil(1, 0), veil(0, seconds, veiled);   // abre escura, e clareia
    else if (color) veil(1, 0, 0, &*color), wait();         // quem sai com a tela coberta chega com ela coberta: clareia quem a escureceu
}
void GameMaps::before(Game& g, float) {
    looked = false;
    if (news) g.tell("chegou", *std::exchange(news, {}));   // na cena nova, depois do começo de todos
    if (inside) { const TileMap* m = here(); if (!m || !g.scene().pieces.contains(walker)) inside = nullptr; else if (const auto c = cell_of(walker); m->passage_at(c[0], c[1]) != inside) inside = nullptr; }
}
void GameMaps::step(Game& g, float seconds) {
    if (!trip) return clear_alone(double(seconds));
    if (leaving) {                                          // a cena não abriu, e o aviso já diz por quê: a de antes continua, e volta a clarear
        const double back = trip->seconds;
        trip.reset(), leaving = false, g.still = false, dark.reset();
        if (back > 0) veil(0, back); else wait();
        return;
    }
    if ((left -= double(seconds)) > 1e-6) return;
    if (!trip->scene.empty()) {
        if (const auto& now = effects.effects.cover(); trip->seconds <= 0 && now[3] >= 1) dark = now;
        leaving = true, g.go(trip->scene);
        return;
    }
    const double back = trip->seconds;
    const bool other = !trip->map.empty();                  // só mudar de lugar não mexe no escuro, que é de quem conta a cena
    arrive(g);
    if (back > 0) alone = 0, veil(0, back); else if (other) wait();
}

// ---- o que os scripts ganham ----
void GameMaps::offer(Game& g, std::vector<ScriptFunction>& list) {
    game = &g, looked = false;
    if (std::exchange(of, g.opened()) != g.opened()) trip.reset(), leaving = false, g.still = false, inside = nullptr, news.reset(), dark.reset(), alone = 0;
    known.clear();
    for (const ScriptFunction& f : list) if (f.name == "escurecer" || f.name == "sortear") known.emplace(f.name, f.run);
    for (ScriptFunction& f : map_questions([this] { return here(); })) list.push_back(std::move(f));

    const auto no = [](const std::string& why) { return ScriptReply{std::nullopt, why}; };
    const Rule who{"quem", "a peça; sem isto, quem a câmera segue", Rule::Text, 1, 80, false};
    // A peça de que se fala, já conferida, ou por que não dá.
    const auto piece = [this](const Arguments& with, std::string& wrong) {
        const auto* asked = text(with, "quem");
        const std::string id = traveller(asked ? *asked : "");
        if (!game->scene().pieces.contains(id)) wrong = "não há peça " + id;
        return id;
    };
    const std::string NoMap = "a cena não tem peça com mapa.arquivo";

    list.push_back({"ir", "Leva quem joga a outro mapa, a outra cena ou a outro lugar, com a tela que escurece e clareia. Quando chega, os scripts ouvem chegou(quem, olha, mapa).",
                    {{"mapa", "o mapa, como \"mapas/vila.mapa.toml\"; vazio, ou sem ele, o de agora", Rule::Text, 0, 1000, false}, {"lugar", "onde se chega na grade: {x, y}", Rule::Any, -MapReach, MapReach - 1, false}, {"olha", "para que lado se chega olhando: cima, direita, baixo ou esquerda", Rule::Text, 0, 20, false},
                     {"cena", "a cena; sem ela, a de mesmo nome do mapa, ou a de agora", Rule::Text, 0, 1000, false}, {"em", "em vez de lugar: uma peça da cena, ou {x, y}, em pontos", Rule::Any, -1e6, 1e6, false}, {"quem", who.about, Rule::Text, 1, 80, false},
                     {"segundos", "quanto a tela leva para escurecer, e para clarear; sem isto, 0.3. 0 troca já", Rule::Number, 0, 60, false}}, "",
                    [this, no](const Arguments& with) {
                        Trip t;
                        if (const auto* v = text(with, "mapa")) t.map = *v;
                        if (const auto* v = text(with, "cena")) t.scene = *v;
                        if (const auto* v = text(with, "olha")) t.side = *v;
                        if (const auto* v = text(with, "quem")) t.who = *v;
                        if (const auto v = with.find("segundos"); v != with.end()) t.seconds = *v->second.as<double>();
                        if (const auto v = with.find("lugar"); v != with.end()) if (t.cell = cell(v->second); !t.cell) return no("lugar: é {x, y}, um lugar na grade, com números inteiros");
                        if (const auto v = with.find("em"); v != with.end()) t.at = v->second;
                        if (t.cell && t.at) return no("é lugar ou em, e não os dois");
                        return no(go(std::move(t)));
                    }});
    list.push_back({"atravessar", "Se a peça está numa passagem do mapa, vai aonde ela leva. Quem acabou de chegar numa só a usa depois de sair dela.", {who}, "sim, se foi",
                    [this, no, piece](const Arguments& with) {
                        std::string wrong;
                        const std::string id = piece(with, wrong);
                        if (!wrong.empty()) return no("quem: " + wrong);
                        const TileMap* m = here();
                        if (!m || trip) return ScriptReply{Value(false), ""};
                        const auto c = cell_of(id);
                        const Passage* p = m->passage_at(c[0], c[1]);
                        if (!p || p == inside) return ScriptReply{Value(false), ""};
                        Trip t;
                        t.map = p->to, t.cell = std::array{p->x, p->y};
                        if (const auto* asked = text(with, "quem")) t.who = *asked;  // sem ele, do outro lado é quem a câmera de lá segue
                        if (p->facing >= 0) t.side = SideNames[p->facing];
                        const std::string why = go(std::move(t));
                        return why.empty() ? ScriptReply{Value(true), ""} : no(why);
                    }});
    ScriptFunction where{"onde", "Diz em que cena, mapa e lugar a peça está: é o que se guarda na partida e se devolve a ir.", {who}, "uma tabela, com cena, mapa e lugar; sem mapa, com cena e em",
                         [this, no, piece](const Arguments& with) {
                             std::string wrong;
                             const std::string id = piece(with, wrong);
                             if (!wrong.empty()) return no("quem: " + wrong);
                             const auto list_of = [](auto x, auto y) { Data d{.table = true}; d.put(1LL, Data{x}), d.put(2LL, Data{y}); return d; };
                             Data all{.table = true};
                             all.put("cena", Data{game->playing()});
                             if (const Game::Ground* at = ground()) {
                                 auto c = cell_of(id);
                                 at->map->wrap(c[0], c[1]);
                                 all.put("mapa", Data{file()}), all.put("lugar", list_of(static_cast<long long>(c[0]), static_cast<long long>(c[1])));
                             } else { const Vec3 p = game->scene().place(id).at; all.put("em", list_of(double(p.x), double(p.y))); }
                             std::string made = write_data(all, "onde", wrong);
                             return wrong.empty() ? ScriptReply{Value(std::move(made)), ""} : no(wrong);
                         }};
    where.gives_table = true;
    list.push_back(std::move(where));
    list.push_back({"lugar_de", "Diz em que lugar da grade uma peça pisa, ou que lugar é um ponto da cena.", {{"de", "a peça, ou {x, y}, em pontos", Rule::Any, -1e9, 1e9}}, "{x, y}, para as perguntas ao mapa",
                    [this, no, NoMap](const Arguments& with) {
                        const Value& v = with.find("de")->second;
                        const auto* id = v.as<std::string>();
                        const auto at = two(v);
                        if (!id && !at) return no("de: é uma peça, ou {x, y}, em pontos");
                        if (id && !game->scene().pieces.contains(*id)) return no("de: não há peça " + *id);
                        if (!ground()) return no(NoMap);
                        const auto c = id ? cell_of(*id) : cell_at((*at)[0], (*at)[1]);
                        return ScriptReply{pair(c[0], c[1]), ""};
                    }});
    list.push_back({"ponto_de", "Diz onde fica, na cena, um lugar da grade.", {{"lugar", "{x, y}", Rule::Any, -MapReach, MapReach - 1}, {"quem", "a peça que vai pisar nele; sem isto, o meio do azulejo", Rule::Text, 1, 80, false}}, "{x, y}, em pontos: com quem, é o que se dá a mover",
                    [this, no, NoMap](const Arguments& with) {
                        const auto c = cell(with.find("lugar")->second);
                        const auto* id = text(with, "quem");
                        if (!c) return no("lugar: é {x, y}, um lugar na grade, com números inteiros");
                        if (id && !game->scene().pieces.contains(*id)) return no("quem: não há peça " + *id);
                        return ground() ? ScriptReply{spot(*c, id ? *id : ""), ""} : no(NoMap);
                    }});
    list.push_back({"encontrar", "Sorteia quem aparece numa região do mapa: o nome que está duas vezes na lista dela sai o dobro.", {{"regiao", "o número da região", Rule::Whole, 1, MostZone}, {"sorteio", "o nome do sorteio; sem isto, \"encontros\"", Rule::Text, 0, 80, false}}, "o nome, ou nada se ali não aparece ninguém",
                    [this, no, NoMap](const Arguments& with) {
                        const TileMap* m = here();
                        if (!m) return no(NoMap);
                        const auto zone = m->zones.find(int(*with.find("regiao")->second.as<double>()));
                        if (zone == m->zones.end() || zone->second.encounters.empty()) return ScriptReply{};
                        const auto draw = known.find("sortear");
                        if (draw == known.end()) return no("este jogo não traz os sorteios");
                        const auto& names = zone->second.encounters;
                        const auto* stream = text(with, "sorteio");
                        const ScriptReply r = draw->second({{"de", 1.}, {"ate", double(names.size())}, {"sorteio", stream ? *stream : std::string("encontros")}});
                        return r.gives ? ScriptReply{Value(names[size_t(*r.gives->as<double>()) - 1]), ""} : no(r.wrong);
                    }});
}
}  // namespace atelie
