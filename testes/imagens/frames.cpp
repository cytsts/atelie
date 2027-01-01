// SPDX-License-Identifier: MIT
// A animação em quadros, só com números: a mesma animação a 30, 60 e 144 quadros por segundo e com passos irregulares dura o mesmo e dá os mesmos
// avisos na mesma ordem; e quem toca, com velocidade, pausa e troca.
#include <cmath>
#include <cstdio>
#include <functional>

#include "atelie/frames.h"

using namespace atelie;
using Cues = std::vector<std::string>;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(double a, double b, double slack = 1e-4) { return std::fabs(a - b) <= slack; }

// O herói dos testes. Anda em quatro quadros de tempos diferentes, 0,11 + 0,07 + 0,11 + 0,13 = 0,42 s a volta, com um aviso no primeiro e outro no
// terceiro; pula uma vez só, em 0,1 + 0,35 + 0,1 = 0,55 s; e fica parado.
static constexpr double Lap = .42, Jump = .55;
static constexpr double Ends[4] = {.11, .18, .29, .42};     // quando acaba cada quadro de "anda"
static FrameSheet hero() {
    FrameSheet s;
    s.image = "heroi.png", s.grid = {.columns = 8, .w = 16, .h = 16};
    FrameClip& walk = s.add("anda", {9, 8, 10, 8}, .11f);
    walk.frames[1].seconds = .07f, walk.frames[3].seconds = .13f, walk.frames[0].cue = "passo", walk.frames[2].cue = "outro-passo";
    FrameClip& jump = s.add("pula", {16, 17, 18}, .1f, false);
    jump.frames[1].seconds = .35f, jump.frames[1].cue = "salto", jump.frames[2].cue = "chao";
    s.add("para", {8}, 1);
    return s;
}
static int walk_frame(double t) { t = std::fmod(t, Lap); int f = 0; while (t >= Ends[f]) f++; return f; }  // a conta feita à mão
static Cues walk_cues(double t) {                           // os avisos de "anda" do começo até `t`, na ordem
    Cues all;
    for (int lap = 0;; lap++) for (const auto& [at, cue] : {std::pair{0., "passo"}, {Ends[1], "outro-passo"}}) { if (lap * Lap + at > t) return all; all.push_back(cue); }
}

// Toca `name` por `seconds`, em passos do tamanho que `step` diz, e conta o que aconteceu.
struct Told { Cues cues; double time = 0, ended = -1, longest = 0; int frame = 0; };
static Told play(const FrameSheet& s, const char* name, double seconds, const std::function<double(int)>& step) {
    FramePlayer p;
    p.sheet = &s, p.play(name);
    Told t;
    double clock = 0;
    for (int i = 0; clock < seconds; i++) {
        const double dt = std::min(step(i), seconds - clock);
        p.advance(float(dt)), clock += dt, t.longest = std::max(t.longest, dt);
        t.cues.insert(t.cues.end(), p.cues.begin(), p.cues.end());
        if (p.ended() && t.ended < 0) t.ended = clock;
    }
    t.time = p.time(), t.frame = p.frame();
    return t;
}
struct Pace { const char* name; std::function<double(int)> step; };
static std::vector<Pace> paces() {
    const auto dice = [](int i) { uint32_t x = uint32_t(i) * 2654435761u + 12345; x ^= x >> 15, x *= 2246822519u, x ^= x >> 13; return double(x % 10000) / 10000; };
    return {{"30 quadros por segundo", [](int) { return 1 / 30.; }}, {"60 quadros por segundo", [](int) { return 1 / 60.; }}, {"144 quadros por segundo", [](int) { return 1 / 144.; }},
            {"passos irregulares", [dice](int i) { return .001 + .05 * dice(i); }},
            {"travadas de mais de uma volta", [dice](int i) { return i % 7 == 3 ? .5 + dice(i) : .002 + .02 * dice(i); }},
            {"um passo só", [](int) { return 1e9; }}};
}

