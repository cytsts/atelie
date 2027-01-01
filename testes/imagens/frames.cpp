// SPDX-License-Identifier: MIT
// A animação em quadros, só com números: a mesma animação a 30, 60 e 144 quadros por segundo e com passos irregulares dura o mesmo e dá os mesmos
// avisos na mesma ordem; quem toca, com velocidade, pausa e troca; e o arquivo em texto, que volta igual byte a byte e recusa o estragado com a linha.
// Uso: frames <pasta deste teste> <pasta onde gravar>
#include <cmath>
#include <cstdio>
#include <functional>

#include "atelie/frames_file.h"
#include "atelie/image.h"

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
    s.heading = "# SPDX-License-Identifier: MIT\n", s.image = "heroi.png", s.grid = {.columns = 8, .w = 16, .h = 16};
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

// ---- o arquivo ----
static const char* const Text = "# SPDX-License-Identifier: MIT\n[folha]\nformato = 1\nimagem = \"heroi.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 8\n\n"
                                "[anda]\nquadros = [9, 8, 10, 8]\ntempo = [0.11, 0.07, 0.11, 0.13]\nrepete = true\naviso.outro-passo = [2]\naviso.passo = [0]\n\n"
                                "[pula]\nquadros = [16, 17, 18]\ntempo = [0.1, 0.35, 0.1]\nrepete = false\naviso.chao = [2]\naviso.salto = [1]\n\n"
                                "[para]\nquadros = [8]\ntempo = 1\nrepete = true\n";
static std::string said(const Flaws& f) { std::string s; for (const Flaw& one : f) s += "\n   " + one.say(); return s.empty() ? "\n   nada" : s; }

static void file(const std::string& here, const std::string& folder) {
    const FrameSheet s = hero();
    Flaws f;
    check(frame_flaws(s).empty() && write_frames(s) == Text, "a folha sai num texto só, sempre igual:\n" + write_frames(s));
    const auto back = read_frames(Text, f);
    check(back && *back == s, "o texto volta a ser a mesma folha" + said(f));
    check(back && write_frames(*back) == Text, "gravar, ler e gravar de novo dá o mesmo texto, byte a byte");

    const std::vector<uint8_t> bytes = load_file(here + "/heroi.quadros.toml");
    const std::string example(bytes.begin(), bytes.end());
    const auto shown = load_frames(here + "/heroi.quadros.toml", f);
    check(shown && !example.empty() && write_frames(*shown) == example, "o exemplo do guia volta igual byte a byte" + said(f));
    check(shown && shown->clips.size() == 3 && shown->clips[2].frames[1].region == Region{16, 32, 16, 24} && shown->clips[2].frames[1].cue == "salto" && !shown->clips[2].loop && shown->clips[1].frames[1].seconds == .15f,
          "e traz os pedaços soltos, os tempos, os avisos e o que não repete");
    if (shown) {
        FramePlayer p;
        p.sheet = &*shown, p.play("anda"), p.advance(.3f);
        check(p.cues == Cues{"passo", "passo"} && p.region() == Region{32, 16, 16, 16}, "e toca como a folha feita por código");
    }

    // Escrito à mão: os campos em outra ordem, um tempo por quadro mesmo sendo iguais, uma lista em duas linhas, linhas em branco, fim de linha do Windows e sem
    // `repete`.
    const auto hand = read_frames("\n# à mão\r\n\r\n[corre]\r\naviso.pe = [ 1 ]\r\ntempo = [0.050,\r\n  5e-2]\r\n\r\n\r\nquadros = [ 1,2 ]\r\n[folha]\r\ngrade.colunas = 4\r\ngrade.espaco = 1\r\ngrade.quadro = [8, 8]\r\nformato = 1\r\n", f);
    const char* tidy = "# à mão\n\n[folha]\nformato = 1\ngrade.quadro = [8, 8]\ngrade.colunas = 4\ngrade.espaco = 1\n\n[corre]\nquadros = [1, 2]\ntempo = 0.05\nrepete = true\naviso.pe = [1]\n";
    check(hand && write_frames(*hand) == tidy, "o escrito à mão é lido, e sai arrumado" + said(f) + (hand ? "\n" + write_frames(*hand) : ""));
    const auto again = read_frames(tidy, f);
    check(hand && again && *again == *hand && write_frames(*again) == tidy, "e o arrumado não muda mais");
    check(hand && hand->clips[0].loop && hand->grid == FrameGrid{.columns = 4, .w = 8, .h = 8, .gap = 1}, "sem dizer, a animação repete");

    FrameSheet mixed = s;
    mixed.clips[2].frames.push_back({.region = {1.5f, 2, 3, 4}, .seconds = .25f});
    const auto loose = read_frames(write_frames(mixed), f);
    check(write_frames(mixed).ends_with("[para]\npedacos = [0, 16, 16, 16, 1.5, 2, 3, 4]\ntempo = [1, 0.25]\nrepete = true\n") && loose && write_frames(*loose) == write_frames(mixed),
          "com um pedaço solto, a animação inteira vai em pedaços, e volta igual");

    const std::string path = folder + "/frames-teste.quadros.toml";
    check(save_frames(s, path, f) && f.empty(), "a folha se grava no disco" + said(f));
    const auto loaded = load_frames(path, f);
    check(loaded && *loaded == s, "e volta dele igual");
    FrameSheet broken = s;
    broken.clips[0].frames[0].seconds = 0;
    check(!save_frames(broken, path, f) && f.size() == 1 && f[0].piece == "anda" && f[0].field == "tempo", "folha com defeito não se grava");
    const auto kept = load_frames(path, f);
    check(kept && *kept == s, "e a que estava no disco fica");
    check(!load_frames(folder + "/nao-ha.quadros.toml", f) && f.size() == 1 && f[0].say().find("não consegui ler") != std::string::npos, "arquivo que não há é recusado com o motivo");
    remove(path.c_str());
}

