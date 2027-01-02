// SPDX-License-Identifier: MIT
#include "atelie/game_events.h"

#include <algorithm>
#include <cmath>

namespace atelie {
static const std::vector<Rule>& fields() {
    static const std::vector<Rule> all{{"evento.nome", "o nome do arquivo em eventos/, sem o fim", Rule::Text, 1, 200}, {"evento.alcance", "a quantos metros se age; sem isto, 1", Rule::Number, 0, 100}, {"evento.tamanho", "[largura, altura] em pontos, para a peça sem imagem", Rule::Any, 0, 1e6}};
    return all;
}
constexpr float Feet = .45f, Body = .8f;                    // de quem anda, quanto da altura pisa no chão, e quanto é corpo
static bool overlap(const Area& a, const Area& b) { return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height; }
static Area grow(const Area& a, float by) { return {a.x - by, a.y - by, a.width + 2 * by, a.height + 2 * by}; }
static Vec2 way(std::string_view side) { return side == "cima" ? Vec2{0, -1} : side == "baixo" ? Vec2{0, 1} : side == "esquerda" ? Vec2{-1, 0} : Vec2{1, 0}; }
static std::string side_of(Vec2 v) { return std::fabs(v.x) > std::fabs(v.y) ? v.x < 0 ? "esquerda" : "direita" : v.y < 0 ? "cima" : "baixo"; }

GameEvents::GameEvents(GameScreens& all, Match& chances, SaveMore& more, GameMaps& places) : story(tales, chances, *this), talk(all), match(chances), screens(all), maps(places) {
    maps.landed = [this](const std::string& who, const std::string& side) { landed(who, side); };
    maps.busy = [this] { return mover && story.holder() == mover; };
    all.first = [this, next = std::move(all.first)](Game& g, const ScreenEvent& e) {
        if (const GameScreen* s = lent == e.screen ? screens.screens.find(lent) : nullptr; s && Value(e.control) == s->read(GameScreen::Itself, "volta")) screens.screens.close(lent);  // quem a abriu foi um evento: pode não haver script que a feche
        return talk.event(g, e, story) || (next && next(g, e));
    };
    story.turned = [this](const std::string& piece, const EventPage* before, const EventPage* now) { dress(piece, before, now); };
    more.put = [this](Piece& p) {
        if (!tales.any) return;
        std::string why;
        p.fields.insert_or_assign(GameState::Field, story.state.write(why));
        if (!why.empty()) trouble("guardar: " + why);
        p.fields.insert_or_assign("jogo.cena", game->playing()), p.fields.insert_or_assign("jogo.lado", facing);
        if (const std::string map = maps.file(); !map.empty()) p.fields.insert_or_assign("jogo.mapa", map);
        if (game->scene().pieces.contains(hero)) p.fields.insert_or_assign("jogo.lugar", place_of(hero));
    };
    const auto clear = [this] { if (!continuing) story.stop(), routes.clear(), seen.reset(); };  // o que corria era do jogo de antes
    more.take = [this, clear](const Piece& p) -> std::string {
        if (!tales.any) return "";
        if (!p.find(GameState::Field)) return clear(), story.restart(), "";  // guardada antes de o jogo ter eventos: eles começam do começo, e não do meio do jogo que estava aberto
        if (std::string why = story.state.read(p.text(GameState::Field)); !why.empty()) return why;
        clear();
        resume = Kept{p.find("jogo.lugar") ? std::optional(*p.find("jogo.lugar")) : std::nullopt, p.text("jogo.lado"), p.text("jogo.cena"), p.text("jogo.mapa")};
        return "";
    };
}

// ---- entrar no jogo ----
void GameEvents::offer(Game& g, std::vector<ScriptFunction>& list) {
    game = &g;
    if (std::exchange(project, g.opened()) != g.opened()) { // outro jogo: nada do anterior passa para ele
        begun = false, story.stop(), talk.close(), worn.clear(), routes.clear(), actors.clear(), fighter.clear(), fought.clear(), resume.reset(), pace = 0, facing = "baixo";
        Flaws flaws;
        tales = Tales::load(g.path("."), flaws, [&](const std::string& f) { return g.inside(f); });
        for (const Flaw& f : flaws) g.trouble(f.say());
        story.languages = &g.languages;
        if (tales.any) g.settings.offer({Conversation::Letters, "@conversa.letras", "@conversa.letras_sobre", true});
    }
    if (!tales.any) return;
    tales.cards = g.editor().cards();
    for (const Rule& r : fields()) g.editor().teach(r);
    for (auto& f : story_functions(story, tales, [this](const std::string& how) { return fighter.empty() ? "não há batalha" : (fought = how, ""); })) {
        if (f.call.name == "comecar_evento") f.call.run = [this, run = std::move(f.call.run)](const Arguments& with) { return look(), run(with); };  // a peça que o script acabou de criar, ou que mudou de evento, já vale
        list.push_back(std::move(f.call));
    }
    known.clear();
    for (const ScriptFunction& f : list) known.insert_or_assign(f.name, f);
    auto functions = script_functions(g.editor());
    functions.insert(functions.end(), list.begin(), list.end());
    std::string why;
    story.heroes = HeroRules(tales.state.text("regras"), std::move(functions), project_files(g.path(".")), why);
    if (!why.empty()) trouble(why);
    if (!std::exchange(begun, true)) story.restart();
}
void GameEvents::open(Game& g) {
    if (!tales.any) return;
    talk.ready(g), worn.clear(), actors.clear(), placed.clear(), routes.clear(), seen.reset(), tapped.clear(), stood.reset(), hero = tales.state.text("quem_joga", "heroi");
    if (!fighter.empty()) fighter.clear(), fought.clear(), story.answer("fuga");  // a cena trocou no meio dela
    for (const auto& [id, p] : g.scene().pieces) for (const Rule& r : fields()) if (const Value* v = p.find(r.name)) {
        std::string wrong = fits(r, *v);
        if (wrong.empty() && r.name == "evento.tamanho") if (const auto* n = v->as<Value::Numbers>(); !n || n->size() != 2) wrong = "é [largura, altura]";
        if (wrong.empty() && r.name == "evento.nome" && !tales.events.contains(*v->as<std::string>())) wrong = "não há o evento " + *v->as<std::string>();
        if (!wrong.empty()) trouble(g.playing() + ": " + id + ", " + r.name + ": " + wrong);
    }
    story.arrive(g.playing(), seats()), look();
    was = g.scene().pieces.contains(hero) ? place_of(hero) : Vec2{};
    meet(false);                                            // quem chega já em cima da porta não volta por ela
}
void GameEvents::close(Game&) { if (!tales.any) return; talk.close(), actors.clear(), routes.clear(), known.clear(); }
std::vector<Story::Place> GameEvents::seats() {
    std::vector<Story::Place> all;
    for (const std::string& e : tales.state.texts("em_toda_cena")) if (tales.events.contains(e)) all.push_back({"", e});
    const auto one = [&](const std::string& id, const Piece& p) { if (const std::string e = p.text("evento.nome"); tales.events.contains(e)) all.push_back({id, e}); };
    one("cena", game->scene().self);
    for (const auto& [id, p] : game->scene().pieces) if (p.find("evento.nome")) one(id, p);
    return all;
}
std::string GameEvents::begin(const std::string& event) {
    if (story.busy()) return "ocupado";
    if (story.lacks_piece(event)) return "sem_peca";  // sem ela, a chave própria ficaria na partida sem dono
    return story.call(event, story.piece_of(event)) ? "" : "sem_pagina";
}
void GameEvents::look() {
    for (Actor& a : actors) a.page = story.page(a.piece);   // ela muda sem que nada mude na cena
    if (seen == game->editor().changes()) return;
    const auto all = seats();
    const auto is = [](const Story::Place& a) { return [&a](const Story::Place& b) { return a.piece == b.piece && a.event == b.event; }; };
    if (!std::equal(all.begin(), all.end(), placed.begin(), placed.end(), [&](const auto& a, const auto& b) { return is(a)(b); })) {  // nasceu ou sumiu alguém, ou ele ou a cena mudou de evento, ou ficou sem
        for (const Story::Place& p : placed) if (std::none_of(all.begin(), all.end(), is(p))) dress(p.piece, story.page(p.piece), nullptr);  // tira o que a página do evento de antes punha nela
        std::vector<Actor> next;
        for (const Story::Place& p : all) if (!p.piece.empty() && p.piece != "cena") {
            const auto old = std::find_if(actors.begin(), actors.end(), [&](const Actor& a) { return a.piece == p.piece; });
            if (old != actors.end()) old->event = p.event;
            next.push_back(old != actors.end() ? *old : Actor{p.piece, p.event});
        }
        actors = std::move(next), placed = all, story.place(all);
    }
    for (Actor& a : actors) {
        a.page = story.page(a.piece), a.reach = 1;
        if (const auto p = game->scene().pieces.find(a.piece); p != game->scene().pieces.end()) a.reach = p->second.number("evento.alcance", 1), a.person = !p->second.text("quadros.arquivo").empty() && !p->second.find("evento.tamanho");
        a.box = feet(a.piece, !routes.contains(a.piece), &a.picture).value_or(Area{0, 0, -1, -1});
    }
    seen = game->editor().changes();
}

// ---- a peça na cena ----
void GameEvents::change(const std::string& piece, const std::string& field, const Value& v) { if (const Answer a = game->editor().run("mudar", {{"peca", piece}, {"campo", field}, {"valor", v}}); !a.ok) trouble(game->playing() + ": " + a.said); }
void GameEvents::dress(const std::string& piece, const EventPage* before, const EventPage* now) {
    const auto own = game->editor().piece(piece);
    if (piece.empty() || !own) return;
    auto& old = worn[piece];
    const auto is_field = [](const std::string& f) { return f.find('.') != f.npos; };
    if (before) for (const auto& [f, v] : before->fields) if (is_field(f) && !(now && now->fields.contains(f))) if (const auto o = old.find(f); o != old.end()) {
        if (o->second) change(piece, f, *o->second); else if (own->find(f)) game->editor().run("tirar", {{"peca", piece}, {"campo", f}});
        old.erase(o);
    }
    if (now) for (const auto& [f, v] : now->fields) if (is_field(f)) { const Value* had = own->find(f); old.try_emplace(f, had ? std::optional(*had) : std::nullopt), change(piece, f, v); }
}
Vec2 GameEvents::place_of(const std::string& piece) { const Vec3 at = game->scene().place(piece).at; return {at.x, at.y}; }
std::optional<Area> GameEvents::feet(const std::string& id, bool whole, Area* picture) {
    const auto p = game->scene().pieces.find(id);
    if (p == game->scene().pieces.end()) return std::nullopt;
    const Affine a = game->scene().place(id);
    const Vec2 at{a.at.x, a.at.y};
    Game::Figure f = game->figure(id, p->second);
    f.size = {f.size.x * std::hypot(a.x.x, a.x.y), f.size.y * std::hypot(a.y.x, a.y.y)};
    const Area all{at.x - f.size.x * f.anchor.x, at.y - f.size.y * f.anchor.y, f.size.x, f.size.y};
    if (picture) *picture = all;
    if (const Value* v = p->second.find("evento.tamanho")) if (const auto* n = v->as<Value::Numbers>(); n && n->size() == 2) { const Area own{at.x - float((*n)[0]) / 2, at.y - float((*n)[1]) / 2, float((*n)[0]), float((*n)[1])}; if (picture && !f.size.x) *picture = own; return own; }
    if (!f.size.x) return Area{at.x, at.y, .01f, .01f};
    const float side = std::min(f.size.x, f.size.y), w = whole ? f.size.x : side * .7f, h = whole ? side : side * Feet;  // quem anda é mais estreito que um azulejo: passa numa porta de um só
    return Area{all.x + (all.width - w) / 2, all.y + all.height - h, w, h};
}
void GameEvents::turn(const std::string& id, const std::string& side, bool moves) {
    const auto p = game->scene().pieces.find(id);
    const FrameSheet* s = p == game->scene().pieces.end() || p->second.text("quadros.arquivo").empty() ? nullptr : game->sheet(p->second.text("quadros.arquivo"));
    const std::string clip = (moves ? "anda-" : "para-") + side;
    if (s && s->find(clip) >= 0 && p->second.text("quadros.toca") != clip) change(id, "quadros.toca", clip);
}
void GameEvents::landed(const std::string& who, const std::string& side) {
    if (!tales.any) return;
    mover = story.holder();
    if (const auto r = routes.find(who); r != routes.end()) {  // a rota era do lugar de antes, e o levaria de volta
        routes.erase(r), seen.reset();
        if (who != hero && here(who)) if (const std::string clip = game->scene().pieces.find(who)->second.text("quadros.toca"); clip.starts_with("anda-")) turn(who, side.empty() ? clip.substr(5) : side, false);
    }
    if (who != hero) return;
    if (!side.empty()) facing = side;
    if (!game->scene().pieces.contains(hero)) return;
    stood.reset(), turn(hero, facing, false), was = place_of(hero), seen.reset(), look(), meet(false);
}

// ---- andar ----
Area GameEvents::below(const Actor& a, const Area& body, bool up) {
    const auto p = game->scene().pieces.find(hero);
    if (!up || !a.person || p == game->scene().pieces.end() || p->second.text("quadros.arquivo").empty() || p->second.find("evento.tamanho")) return body;
    const float more = body.height * (Body / Feet - 1);
    return {body.x, body.y - more, body.width, body.height + more};
}
bool GameEvents::blocked(const std::string& id, Area b, bool also_player, bool up) {
    if (const auto from = feet(id, false); from && !maps.lets(*from, b)) return true;
    const float gap = game->project.points_per_metre / 2;
    const int nx = int(b.width / gap) + 1, ny = int(b.height / gap) + 1;
    for (int i = 0; i <= nx; i++) for (int k = 0; k <= ny; k++) if (game->solid({b.x + (b.width - .01f) * float(i) / float(nx), b.y + (b.height - .01f) * float(k) / float(ny)})) return true;
    for (const Actor& a : actors) {
        if (a.piece == id || a.piece == hero || a.box.width <= 0 || !overlap(a.box, id == hero ? below(a, b, up) : b)) continue;
        const auto p = game->scene().pieces.find(a.piece);
        const Value* passes = a.page ? [&] { const auto f = a.page->fields.find("passa"); return f == a.page->fields.end() ? nullptr : &f->second; }() : nullptr;
        if ((passes && passes->as<bool>() && *passes->as<bool>()) || p == game->scene().pieces.end() || (!p->second.yes("imagem.visivel", true) && !p->second.find("evento.tamanho"))) continue;
        const auto now = feet(id, false);                   // quem já está em cima pode sair
        if (!now || !overlap(a.box, *now)) return true;
    }
    if (also_player) if (const auto h = feet(hero, false); h && overlap(*h, b)) { const auto now = feet(id, false); return !now || !overlap(*h, *now); }
    return false;
}
void GameEvents::move_player(float seconds) {
    const auto p = game->scene().pieces.find(hero);
    if (p == game->scene().pieces.end()) return;
    const double speed = tales.state.number("passo", 4);
    const bool ours = speed > 0 && p->second.text("script.arquivo").empty() && p->second.text("corpo.tipo").empty() && !routes.contains(hero);
    Vec2 to{game->input("direita") - game->input("esquerda"), game->input("baixo") - game->input("cima")};
    if (story.busy() || maps.stops(hero)) to = {};              // na viagem de um script, com a tela escura, também espera
    const float far = std::hypot(to.x, to.y);
    if (ours && far > .05f) {
        const float step = float(speed) * game->project.points_per_metre * seconds / std::max(far, 1.f);
        const Value* now = p->second.find("lugar.em");
        const auto* at = now ? now->as<Value::Numbers>() : nullptr;
        Vec2 v = at && at->size() == 2 ? Vec2{float((*at)[0]), float((*at)[1])} : Vec2{};
        const Vec2 first = v;
        Area box = *feet(hero, false);
        for (const Vec2 by : {Vec2{to.x * step, 0}, Vec2{0, to.y * step}}) {  // um lado de cada vez: na parede, escorrega
            for (const float part : {1.f, .5f, .25f, .125f}) {  // na parede, o último pedaço é menor: ele encosta
                const Vec2 go{by.x * part, by.y * part};
                const Area next{box.x + go.x, box.y + go.y, box.width, box.height};
                if (!go.x && !go.y) break;
                if (!blocked(hero, next, false, by.y < 0)) { box = next, v = {v.x + go.x, v.y + go.y}; break; }
            }
        }
        if (side_of(to) != facing && !(std::fabs(std::fabs(to.x) - std::fabs(to.y)) < .01f && (way(facing).x * to.x + way(facing).y * to.y) > 0)) facing = side_of(to);  // na diagonal, continua virado para onde já estava
        if (v.x != first.x || v.y != first.y) change(hero, "lugar.em", v);
        turn(hero, facing, true), walks = true;
    } else if (std::exchange(walks, false)) turn(hero, facing, false);
    if (!ours) { const Vec2 now = place_of(hero), moved{now.x - was.x, now.y - was.y}; if (!routes.contains(hero) && std::hypot(moved.x, moved.y) > .1f) facing = side_of(moved); }
}
void GameEvents::move_routes(float seconds) {
    const double metre = double(game->project.points_per_metre);
    std::vector<std::string> ids;
    for (const auto& [id, r] : routes) ids.push_back(id);
    for (const std::string& id : ids) {
        Route& r = routes.find(id)->second;
        const auto p = game->scene().pieces.find(id);
        std::string side = id == hero ? facing : "baixo";
        bool done = p == game->scene().pieces.end();
        for (int quick = 0; !done && quick < 50; quick++) { // virar não leva tempo; cinquenta viradas num passo já é laço
            if (r.at >= r.asked.steps.size()) { if (!r.asked.repeats) { done = true; break; } r.at = 0; }
            const std::string& step = r.asked.steps[r.at];
            const size_t cut = step.find(' ');
            const std::string what = step.substr(0, cut), rest = cut == step.npos ? "" : step.substr(cut + 1);
            if (what == "olha") { side = rest, turn(id, rest, false), r.at++; if (id == hero) facing = rest; continue; }
            if (what == "espera") {
                if (!std::exchange(r.begun, true)) r.left = std::atof(rest.c_str());
                if ((r.left -= double(seconds)) > 1e-6) break;
                r.begun = false, r.at++;
                continue;
            }
            const Vec2 to = way(what);
            const auto* now = p->second.find("lugar.em") ? p->second.find("lugar.em")->as<Value::Numbers>() : nullptr;
            const Vec2 at = now && now->size() == 2 ? Vec2{float((*now)[0]), float((*now)[1])} : Vec2{};
            if (!std::exchange(r.begun, true)) r.left = std::atof(rest.c_str()) * metre, r.from = at, r.to = {at.x + to.x * float(r.left), at.y + to.y * float(r.left)}, r.stuck = 0;
            const double by = std::min(r.left, r.asked.speed * metre * double(seconds));
            Area box = *feet(id, false);
            box.x += to.x * float(by), box.y += to.y * float(by);
            side = what;
            if (id == hero) facing = what;
            if (by > 0 && !r.asked.through && blocked(id, box, id != hero, what == "cima")) {
                turn(id, what, false);
                if ((r.stuck += double(seconds)) > 1 && r.asked.waited) r.begun = false, r.at++;  // há quem espere por ela: desiste deste passo
                break;
            }
            r.stuck = 0, r.left -= by;
            change(id, "lugar.em", r.left <= 1e-6 ? r.to : Vec2{at.x + to.x * float(by), at.y + to.y * float(by)}), turn(id, what, true);
            if (r.left <= 1e-6) r.begun = false, r.at++;
            break;
        }
        if (!done && r.at >= r.asked.steps.size() && !r.asked.repeats) done = true;
        if (done) { if (p != game->scene().pieces.end() && r.at && !r.asked.steps.back().starts_with("olha")) turn(id, side, false); routes.erase(id); }
    }
}

// ---- encostar e agir ----
void GameEvents::meet(bool start) {
    const auto body = feet(hero, false);
    const Vec2 now = body ? place_of(hero) : was;
    const bool moved = std::hypot(now.x - was.x, now.y - was.y) > .001f || game->input("esquerda") + game->input("direita") + game->input("cima") + game->input("baixo") > .05f;
    was = now;
    if (!body || (start && story.busy())) return;
    std::string hit;
    for (Actor& a : actors) {
        if (a.piece == hero) continue;
        const bool touches = a.box.width > 0 && overlap(grow(a.box, 1), below(a, *body, facing == "cima"));
        const std::string trigger = a.page ? a.page->trigger() : "";
        const bool waits = trigger == "encostar" || trigger == "encostado", fresh = touches && waits && !a.touching;  // a porta que se abre com quem joga já encostado também o deixa entrar; e o botão do chão que troca de página, não fica indo e voltando
        if (!hit.empty() && fresh) continue;                // um por passo: o outro fica para o seguinte
        a.touching = touches && waits && (!start || a.touching || moved || trigger == "encostado");  // parado, ainda não encostou: conta quando ele andar
        if (!start || !fresh) continue;
        if (a.touching) hit = a.piece;
    }
    if (!hit.empty()) story.start(hit);
}
void GameEvents::act() {
    const std::string tap = std::exchange(tapped, {});
    const auto body = feet(hero, false);
    if (!body || story.busy() || (tap.empty() && !game->pressed("agir"))) return;
    const float metre = game->project.points_per_metre;
    const Vec2 to = way(facing), middle{body->x + body->width / 2, body->y + body->height / 2};
    const Actor* best = nullptr;
    float near = 1e9f;
    for (const Actor& a : actors) {
        if (!a.page || a.page->trigger() != Triggers[0] || a.page->lines.empty() || a.box.width <= 0 || a.piece == hero) continue;
        const float reach = float(a.reach) * metre, far = std::hypot(a.box.x + a.box.width / 2 - middle.x, a.box.y + a.box.height / 2 - middle.y);
        Area ahead = below(a, *body, to.y < 0);             // do pé para a frente, até o alcance
        if (to.x < 0) ahead.x -= reach;
        if (to.y < 0) ahead.y -= reach;
        if (to.x != 0) ahead.width += reach; else ahead.height += reach;
        const std::string side = tap.empty() ? facing : side_of({a.box.x + a.box.width / 2 - middle.x, a.box.y + a.box.height / 2 - middle.y});
        const bool good = (tap.empty() ? overlap(ahead, a.box) : a.piece == tap && overlap(grow(*body, reach * 1.5f), a.box)) || ((tap.empty() || a.piece == tap) && maps.over_counter(hero, a.piece, side_named(side)));
        if (good && far < near) best = &a, near = far;
    }
    if (!best) return;
    const Vec2 toward{best->box.x + best->box.width / 2 - middle.x, best->box.y + best->box.height / 2 - middle.y};
    const std::string piece = best->piece, back = side_of({-toward.x, -toward.y});
    if (!tap.empty()) facing = side_of(toward), turn(hero, facing, false);
    if (!best->page->fields.contains("quadros.toca") && !routes.contains(piece)) turn(piece, back, false);  // quem ouve vira para quem fala
    story.start(piece);
}

void GameEvents::wander() {
    const std::string event = tales.state.text("encontro");
    const TileMap* map = event.empty() ? nullptr : maps.here();
    if (!map || !here(hero)) return stood.reset();
    auto at = maps.cell_of(hero);
    map->wrap(at[0], at[1]);
    const auto from = std::exchange(stood, at);
    if (!from || *from == at || story.busy() || maps.stops(hero) || routes.contains(hero)) return;  // quem é levado não encontra ninguém
    const auto zone = map->zones.find(map->zone_at(at[0], at[1]));
    if (zone == map->zones.end() || zone->second.encounters.empty()) return;
    Dice& dice = match.dice("encontros");
    const auto usual = int64_t(tales.state.number("encontro_a_cada", 30));
    if (pace <= 0) pace = dice.between(1, usual) + dice.between(0, usual - 1);  // em média, `usual`, e quase nunca dois seguidos
    if (--pace > 0) return;
    const auto& names = zone->second.encounters;
    story.call(event, {}, Arguments{{"encontro", names[size_t(dice.between(0, int64_t(names.size()) - 1))]}});
}

// ---- a cada quadro, e a cada passo ----
void GameEvents::input(Game& g, GameFrame& f) {
    if (!tales.any) return;
    const bool box = talk.open();
    talk.update(g, f);
    if (const auto v = talk.take()) story.answer(*v);
    if (story.busy() && fighter.empty()) f.taken = true;    // quem joga não anda; na batalha, quem lê a entrada é o script dela
    const auto at = f.actions.place(Game::Tap);
    if (box || talk.open()) wiped = true;
    else if (wiped) wiped = !f.actions.fingers().empty();
    else if (at && f.actions.pressed(Game::Tap) && !f.taken && !f.held) {
        const Vec2 spot = g.camera.to_scene(*at, {}, f.view.width, f.view.height);
        float near = 1e9f;
        for (const Actor& a : actors) if (const Area r = grow(a.picture, g.project.points_per_metre * .2f); a.picture.width > 0 && r.has(spot)) if (const float far = std::hypot(a.picture.x + a.picture.width / 2 - spot.x, a.picture.y + a.picture.height / 2 - spot.y); far < near) tapped = a.piece, near = far;
    }
}
void GameEvents::step(Game& g, float seconds) {
    if (!tales.any) return;
    game = &g;
    settle_fight(), look();
    move_player(seconds), move_routes(seconds), look();
    if (maps.stops(hero)) tapped.clear(); else meet(true), act();  // no escuro, nada começa: nem a porta que mudaria o destino, nem o toque que ninguém viu onde caiu
    wander();
    story.step(double(seconds)), settle_fight(), look();
    if (talk.open() && !story.waits()) talk.close();        // também a de quem perguntou e sumiu
}
void GameEvents::settle_fight() {
    if (fighter.empty()) return;
    if (!story.waits()) fought = "fuga";                    // quem a começou sumiu
    if (fought.empty() && (!here(fighter) || game->fell(fighter))) trouble("o script da batalha parou no meio dela, e o evento segue como se o grupo fugisse"), fought = "fuga";
    if (fought.empty()) return;
    if (here(fighter)) game->editor().run("apagar", {{"peca", fighter}});
    fighter.clear(), story.answer(std::exchange(fought, {}));
}

// ---- o que os comandos pedem ----
void GameEvents::ask(const StoryAsk& a) {
    if (a.kind != StoryAsk::Battle) return talk.begin(*game, a, story);
    const std::string script = tales.state.text("batalha");
    talk.close();
    if (script.empty()) return trouble("não há quem faça a batalha " + a.text + ": falta batalha = \"scripts/batalha.lua\" em eventos/estado.toml. O evento segue como se o grupo vencesse"), story.answer("vitoria");
    const Answer made = game->editor().run("criar", {{"nome", "Batalha"}});
    if (!made.ok) return trouble("batalha: " + made.said), story.answer("fuga");
    fighter = made.said, change(fighter, "script.arquivo", script);
    game->send(fighter, "batalha", {a.text, double(a.seed)});
    if (!game->fell(fighter) && !game->hears(fighter, "batalha")) trouble(script + ": falta a função batalha(nome, semente), e o evento segue como se o grupo fugisse"), fought = "fuga";
}
void GameEvents::walk(const StoryRoute& r) { if (here(r.piece)) routes.insert_or_assign(r.piece, Route{r}), seen.reset(); else trouble(game->playing() + ": mover: não há a peça " + r.piece); }
bool GameEvents::here(const std::string& piece) { return game->scene().pieces.contains(piece); }
std::string GameEvents::call(const std::string& function, const Arguments& with) {
    if (function == "abrir_tela") { const auto i = with.find("tela"); return lent = *i->second.as<std::string>(), talk.close(), screens.screens.open(lent); }
    const auto f = known.find(function);
    return f == known.end() ? function + ": este jogo não traz isto" : f->second.run(with).wrong;
}
void GameEvents::tell(const std::string& function, const std::vector<Value>& with) { game->tell(function, with); }
std::string GameEvents::save(int slot) {
    const auto f = known.find("guardar");
    if (f == known.end()) return "este jogo não guarda partida";
    const ScriptReply r = f->second.run({{"partida", "{}"}, {"espaco", slot}});
    return !r.wrong.empty() ? r.wrong : r.gives && r.gives->as<std::string>() ? *r.gives->as<std::string>() : "";
}
bool GameEvents::kept() {
    const auto f = known.find("espacos");
    if (f == known.end()) return false;
    const ScriptReply r = f->second.run({});
    std::string why;
    auto all = r.gives && r.gives->as<std::string>() ? read_data(*r.gives->as<std::string>(), why) : std::nullopt;
    if (all) for (size_t i = 1; i < all->pairs.size(); i += 2) {
        const Data *slot = all->pairs[i].find("espaco"), *state = all->pairs[i].find("estado");
        if (slot && state && slot->one == Data::One(0LL) && state->one != Data::One(std::string("estragada"))) return true;
    }
    return false;
}
std::string GameEvents::load(int slot, bool& found) {
    const auto f = known.find("recuperar");
    if (f == known.end()) return "este jogo não guarda partida";
    resume.reset();
    GameState before = story.state;
    continuing = true;
    const ScriptReply r = f->second.run({{"espaco", slot}});
    continuing = false;
    if (!r.wrong.empty() || !r.gives) return r.wrong;
    const auto back = [&](const std::string& why) { return before.changes = story.state.changes + 1, story.state = std::move(before), why; };
    if (!resume || resume->scene.empty()) return back("esta partida não diz em que cena estava: não foi guardada com os eventos");
    const Kept at = *std::exchange(resume, {});
    if (const std::string why = maps.go({.scene = at.scene, .map = at.map, .cell = {}, .at = at.place, .side = at.side, .who = hero, .seconds = 0, .again = true}); !why.empty()) return back("a partida estava num lugar que este jogo não tem mais: " + why);
    story.stop();                                           // o que corria era do jogo de antes
    return found = true, "";
}
void GameEvents::trouble(const std::string& what) { game->trouble(what); }
Arguments GameEvents::own(const std::string& piece) {
    if (piece == "cena") return own_values(game->scene().self);
    const auto p = game->scene().pieces.find(piece);
    return p == game->scene().pieces.end() ? Arguments{} : own_values(p->second);
}
}  // namespace atelie