// O teste principal: o tempo é que manda, nunca o número de quadros desenhados.
static void time_rules() {
    const FrameSheet s = hero();
    for (const double seconds : {.05, .3, 1., 3.3, 7.77, 10.}) {
        const Cues want = walk_cues(seconds);
        for (const Pace& pace : paces()) {
            const Told t = play(s, "anda", seconds, pace.step);
            const std::string with = std::string(", com ") + pace.name + " em " + std::to_string(seconds) + " s";
            check(t.frame == walk_frame(seconds), "o quadro de agora sai do tempo que passou" + with + ": deu o " + std::to_string(t.frame));
            check(near(t.time, std::fmod(seconds, Lap)), "a volta está no mesmo instante" + with);
            check(t.cues == want, "os mesmos avisos, na mesma ordem" + with + ": deu " + std::to_string(t.cues.size()) + " e eram " + std::to_string(want.size()));
        }
    }
    check(walk_cues(10).size() == 48 && walk_cues(.3) == Cues{"passo", "outro-passo"}, "a conta à mão: em dez segundos cabem 24 voltas começadas, com dois avisos cada");
    for (const Pace& pace : paces()) {
        const Told t = play(s, "pula", 3, pace.step);
        const std::string with = std::string(", com ") + pace.name;
        check(t.ended >= Jump - 1e-4 && t.ended - t.longest <= Jump + 1e-4, "a que não repete dura o que os tempos dela somam, no primeiro passo depois do fim" + with + ": acabou em " + std::to_string(t.ended));
        check(t.frame == 2 && near(t.time, Jump), "e para no último quadro" + with);
        check(t.cues == Cues{"salto", "chao"}, "avisa uma vez só, mesmo parada no fim por muito tempo" + with);
    }
}

static void cues() {
    const FrameSheet s = hero();
    FramePlayer p;
    p.sheet = &s;
    p.advance(1);
    check(p.cues.empty() && !p.clip() && p.frame() == 0 && p.region() == Region{} && !p.ended(), "sem animação, não há o que tocar nem o que avisar");
    p.play("anda"), p.advance(0);
    check(p.cues == Cues{"passo"}, "o primeiro quadro também é alcançado, ao começar");
    p.advance(0), check(p.cues.empty(), "parado no mesmo quadro, não avisa de novo");
    p.advance(.05f), check(p.cues.empty() && p.frame() == 0, "nem andando dentro dele");
    p.advance(.2f);
    check(p.cues == Cues{"outro-passo"} && p.frame() == 2, "um passo que pula um quadro inteiro avisa o marcado em que chegou");
    p.advance(.1f), check(p.cues.empty() && p.frame() == 3, "quadro sem marca não avisa");
    p.advance(.1f), check(p.cues == Cues{"passo"} && p.frame() == 0, "a volta seguinte alcança o primeiro de novo");
    p.advance(float(Lap * 2 + .2));
    check((p.cues == Cues{"outro-passo", "passo", "outro-passo", "passo", "outro-passo"}) && p.frame() == 2, "um passo de mais de duas voltas avisa cada quadro marcado por que passou, na ordem");
    p.advance(.01f), check(p.cues.empty(), "e os avisos são só os do último passo");

    p.play("anda", true), p.advance(float(Lap * 50.5));
    check(p.cues.size() == 102 && near(p.time(), Lap / 2, 1e-3), "cinquenta voltas num passo ainda avisam todas");
    p.play("anda", true), p.advance(1e9f);
    check(p.cues.size() <= 3 && p.time() >= 0 && p.time() < float(Lap), "um passo absurdo não trava: só a última volta avisa");
    p.play("anda", true), p.advance(INFINITY), p.advance(NAN), p.advance(-1);
    check(p.frame() == 0 && p.time() == 0, "tempo que não existe, ou para trás, não anda");

    FrameSheet one;
    one.add("pisca", {3}, 1).frames[0].cue = "piscou";
    p.sheet = &one;
    check(!p.clip() && p.region() == Region{}, "trocada a folha, a animação da outra não vale mais");
    p.play("pisca"), p.advance(3.5f);
    check(p.cues == Cues(4, "piscou") && near(p.time(), .5), "e a da folha nova começa do zero, mesmo com o mesmo número; a de um quadro só avisa a cada volta");
    one.clips[0].frames[0].seconds = 0, p.play("pisca", true), p.advance(5);
    check(p.cues == Cues{"piscou"} && p.frame() == 0 && !p.ended(), "quadro sem tempo não anda nem trava");
}