// O que não pode ser gravado, numa folha feita por código: cada um dá um defeito só, que diz onde.
static void flaws() {
    const auto one = [](const char* what, const char* clip, const char* field, const std::function<void(FrameSheet&)>& spoil) {
        FrameSheet s = hero();
        spoil(s);
        const Flaws f = frame_flaws(s);
        check(f.size() == 1 && f[0].piece == clip && f[0].field == field, std::string("não se grava ") + what + said(f));
    };
    one("tempo zero", "anda", "tempo", [](FrameSheet& s) { s.clips[0].frames[2].seconds = 0; });
    one("tempo negativo", "anda", "tempo", [](FrameSheet& s) { s.clips[0].frames[2].seconds = -1; });
    one("tempo que não é número", "pula", "tempo", [](FrameSheet& s) { s.clips[1].frames[0].seconds = NAN, s.clips[1].frames[1].seconds = INFINITY; });
    one("animação sem quadro", "para", "quadros", [](FrameSheet& s) { s.clips[2].frames.clear(); });
    one("quadro da grade sem grade", "anda", "quadros", [](FrameSheet& s) { s.grid = {}, s.clips.resize(1); });
    one("grade sem tamanho", "folha", "grade.quadro", [](FrameSheet& s) { s.grid.w = 0; });
    one("grade sem coluna", "folha", "grade.colunas", [](FrameSheet& s) { s.grid.columns = 0; });
    one("beira negativa", "folha", "grade.beira", [](FrameSheet& s) { s.grid.margin = -1; });
    one("espaço negativo", "folha", "grade.espaco", [](FrameSheet& s) { s.grid.gap = -1; });
    one("pedaço sem largura", "para", "pedacos", [](FrameSheet& s) { s.clips[2].frames[0] = {.region = {0, 0, 0, 16}}; });
    one("pedaço fora da folha", "para", "pedacos", [](FrameSheet& s) { s.clips[2].frames[0] = {.region = {-1, 0, 16, 16}}; });
    one("nome com maiúscula", "Anda", "", [](FrameSheet& s) { s.clips[0].name = "Anda"; });
    one("nome vazio", "", "", [](FrameSheet& s) { s.clips[0].name = ""; });
    one("o nome da folha", "folha", "", [](FrameSheet& s) { s.clips[0].name = "folha"; });
    one("nome repetido", "anda", "", [](FrameSheet& s) { s.clips[1].name = "anda"; });
    one("aviso com espaço", "anda", "aviso.o passo", [](FrameSheet& s) { s.clips[0].frames[0].cue = "o passo"; });
    one("imagem com letra de controle", "folha", "imagem", [](FrameSheet& s) { s.image = "a\nb.png"; });
    one("imagem fora do UTF-8", "folha", "imagem", [](FrameSheet& s) { s.image = "\xE3.png"; });
    one("topo que não é comentário", "", "", [](FrameSheet& s) { s.heading = "oi\n"; });
    one("topo sem fim de linha", "", "", [](FrameSheet& s) { s.heading = "# oi"; });
}

