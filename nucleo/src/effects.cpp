// SPDX-License-Identifier: MIT
#include "atelie/effects.h"

#include <algorithm>
#include <cmath>

namespace atelie {
static constexpr double Slack = 1e-5;                       // em segundos: sessenta passos de 1/60 somam um segundo, mesmo com o resto da conta
static constexpr float Thin = .01f;                         // a carta de lado: largura zero, para `Sprite`, seria a do pedaço inteiro
static constexpr float TileW = 320, TileH = 180, Slant = .14f;  // a chuva é um pedaço que se repete, em pontos da cena, e cai um pouco de lado
static constexpr int DropsInTile = 160;
static constexpr Region White{0, 0, 32, 32}, Puff{32, 0, 32, 32};  // em `picture`

float bend(Curve c, float t) {
    t = std::clamp(t, 0.f, 1.f);
    switch (c) {
    case Curve::SlowStart: return t * t;
    case Curve::SlowEnd: return 1 - (1 - t) * (1 - t);
    case Curve::Spring: return 1 - std::exp(-6 * t) * std::cos(9.42477796f * t) * (1 - t);
    default: return t;
    }
}

Effects::Effects(uint64_t s) : seed(s), luck(s), veil{0, 0, 0, 0}, tone{1, 1, 1}, seen_veil(veil), seen_tone(tone), due_veil(veil), due_tone(tone) {
    switches = {{"deslizar", "peças que deslizam", true}, {"rodar", "peças que giram", true}, {"crescer", "peças que mudam de tamanho", true}, {"colorir", "peças que mudam de cor", false},
                {"opacidade", "peças que aparecem e somem aos poucos", false}, {"virar", "cartas que viram", true}, {"escurecer", "tela que escurece aos poucos", false}, {"tom", "cena que muda de tom aos poucos", false},
                {"tremer", "tela que treme", true}, {"chuva", "chuva", true}, {"poeira", "poeira", true}, {"golpe", "animação de golpe", false}};
}
bool Effects::turn(std::string_view name, bool on) {
    for (Switch& s : switches) if (s.name == name) return s.on = on, true;
    return false;
}
float Effects::chance() {                                   // splitmix64: o mesmo em toda máquina
    uint64_t z = luck += 0x9E3779B97F4A7C15u;
    z = (z ^ z >> 30) * 0xBF58476D1CE4E5B9u, z = (z ^ z >> 27) * 0x94D049BB133111EBu;
    return float((z ^ z >> 31) >> 40) / float(1 << 24);
}
void Effects::forget() { seen_veil = {0, 0, 0, 0}, seen_tone = {1, 1, 1}, calm = 1; }
void Effects::start(Editor& e) {
    editor = &e, moves.clear(), newest.clear(), cards.clear(), motes.clear(), drops.clear(), luck = seed;
    veil = {0, 0, 0, 0}, tone = {1, 1, 1}, due_veil = veil, due_tone = tone, shaking = {}, rain = raining = 0, fresh = true, veil_ahead = tone_ahead = false;
    for (int i = 0; i < DropsInTile; i++) {
        Drop d;
        d.x = chance(), d.y = chance(), d.speed = 260 + chance() * 140, d.length = 9 + chance() * 7;
        drops.push_back(d);
    }
}

// ---- a peça ----
Effects::Numbers Effects::read(const std::string& piece, const char* field, Numbers otherwise) const {
    const auto p = editor->piece(piece);
    const Value* v = p ? p->find(field) : nullptr;
    if (!v) return otherwise;
    if (const auto* one = v->as<double>()) return Numbers(otherwise.size(), *one);  // a escala pode ser um número só
    const auto* list = v->as<Numbers>();
    return list && list->size() == otherwise.size() ? *list : otherwise;
}
// Passa pelo comando do editor, com os limites de sempre. Peça apagada, ou valor que o jogo não aceita: nada muda, e o tempo segue até o aviso.
void Effects::write(const Move& m, const char* field, Value v) { editor->run("mudar", {{"peca", m.piece}, {"campo", field}, {"valor", std::move(v)}}); }
std::optional<Vec2> Effects::place(const std::string& id) const {
    auto p = editor->piece(id);
    if (!p) return {};
    Affine a = own_place(*p, true);
    while (!p->parent.empty()) {
        p = editor->piece(p->parent);
        if (!p) break;
        a = own_place(*p, true) * a;
    }
    return Vec2{a.at.x, a.at.y};
}
static Value size_value(double x, double y) { return x == y ? Value(x) : Value(Value::Numbers{x, y}); }

// ---- um movimento ----
Effects::Move* Effects::find(int id) {
    const auto i = std::lower_bound(moves.begin(), moves.end(), id, [](const Move& m, int n) { return m.id < n; });
    return i != moves.end() && i->id == id && !i->done ? &*i : nullptr;
}
int Effects::add(Move m) {
    if (moves.size() >= MostMoves) throw std::runtime_error("já há " + std::to_string(MostMoves) + " movimentos andando: espere um acabar");
    m.id = ++last, moves.push_back(std::move(m));
    return last;
}
bool Effects::claim(const Move& m, const std::string& what) {
    std::set<int>& ids = newest[{m.piece, what}];
    ids.insert(m.id);
    for (auto i = ids.end(); i != ids.begin();) if (!find(*--i)) { ids.erase(ids.begin(), i); break; }  // este já acabou, e não se cancela mais: os de antes dele não contam
    return *ids.rbegin() == m.id;
}
void Effects::settle(const Move& m) {
    for (Move& o : moves) if (o.id < m.id && o.kind == Flip && o.begun && !o.done && !o.swapped && o.piece == m.piece) swap(o);
}
void Effects::swap(Move& m) {
    settle(m), m.swapped = true;
    if (!m.file.empty() && claim(m, "imagem.arquivo")) write(m, "imagem.arquivo", m.file);
    if (!m.cut.empty() && claim(m, "imagem.pedaco")) write(m, "imagem.pedaco", m.cut);
}
// `crescer` é dono do tamanho, e `virar` só estreita o que houver: os dois andam juntos.
void Effects::paint(const Move& m, Card& c) {
    c.shown = {c.size[0] * c.wide, c.size[1]};
    write(m, "lugar.escala", size_value(c.shown[0], c.shown[1]));
}
void Effects::sync() {
    for (auto& [piece, c] : cards) if (editor->piece(piece)) if (const Numbers now = read(piece, "lugar.escala", {1, 1}); now != c.shown) c.size = c.shown = now;
}
// Só agora se lê de onde ele parte: o que veio antes, na sequência, já chegou. Quem mexia no mesmo valor o perde.
void Effects::begin(Move& m) {
    m.begun = true;
    if (m.kind != Shake && m.kind != Strike && !claim(m, switches[m.kind].name)) { m.lost = true; return; }  // esperou, e um pedido depois já passou na frente, ande ele ainda ou não. Da virada, resta a face: troca com a carta de lado, ou no fim
    if (m.kind != Strike) for (Move& o : moves) if (&o != &m && o.begun && !o.done && !o.lost && o.kind == m.kind && o.piece == m.piece) o.lost = true;
    if (m.kind == Flip) settle(m);                          // a virada de antes não troca mais depois desta
    switch (m.kind) {
    case Slide: m.from = read(m.piece, "lugar.em", {0, 0}); break;
    case Turn: m.from = read(m.piece, "lugar.giro", {0}); break;
    case Grow:
        m.from = cards.contains(m.piece) ? cards[m.piece].size : read(m.piece, "lugar.escala", {1, 1});
        for (size_t i = 0; i < 2; i++) if (m.from[i] < 0) m.to[i] = -m.to[i];  // a peça espelhada continua espelhada
        break;
    case Flip: {
        Card& c = cards[m.piece];
        if (!c.flip) c.size = c.shown = read(m.piece, "lugar.escala", {1, 1});
        c.flip = m.id;
        break;
    }
    case Tint: m.from = read(m.piece, "imagem.cor", {1, 1, 1}); break;
    case Fade: m.from = read(m.piece, "imagem.opacidade", {1}); break;
    case Veil:
        m.from = veil;
        if (m.to[3] == 0) std::copy_n(m.from.begin(), 3, m.to.begin());  // clareia sem mudar de cor no caminho
        else if (m.from[3] == 0) std::copy_n(m.to.begin(), 3, m.from.begin());
        break;
    case Tone: m.from = tone; break;
    case Rain: m.from = {rain}; break;
    case Shake: m.from = {double(chance()) * 6.28, double(chance()) * 6.28}; break;
    default: break;
    }
}
void Effects::show(Move& m, float part) {
    const double k = double(bend(m.curve, part));
    Numbers now(m.to.size());
    const auto between = [&](double least, double most) {  // no fim, o valor exato que o script pediu
        for (size_t i = 0; i < now.size(); i++) now[i] = part >= 1 ? m.to[i] : std::clamp(m.from[i] + (m.to[i] - m.from[i]) * k, least, most);
    };
    if (m.kind == Flip) {
        if ((m.lost ? part >= 1 : k >= .5) && !m.swapped) swap(m);  // de lado, troca a imagem
        if (m.lost) return;
        Card& c = cards[m.piece];
        c.wide = part >= 1 ? 1 : std::max(double(Thin), std::fabs(std::cos(k * 3.14159265358979)));
        paint(m, c);
        if (part >= 1) cards.erase(m.piece);
        return;
    }
    if (m.kind == Strike) {
        if (const auto at = m.piece.empty() ? std::nullopt : place(m.piece)) m.at = *at;
        return;
    }
    if (m.lost) return;
    switch (m.kind) {
    case Slide: between(-1e6, 1e6), write(m, "lugar.em", now); break;
    case Turn: between(-1e6, 1e6), write(m, "lugar.giro", now[0]); break;
    case Grow:
        between(-1e6, 1e6);
        for (size_t i = 0; i < 2; i++) now[i] = m.to[i] < 0 ? std::min(now[i], -.001) : std::max(now[i], .001);
        if (const auto c = cards.find(m.piece); c != cards.end()) c->second.size = now, paint(m, c->second);
        else write(m, "lugar.escala", size_value(now[0], now[1]));
        break;
    case Tint: between(0, 1), write(m, "imagem.cor", now); break;
    case Fade: between(0, 1), write(m, "imagem.opacidade", now[0]); break;
    case Veil: between(0, 1), veil = now, due_veil = at_once(m) || lighter(Veil, now, due_veil) ? now : due_veil; break;
    case Tone:
        between(0, 1), tone = now;
        for (size_t i = 0; i < now.size(); i++) due_tone[i] = at_once(m) ? now[i] : std::max(due_tone[i], now[i]);
        break;
    case Rain: between(0, 1), rain = now[0]; break;
    case Shake: {                                           // vai e volta umas dez vezes por segundo, cada vez menos
        const double left = part >= 1 ? 0 : m.to[0] * (1 - double(part)) * (1 - double(part));
        shaking = {float(left * std::sin(m.passed * 59 + m.from[0])), float(left * std::sin(m.passed * 71 + m.from[1]))};
        break;
    }
    default: break;
    }
}

// ---- o passo ----
std::vector<Effects::Notice> Effects::before(float seconds) {
    std::vector<Notice> notices;
    sync();
    std::vector<std::pair<int, double>> ended;              // quem acabou neste passo, e o tempo que sobrou: quem espera começa com ele, e a sequência dura a soma
    for (Move& m : moves) {
        double left = double(seconds);
        if (m.after) {
            if (find(m.after)) continue;
            for (const auto& [id, rest] : ended) if (id == m.after) left = rest;
            m.after = 0;
        }
        if (!m.begun) begin(m);
        const double whole = plays(m.kind) ? m.seconds : 0;
        m.passed += left * m.speed, m.done = m.passed >= whole - Slack;
        show(m, m.done ? 1 : float(m.passed / whole));
        const auto with = m.piece.empty() ? std::vector<Value>{} : std::vector<Value>{m.piece};
        if (m.kind == Strike) {
            m.player.advance(m.done ? 1e6f : float(left * m.speed));  // acabou: os quadros que faltam ainda avisam
            for (const std::string& cue : m.player.cues) notices.push_back({"aviso", {cue}});
        }
        if (!m.done) continue;
        if (!m.event.empty()) notices.push_back({m.event, with});
        ended.emplace_back(m.id, std::clamp((m.passed - whole) / m.speed, 0., left));
    }
    std::erase_if(moves, [](const Move& m) { return m.done; });
    if (moves.empty()) newest.clear();
    return notices;
}
void Effects::chase(double most, const Numbers& to_veil, const Numbers& to_tone) {
    const auto follow = [&](Numbers& seen, const Numbers& wanted) { for (size_t i = 0; i < seen.size(); i++) seen[i] += std::clamp(wanted[i] - seen[i], -most, most); };
    if (seen_veil[3] <= 0) std::copy_n(to_veil.begin(), 3, seen_veil.begin());  // o que não se vê pode mudar de cor de uma vez
    follow(seen_veil, to_veil), follow(seen_tone, to_tone);
}
// Aonde o escuro, ou o tom, chegaria só com o que já anda ou começaria no passo seguinte, e dele vale o último pedido: o que acaba nesse passo já conta, o que
// clareia vai até o fim, e o que leva tempo para escurecer fica onde está. Quem espera por outro que ainda não acabou continua esperando.
// `due`: até onde dá para escurecer com a tela aberta, que é aonde levou um pedido de zero segundo.
Effects::Numbers Effects::goal(Kind kind, Numbers& due) const {
    Numbers now = kind == Veil ? veil : tone, value = now;
    const auto by = newest.find({"", switches[kind].name});
    const int touched = by == newest.end() || by->second.empty() ? 0 : *by->second.rbegin();  // o último que já mexeu aqui: os pedidos antes dele estão superados
    std::set<int> running;                                  // os que o passo seguinte não acaba. Quem espera por um que já acabou, ou que acaba logo que o passo começa, não espera mais
    for (const Move& m : moves) {
        const bool waits = running.contains(m.after), instant = m.passed + m.speed / 60 >= (plays(m.kind) ? m.seconds : 0) - Slack;  // acaba no passo seguinte
        if (waits || !instant) running.insert(m.id);
        if (waits) continue;
        if (m.kind != kind || m.lost || m.id < touched) continue;
        Numbers to = m.to;
        if (kind == Veil && to[3] == 0) std::copy_n(now.begin(), 3, to.begin());  // clareia sem mudar de cor no caminho
        if (instant) now = to;
        if (at_once(m)) due = to;
        value = lighter(kind, to, now) ? to : now;
    }
    return value;
}
bool Effects::lighter(Kind kind, const Numbers& a, const Numbers& b) {
    if (kind == Veil) return a[3] < b[3];
    return a != b && std::equal(a.begin(), a.end(), b.begin(), [](double x, double y) { return x >= y; });
}
void Effects::idle(float seconds) {
    Numbers veil_due = due_veil, tone_due = due_tone, to_veil = goal(Veil, veil_due), to_tone = goal(Tone, tone_due);
    veil_ahead = tone_ahead = true;                         // `wanted` diz até quando
    // o que escurece com tempo espera, também no que a tela ainda não tinha alcançado dele
    if (to_veil[3] > seen_veil[3]) {
        to_veil[3] = std::min(to_veil[3], veil_due[3]);
        if (to_veil[3] <= seen_veil[3]) to_veil = seen_veil;
    }
    for (size_t i = 0; i < to_tone.size(); i++) if (to_tone[i] < seen_tone[i]) to_tone[i] = std::min(seen_tone[i], std::max(to_tone[i], tone_due[i]));
    chase(double(Swing * seconds), to_veil, to_tone);
}
// O que clareou na espera não volta a escurecer: fica onde está até o valor da cena chegar ali.
const Effects::Numbers& Effects::wanted(Kind kind, bool& ahead) const {
    const Numbers& now = kind == Veil ? veil : tone;
    const Numbers& seen = kind == Veil ? seen_veil : seen_tone;
    Numbers due = now;
    ahead = ahead && lighter(kind, seen, now) && lighter(kind, goal(kind, due), now);
    return ahead ? seen : now;
}
void Effects::after(float seconds) {
    const bool jump = fresh && calm >= .5;                  // cenas abertas uma atrás da outra também não piscam
    const double most = jump ? 1 : double(Swing * seconds);
    calm = jump ? 0 : calm + double(seconds);
    chase(most, Numbers(wanted(Veil, veil_ahead)), Numbers(wanted(Tone, tone_ahead))), fresh = false;
    if (rain > 0) raining += double(seconds);
    if (!plays(Dust)) motes.clear();
    for (Mote& m : motes) {
        m.age += seconds, m.at.x += m.speed.x * seconds, m.at.y += m.speed.y * seconds;
        m.speed.x -= m.speed.x * 2 * seconds, m.speed.y -= m.speed.y * 2 * seconds;
    }
    std::erase_if(motes, [](const Mote& m) { return m.age >= m.life; });
}
void Effects::at_once(const Move& m, Numbers& seen) const { if (fresh && calm >= .5 && m.seconds == 0 && !m.after) seen = m.to; }
void Effects::raise(Vec2 at, int count, Color color) {
    if (!plays(Dust)) return;
    for (int i = 0; i < count && motes.size() < MostDust; i++) {
        const float way = (chance() * 1.2f - 1.1f) * 3.14159265f, fast = 12 + chance() * 30;  // quase tudo para os lados e para cima
        Mote m{at, {std::cos(way) * fast, std::sin(way) * fast * .6f}, 0, .35f + chance() * .45f, 4 + chance() * 5, color};
        m.at.x += (chance() - .5f) * 8;
        motes.push_back(m);
    }
}

// ---- cancelar e apressar ----
std::vector<Effects::Move*> Effects::chain(int id) {
    std::vector<Move*> all;
    for (Move& m : moves) if (!id || m.id == id || std::any_of(all.begin(), all.end(), [&](const Move* o) { return o->id == m.after; })) all.push_back(&m);
    return all;
}
void Effects::cancel(int id) {
    sync();
    for (Move* m : chain(id)) {
        if (m->begun && !m->lost && m->kind == Flip) { Card& c = cards[m->piece]; c.wide = 1, paint(*m, c), cards.erase(m->piece); }  // a carta não fica de lado
        if (m->begun && !m->lost && m->kind == Shake) shaking = {};
        for (auto& [value, ids] : newest) ids.erase(m->id);
        m->done = true;
    }
    std::erase_if(moves, [](const Move& m) { return m.done; });
}
void Effects::hurry(int id, double times) {
    for (Move* m : chain(id)) if (times > 0) m->speed = times; else m->seconds = 0;
}

// ---- o que o script chama ----
void Effects::offer(std::vector<ScriptFunction>& list) {
    using A = const Arguments&;
    const auto number = [](A a, const char* name, double otherwise) { const auto i = a.find(name); return i == a.end() ? otherwise : *i->second.as<double>(); };
    const auto text = [](A a, const char* name) { const auto i = a.find(name); return i == a.end() ? std::string() : *i->second.as<std::string>(); };
    const auto numbers = [](A a, const char* name, size_t count, Numbers otherwise) {
        const auto i = a.find(name);
        if (i == a.end()) return otherwise;
        const auto* found = i->second.as<Numbers>();
        if (!found || found->size() != count) throw std::runtime_error(std::string(name) + ": é uma lista de " + std::to_string(count) + " números");
        return *found;
    };
    // Os quatro argumentos de todo movimento vão depois dos que são só dele, e antes dos raros.
    const auto rules = [](std::vector<Rule> own, double seconds, std::vector<Rule> rare = {}) {
        std::string usual = std::to_string(seconds);
        usual.erase(usual.find_last_not_of('0') + 1);
        own.push_back({"segundos", "quanto dura; sem isto, " + usual, Rule::Number, 0, 3600, false});
        own.push_back({"curva", "reta, comeco-suave, fim-suave ou mola; sem isto, fim-suave", Rule::Text, 0, 20, false});
        own.push_back({"aviso", "o evento que os scripts recebem quando acaba", Rule::Text, 1, 80, false});
        own.push_back({"depois", "o número do movimento que tem de acabar antes", Rule::Whole, 1, 2e9, false});
        own.insert(own.end(), rare.begin(), rare.end());
        return own;
    };
    const auto teach = [&](const char* name, const char* about, std::vector<Rule> r, const char* gives, std::function<std::optional<Value>(A)> run) {
        list.push_back({name, about, r, gives, [this, name = std::string(name), r, run = std::move(run)](A a) {
                            if (!editor) return ScriptReply{std::nullopt, name + ": a cena ainda não começou"};
                            if (const std::string wrong = editor->check(r, a); !wrong.empty()) return ScriptReply{std::nullopt, name + ": " + wrong};
                            try { return ScriptReply{run(a), ""}; } catch (const std::runtime_error& e) { return ScriptReply{std::nullopt, name + ": " + e.what()}; }
                        }});
    };
    const auto move = [=, this](Kind kind, A a, double seconds) {
        static constexpr const char* Curves[] = {"reta", "comeco-suave", "fim-suave", "mola"};
        Move m;
        m.kind = kind, m.piece = text(a, "peca"), m.event = text(a, "aviso"), m.after = int(number(a, "depois", 0)), m.seconds = number(a, "segundos", seconds);
        if (!m.piece.empty() && !editor->scene().flat) throw std::runtime_error("peca: só numa cena 2D");
        if (m.after > last) throw std::runtime_error("depois: ainda não há o movimento " + std::to_string(m.after) + ": só se espera por um que já foi pedido");
        if (const std::string name = text(a, "curva"); !name.empty()) {
            const auto i = std::find(std::begin(Curves), std::end(Curves), name);
            if (i == std::end(Curves)) throw std::runtime_error("curva: é reta, comeco-suave, fim-suave ou mola, e não " + name);
            m.curve = Curve(i - std::begin(Curves));
        }
        return m;
    };
    // Um lugar da cena: uma peça, ou [x, y].
    const auto where = [=, this](A a, std::string* piece) {
        const auto* id = a.find("onde")->second.as<std::string>();
        if (!id) { const auto at = numbers(a, "onde", 2, {}); return Vec2{float(at[0]), float(at[1])}; }
        if (!editor->scene().flat) throw std::runtime_error("onde: só numa cena 2D");
        const auto at = place(*id);
        if (!at) throw std::runtime_error("onde: não há peça " + *id);
        if (piece) *piece = *id;
        return *at;
    };
    const Rule piece{"peca", "a peça", Rule::OnePiece}, part{"quanto", "de 0 a 1", Rule::Number, 0, 1}, spot{"onde", "uma peça, ou [x, y] na cena", Rule::Any};
    const Rule color{"cor", "[vermelho, verde, azul], de 0 a 1", Rule::Any, 0, 1}, other_color{"cor", color.about, Rule::Any, 0, 1, false};
    const char* const Gives = "o número do movimento";

    teach("deslizar", "Leva a peça até um lugar.", rules({piece, {"em", "[x, y], a partir do pai dela", Rule::Any}}, .3), Gives, [=, this](A a) { Move m = move(Slide, a, .3); m.to = numbers(a, "em", 2, {}); return Value(add(m)); });
    teach("rodar", "Gira a peça até um ângulo.", rules({piece, {"giro", "graus; mais de 360 dá voltas", Rule::Number, -36000, 36000}}, .3), Gives, [=, this](A a) { Move m = move(Turn, a, .3); m.to = {number(a, "giro", 0)}; return Value(add(m)); });
    teach("crescer", "Leva a peça até um tamanho.", rules({piece, {"escala", "um número, ou [x, y]; 1 é o tamanho dela", Rule::Any, .001, 1000}}, .3), Gives, [=, this](A a) {
        Move m = move(Grow, a, .3);
        const auto* one = a.find("escala")->second.as<double>();
        m.to = one ? Numbers{*one, *one} : numbers(a, "escala", 2, {});
        return Value(add(m));
    });
    teach("colorir", "Leva a peça até uma cor, que multiplica a da imagem.", rules({piece, color}, .3), Gives, [=, this](A a) { Move m = move(Tint, a, .3); m.to = numbers(a, "cor", 3, {}); return Value(add(m)); });
    teach("opacidade", "Faz a peça aparecer ou sumir aos poucos.", rules({piece, {"quanto", "0 some, 1 aparece inteira", Rule::Number, 0, 1}}, .3), Gives, [=, this](A a) { Move m = move(Fade, a, .3); m.to = {number(a, "quanto", 1)}; return Value(add(m)); });
    teach("virar", "Vira a peça como uma carta: no meio, troca a imagem.", rules({piece, {"pedaco", "o pedaço da folha do outro lado: [x, y, largura, altura]", Rule::Any, 0, 65536, false}}, .4, {{"arquivo", "a imagem do outro lado, se é outra", Rule::Text, 1, 1000, false}}), Gives,
          [=, this](A a) { Move m = move(Flip, a, .4); m.cut = numbers(a, "pedaco", 4, {}), m.file = text(a, "arquivo"); return Value(add(m)); });
    teach("escurecer", "Cobre a tela com uma cor: 1 tapa tudo, 0 volta a ver.", rules({part}, .5, {other_color}), Gives, [=, this](A a) {
        Move m = move(Veil, a, .5);
        m.to = numbers(a, "cor", 3, {0, 0, 0}), m.to.push_back(number(a, "quanto", 1)), at_once(m, seen_veil);
        return Value(add(m));
    });
    teach("tom", "Muda o tom da cena: a cor multiplica tudo, e [1, 1, 1] é o normal.", rules({color}, .5), Gives, [=, this](A a) { Move m = move(Tone, a, .5); m.to = numbers(a, "cor", 3, {}), at_once(m, seen_tone); return Value(add(m)); });
    teach("tremer", "Treme a câmera, cada vez menos.", rules({{"forca", "em pontos da cena; sem isto, 4", Rule::Number, 0, 100, false}}, .4), Gives, [=, this](A a) { Move m = move(Shake, a, .4); m.to = {number(a, "forca", 4)}; return Value(add(m)); });
    teach("chuva", "Faz chover até mandar parar: 0 para, 1 é temporal.", rules({part}, 1), Gives, [=, this](A a) { Move m = move(Rain, a, 1); m.to = {number(a, "quanto", 0)}; return Value(add(m)); });
    teach("poeira", "Levanta um pouco de poeira.", {spot, {"quantas", "quantos pedacinhos; sem isto, 12", Rule::Whole, 1, 200, false}, other_color}, "", [=, this](A a) -> std::optional<Value> {
        const auto c = numbers(a, "cor", 3, {.91, .85, .69});
        raise(where(a, nullptr), int(number(a, "quantas", 12)), {float(c[0]), float(c[1]), float(c[2]), .7f});
        return {};
    });
    teach("golpe", "Toca uma animação em quadros por cima da cena, uma vez.",
          {{"folha", "a folha de quadros", Rule::Text, 1, 1000}, spot, {"toca", "o nome da animação; sem isto, a primeira", Rule::Text, 1, 80, false}, {"aviso", "o evento que os scripts recebem quando acaba", Rule::Text, 1, 80, false},
           {"depois", "o número do movimento que tem de acabar antes", Rule::Whole, 1, 2e9, false}, {"escala", "1 é o tamanho do quadro", Rule::Number, .01, 100, false}}, Gives, [=, this](A a) {
              Move m = move(Strike, a, 0);
              const std::string name = text(a, "folha"), clip = text(a, "toca");
              if (strips) m.strip = strips(name);
              const FrameSheet* const s = m.strip.sheet;
              if (!s || s->clips.empty()) throw std::runtime_error("folha: não há a folha de quadros " + name);
              const int i = clip.empty() ? 0 : s->find(clip);
              if (i < 0) throw std::runtime_error("toca: a folha " + name + " não tem a animação " + clip);
              if (s->clips[size_t(i)].loop) throw std::runtime_error("toca: a animação " + s->clips[size_t(i)].name + " repete sem fim: ponha repete = false nela");
              m.at = where(a, &m.piece), m.scale = float(number(a, "escala", 1)), m.seconds = double(s->clips[size_t(i)].seconds());
              m.player.sheet = s, m.player.play(s->clips[size_t(i)].name);
              return Value(add(m));
          });
    const Rule which{"movimento", "o número dele; sem isto, todos", Rule::Whole, 1, 2e9, false};
    teach("cancelar_movimento", "Para um movimento onde está, sem aviso, e os que esperavam por ele.", {which}, "", [=, this](A a) -> std::optional<Value> { cancel(int(number(a, "movimento", 0))); return {}; });
    teach("apressar_movimento", "Acelera um movimento, e os que esperam por ele.", {which, {"vezes", "2 é o dobro da velocidade; sem isto, acaba no próximo passo", Rule::Number, .01, 100, false}}, "",
          [=, this](A a) -> std::optional<Value> { hurry(int(number(a, "movimento", 0)), number(a, "vezes", 0)); return {}; });
}

// ---- o quadro ----
Pixels Effects::picture() {
    Pixels p{64, 32, 4, std::vector<uint8_t>(64 * 32 * 4, 255)};
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {  // à esquerda, branco; à direita, um floco redondo que some na beira
        const float d = std::max(0.f, 1 - std::hypot(float(x) - 15.5f, float(y) - 15.5f) / 15.5f);
        p.data[size_t(y * 64 + x + 32) * 4 + 3] = uint8_t(d * (2 - d) * 255);
    }
    return p;
}
void Effects::aim(Camera2D& c) const { c.at.x += shaking.x, c.at.y += shaking.y; }
void Effects::draw(Sprites& sprites, const Camera2D& camera, int width, int height, int art) {
    // O # não cabe no número de uma peça nem no de uma camada do mapa: ninguém usa estas por acaso.
    int over = sprites.find_layer("#efeitos"), cover = sprites.find_layer("#escuro");
    if (over < 0) over = sprites.add_layer({.name = "#efeitos", .order = 1'000'000});
    if (cover < 0) cover = sprites.add_layer({.name = "#escuro", .order = 1'000'001, .parallax = {0, 0}});
    const float w = float(width) / camera.zoom, h = float(height) / camera.zoom, across = std::hypot(w, h);
    for (const Mote& m : motes) {
        const float old = m.age / m.life, side = m.size * (1 + old);
        sprites.list.push_back({.image = art, .layer = over, .region = Puff, .at = m.at, .size = {side, side}, .color = with(m.color, m.color.a * (1 - old))});
    }
    if (const int count = int(std::lround(rain * DropsInTile)); count > 0 && plays(Rain)) {
        const float see_w = camera.turn == 0 ? w : across, see_h = camera.turn == 0 ? h : across;
        float big = 1;                                      // de muito longe, o pedaço cresce, para caber no teto
        const auto need = [&](float see, float tile) { return int(see / (tile * big)) + 2; };
        while (size_t(need(see_w, TileW) * need(see_h, TileH) * count) > MostDrops) big += .5f;
        const float tw = TileW * big, th = TileH * big, left = std::floor((camera.at.x - see_w / 2) / tw) * tw, top = std::floor((camera.at.y - see_h / 2) / th) * th;
        const float lean = std::atan(Slant) * 180 / 3.14159265f;
        for (int i = 0; i < count; i++) {
            const Drop& d = drops[size_t(i)];
            const double fell = raining * double(d.speed * big), x = std::fmod(double(d.x * tw) - fell * double(Slant), double(tw)), y = std::fmod(double(d.y * th) + fell, double(th));
            const Vec2 at{left + float(x < 0 ? x + double(tw) : x), top + float(y)};
            for (int r = 0; r < need(see_h, TileH); r++) for (int c = 0; c < need(see_w, TileW); c++)
                sprites.list.push_back({.image = art, .layer = over, .region = White, .at = {at.x + float(c) * tw, at.y + float(r) * th}, .size = {big, d.length * big}, .turn = lean, .color = hex(0xD4E4FF, .6f)});
        }
    }
    if (const Color t{float(seen_tone[0]), float(seen_tone[1]), float(seen_tone[2])}; t.r != 1 || t.g != 1 || t.b != 1)
        for (Sprite& s : sprites.list) s.color.r *= t.r, s.color.g *= t.g, s.color.b *= t.b;
    for (const Move& m : moves) {                           // o golpe brilha por cima, sem o tom
        if (m.kind != Strike || !m.begun || !plays(Strike)) continue;
        const Region r = m.player.region();
        sprites.list.push_back({.image = m.strip.image, .layer = over, .region = r, .at = m.at, .size = {r.w * m.scale, r.h * m.scale}, .order = 1});
    }
    if (seen_veil[3] > 0) sprites.list.push_back({.image = art, .layer = cover, .region = White, .size = {across * 1.1f, across * 1.1f}, .color = {float(seen_veil[0]), float(seen_veil[1]), float(seen_veil[2]), float(seen_veil[3])}});
}
}  // namespace atelie