static void player() {
    const FrameSheet s = hero();
    FramePlayer p;
    check(!p.play("anda"), "sem folha, não toca");
    p.sheet = &s;
    check(p.play("anda") && p.clip() == &s.clips[0] && p.region() == Region{16, 16, 16, 16}, "tocar começa do primeiro quadro, e o pedaço da folha sai pronto para a imagem");
    p.advance(.15f);
    check(p.frame() == 1 && p.region() == Region{0, 16, 16, 16} && near(p.time(), .15), "o pedaço muda com o tempo");
    check(p.play("anda") && near(p.time(), .15), "pedir a que já toca não a recomeça");
    check(!p.play("voa") && p.clip() == &s.clips[0] && near(p.time(), .15), "pedir a que não existe deixa a de antes tocando");
    check(p.play("anda", true) && p.time() == 0 && p.frame() == 0, "a não ser que se mande recomeçar");
    p.advance(.15f), p.play("pula");
    check(p.clip() == &s.clips[1] && p.frame() == 0 && p.time() == 0 && p.region() == Region{0, 32, 16, 16}, "trocar de animação começa a outra do primeiro quadro");

    p.paused = true, p.advance(1);
    check(p.time() == 0 && p.cues.empty() && !p.ended(), "em pausa o tempo não anda");
    p.paused = false, p.speed = 2, p.advance(.1f);
    check(near(p.time(), .2) && p.cues == Cues{"salto"}, "a velocidade multiplica o tempo");
    p.advance(.17f), check(!p.ended() && p.cues == Cues{"chao"}, "no dobro da velocidade ainda falta um pouco aos 0,27 s");
    p.advance(.01f), check(p.ended() && p.cues.empty(), "e acaba na metade do tempo");
    p.advance(1), check(p.ended() && p.cues.empty() && p.frame() == 2, "acabada, fica no último quadro, calada");
    check(p.play("pula") && p.ended(), "pedir a mesma, já acabada, não a recomeça");
    p.play("pula", true), p.speed = .5f, p.advance(.3f);
    check(near(p.time(), .15) && p.frame() == 1, "na metade da velocidade leva o dobro");
    p.speed = 0, p.advance(1), check(near(p.time(), .15) && p.cues.empty(), "velocidade zero fica parada");
    p.speed = -1, p.advance(1), check(near(p.time(), .15), "e não toca de trás para a frente");

    FrameSheet loose;
    loose.grid = {.columns = 4, .w = 16, .h = 24, .margin = 1, .gap = 2};
    loose.add("mista", {5}).frames.push_back({.region = {3, 4, 50, 60}, .seconds = .2f});
    p = {}, p.sheet = &loose, p.play("mista");
    check(p.region() == Region{19, 27, 16, 24}, "o quadro da grade leva em conta a beira e o espaço");
    p.advance(.1f), check(p.region() == Region{3, 4, 50, 60}, "e o pedaço solto vale como está");
    check(near(loose.clips[0].seconds(), .3) && near(s.clips[0].seconds(), Lap) && near(s.clips[1].seconds(), Jump), "a volta dura a soma dos tempos dos quadros");
    check(s.find("pula") == 1 && s.find("voa") == -1, "a animação se acha pelo nome");
    loose.clips.clear(), p.advance(1);
    check(!p.clip() && p.frame() == 0 && p.region() == Region{}, "se a folha muda por baixo, quem toca não se perde");
}

int main() {
    time_rules(), cues(), player();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
