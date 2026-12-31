// SPDX-License-Identifier: MIT
#include "atelie/actions.h"

#include <charconv>
#include <set>
#include <sstream>
#include <utility>

#include "atelie/keyboard.h"

namespace atelie {
static Vec2 minus(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
static float size(Vec2 a) { return std::hypot(a.x, a.y); }
static float along(Vec2 a, Way w) { return w == Way::Left ? -a.x : w == Way::Right ? a.x : w == Way::Up ? -a.y : a.y; }  // na tela, para baixo é positivo

void Actions::bind(int action, std::vector<Source> sources) { states[action].sources = std::move(sources); }
float Actions::value(int action) const { const State* s = find(action); return s ? s->now : 0; }
bool Actions::pressed(int action) const { const State* s = find(action); return s && (s->happened || (s->now > .5f && s->before <= .5f)); }
bool Actions::released(int action) const { const State* s = find(action); return s && s->now <= .5f && s->before > .5f; }
std::optional<Vec2> Actions::place(int action) const { const State* s = find(action); return s ? s->place : std::nullopt; }

void Actions::read(const Moment& m) {
    follow(m);
    for (auto& [action, s] : states) {
        s.before = s.now, s.now = 0, s.happened = false, s.place.reset();
        for (const Source& from : s.sources) {
            std::optional<Vec2> place;
            const float v = m.lost ? 0 : measure(from, m, place);
            if (v > s.now) s.now = v, s.place = place;
            s.happened |= v > 0 && (from.kind == Source::Tap || from.kind == Source::Swipe);  // dois em quadros seguidos são dois
        }
    }
}

float Actions::measure(const Source& s, const Moment& m, std::optional<Vec2>& place) const {
    switch (s.kind) {
        case Source::Key: return std::find(m.held.begin(), m.held.end(), s.input) != m.held.end() ? 1.f : 0.f;
        case Source::Stick:
            for (const auto& a : m.sticks) if (a.axis == s.input) return std::clamp(a.value * s.sign, 0.f, 1.f);
            return 0;
        case Source::Tap:
            if (tap.fingers != s.fingers || !s.area.has(tap.place)) return 0;
            place = tap.place;
            return 1;
        case Source::Swipe: return swipe.fingers == s.fingers && swipe.way == s.way ? 1.f : 0.f;
        case Source::Pull:
            if (drag.fingers != s.fingers) return 0;
            place = drag.at;
            return std::clamp(along(gesture.pull, s.way) / (full_pull * m.mm), 0.f, 1.f);
        case Source::Touch:
            for (const Track& t : tracks) if (t.here && t.button && s.area.has(t.from)) { place = t.at; return 1; }
            return 0;
    }
    return 0;
}

// Os dedos deste quadro contra os do anterior, e o gesto que eles fazem juntos: começa com o primeiro dedo e acaba quando o último sai.
void Actions::follow(const Moment& m) {
    tap = {}, swipe = {}, drag = {};
    if (m.lost) { tracks.clear(), gesture = {}; return; }
    for (Track& t : tracks) t.here = t.fresh = false, t.before = t.at;
    for (const Finger& f : m.fingers) {
        const Vec2 at{f.x, f.y};
        const auto known = std::find_if(tracks.begin(), tracks.end(), [&](const Track& t) { return t.id == f.id; });
        if (known != tracks.end()) { known->at = at, known->here = true; continue; }
        bool button = false;
        for (const auto& [action, s] : states) for (const Source& from : s.sources) button |= from.kind == Source::Touch && from.area.has(at);
        tracks.push_back({f.id, at, at, at, button, true, true});
    }

    if (gesture.on) gesture.seconds += m.seconds;           // o tempo de antes do dedo encostar não é do gesto
    int stayed = 0, here = 0;
    for (const Track& t : tracks) {
        if (t.button || t.fresh) continue;
        const Vec2 whole = minus(t.at, t.from);
        gesture.far |= size(whole) > slop * m.mm;
        if (t.here) stayed++; else gesture.lifted++, gesture.carried.x += whole.x, gesture.carried.y += whole.y;
    }
    // Acaba quando não fica nenhum dos dedos, mesmo que outro encoste no mesmo quadro: assim dois polegares rápidos dão dois toques.
    if (gesture.on && !stayed) finish(m.mm);

    Vec2 center, moved, pull;
    std::vector<const Track*> pair;
    for (const Track& t : tracks) {
        if (t.button || !t.here) continue;
        if (!gesture.on) gesture = {}, gesture.on = true, gesture.from = t.at;
        here++, center.x += t.at.x, center.y += t.at.y, pull.x += t.at.x - t.from.x, pull.y += t.at.y - t.from.y;
        if (!t.fresh) moved.x += t.at.x - t.before.x, moved.y += t.at.y - t.before.y, pair.push_back(&t);
    }
    gesture.fingers = std::max(gesture.fingers, here);
    if (here && gesture.far) {
        const float n = float(here);
        gesture.pull = {pull.x / n, pull.y / n};
        drag.fingers = gesture.fingers, drag.from = gesture.from, drag.at = {center.x / n, center.y / n};
        if (stayed) drag.moved = {moved.x / float(stayed), moved.y / float(stayed)};
        if (pair.size() == 2) if (const float was = size(minus(pair[0]->before, pair[1]->before)); was > 0) drag.spread = size(minus(pair[0]->at, pair[1]->at)) / was;
    }
    std::erase_if(tracks, [](const Track& t) { return !t.here; });
}

// O que os dedos fizeram, agora que todos saíram.
void Actions::finish(float mm) {
    const Vec2 all{gesture.carried.x / float(gesture.lifted), gesture.carried.y / float(gesture.lifted)};
    if (!gesture.far && gesture.seconds <= quick_tap) tap = {gesture.fingers, gesture.from};
    if (gesture.far && gesture.seconds <= quick_swipe && size(all) >= long_swipe * mm)
        swipe = {gesture.fingers, std::fabs(all.x) > std::fabs(all.y) ? (all.x < 0 ? Way::Left : Way::Right) : (all.y < 0 ? Way::Up : Way::Down)};
    gesture = {};
}

// ---- os dedos do sistema ----
void Touches::down(int number, float x, float y) { up(number), list.push_back({number, {next++, x, y}, false, false, turn++, 0}); }
void Touches::move(int number, float x, float y) { for (One& o : list) if (o.number == number && !o.gone) o.finger.x = x, o.finger.y = y; }
void Touches::up(int number) { for (One& o : list) if (o.number == number && !o.gone) o.gone = true, o.ended = turn++; }
std::vector<Finger> Touches::take(bool& lost) {
    if (lost = std::exchange(cancelled, false); lost) return {};  // o jogo não olha os dedos deste quadro: quem já encostou de novo fica para o seguinte
    std::erase_if(list, [](const One& o) { return o.gone && o.seen; });
    std::vector<Finger> now;
    for (One& o : list) {                                   // dois toques seguidos entre dois quadros são dois toques, e não um de dois dedos
        const bool early = std::any_of(list.begin(), list.end(), [&](const One& other) { return other.gone && other.ended < o.began; });
        if (!early) now.push_back(o.finger), o.seen = true;
    }
    return now;
}

// ---- a gravação ----
static std::string text(float v) { char b[32]; const auto end = std::to_chars(b, b + sizeof b, v).ptr; return {b, end}; }  // o menor texto que volta ao mesmo número
std::string write_moment(const Moment& m, const Moment& before) {
    std::string s = text(m.seconds);
    if (m.width != before.width || m.height != before.height || m.mm != before.mm) s += " tela " + std::to_string(m.width) + " " + std::to_string(m.height) + " " + text(m.mm);
    for (const InputEnum k : m.held) s += std::string(" tecla ") + Keyboard::name(k);
    for (const auto& a : m.sticks) s += std::string(" eixo ") + Keyboard::name(a.axis) + " " + text(a.value);
    for (const Finger& f : m.fingers) s += " dedo " + std::to_string(f.id) + " " + text(f.x) + " " + text(f.y);
    if (m.look.x != 0 || m.look.y != 0) s += " olhar " + text(m.look.x) + " " + text(m.look.y);
    return s + (m.lost ? " solta\n" : "\n");
}

bool read_moments(const std::string& file, std::vector<Moment>& list, std::string& why) {
    list.clear();
    if (!file.starts_with(MomentsHeader)) { why = "não é uma gravação de momentos desta versão"; return false; }
    std::istringstream lines(file.substr(std::string(MomentsHeader).size()));
    Moment before;
    int at = 1;
    for (std::string line; std::getline(lines, line);) {
        at++;
        std::istringstream words(line);
        std::string word;
        bool ok = true;
        const auto number = [&](auto& v) {
            if (!(words >> word)) return ok = false;
            const auto [end, error] = std::from_chars(word.data(), word.data() + word.size(), v);
            return ok = error == std::errc{} && end == word.data() + word.size() && std::isfinite(double(v));
        };
        const auto name = [&](InputEnum& k) {
            ok = bool(words >> word);
            for (int i = 1; ok && i < Keyboard::Count; i++) if (word == Keyboard::name(InputEnum(i))) { k = InputEnum(i); return true; }
            return ok = false;
        };
        Moment m;
        m.width = before.width, m.height = before.height, m.mm = before.mm;
        std::set<int> ids;
        number(m.seconds), ok = ok && m.seconds >= 0;
        for (std::string what; ok && words >> what;) {
            InputEnum k = INPUT_NONE;
            float v = 0;
            Finger f = {};
            if (what == "tela") ok = number(m.width) && number(m.height) && number(m.mm) && m.width > 0 && m.height > 0 && m.mm > 0;
            else if (what == "tecla" && name(k)) m.held.push_back(k);
            else if (what == "eixo" && name(k) && number(v) && k >= GPAD_LX && k <= GPAD_RY && std::fabs(v) <= 1) m.sticks.push_back({k, v});
            else if (what == "dedo" && number(f.id) && number(f.x) && number(f.y) && ids.insert(f.id).second) m.fingers.push_back(f);
            else if (what == "olhar") ok = number(m.look.x) && number(m.look.y);
            else if (what == "solta") m.lost = true;
            else ok = false;
        }
        if (!ok || !m.width) { why = "não entendi a linha " + std::to_string(at) + ": " + line.substr(0, 80); list.clear(); return false; }
        list.push_back(m), before = m;
    }
    return true;
}
}  // namespace atelie
