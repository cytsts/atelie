// SPDX-License-Identifier: MIT
// O estado do jogo e quem roda os eventos. A leitura da pasta, a conferência e os testes em texto estão em story_check.cpp.
#include "atelie/story.h"

#include <algorithm>
#include <cmath>

#include "event_words.h"

namespace atelie {
using enum EventCommand::Order;
// ---- a tabela ----
static const long long* whole(const Data* d) { return d && !d->table ? std::get_if<long long>(&d->one) : nullptr; }
static const std::string* words_of(const Data* d) { return d && !d->table ? std::get_if<std::string>(&d->one) : nullptr; }
static Data* field(const Data& d, const char* name) { return const_cast<Data&>(d).find(name); }
static void put(Data& d, const char* name, long long v) { if (Data* f = d.find(name)) *f = Data{v}; else d.put(std::string(name), v); }
static std::vector<const Data*> listed(const Data& d) {     // os valores de uma lista, na ordem do número
    std::vector<std::pair<long long, const Data*>> all;
    for (size_t i = 0; i + 1 < d.pairs.size(); i += 2) if (const auto* n = whole(&d.pairs[i])) all.emplace_back(*n, &d.pairs[i + 1]);
    std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<const Data*> out;
    for (const auto& [n, v] : all) out.push_back(v);
    return out;
}

// ---- as regras de herói ----
HeroRules::HeroRules(const std::string& file, std::vector<ScriptFunction> functions, ScriptFiles files, std::string& why) {
    if (file.empty()) return;
    std::erase_if(functions, [](const ScriptFunction& f) { return f.name == "entregar_heroi" || f.name == "receber_heroi"; });
    functions.push_back({"entregar_heroi", "", {{"heroi", "", Rule::Text, 0, double(Data::MostText)}}, "", [to = handed](const Arguments& with) { std::string bad; *to = read_data(only(with, "heroi"), bad).value_or(Data{}); return ScriptReply{}; }, "heroi"});
    functions.push_back({"receber_heroi", "", {}, "a tabela", [from = handed](const Arguments&) { std::string bad; return ScriptReply{Value(write_data(*from, "heroi", bad)), bad}; }, "", true});
    script = lua_script(std::move(functions), {}, std::move(files));
    const std::string text = "local regras = incluir(" + Value(file).write() + ") if type(regras) ~= 'table' or not regras.novo or not regras.cheio then error('devolva uma tabela com novo e cheio', 0) end "
                             "function novo_heroi(nome, nivel) entregar_heroi(regras.novo(nome, nivel)) end function heroi_cheio() local h = regras.cheio(receber_heroi()) entregar_heroi({hp = h.hp, energy = h.energy}) end";
    if (!script->load(text, "regras")) why = script->error()->say(), script.reset();
}
Data HeroRules::make(const Cards& cards, const std::string& type, const std::string& name, int level, std::string& why) {
    if (script) {
        *handed = {};
        if (!script->send("novo_heroi", {name, level})) return why = script->error() ? script->error()->say() : "as regras de herói pararam", Data{};
        if (const auto* card = words_of(field(*handed, "card")); !handed->table || !card || *card != name || !whole(field(*handed, "hp")) || !whole(field(*handed, "energy")) || !whole(field(*handed, "level"))) return why = "regras: novo devolve um herói com card, level, hp e energy, com números inteiros", Data{};
        return *handed;
    }
    Data h{.table = true};
    h.put(std::string("card"), name), h.put(std::string("level"), static_cast<long long>(level)), h.put(std::string("xp"), 0LL);
    const auto [hp, energy] = full(cards, type, h, why);
    return h.put(std::string("hp"), hp), h.put(std::string("energy"), energy), h;
}
std::pair<long long, long long> HeroRules::full(const Cards& cards, const std::string& type, const Data& hero, std::string& why) {
    if (script) {
        *handed = hero;
        if (!script->send("heroi_cheio", {})) return why = script->error() ? script->error()->say() : "as regras de herói pararam", std::pair{0LL, 0LL};
        const auto *hp = whole(field(*handed, "hp")), *energy = whole(field(*handed, "energy"));
        if (!hp || !energy) return why = "regras: cheio devolve hp e energy, com números inteiros", std::pair{0LL, 0LL};
        return {*hp, *energy};
    }
    const auto* card = words_of(field(hero, "card"));
    const auto of = [&](const char* f) { const Value* v = card ? cards.value(type, *card, f) : nullptr; const auto* n = v ? v->as<double>() : nullptr; return n ? std::llround(*n) : 0LL; };
    return {of("vida"), of("folego")};
}

// ---- o estado ----
void GameState::turn(const std::string& name, bool yes) { if (yes ? switches.insert(name).second : switches.erase(name) > 0) changes++; }
void GameState::set(const std::string& name, double v) {
    if (!std::isfinite(v)) return;
    v = std::clamp(v, -1e15, 1e15);
    if (number(name) == v) return;
    if (v == 0) variables.erase(name); else variables.insert_or_assign(name, v);
    changes++;
}
Data* GameState::hero(std::string_view card) { for (Data& h : heroes) if (const auto* c = words_of(field(h, "card")); c && *c == card) return &h; return nullptr; }
Data GameState::group() const {
    Data g{.table = true}, all{.table = true}, things{.table = true};
    for (const Data& h : heroes) all.put(static_cast<long long>(all.pairs.size() / 2 + 1), h);
    for (const auto& [item, n] : bag) things.put(item, n);
    return g.put(std::string("heroes"), std::move(all)), g.put(std::string("bag"), std::move(things)), g.put(std::string("money"), money), g;
}
std::string GameState::set_group(const Data& g) {
    const Data *all = field(g, "heroes"), *things = field(g, "bag");
    const auto* coins = whole(field(g, "money"));
    if (!g.table || !all || !all->table || !things || !things->table || !coins || *coins < 0 || *coins > MostMoney) return "o grupo é {heroes = {...}, bag = {...}, money = 0}, com o dinheiro inteiro, de 0 a " + std::to_string(MostMoney);
    std::vector<Data> people;
    for (const Data* h : listed(*all)) {
        const auto* card = words_of(field(*h, "card"));
        if (!h->table || !card) return "heroes: cada um é uma tabela com card, o nome da ficha dele";
        for (const char* must : {"level", "hp", "energy"}) if (!whole(field(*h, must))) return "heroes: " + *card + ": falta " + must + ", com um número inteiro";
        people.push_back(*h);
    }
    if (people.size() != all->pairs.size() / 2) return "heroes: é uma lista";
    std::map<std::string, long long, std::less<>> held;
    for (size_t i = 0; i < things->pairs.size(); i += 2) {
        const auto* item = words_of(&things->pairs[i]);
        const auto* n = whole(&things->pairs[i + 1]);
        if (!item || !n || *n < 1) return "bag: cada item tem um número inteiro, de 1 em diante";
        held[*item] = *n;
    }
    return heroes = std::move(people), bag = std::move(held), money = *coins, changes++, "";
}
std::string GameState::write(std::string& why) const {
    Data all{.table = true}, on{.table = true}, numbers{.table = true}, others{.table = true};
    for (const std::string& s : switches) on.put(static_cast<long long>(on.pairs.size() / 2 + 1), s);
    for (const auto& [name, v] : variables) if (v == std::floor(v)) numbers.put(name, static_cast<long long>(v)); else numbers.put(name, v);
    for (const auto& [item, n] : kept) others.put(item, n);
    all.put(std::string("chaves"), std::move(on)), all.put(std::string("variaveis"), std::move(numbers)), all.put(std::string("grupo"), group()), all.put(std::string("guardados"), std::move(others));
    return write_data(all, "eventos", why);
}
std::string GameState::read(const std::string& text) {
    std::string why;
    const auto all = read_data(text, why);
    const auto part = [&](const char* name) { const Data* d = all ? field(*all, name) : nullptr; return d && d->table ? d : nullptr; };
    const Data *on = part("chaves"), *numbers = part("variaveis"), *people = part("grupo"), *others = part("guardados");
    if (!on || !numbers || !people || !others) return "o estado dos eventos está estragado" + (why.empty() ? "" : ": " + why);
    GameState s;
    for (const Data* d : listed(*on)) if (const auto* t = words_of(d)) s.switches.insert(*t);
    for (size_t i = 0; i < numbers->pairs.size(); i += 2) if (const auto* name = words_of(&numbers->pairs[i])) { const Data& v = numbers->pairs[i + 1]; if (const auto* n = whole(&v)) s.variables[*name] = double(*n); else if (const auto* d = std::get_if<double>(&v.one)) s.variables[*name] = *d; }
    for (size_t i = 0; i < others->pairs.size(); i += 2) if (const auto *name = words_of(&others->pairs[i]); name && whole(&others->pairs[i + 1])) s.kept[*name] = *whole(&others->pairs[i + 1]);
    if (why = s.set_group(*people); !why.empty()) return why;
    return s.changes = changes + 1, *this = std::move(s), "";
}

// ---- os eventos do projeto ----
Tales::Code Tales::code(const std::string& event, const std::string& page, const EventLines& lines) {
    Code c{event, page, &lines, event_jumps(lines), {}, {}};
    for (const EventLine& l : lines) { const EventCommand* e = event_command(l.name); c.orders.push_back(e ? e->order : EventCommand::None), c.own.push_back(asks_own(l)); }
    return c;
}
void Tales::compile() {
    codes.clear();
    for (const auto& [name, file] : events) for (const EventPage& p : file.pages) codes[name].push_back(code(name, p.name, p.lines));
}
std::string Tales::item_type(std::string_view item) const { for (const std::string& t : item_types()) if (cards.find(t, item)) return t; return ""; }
long long Tales::price(std::string_view item) const { const Value* v = cards.value(item_type(item), item, "preco"); const auto* n = v ? v->as<double>() : nullptr; return n ? std::llround(*n) : -1; }
std::string Tales::card_name(std::string_view id) const {
    auto types = item_types();
    types.push_back(hero_type());
    for (const std::string& t : types) if (const Value* v = cards.value(t, id, "nome")) if (const auto* name = v->as<std::string>(); name && !name->empty()) return *name;
    return std::string(id);
}

// ---- contas ----
double Story::amount(const Value* v, double otherwise) const {
    if (!v) return otherwise;
    if (const auto* name = v->as<std::string>()) return state.number(*name);
    const auto* n = v->as<double>();
    return n ? *n : otherwise;
}
static long long many(double n) { return std::llround(std::clamp(n, -1e9, 1e9)); }
long long Story::count(std::string_view item) const {
    for (const auto* all : {&state.bag, &state.kept}) if (const auto i = all->find(item); i != all->end()) return i->second;
    return 0;
}
long long Story::give(const std::string& item, long long n) {
    const std::string type = tales.item_type(item);
    if (type.empty()) return hurt("não há o item " + item), 0;
    auto& all = type == tales.item_types()[0] ? state.bag : state.kept;
    const long long had = count(item), has = std::clamp(had + n, 0LL, std::max(had, static_cast<long long>(tales.state.number("cabem", 99))));
    if (has) all[item] = has; else all.erase(item);
    if (has != had) state.changes++;
    return has - had;
}
bool Story::buy(const std::string& item, long long n, std::optional<long long> price) {
    const long long each = price.value_or(tales.price(item)), had = count(item);
    if (n < 1 || each < 0 || tales.item_type(item).empty() || each * n > state.money || had + n > static_cast<long long>(tales.state.number("cabem", 99))) return false;
    return state.money -= each * n, state.changes++, give(item, n), true;
}
bool Story::sell(const std::string& item, long long n, std::optional<long long> price) {
    if (n < 1 || count(item) < n) return false;
    return give(item, -n), state.money = std::min(GameState::MostMoney, state.money + std::max(0LL, price.value_or(sale_price(item))) * n), state.changes++, true;
}
std::string Story::words(const std::string& written, const Arguments& own) const { int left = MostPlaces; return words(written, own, 0, left); }
std::string Story::words(const std::string& written, const Arguments& own, int deep, int& left) const {
    const Languages& l = languages ? *languages : tales.languages;
    const std::string text = l.say(written);
    std::string o;
    for (size_t i = 0; i < text.size();) {
        const size_t end = text[i] == '{' ? text.find('}', i) : text.npos;
        if (end == text.npos) { o += text[i++]; continue; }
        const std::string place = text.substr(i + 1, end - i - 1), short_name = place.substr(place.find('.') + 1), name = short_name.starts_with("eu.") ? only(own, short_name.substr(3)) : short_name;
        if (const auto v = place.starts_with("eu.") ? own.find(short_name) : own.end(); v != own.end() && deep < MostWords && left > 0) {
            left--;
            const auto* t = v->second.as<std::string>(); const auto* n = v->second.as<double>(); o += t ? words(*t, own, deep + 1, left) : n ? l.number(*n) : v->second.write();
        } else if (place == "dinheiro") o += l.number(double(state.money));
        else if (place.starts_with("v.")) o += l.number(state.number(name));
        else if (place.starts_with("item.")) o += l.number(double(count(name)));
        else if (place.starts_with("nome.")) o += l.say(tales.card_name(name));
        else if (place.starts_with("heroi.")) { const size_t n = size_t(std::atoi(name.c_str())); if (n >= 1 && n <= state.heroes.size()) if (const auto* card = words_of(field(state.heroes[n - 1], "card"))) o += l.say(tales.card_name(*card)); }
        else o += text.substr(i, end + 1 - i);
        i = end + 1;
    }
    return o;
}
static std::string whole(const std::string& name, const std::string& home) { return name.starts_with("eu.") ? home + name.substr(2) : name; }  // a chave, como o estado a guarda
std::vector<std::string> Story::switches(const Value& v, const std::string& home) {
    std::vector<std::string> all = names(v);
    for (std::string& s : all) s = whole(s, home);
    return all;
}
bool Story::serves(const Arguments& with, const std::string& home, std::string* why) const {
    const auto no = [&](const auto& text) { if (why) *why = text(); return false; };
    const auto show = [&](double n) { return Value(n).write(); };
    const Value *most = nullptr, *same = nullptr, *least = nullptr, *item = nullptr, *each = nullptr;
    const std::string* variable = nullptr;
    const auto lit = [&](const std::string& s) { return state.on(whole(s, home)); };
    for (const auto& [f, v] : with) {
        if (f == "chave") { if (const auto* t = v.as<std::string>()) { if (!lit(*t)) return no([&] { return "chave: " + *t + " está desligada"; }); } else for (const std::string& s : names(v)) if (!lit(s)) return no([&] { return "chave: " + s + " está desligada"; }); }
        else if (f == "sem_chave") { for (const std::string& s : names(v)) if (lit(s)) return no([&] { return "sem_chave: " + s + " está ligada"; }); }
        else if (f == "variavel") variable = v.as<std::string>(); else if (f == "ao_menos") least = &v; else if (f == "ate") most = &v; else if (f == "igual") same = &v;
        else if (f == "item") item = &v; else if (f == "quantos") each = &v;
        else if (f == "sem_item") { if (const long long n = count(*v.as<std::string>())) return no([&] { return "sem_item: o grupo tem " + std::to_string(n) + " de " + *v.as<std::string>(); }); }
        else if (f == "heroi" || f == "sem_heroi") { const std::string& h = *v.as<std::string>(); const bool in = const_cast<GameState&>(state).hero(h); if (in != (f == "heroi")) return no([&] { return f + ": " + h + (in ? " está no grupo" : " não está no grupo"); }); }
        else if (f == "dinheiro") { if (double(state.money) < amount(&v, 0)) return no([&] { return "dinheiro: o grupo tem " + std::to_string(state.money) + ", e era para ter ao menos " + show(amount(&v, 0)); }); }
        else if (f == "partida") { if (const bool kept = world.kept(); kept != *v.as<bool>()) return no([&] { return kept ? "partida: há uma guardada" : "partida: não há nenhuma guardada"; }); }
        else if (f == "ate_dinheiro") { if (double(state.money) > amount(&v, 0)) return no([&] { return "ate_dinheiro: o grupo tem " + std::to_string(state.money) + ", e era para ter no máximo " + show(amount(&v, 0)); }); }
    }
    if (variable) {
        const double n = state.number(*variable);
        for (const auto& [limit, fine, text] : {std::tuple{least, n >= amount(least, n), " ou mais"}, std::tuple{most, n <= amount(most, n), " ou menos"}, std::tuple{same, n == amount(same, n), ""}})
            if (limit && !fine) return no([&] { return "variavel: " + *variable + " é " + show(n) + ", e era para ser " + show(amount(limit, 0)) + text; });
    }
    if (item) for (const std::string& i : names(*item)) if (double(count(i)) < amount(each, 1)) return no([&] { return "item: o grupo tem " + std::to_string(count(i)) + " de " + i + ", e era para ter ao menos " + show(amount(each, 1)); });
    return true;
}

// ---- a cena ----
void Story::restart() {
    const size_t was = state.changes;
    state = {}, state.changes = was + 1, state.money = static_cast<long long>(tales.state.number("dinheiro", 0));
    for (const std::string& item : tales.state.texts("bolsa")) give(item, 1);
    for (const std::string& name : tales.state.texts("grupo")) {
        std::string why;
        Data h = heroes.make(tales.cards, tales.hero_type(), name, 1, why);
        if (why.empty() && tales.cards.find(tales.hero_type(), name)) state.heroes.push_back(std::move(h)); else world.trouble("eventos/estado.toml: grupo: " + name + ": " + (why.empty() ? "não há esta ficha" : why));
    }
}
void Story::arrive(const std::string& s, const std::vector<Place>& all) {
    scene = s;
    seats.clear();
    std::vector<decltype(side)::node_type> travelling;      // o paralelo que pediu a viagem segue nesta; os outros acabam
    for (auto i = side.begin(); i != side.end();) { const auto r = i++; if (!r->second.dead && (r->second.on == Run::Scene || now == &r->second)) travelling.push_back(side.extract(r)); }
    side.clear();
    for (auto& node : travelling) {                         // fora da cena dele, tem outro nome: aqui pode haver uma peça com o mesmo número e o mesmo evento
        Run& r = node.mapped();
        r.away = !r.piece.empty() && r.home != home(r.piece);
        node.key() = (r.away ? r.home : r.piece) + "|" + r.stack.front().code->event;
        side.insert(std::move(node));
    }
    if (asking && (!main || main->number != *asking)) asking.reset(), answered.reset();
    if (asking && !answered) asking.reset(), main->on = Run::Free;  // a caixa saiu com a cena de antes: a mesma linha pergunta de novo nesta
    place(all);
}
void Story::place(const std::vector<Place>& all) {
    std::vector<Seat> now_all;
    for (const Place& p : all) {
        const auto old = std::find_if(seats.begin(), seats.end(), [&](const Seat& s) { return s.piece == p.piece && s.event == p.event; });
        now_all.push_back(old != seats.end() ? *old : Seat{p.piece, p.event, home(p.piece)});
    }
    for (auto& [key, r] : side) if (!r.away && std::none_of(now_all.begin(), now_all.end(), [&](const Seat& s) { return s.piece + "|" + s.event == key; })) {
        r.dead = true;                                      // só sai da lista quando nenhum roda: quem chamou isto pode ser um comando dela
        if (asking == r.number) asking.reset(), answered.reset();  // ninguém mais espera a resposta, e a caixa fica livre
    }
    if (!now) bury();
    seats = std::move(now_all), seen.reset(), look();
}
int Story::choose(const std::string& event, const std::string& where) const {
    const auto e = tales.events.find(event);
    if (e != tales.events.end()) for (size_t i = e->second.pages.size(); i-- > 0;) if (serves(e->second.pages[i].fields, where)) return int(i);
    return -1;
}
void Story::look() {
    if (seen == state.changes) return;
    seen = state.changes;
    for (auto& [key, r] : side) if (r.away && !r.stack.empty()) {  // quem corre fora da cena dele também deixa de repetir quando a página já não vale
        const Tales::Code* code = r.stack.front().code;
        const int page = choose(code->event, r.home);
        r.old |= page < 0 || code != &tales.code(code->event, size_t(page));
    }
    for (Seat& s : seats) {
        const int page = choose(s.event, s.home), was = s.page;
        if (page == was) continue;
        s.page = page;
        if (const auto r = side.find(s.piece + "|" + s.event); r != side.end() && !r->second.stack.empty()) r->second.old |= page < 0 || r->second.stack.front().code != &tales.code(s.event, size_t(page));  // o que chegou de viagem ainda está na dele
        const auto e = tales.events.find(s.event);
        if (turned && e != tales.events.end()) turned(s.piece, was < 0 ? nullptr : &e->second.pages[size_t(was)], page < 0 ? nullptr : &e->second.pages[size_t(page)]);
    }
}
std::string Story::piece_of(std::string_view event) const {
    const auto s = std::find_if(seats.begin(), seats.end(), [&](const Seat& one) { return one.event == event && !one.piece.empty(); });
    return s == seats.end() ? "" : s->piece;
}
const EventPage* Story::page(std::string_view piece) const {
    for (const Seat& s : seats) if (s.piece == piece) { const auto e = tales.events.find(s.event); return e == tales.events.end() || s.page < 0 ? nullptr : &e->second.pages[size_t(s.page)]; }
    return nullptr;
}

// ---- rodar ----
Story::Run Story::fresh(const Seat& s) {
    Run r{s.piece, s.home, {}};
    r.stack.push_back({&tales.code(s.event, size_t(s.page))}), r.number = ++numbers, r.own = world.own(s.piece);
    return r;
}
void Story::stop() {
    asking.reset(), answered.reset();
    if (!now) return main.reset(), side.clear();
    if (main) main->dead = true;
    for (auto& [key, r] : side) r.dead = true;
}
bool Story::start(const std::string& piece) {
    look();
    if (main) return false;
    for (const Seat& s : seats) if (s.piece == piece && s.page >= 0 && !tales.code(s.event, size_t(s.page)).lines->empty()) return main = fresh(s), true;
    return false;
}
bool Story::call(const std::string& event, const std::string& piece, std::optional<Arguments> own) {
    if (main) return false;
    const Seat s{piece, event, home(piece), choose(event, home(piece))};
    if (s.page >= 0) main = fresh(s);
    if (main && own) main->own = std::move(*own);
    return s.page >= 0;
}
bool Story::call(const Tales::Code& code, const std::string& piece) {
    if (main) return false;
    Run r{piece, home(piece), {}};
    r.stack.push_back({&code}), r.number = ++numbers, r.own = world.own(piece), main = std::move(r);
    return true;
}
void Story::step(double seconds) {
    look();
    if (automatic) for (const Seat& s : seats) {
        if (s.page < 0) continue;
        const std::string trigger = tales.events.find(s.event)->second.pages[size_t(s.page)].trigger();
        if (trigger == "sozinho" && !main && !tales.code(s.event, size_t(s.page)).lines->empty()) main = fresh(s);
        else if (trigger == "paralelo" && !tales.code(s.event, size_t(s.page)).lines->empty()) if (const std::string key = s.piece + "|" + s.event; !side.contains(key)) side.emplace(key, fresh(s));
    }
    int all = 0;
    if (main) { go(*main, seconds, all); if (main && (main->dead || (main->stack.empty() && main->on == Run::Free))) main.reset(); }
    if (!side.empty()) {                                    // cada passo começa por outro: se o teto de todos acaba, não é sempre o mesmo que fica sem vez
        std::vector<std::string> keys;
        for (const auto& [key, r] : side) keys.push_back(key);
        for (size_t i = 0, first = turn++ % keys.size(); i < keys.size(); i++) if (const auto r = side.find(keys[(first + i) % keys.size()]); r != side.end()) { Run& one = r->second; go(one, seconds, all); if (one.stack.empty() && one.on == Run::Free) one.dead = true; }
        bury();
    }
    look();
}
std::string Story::at() const {
    if (!now || now->stack.empty()) return "eventos";
    const Frame& f = now->stack.back();
    const std::string file = f.code->event.ends_with(".toml") ? f.code->event : Tales::file_of(f.code->event);
    return file + ": linha " + std::to_string(f.at < f.code->lines->size() ? (*f.code->lines)[f.at].line : 0) + (f.code->page.empty() ? "" : ", " + f.code->page);
}
void Story::hurt(const std::string& wrong) { world.trouble(at() + ": " + wrong); }
void Story::go(Run& r, double seconds, int& all) {
    now = &r;
    int steps = 0;
    if (!r.dead && ready(r, seconds)) while (!r.dead && !r.stack.empty()) {
        Frame& f = r.stack.back();
        if (f.at >= f.code->lines->size()) { r.stack.pop_back(); continue; }
        if (steps >= MostInStep) { hurt("fez " + std::to_string(MostInStep) + " comandos num passo sem esperar nada, e continua no seguinte: ponha um esperar no laço"); break; }
        if (all >= MostInAll) { world.trouble("eventos: todos juntos passaram de " + std::to_string(MostInAll) + " comandos num passo, e alguns ficam para o seguinte"); break; }
        if (f.code->orders[f.at] == None) { f.at++; continue; }
        steps++, all++;
        if (!one(r)) break;
    }
    now = nullptr;
}
void Story::answer(const Value& v) { if (asking) answered = v; }
bool Story::ask(Run& r, StoryAsk a) {
    if (asking) return false;                               // há outro na caixa: espera a vez
    return asking = r.number, answered.reset(), r.on = Run::Answer, world.ask(a), false;
}
// Se a espera acabou. A resposta se entende aqui, pela linha em que ele parou.
bool Story::ready(Run& r, double seconds) {
    switch (r.on) {
    case Run::Free: return true;
    case Run::Time: if ((r.wait -= seconds) > 1e-6) return false; break;
    case Run::Walk: if (world.walking(r.what)) return false; break;
    case Run::Scene: if (world.going()) return false; break;
    case Run::Covered: if (world.covered(r.what)) return false; break;
    case Run::Answer: {
        if (asking != r.number || !answered) return false;
        const Value v = *std::exchange(answered, std::nullopt);
        asking.reset();
        Frame& f = r.stack.back();
        const EventLine& l = (*f.code->lines)[f.at];
        const auto* n = v.as<double>();
        const auto* t = v.as<std::string>();
        const int order = f.code->orders[f.at];
        if (order == Numero) { EventLine own = l; if (f.code->own[f.at]) fill_own(own, r.own); state.set(only(own.with, "em"), n ? *n : 0), f.at++; }
        else if (order == Escolha || order == Batalha) {
            size_t part = f.at;
            for (long long i = 0;;) {                       // de parte em parte, até a escolhida; se ela não está lá, vai ao fim
                part = size_t(f.code->jumps[part]);
                if (f.code->orders[part] == Fim || (order == Escolha ? ++i == (n ? std::llround(*n) : 1) : t && (*f.code->lines)[part].name == *t)) break;
            }
            f.at = part + 1;
        } else f.at++;
    } break;
    }
    return r.on = Run::Free, true;
}
StoryAsk story_talk(const Tales& tales, const std::string& event, const EventLine& l, const std::vector<EventLine>& parts,
                    const Arguments& own, const StoryWords& words, const StoryNote& hurt) {
    StoryAsk a;
    if (l.name == "numero") return a.kind = StoryAsk::Number, a.text = words(only(l.with, "pergunta")), a;
    if (l.name == "escolha") {
        a.kind = StoryAsk::Choose;
        for (EventLine part : parts) {
            if (const std::string why = fill_own(part, own); !why.empty()) hurt("opcao: " + why), part.with.clear();  // fica em branco: a lista não perde a ordem
            a.options.push_back(words(only(part.with, "texto")));
        }
        return a;
    }
    const auto e = tales.events.find(event);
    const auto usual = [&](const char* name) -> std::string {  // o da linha; senão, o de [evento], com o valor da peça
        if (l.with.contains(name) || e == tales.events.end()) return only(l.with, name);
        const auto head = e->second.fields.find(name);
        if (head == e->second.fields.end()) return "";
        EventLine one{l.name, {{name, head->second}}, {}, 0};
        if (const std::string why = fill_own(one, own); !why.empty()) return hurt("[evento]: " + why), "";
        return only(one.with, name);
    };
    a.text = words(only(l.with, "texto")), a.who = words(usual("quem")), a.face = usual("rosto");
    return a;
}
bool Story::one(Run& r) {
    Frame& f = r.stack.back();
    const int jump = f.code->jumps[f.at];
    EventLine filled;
    if (f.code->own[f.at]) {
        filled = (*f.code->lines)[f.at];
        if (const std::string why = fill_own(filled, r.own); !why.empty()) {  // sem o valor, não se adivinha: pula o comando, com o bloco dele
            hurt(filled.name + ": " + why);
            if (event_command(filled.name)->opens) while (f.code->orders[f.at] != Fim) f.at = size_t(f.code->jumps[f.at]);
            return f.at++, true;
        }
    }
    const EventLine& l = f.code->own[f.at] ? filled : (*f.code->lines)[f.at];
    const auto wait = [&](auto what) { f.at++, r.on = what; return false; };
    const auto next = [&] { f.at++; return true; };
    const auto branch = [&](bool good) { f.at = good ? f.at + 1 : size_t(jump) + 1; return true; };
    const auto each = [&](const Value& v, bool on) { for (const std::string& s : switches(v, r.home)) state.turn(s, on); };
    const auto piece = [&](const std::string& p) { return p == Me ? r.piece : p == Player ? tales.state.text("quem_joga", "heroi") : p; };
    const auto price = [&]() -> std::optional<long long> { const Value* v = find(l, "preco"); return v ? std::optional(std::max(0LL, many(amount(v, 0)))) : std::nullopt; };
    const auto slot = [&] { return int(amount(find(l, "espaco"), 0)); };
    const auto yes = [&](const char* name) { const Value* v = find(l, name); const bool* b = v ? v->as<bool>() : nullptr; return b && *b; };
    const auto talk = [&](const std::vector<EventLine>& parts) {
        return story_talk(tales, f.code->event, l, parts, r.own, [&](const std::string& s) { return words(s, r.own); }, [&](const std::string& why) { hurt(why); });
    };
    switch (f.code->orders[f.at]) {
    case Fala: {
        StoryAsk a = talk({});
        for (size_t i = f.at + 1; i < f.code->orders.size(); i++) if (const auto o = f.code->orders[i]; o != None) { a.followed = o == Escolha || o == Numero; break; }
        return ask(r, std::move(a));
    }
    case Escolha: {
        std::vector<EventLine> parts;
        for (int i = jump; f.code->orders[size_t(i)] == Part; i = f.code->jumps[size_t(i)]) parts.push_back((*f.code->lines)[size_t(i)]);
        return ask(r, talk(parts));
    }
    case Numero: {
        StoryAsk a = talk({});
        a.least = std::round(amount(find(l, "de"), 0)), a.most = std::max(a.least, std::round(amount(find(l, "ate"), 99)));
        return ask(r, std::move(a));
    }
    case Loja: return ask(r, {.kind = StoryAsk::Shop, .options = names(*find(l, "itens")), .sells = yes("vende")});
    case Batalha: return ask(r, {.kind = StoryAsk::Battle, .text = only(l.with, "grupo"), .seed = uint64_t(match.dice("eventos").between(1, 1'000'000'000))});
    case Part: { size_t i = size_t(jump); while (f.code->orders[i] != Fim) i = size_t(f.code->jumps[i]); return f.at = i + 1, true; }  // acabou a parte de antes: vai ao fim do bloco
    case Se: return branch(serves(l.with, r.home));
    case Repetir: {
        const auto [left, first] = f.left.try_emplace(f.at, -1);
        if (r.old && !first && !find(l, "vezes")) return r.stack.clear(), true;  // a página dele já não vale: acaba o que começou, e não dá outra volta
        if (const Value* v = find(l, "vezes"); first && v) left->second = std::max(0LL, many(amount(v, 0)));
        if (left->second == 0) return f.left.erase(left), branch(false);
        if (left->second > 0) left->second--;
        return next();
    }
    case Sair: return f.left.erase(size_t(jump)), f.at = size_t(f.code->jumps[size_t(jump)]) + 1, true;
    case Fim: return f.code->orders[size_t(jump)] == Repetir ? (f.at = size_t(jump), true) : next();
    case Parar: return r.stack.pop_back(), true;
    case Esperar: return r.wait = amount(find(l, "segundos"), 0), wait(Run::Time);
    case Chamar: {
        const std::string event = only(l.with, "evento");
        if (r.stack.size() >= MostDeep) return hurt("um evento chama outro até " + std::to_string(MostDeep) + " de fundo, e este ficou de fora: eles se chamam em roda?"), next();
        const int page = choose(event, r.home);
        if (!tales.events.contains(event)) hurt("não há o evento " + event);
        f.at++;
        if (page >= 0) r.stack.push_back({&tales.code(event, size_t(page))});
        return true;
    }
    case Ligar: return each(*find(l, "chave"), true), next();
    case Desligar: return each(*find(l, "chave"), false), next();
    case Variavel: {
        const std::string name = only(l.with, "nome");
        double v = amount(find(l, "poe"), state.number(name));
        if (const Value* luck = find(l, "sorteia")) { const auto& n = *luck->as<Value::Numbers>(); v = double(match.dice("eventos").between(int64_t(n[0]), int64_t(n[1]))); }
        return state.set(name, (v + amount(find(l, "soma"), 0)) * amount(find(l, "vezes"), 1)), next();
    }
    case Recomecar: return restart(), next();
    case Dar: return give(only(l.with, "item"), std::max(0LL, many(amount(find(l, "quantos"), 1)))), next();
    case Tirar: return give(only(l.with, "item"), -std::max(0LL, many(amount(find(l, "quantos"), 1)))), next();
    case Comprar: return branch(buy(only(l.with, "item"), many(amount(find(l, "quantos"), 1)), price()));
    case Vender: return branch(sell(only(l.with, "item"), many(amount(find(l, "quantos"), 1)), price()));
    case Dinheiro: return state.money = std::clamp(state.money + many(amount(find(l, "quanto"), 0)), 0LL, GameState::MostMoney), state.changes++, next();
    case Entra: {
        const std::string name = only(l.with, "heroi");
        if (state.hero(name)) return next();
        if (!tales.cards.find(tales.hero_type(), name)) return hurt("não há o herói " + name), next();
        std::string why;
        Data h = heroes.make(tales.cards, tales.hero_type(), name, int(std::clamp(amount(find(l, "nivel"), 1), 1., 999.)), why);
        if (why.empty()) state.heroes.push_back(std::move(h)), state.changes++; else hurt(why);
        return next();
    }
    case Sai: if (const Data* h = state.hero(only(l.with, "heroi"))) state.heroes.erase(state.heroes.begin() + (h - state.heroes.data())), state.changes++; return next();
    case Cura: {
        const std::string who = only(l.with, "heroi");
        const Value *life = find(l, "vida"), *breath = find(l, "folego");
        for (size_t i = 0; i < state.heroes.size(); i++) {
            const auto* card = words_of(field(state.heroes[i], "card"));
            if (!who.empty() && (!card || *card != who)) continue;
            std::string why;
            const Data was = state.heroes[i];               // as regras são um script, que pode trocar o grupo inteiro no meio da conta
            const auto [hp, energy] = heroes.full(tales.cards, tales.hero_type(), was, why);
            if (!why.empty()) { hurt(why); continue; }
            if (i >= state.heroes.size()) break;
            Data& h = state.heroes[i];
            const auto now_has = [&](const char* name) { const auto* n = whole(field(h, name)); return n ? *n : 0; };
            const bool all = !life && !breath;
            if (all || life) put(h, "hp", all ? hp : std::clamp(now_has("hp") + many(amount(life, 0)), 0LL, std::max(hp, 0LL)));
            if (all || breath) put(h, "energy", all ? energy : std::clamp(now_has("energy") + many(amount(breath, 0)), 0LL, std::max(energy, 0LL)));
            state.changes++;
        }
        return next();
    }
    case Mover: {
        const Value* speed = find(l, "velocidade");
        StoryRoute route{piece(only(l.with, "peca")), names(*find(l, "caminho")), speed ? *speed->as<double>() : 2, yes("repete"), yes("atravessa"), yes("espera")};
        world.walk(route);
        if (!route.waited || route.repeats) return next();
        return r.what = route.piece, wait(Run::Walk);
    }
    case Ir: {
        StoryTrip to{only(l.with, "cena"), only(l.with, "mapa"), {}, {}, only(l.with, "olha")};
        if (const Value* cell = find(l, "lugar")) { const auto& n = *cell->as<Value::Numbers>(); to.cell = std::array{int(n[0]), int(n[1])}; }
        if (const Value* spot = find(l, "em")) to.place = spot->as<std::string>() ? Value(piece(*spot->as<std::string>())) : *spot;
        if (const std::string why = world.go(to); !why.empty()) return hurt(why), next();
        return wait(Run::Scene);
    }
    case Tela: {
        const std::string name = only(l.with, "nome");
        if (const std::string why = world.call("abrir_tela", {{"tela", name}}); !why.empty()) return hurt(why), next();
        return r.what = name, wait(Run::Covered);
    }
    case Efeito: {
        Arguments with = l.with;
        const std::string name = only(with, "nome");
        with.erase("nome"), with.erase("espera");
        if (const auto where = with.find("onde"); where != with.end() && where->second.as<std::string>()) where->second = Value(piece(*where->second.as<std::string>()));
        if (const std::string why = world.call(name, with); !why.empty()) return hurt(why), next();
        if (!yes("espera")) return next();
        return r.wait = amount(find(l, "segundos"), .5), wait(Run::Time);
    }
    case Fechar: if (const std::string why = world.call("fechar_jogo", {}); !why.empty()) hurt(why); return r.stack.clear(), true;
    case Guardar: { if (const std::string why = world.save(slot()); !why.empty()) hurt(why); return next(); }
    case Continuar: {
        bool found = false;
        const uint64_t luck = yes("outra_sorte") ? uint64_t(match.dice("eventos").between(1, 1'000'000'000'000)) : 0;  // tirada da partida de agora: o percurso gravado continua igual
        if (const std::string why = world.load(slot(), found); !why.empty()) hurt(why);
        if (found && luck) match.sow(luck);
        if (!found) return next();
        return r.stack.clear(), r.on = Run::Free, false;
    }
    case Avisar: {
        std::vector<Value> with;
        if (const Value* v = find(l, "com")) {
            if (const auto* n = v->as<Value::Numbers>()) with.assign(n->begin(), n->end()); else if (const auto* t = v->as<Value::Texts>()) with.assign(t->begin(), t->end()); else with.push_back(*v);
        }
        f.at++;
        return world.tell(only(l.with, "funcao"), with), true;
    }
    case Som: case Musica: {
        Arguments with = l.with;
        if (const std::string why = world.call(f.code->orders[f.at] == Som ? "tocar" : "musica", with); !why.empty()) hurt(why);
        return next();
    }
    case None: case Test: break;                            // sem `default`: o comando que ninguém roda não compila
    }
    return hurt(l.name + ": só serve nos casos de teste"), next();
}

// ---- o script ----
std::vector<StoryFunction> story_functions(Story& story, const Tales& tales, std::function<std::string(const std::string&)> fight) {
    std::vector<StoryFunction> list;
    GameState& s = story.state;
    const auto number = [](const Arguments& with, const char* f) { return *with.find(f)->second.as<double>(); };
    const auto no = [](std::string why) { return ScriptReply{std::nullopt, std::move(why)}; };
    const Rule key{"nome", "como está em eventos/estado.toml", Rule::Text, 1, 80}, item{"item", "o nome fixo da ficha", Rule::Text, 1, 80}, table{"grupo", "{heroes, bag, money}", Rule::Text, 0, double(Data::MostText)};
    const auto known = [&tales](const auto& all, const std::string& name, const char* what) { return all.contains(name) ? "" : std::string(what) + " " + name + " não está em eventos/estado.toml"; };
    const auto receive = [&s, &tales](const std::string& text) {
        std::string why;
        const auto g = read_data(text, why);
        if (!g) return why;
        GameState next = s;
        if (why = next.set_group(*g); !why.empty()) return why;
        for (const Data& h : next.heroes) if (const auto* card = words_of(field(h, "card")); !tales.cards.find(tales.hero_type(), *card)) return "heroes: não há a ficha " + *card;
        for (const auto& [thing, n] : next.bag) if (tales.item_type(thing) != tales.item_types()[0]) return "bag: não há o item " + thing;
        return s = std::move(next), std::string();
    };
    list.push_back({{"chave", "Diz se uma chave dos eventos está ligada.", {key}, "sim ou não", [=, &s, &tales](const Arguments& w) { const std::string n = only(w, "nome"), bad = known(tales.state.switches, n, "a chave"); return bad.empty() ? ScriptReply{Value(s.on(n)), ""} : no(bad); }}, "chave"});
    list.push_back({{"mudar_chave", "Liga ou desliga uma chave dos eventos.", {key, {"valor", "true liga", Rule::Yes}}, "", [=, &s, &tales](const Arguments& w) { const std::string n = only(w, "nome"), bad = known(tales.state.switches, n, "a chave"); if (bad.empty()) s.turn(n, *w.find("valor")->second.as<bool>()); return no(bad); }}, "chave"});
    list.push_back({{"variavel", "Diz o valor de uma variável dos eventos.", {key}, "o número", [=, &s, &tales](const Arguments& w) { const std::string n = only(w, "nome"), bad = known(tales.state.variables, n, "a variável"); return bad.empty() ? ScriptReply{Value(s.number(n)), ""} : no(bad); }}, "variavel"});
    list.push_back({{"mudar_variavel", "Muda uma variável dos eventos.", {key, {"valor", "o número", Rule::Number, -1e15, 1e15}}, "", [=, &s, &tales](const Arguments& w) { const std::string n = only(w, "nome"), bad = known(tales.state.variables, n, "a variável"); if (bad.empty()) s.set(n, number(w, "valor")); return no(bad); }}, "variavel"});
    list.push_back({{"grupo", "Dá o grupo inteiro: heróis, bolsa e dinheiro.", {}, "{heroes, bag, money}", [&s](const Arguments&) { std::string why; const std::string text = write_data(s.group(), "grupo", why); return ScriptReply{Value(text), why}; }, "", true}});
    list.push_back({{"mudar_grupo", "Troca o grupo inteiro.", {table}, "", [=](const Arguments& w) { return no(receive(only(w, "grupo"))); }, "grupo"}});
    list.push_back({{"quantos", "Diz quantos de um item o grupo tem.", {item}, "quantos", [=, &story, &tales](const Arguments& w) { const std::string n = only(w, "item"); return tales.item_type(n).empty() ? no("não há o item " + n) : ScriptReply{Value(double(story.count(n))), ""}; }}, "item"});
    list.push_back({{"dar_item", "Põe um item na bolsa; com número negativo, tira.", {item, {"quantos", "sem isto, um", Rule::Whole, -1e6, 1e6, false}}, "quantos entraram", [=, &story, &tales](const Arguments& w) {
                        const std::string n = only(w, "item");
                        return tales.item_type(n).empty() ? no("não há o item " + n) : ScriptReply{Value(double(story.give(n, w.contains("quantos") ? static_cast<long long>(number(w, "quantos")) : 1))), ""};
                    }}, "item"});
    list.push_back({{"comecar_evento", "Começa um evento comum, que prende o jogo até acabar.", {{"nome", "o do arquivo, sem o fim", Rule::Text, 1, 200}}, "se começou", [=, &story, &tales](const Arguments& w) {
                        const std::string n = only(w, "nome");
                        if (!tales.events.contains(n)) return no("não há o evento " + n);
                        if (story.lacks_piece(n)) return no("o evento " + n + " fala da peça dele, com eu, e nenhuma desta cena o tem: ponha evento.nome = \"" + n + "\" numa peça, ou comece um evento que não use eu");  // sem ela, a chave própria ficaria na partida sem dono
                        return ScriptReply{Value(story.call(n, story.piece_of(n))), ""};
                    }}, "evento"});
    list.push_back({{"em_evento", "Diz se há um evento prendendo o jogo.", {}, "sim ou não", [&story](const Arguments&) { return ScriptReply{Value(story.busy()), ""}; }}});
    Rule given = table;
    given.needed = false, given.about = "como ele ficou; sem isto, não muda";
    list.push_back({{"fim_da_batalha", "Acaba a batalha que um evento começou.", {{"como", "vitoria, derrota ou fuga", Rule::Text, 1, 20}, given}, "", [=](const Arguments& w) {
                        const std::string how = only(w, "como");
                        if (how != "vitoria" && how != "derrota" && how != "fuga") return no("como: é vitoria, derrota ou fuga");
                        if (w.contains("grupo")) if (const std::string why = receive(only(w, "grupo")); !why.empty()) return no(why);
                        return no(fight(how));
                    }, "grupo"}});
    return list;
}
}  // namespace atelie