// Cada arquivo estragado é recusado, na linha certa, com o que fazer.
static void refusals() {
    const std::string top = "[folha]\nformato = 1\ngrade.quadro = [16, 16]\ngrade.colunas = 8\n\n[anda]\n";  // o que vem depois está na linha 7
    const std::string walk = top + "quadros = [0, 1, 2]\n";                                                  // e depois deste, na 8
    const auto refused = [](const std::string& text, int line, const char* says, size_t many = 1) {
        Flaws f;
        const auto s = read_frames(text, f);
        const bool ok = !s && f.size() == many && f[0].line == line && f[0].say().find(says) != std::string::npos;
        check(ok, "recusa na linha " + std::to_string(line) + ", com \"" + says + "\": " + text.substr(0, 120) + "\n   disse:" + said(f));
    };
    refused("", 0, "falta a linha [folha]");
    refused("[anda]\nquadros = [0]\ntempo = 1\n", 0, "falta a linha [folha]");
    refused("tempo = 1\n" + walk, 1, "antes dos campos vem a linha [folha]");
    refused("\xEF\xBB\xBF" + walk, 1, "marca invisível");
    refused("[folha]\nimagem = \"a.png\"\n", 1, "falta formato = 1");
    refused("[folha]\nformato = \"1\"\n", 2, "falta formato = 1");
    refused("[folha]\nformato = 1.5\n", 2, "falta formato = 1");
    refused("[folha]\nformato = 2\nnovidade = {}\n[anda]\n", 2, "mais novo");
    refused(top + "quadros = [0]\ntempo = 1\n[anda]\n", 9, "já é da animação da linha 6");
    refused(top + "quadros = [0]\ntempo = 1\n[folha]\n", 9, "já é da animação da linha 1");
    refused(top + "quadros = [0]\ntempo = 1\ntempo = 2\n", 9, "já está na linha 8");
    refused("[folha]\nformato = 1\n[Anda]\nquadros = [0]\n", 3, "minúsculas sem acento");
    refused("[folha]\nformato = 1\n[anda\n", 3, "minúsculas sem acento");
    refused("[folha]\nformato = 1\n[anda] x\n", 3, "uma linha só com [nome-dela]");
    refused("[folha]\nformato = 1\n[]\n", 3, "minúsculas sem acento");
    refused("[folha]\nformato = 1\n[\"anda\"]\n", 3, "minúsculas sem acento");
    refused(walk + "tempo\n", 8, "não entendi a linha");
    refused(walk + "tempo 1\n", 8, "não entendi a linha");
    refused(walk + "tempo = \n", 8, "não entendi o valor");
    refused(walk + "tempo = 0,1\n", 8, "se escreve com ponto");
    refused(walk + "tempo = 1 2\n", 8, "sobrou algo");
    refused(walk + "tempo = 1 # um segundo\n", 8, "só no topo");
    refused(walk + "# um segundo\ntempo = 1\n", 8, "só no topo");
    refused(walk + "tempo = [0.1,\n0.2, 0.3\n", 8, "falta o ] da lista");
    refused(walk + "tempo = [0.1, # o primeiro\n0.2, 0.3]\n", 8, "só no topo", 2);  // e a linha que sobrou
    refused(walk + "tempo = [0.1 0.2 0.3]\n", 8, "vírgula");
    refused(walk + "tempo = \"r\xE3pido\"\n", 8, "não é UTF-8");
    refused("# \x01\n" + walk + "tempo = 1\n", 1, "letra de controle");
    refused(walk + "<<<<<<< HEAD\ntempo = 1\n", 8, "briga do git");

    refused(top + "tempo = 1\n", 6, "de um jeito só");
    refused(walk + "pedacos = [0, 0, 16, 16]\ntempo = 1\n", 6, "de um jeito só");
    refused(top + "quadros = 3\ntempo = 1\n", 7, "lista dos números dos quadros");
    refused(top + "quadros = [0, 1.5]\ntempo = 1\n", 7, "lista dos números dos quadros");
    refused(top + "quadros = [0, -1]\ntempo = 1\n", 7, "lista dos números dos quadros");
    refused(top + "quadros = [\"um\"]\ntempo = 1\n", 7, "lista dos números dos quadros");
    refused(top + "quadros = [1e9]\ntempo = 1\n", 7, "lista dos números dos quadros");
    refused(top + "quadros = []\ntempo = 1\n", 7, "ao menos um quadro");
    refused(top + "pedacos = []\ntempo = 1\n", 6, "ao menos um quadro");
    refused(top + "pedacos = [0, 0, 16]\ntempo = 1\n", 7, "quatro números por quadro");
    refused(top + "pedacos = [0, 0, 16, 0]\ntempo = 1\n", 7, "largura e altura maiores que zero");
    refused(top + "pedacos = [0, -2, 16, 16]\ntempo = 1\n", 7, "nenhum negativo");
    refused(top + "pedacos = [0, 0, 1e300, 16]\ntempo = 1\n", 7, "pontos da folha");
    refused(walk, 6, "falta tempo");
    refused(walk + "tempo = \"rápido\"\n", 8, "é em segundos");
    refused(walk + "tempo = true\n", 8, "é em segundos");
    refused(walk + "tempo = 0\n", 8, "maior que zero");
    refused(walk + "tempo = -0.1\n", 8, "maior que zero");
    refused(walk + "tempo = 1e300\n", 8, "maior que zero");
    refused(walk + "tempo = [0.1, 0, 0.1]\n", 8, "maior que zero");
    refused(walk + "tempo = [0.1, 0.2]\n", 8, "tem 2 tempos para 3 quadros");
    refused(walk + "tempo = [0.1,\n  0.2]\n", 8, "tem 2 tempos para 3 quadros");  // a linha é a em que o campo começa
    refused(walk + "tempo = []\n", 8, "tem 0 tempos para 3 quadros");
    refused(walk + "tempo = 1\nrepete = \"sim\"\n", 9, "é true ou false");
    refused(walk + "tempo = 1\nrepete = 1\n", 9, "é true ou false");
    refused(walk + "tempo = 1\nvelocidade = 2\n", 9, "a animação tem quadros ou pedacos, tempo, repete e aviso.nome");
    refused(walk + "tempo = 1\naviso = [0]\n", 9, "a animação tem quadros ou pedacos, tempo, repete e aviso.nome");
    refused(walk + "tempo = 1\naviso.Passo = [0]\n", 9, "o nome do aviso");
    refused(walk + "tempo = 1\naviso. = [0]\n", 9, "o nome do aviso");
    refused(walk + "tempo = 1\naviso.passo = 0\n", 9, "lista dos quadros que avisam");
    refused(walk + "tempo = 1\naviso.passo = []\n", 9, "tire a linha");
    refused(walk + "tempo = 1\naviso.passo = [0.5]\n", 9, "lista dos quadros que avisam");
    refused(walk + "tempo = 1\naviso.passo = [3]\n", 9, "tem 3 quadros, contados do zero: não há o 3");
    refused(walk + "tempo = 1\naviso.passo = [1]\naviso.salto = [0, 1]\n", 10, "o quadro 1 já avisa passo");
    refused(walk + "tempo = 1\naviso.passo = [1, 1]\n", 9, "o quadro 1 já avisa passo");

    refused("[folha]\nformato = 1\n\n[anda]\nquadros = [0]\ntempo = 1\n", 5, "a folha não diz a grade");
    refused("[folha]\nformato = 1\ngrade.quadro = [16, 16]\n", 1, "falta grade.colunas");
    refused("[folha]\nformato = 1\ngrade.colunas = 8\n", 1, "falta grade.quadro");
    refused("[folha]\nformato = 1\ngrade.beira = 1\n", 1, "falta grade.quadro");
    refused("[folha]\nformato = 1\ngrade.quadro = [16]\ngrade.colunas = 8\n", 3, "a largura e a altura de um quadro");
    refused("[folha]\nformato = 1\ngrade.quadro = [16, 0]\ngrade.colunas = 8\n", 3, "a largura e a altura de um quadro");
    refused("[folha]\nformato = 1\ngrade.quadro = 16\ngrade.colunas = 8\n", 3, "a largura e a altura de um quadro");
    refused("[folha]\nformato = 1\ngrade.quadro = [16, 16]\ngrade.colunas = 0\n", 4, "quantos quadros a folha tem por linha");
    refused("[folha]\nformato = 1\ngrade.quadro = [16, 16]\ngrade.colunas = 2.5\n", 4, "quantos quadros a folha tem por linha");
    refused(top.substr(0, top.find("\n[anda]")) + "grade.beira = -1\n", 5, "a beira da folha");
    refused(top.substr(0, top.find("\n[anda]")) + "grade.espaco = \"2\"\n", 5, "o espaço entre dois quadros");
    refused("[folha]\nformato = 1\nimagem = 3\n", 3, "é o arquivo da folha");
    refused("[folha]\nformato = 1\nimagem = \"\"\n", 3, "tire a linha");
    refused("[folha]\nformato = 1\nimagem = \"a\\u0001.png\"\n", 3, "sem letra de controle");
    refused("[folha]\nformato = 1\ntipo = \"2d\"\n", 3, "a folha tem formato, imagem");

    Flaws f;
    std::string many = "[folha]\nformato = 1\n";
    for (int i = 0; i < 30; i++) many += "?\n";
    check(!read_frames(many, f) && f.size() == 21 && f[20].say() == "e mais 10" && f[0].line == 3 && f[19].line == 22, "muitos defeitos vêm em ordem de linha, e só os vinte primeiros");
    check(!read_frames(walk + "tempo = 1 2\naviso.passo = [9]\nrepete = \"sim\"\n", f) && f.size() == 1 && f[0].line == 8, "primeiro vêm os defeitos de escrita; os de conteúdo ficam para depois");
    check(!read_frames(walk + "tempo = 1\naviso.passo = [9]\nrepete = \"sim\"\n[pula]\nquadros = [0]\n", f) && f.size() == 3 && f[0].line == 9 && f[1].line == 10 && f[2].line == 11 && f[2].piece == "pula" && f[0].say() == "linha 9, anda, aviso.passo: a animação tem 3 quadros, contados do zero: não há o 9",
          "os de conteúdo vêm todos juntos, cada um com a linha, a animação e o campo" + said(f));
}

int main(int argc, char** argv) {
    if (argc < 3) return printf("uso: %s <pasta deste teste> <pasta onde gravar>\n", argv[0]), 2;
    time_rules(), cues(), player(), file(argv[1], argv[2]), flaws(), refusals();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors ? 1 : 0;
}
