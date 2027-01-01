// SPDX-License-Identifier: MIT
// Os movimentos e efeitos, só com números: o valor no tempo, a sequência, o aviso, cancelar e apressar; a peça apagada no meio; cada efeito desligado
// com o mesmo fim; a tela que não pisca; a chuva e a poeira com teto e sorteio próprio. E cada exemplo do guia, rodado.
#include <array>
#include <chrono>
#include <cstdio>

#include "atelie/effects.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(double a, double b, double slack = 1e-4) { return std::fabs(a - b) <= slack; }
static constexpr float Step = 1 / 60.f;

// Uma cena 2D com um herói, um inimigo e uma carta, o script e os efeitos, como um jogo os ligaria.
struct World {
    Editor editor;
    Effects effects;
    FrameSheet cuts;
    std::unique_ptr<Script> script;
    std::vector<std::string> said, heard;                   // o que o script disse, e os avisos que saíram
    Camera2D camera;
    Sprites sprites;

    explicit World(const std::string& text = "", uint64_t seed = 1) : editor([] { Scene s; s.flat = true; return s; }()), effects(seed) {
        for (const char* line : {"criar nome=\"Herói\" numero=\"heroi\" em=[0, 0]", "criar nome=\"Inimigo\" numero=\"inimigo\" em=[50, 10]", "criar nome=\"Carta\" numero=\"carta\" em=[10, 20]", "mudar peca=\"carta\" campo=\"imagem.pedaco\" valor=[0, 0, 16, 24]"}) editor.run(line);
        cuts.grid = {.columns = 4, .w = 32, .h = 32};
        cuts.add("corte", {0, 1, 2, 3}, .1f, false).frames[2].cue = "acertou";
        cuts.add("gira", {0, 1}, .1f);
        effects.strips = [this](const std::string& name) { return name == "arte/corte.quadros.toml" ? Effects::Strip{&cuts, 1} : Effects::Strip{}; };
        effects.start(editor);
        auto list = script_functions(editor, [this](const std::string& line) { said.push_back(line); });
        effects.offer(list);
        script = lua_script(list);
        if (!text.empty()) run(text);
    }
    void run(const std::string& text) { script->load(text, "teste.lua"); check(!script->error(), script->error() ? script->error()->say() : ""); }
    void step(int times = 1, float seconds = Step) {
        for (int i = 0; i < times; i++) {
            for (const auto& n : effects.before(seconds)) heard.push_back(n.event), script->send(n.event, n.with);
            script->send(Script::Step, {seconds});
            effects.after(seconds);
        }
    }
    const Value* field(const char* piece, const char* name) { const auto i = editor.scene().pieces.find(piece); return i == editor.scene().pieces.end() ? nullptr : i->second.find(name); }
    double at(const char* piece, const char* name, size_t k = 0) {
        const Value* v = field(piece, name);
        if (!v) return -999;
        if (const auto* n = v->as<double>()) return *n;
        return v->as<Value::Numbers>()->at(k);
    }
    void draw(int w = 320, int h = 180) { sprites.list.clear(), sprites.list.push_back({.image = 2, .size = {10, 10}}), effects.draw(sprites, camera, w, h, 0); }
    size_t drawn(const char* layer, int image) { size_t n = 0; for (const Sprite& s : sprites.list) n += s.image == image && sprites.layers[size_t(s.layer)].name == layer; return n; }
    std::string picture() {                                 // tudo o que iria para a placa, em texto
        draw();
        sprites.arrange(camera, {{64, 32, Filter::Linear}, {128, 32, Filter::Point}, {16, 16, Filter::Point}}, 320, 180);
        return {reinterpret_cast<const char*>(sprites.quads.data()), sprites.quads.size() * sizeof(Sprites::Quad)};
    }
};
using Heard = std::vector<std::string>;

static void curves() {
    bool ends = true, forward = true;
    float most = 0;
    for (const Curve c : {Curve::Straight, Curve::SlowStart, Curve::SlowEnd, Curve::Spring}) {
        ends &= bend(c, 0) == 0 && bend(c, 1) == 1 && bend(c, -3) == 0 && bend(c, 7) == 1;
        for (int i = 1; i <= 100; i++) if (c == Curve::Spring) most = std::max(most, bend(c, float(i) / 100)); else forward &= bend(c, float(i) / 100) > bend(c, float(i - 1) / 100);
    }
    check(ends && forward, "toda curva começa em 0 e acaba em 1, e só a mola volta");
    check(most > 1.03f && most < 1.3f, "a mola passa um pouco do ponto");
    check(bend(Curve::SlowStart, .25f) < .25f && bend(Curve::SlowEnd, .25f) > .25f && bend(Curve::Straight, .25f) == .25f, "começo suave anda menos no começo, e fim suave, mais");
}

static void moves() {
    World w("m = deslizar{peca = 'heroi', em = {100, -40}, segundos = 1, curva = 'reta', aviso = 'chegou'}\nassert(math.type(m) == 'integer')\nfunction chegou(peca) dizer('chegou ' .. peca) end");
    w.step(30);
    check(near(w.at("heroi", "lugar.em"), 50, .01) && near(w.at("heroi", "lugar.em", 1), -20, .01) && w.heard.empty(), "no meio do tempo, está no meio do caminho");
    w.step(29);
    check(w.heard.empty() && w.at("heroi", "lugar.em") < 100, "não chega antes da hora");
    w.step();
    check(*w.field("heroi", "lugar.em") == Value(Vec2{100, -40}) && w.said == Heard{"chegou heroi"} && w.effects.moving() == 0, "em sessenta passos de 1/60 chega ao valor exato, e avisa com a peça");
    w.step(60);
    check(w.heard == Heard{"chegou"}, "o aviso sai uma vez só");

    bool exact = true;                                      // com número quebrado, a conta do caminho quase nunca fecha no último dígito
    for (int i = 1; i < 60; i++) { World odd("deslizar('heroi', {" + std::to_string(i) + " / 7, 0.1}, 0.05)"); odd.editor.run("mover peca=\"heroi\" em=[0.3, 0.7]"), odd.step(4), exact &= odd.at("heroi", "lugar.em") == i / 7. && odd.at("heroi", "lugar.em", 1) == .1; }
    check(exact, "o valor do fim é o que o script pediu, até o último dígito");

    World all("rodar('heroi', 90, .5)\ncrescer('heroi', 2, .5)\ncolorir('heroi', {1, 0, .5}, .5)\nopacidade('heroi', 0, .5)\ncrescer('inimigo', {2, 3}, .5)");
    all.step(15);
    check(all.at("heroi", "lugar.giro") > 0 && all.at("heroi", "lugar.giro") < 90 && all.at("heroi", "lugar.escala") > 1 && all.at("heroi", "imagem.cor", 1) < 1 && all.at("heroi", "imagem.opacidade") < 1, "giro, tamanho, cor e transparência andam juntos, a partir do padrão de cada um");
    all.step(15);
    check(all.at("heroi", "lugar.giro") == 90 && *all.field("heroi", "lugar.escala") == Value(2) && *all.field("heroi", "imagem.cor") == Value(Value::Numbers{1, 0, .5}) && all.at("heroi", "imagem.opacidade") == 0 && all.at("inimigo", "lugar.escala", 1) == 3, "e chegam todos exatos");
    World spring("opacidade('heroi', .5, 0)\nopacidade{peca = 'heroi', quanto = 1, segundos = 1, curva = 'mola', depois = 1}");
    bool inside = true;
    for (int i = 0; i < 70; i++) spring.step(), inside &= spring.at("heroi", "imagem.opacidade") <= 1;
    check(inside && spring.at("heroi", "imagem.opacidade") == 1, "a mola não passa do limite de uma cor ou transparência");
}

static void order() {
    const char* text = "a = deslizar{peca = 'heroi', em = {10, 0}, segundos = .25, curva = 'reta', aviso = 'um'}\nb = deslizar{peca = 'heroi', em = {10, 30}, segundos = .25, curva = 'reta', depois = a, aviso = 'dois'}\n"
                       "rodar{peca = 'heroi', giro = 10, segundos = .5, aviso = 'junto'}";
    World w(text), coarse(text), one(text);
    w.step(20);
    check(w.at("heroi", "lugar.em") == 10 && near(w.at("heroi", "lugar.em", 1), 10, .01) && w.heard == Heard{"um"}, "o segundo só começa quando o primeiro acaba, e parte de onde ele chegou");
    w.step(10), coarse.step(5, .1f), one.step(1, .5f);
    const Heard told{"um", "dois", "junto"};
    check(w.heard == told && coarse.heard == told && one.heard == told && *one.field("heroi", "lugar.em") == Value(Vec2{10, 30}) && *coarse.field("heroi", "lugar.em") == Value(Vec2{10, 30}), "a sequência dura a soma, em trinta passos, em cinco ou num só");
    World late("rodar('heroi', 1, 0)");
    late.step(2), late.run("deslizar{peca = 'heroi', em = {1, 1}, segundos = 0, depois = 1}"), late.step();
    check(late.at("heroi", "lugar.em") == 1, "esperar por quem já acabou é começar já");

    World twice("deslizar{peca = 'heroi', em = {100, 0}, segundos = 1, aviso = 'velho'}");
    twice.step(10);
    twice.run("deslizar{peca = 'heroi', em = {0, 50}, segundos = .2, aviso = 'novo'}");
    twice.step(60);
    check(*twice.field("heroi", "lugar.em") == Value(Vec2{0, 50}) && twice.heard == Heard{"novo", "velho"}, "dois no mesmo valor: vale o mais novo, e os dois avisam");
}

static void stops() {
    World w("a = deslizar{peca = 'heroi', em = {100, 0}, segundos = 1, aviso = 'a'}\ndeslizar{peca = 'heroi', em = {0, 0}, segundos = 1, depois = a, aviso = 'b'}\nrodar{peca = 'inimigo', giro = 90, segundos = 1, aviso = 'c'}\nfunction para() cancelar_movimento(a) end");
    w.step(30);
    const double middle = w.at("heroi", "lugar.em");
    w.script->send("para"), w.step(120);
    check(middle > 10 && middle < 100 && w.at("heroi", "lugar.em") == middle && w.heard == Heard{"c"}, "cancelado, fica onde está e não avisa, nem quem esperava por ele; o resto segue");
    World fast("a = deslizar{peca = 'heroi', em = {100, 0}, segundos = 1, aviso = 'a'}\ndeslizar{peca = 'heroi', em = {0, 0}, segundos = 1, depois = a, aviso = 'b'}\napressar_movimento(a, 4)");
    fast.step(14);
    check(fast.heard.empty(), "quatro vezes mais rápido não é já");
    fast.step(1);
    check(fast.heard == Heard{"a"}, "é em um quarto do tempo");
    fast.step(15);
    check(fast.heard == Heard{"a", "b"} && fast.at("heroi", "lugar.em") == 0, "e quem esperava por ele também se apressa");
    for (const bool middle : {true, false}) {               // um espera, outro pedido depois acaba, e o último é cancelado
        World w3("x = rodar('inimigo', 9, .5)\ndeslizar{peca = 'heroi', em = {1, 0}, segundos = .1, depois = x}\n" + std::string(middle ? "deslizar('heroi', {2, 0}, .1)\n" : "") + "function outro() z = deslizar('heroi', {3, 0}, 1) end\nfunction para() cancelar_movimento(z) end");
        w3.step(10), w3.script->send("outro"), w3.step(5), w3.script->send("para");
        const double left = w3.at("heroi", "lugar.em");
        w3.step(60);
        check(w3.at("heroi", "lugar.em") == (middle ? left : 1) && left != 1, middle ? "cancelado o último, o antigo que esperava não passa por cima do que já acabou" : "e, sem outro no meio, o que esperava anda");
    }
    World skip("a = deslizar{peca = 'heroi', em = {100, 0}, segundos = 9, aviso = 'a'}\ndeslizar{peca = 'heroi', em = {7, 0}, segundos = 9, depois = a, aviso = 'b'}\ngolpe{folha = 'arte/corte.quadros.toml', onde = 'inimigo', aviso = 'c'}\nfunction pula() apressar_movimento() end");
    skip.step(3), skip.script->send("pula"), skip.step();
    check(skip.heard == Heard{"a", "b", "aviso", "c"} && skip.at("heroi", "lugar.em") == 7 && skip.effects.moving() == 0, "apressar sem dizer qual acaba tudo no próximo passo, com todos os avisos");

    World gone("deslizar{peca = 'heroi', em = {100, 0}, segundos = .5, aviso = 'a'}\nvirar{peca = 'heroi', segundos = .5, aviso = 'b'}\ngolpe{folha = 'arte/corte.quadros.toml', onde = 'heroi', aviso = 'c'}\nfunction some() apagar('heroi') end");
    gone.step(5), gone.script->send("some"), gone.step(40), gone.draw();
    check(!gone.script->error() && gone.heard == Heard{"aviso", "c", "a", "b"} && gone.editor.scene().pieces.size() == 2, "peça apagada no meio não derruba nada, e os avisos saem na hora de sempre");
}

static void flips() {
    World w("virar('carta', {16, 0, 16, 24}, .4, 'reta', 'virou')");
    double least = 9, before = 0;
    for (int i = 0; i < 24; i++) {
        w.step();
        const double wide = w.at("carta", "lugar.escala");
        if (w.at("carta", "imagem.pedaco") == 0) before = wide;
        least = std::min(least, wide);
    }
    check(least > .009 && least < .02 && before < .15, "a carta fica de lado, nunca com largura zero, e é aí que a imagem troca");
    check(w.at("carta", "imagem.pedaco") == 16 && *w.field("carta", "lugar.escala") == Value(1) && w.heard == Heard{"virou"}, "no fim, do outro lado e do tamanho de antes");
    World cut("mudar('carta', 'lugar.escala', {2, 1})\nlocal a = virar('carta', {16, 0, 16, 24}, .4)\nfunction para() cancelar_movimento(a) end");
    cut.step(10), cut.script->send("para");
    check(cut.at("carta", "lugar.escala") == 2 && cut.at("carta", "lugar.escala", 1) == 1, "cancelada no meio, a carta não fica de lado");
    World mirror("mudar('carta', 'lugar.escala', {-1, 1})\ncrescer('carta', 2, .2)");
    bool sided = true;
    for (int i = 0; i < 12; i++) mirror.step(), sided &= mirror.at("carta", "lugar.escala") <= -1 && mirror.at("carta", "lugar.escala", 1) >= 1;
    check(sided && *mirror.field("carta", "lugar.escala") == Value(Value::Numbers{-2, 2}), "a peça espelhada cresce sem desvirar");
    mirror.run("virar('carta', {16, 0, 16, 24}, .2)"), mirror.step(20);
    check(*mirror.field("carta", "lugar.escala") == Value(Value::Numbers{-2, 2}), "nem ao virar como carta");
    World again("virar('carta', {16, 0, 16, 24}, .8)");
    again.step(20), again.run("virar('carta', {32, 0, 16, 24}, .1)"), again.step(60);
    check(again.at("carta", "imagem.pedaco") == 32 && *again.field("carta", "lugar.escala") == Value(1), "virar de novo no meio: vale a última imagem, no tamanho certo");
    World early("virar('carta', {16, 0, 16, 24}, 1)");
    early.step(5), early.run("virar('carta', {32, 0, 16, 24}, .1)"), early.step(80);
    check(early.at("carta", "imagem.pedaco") == 32, "mesmo que a primeira ainda não tivesse chegado ao meio");
    for (const std::string last : {"pedaco = {32, 0, 16, 24}", "arquivo = 'b.png'", "pedaco = {32, 0, 16, 24}, arquivo = 'b.png'"}) {
        World three("virar{peca = 'carta', pedaco = {16, 0, 16, 24}, arquivo = 'a.png', segundos = .8}");
        three.step(), three.run("crescer('carta', 2)"), three.step(), three.run("virar{peca = 'carta', segundos = .1, " + last + "}"), three.step();
        check(three.field("carta", "imagem.arquivo") != nullptr, "a virada de antes mostra a face dela assim que outra começa");
        three.step(80);
        check(three.at("carta", "imagem.pedaco") == (last[0] == 'p' ? 32 : 16) && *three.field("carta", "imagem.arquivo") == Value(last.find("b.png") == last.npos ? "a.png" : "b.png") && three.at("carta", "lugar.escala") == 2, "virar, crescer e virar: fica a face da última, com " + last);
    }
    const std::string newer = "virar{peca = 'carta', pedaco = {32, 0, 16, 24}, segundos = .6}";
    World alone(newer), behind("x = rodar('heroi', 9, .1)\nvirar{peca = 'carta', pedaco = {16, 0, 16, 24}, arquivo = 'a.png', segundos = .8, depois = x}\n" + newer);
    bool same = true;
    double shown = 9;
    for (int i = 0; i < 70; i++) {
        alone.step(), behind.step();
        same &= alone.at("carta", "lugar.escala") == behind.at("carta", "lugar.escala") && alone.at("carta", "imagem.pedaco") == behind.at("carta", "imagem.pedaco");
        if (shown == 9 && behind.field("carta", "imagem.arquivo")) shown = behind.at("carta", "lugar.escala");
    }
    check(same, "a virada antiga que esperava não toma a largura da mais nova que já anda");
    check(shown < .2, "e a face dela entra com a carta de lado: " + std::to_string(shown));
    World late("x = rodar('heroi', 9, .5)\nvirar{peca = 'carta', pedaco = {16, 0, 16, 24}, segundos = .4, depois = x, aviso = 'velha'}\nvirar{peca = 'carta', pedaco = {32, 0, 16, 24}, segundos = .2}");
    bool still = true;
    for (int i = 0; i < 70; i++) {
        late.step();
        still &= i < 15 || (late.at("carta", "lugar.escala") == 1 && late.at("carta", "imagem.pedaco") == 32);
    }
    check(still && late.heard == Heard{"velha"}, "a virada antiga que começa depois de a mais nova acabar não mexe na carta, e avisa");
    for (const int when : {5, 15}) {                        // a virada leva 24 passos, e troca de face no 12
        World stop("virar('carta', {16, 0, 16, 24}, .8)\nlocal n\nfunction outra() n = virar('carta', {32, 0, 16, 24}, .4, 'reta') end\nfunction para() cancelar_movimento(n) end");
        stop.step(2), stop.script->send("outra"), stop.step(when), stop.script->send("para"), stop.step(60);
        check(stop.at("carta", "imagem.pedaco") == (when > 12 ? 32 : 16) && *stop.field("carta", "lugar.escala") == Value(1), "cancelar a virada nova no passo " + std::to_string(when) + " deixa a face em que a carta estava");
    }
    World both("crescer('carta', 3, 1)");
    both.step(20), both.run("virar('carta', {16, 0, 16, 24}, .2)"), both.step(60);
    check(*both.field("carta", "lugar.escala") == Value(3) && both.at("carta", "imagem.pedaco") == 16, "virar enquanto cresce acaba no tamanho pedido");
}

// Virar e crescer a mesma carta: o caminho inteiro, e não só o fim.
static void together() {
    const std::string flip = "v = virar{peca = 'carta', pedaco = {16, 0, 16, 24}, segundos = .4", grow = "c = crescer{peca = 'carta', escala = 3, segundos = .8, curva = 'reta'";
    const auto wide = [](World& w) { return w.at("carta", "lugar.escala"); };
    const auto high = [&](World& w) { return w.field("carta", "lugar.escala")->as<double>() ? std::fabs(wide(w)) : w.at("carta", "lugar.escala", 1); };
    for (const bool first : {true, false}) for (const bool wait : {true, false}) for (const double side : {1., -1.}) {
        const std::string rest = wait ? ", depois = a}\n" : "}\n", what = std::string(first ? "virar e crescer" : "crescer e virar") + (wait ? ", depois de outro" : "") + (side < 0 ? ", espelhada" : "");
        World w(std::string("mudar('carta', 'lugar.escala', {") + (side < 0 ? "-1" : "1") + ", 1})\n" + (wait ? "a = deslizar('carta', {10, -40}, .2)\n" : "") + (first ? flip + rest + grow + rest : grow + rest + flip + rest));
        if (wait) w.step(12);                               // no passo em que o primeiro acaba os outros dois já começam, sem tempo de sobra
        double least = 9, most = 0, before = 1, cut = 0, turned = 9;
        bool sided = true;
        for (int i = 0; i < 60; i++) {
            w.step();
            const double x = wide(w) * side, y = high(w), now = w.at("carta", "imagem.pedaco");
            if (now != cut) turned = std::min(turned, x / y), cut = now;
            least = std::min(least, x / y), most = std::max(most, std::fabs(y - before)), before = y, sided &= x > 0;
        }
        check(least < .1, what + ": a carta fica estreita: " + std::to_string(least));
        check(most > .03 && most < .05, what + ": o tamanho sobe aos poucos: " + std::to_string(most));
        check(cut == 16 && turned < .2, what + ": a face troca com ela de lado: " + std::to_string(turned));
        check(sided && *w.field("carta", "lugar.escala") == (side < 0 ? Value(Value::Numbers{-3, 3}) : Value(3)), what + ": e acaba no valor exato, do mesmo lado");
    }
    const std::string both = flip + ", aviso = 'virou'}\n" + grow + ", aviso = 'cresceu'}\nfunction faz() ";
    World one(both + "cancelar_movimento(v) end");
    one.step(8);
    const double tall = high(one);
    one.script->send("faz");
    check(tall > 1.2 && *one.field("carta", "lugar.escala") == Value(tall), "cancelada a virada, a carta fica de frente no tamanho em que estava");
    one.step();
    check(high(one) > tall && high(one) < tall + .05 && wide(one) == high(one), "e continua a crescer");
    one.step(60);
    check(*one.field("carta", "lugar.escala") == Value(3) && one.heard == Heard{"cresceu"}, "até o valor exato");
    World two(both + "cancelar_movimento(c) end");
    two.step(8);
    const double stopped = high(two);
    two.script->send("faz"), two.step();
    check(high(two) == stopped && wide(two) < stopped * .9, "cancelado o crescer, a virada segue no tamanho em que parou");
    two.step(60);
    check(*two.field("carta", "lugar.escala") == Value(stopped) && two.heard == Heard{"virou"}, "e acaba nele");
    for (const char* size : {"2", "{-2, 1.5}"}) {
        World own(flip + "}\nfunction faz() mudar('carta', 'lugar.escala', " + size + ") end\nfunction para() mudar('carta', 'lugar.escala', " + size + ") cancelar_movimento(v) end");
        const Value wanted = size[0] == '2' ? Value(2) : Value(Value::Numbers{-2, 1.5});
        const double x = size[0] == '2' ? 2 : -2, y = size[0] == '2' ? 2 : 1.5;
        own.step(8), own.script->send("faz"), own.step();
        check(wide(own) / x > 0 && wide(own) / x < .5 && high(own) == y, std::string("o script muda o tamanho no meio da virada: ela segue com o novo, ") + size);
        own.step(40);
        check(*own.field("carta", "lugar.escala") == wanted, "e acaba nele, exato");
        World stop(flip + "}\nfunction para() mudar('carta', 'lugar.escala', " + size + ") cancelar_movimento(v) end");
        stop.step(8), stop.script->send("para");
        check(*stop.field("carta", "lugar.escala") == wanted, "mudado e cancelado na mesma hora, também");
    }
    World gone(both + "apagar('carta') end\nfunction volta() criar{nome = 'Carta', numero = 'carta'} end");
    gone.step(8), gone.script->send("faz"), gone.step(2);
    check(!gone.script->error() && !gone.field("carta", "lugar.escala"), "a carta apagada no meio não volta");
    gone.script->send("volta"), gone.step(60);
    check(!gone.script->error() && gone.heard == Heard{"virou", "cresceu"} && *gone.field("carta", "lugar.escala") == Value(3), "os dois avisam, e a que nasce com o mesmo número acaba no tamanho pedido");
}

// Cada par de efeitos, nas duas ordens, já ou depois de outro: a cada passo, o que um mostra sozinho é o que mostra com o outro ao lado.
static void pairs() {
    const std::pair<const char*, std::string> calls[] = {{"deslizar", "deslizar{peca = 'carta', em = {90, 50}"}, {"rodar", "rodar{peca = 'carta', giro = 30"}, {"crescer", "crescer{peca = 'carta', escala = {2, 3}"}, {"colorir", "colorir{peca = 'carta', cor = {.2, .5, 0}"},
        {"opacidade", "opacidade{peca = 'carta', quanto = 0"}, {"virar", "virar{peca = 'carta', pedaco = {16, 0, 16, 24}"}, {"escurecer", "escurecer{quanto = .8"}, {"tom", "tom{cor = {.5, .4, 1}"}, {"tremer", "tremer{forca = 5"}, {"chuva", "chuva{quanto = 1"},
        {"golpe", "golpe{folha = 'arte/corte.quadros.toml', onde = 'inimigo'"}, {"poeira", "poeira{onde = 'inimigo'"}};
    constexpr size_t Wide = 3, High = 4, ShakeX = 9, ShakeY = 10, Count = 14;
    const auto look = [](World& w) {
        w.draw();
        Camera2D c;
        w.effects.aim(c);
        const auto or_else = [&](const char* name, size_t k, double other) { return w.field("carta", name) ? w.at("carta", name, k) : other; };
        std::vector<double> all{w.at("carta", "lugar.em"), w.at("carta", "lugar.em", 1), or_else("lugar.giro", 0, 0), or_else("lugar.escala", 0, 1), or_else("lugar.escala", 1, 1), or_else("imagem.cor", 0, 1), or_else("imagem.cor", 1, 1), or_else("imagem.opacidade", 0, 1), w.at("carta", "imagem.pedaco"),
            double(c.at.x), double(c.at.y), double(w.sprites.list[0].color.r), double(w.sprites.list[0].color.g), 0, double(w.drawn("#efeitos", 0)), 0, 0, 0};
        for (const Sprite& s : w.sprites.list) {
            if (w.sprites.layers[size_t(s.layer)].name == "#escuro") all[13] = double(s.color.a);
            else if (s.image == 1) all[15] = double(s.region.x) + 1, all[16] = double(s.color.r), all[17] = double(s.at.x);
        }
        return all;
    };
    for (const bool wait : {false, true}) for (size_t a = 0; a < std::size(calls); a++) for (size_t b = 0; b < std::size(calls); b++) {
        if (a == b) continue;
        const auto line = [&](size_t i) { return calls[i].second + (std::string(calls[i].first) == "poeira" ? "" : std::string(std::string(calls[i].first) == "golpe" ? "" : ", segundos = .4") + (wait ? ", depois = a" : "")) + "}\n"; };
        const std::string start = wait ? "a = rodar('heroi', 9, .1)\n" : "", names = std::string(calls[a].first) + " e " + calls[b].first + (wait ? ", depois de outro" : "");
        World idle(start), one(start + line(a)), two(start + line(b)), both(start + line(a) + line(b));
        const bool dice = names.find("poeira") != names.npos && names.find("tremer") != names.npos;  // os dois sorteiam: o tremor e a vida de cada grão saem outros
        int wrong = 0;
        for (int i = 0; i < 36; i++) {
            idle.step(), one.step(), two.step(), both.step();
            const auto none = look(idle), x = look(one), y = look(two), z = look(both);
            for (size_t k = 0; k < z.size(); k++) {
                if (dice && (k == ShakeX || k == ShakeY || k == Count)) continue;
                if (!near(z[k], k == Wide || k == High ? x[k] * y[k] : x[k] + y[k] - none[k], 1e-3) && !wrong++) check(false, names + ": no passo " + std::to_string(i) + ", o valor " + std::to_string(k) + " é " + std::to_string(z[k]));
            }
        }
        check(!wrong, names + " andam juntos");
    }
}

// Cada efeito ligado, desligado e no movimento reduzido: o mesmo fim e os mesmos avisos, na mesma ordem dentro de cada um.
static void switches() {
    const std::pair<const char*, const char*> calls[] = {{"deslizar", "deslizar{peca = 'heroi', em = {9, 9}, aviso = 'fim'}"}, {"rodar", "rodar{peca = 'heroi', giro = 30, aviso = 'fim'}"}, {"crescer", "crescer{peca = 'heroi', escala = 2, aviso = 'fim'}"},
        {"colorir", "colorir{peca = 'heroi', cor = {1, 0, 0}, aviso = 'fim'}"}, {"opacidade", "opacidade{peca = 'heroi', quanto = 0, aviso = 'fim'}"}, {"virar", "virar{peca = 'carta', pedaco = {16, 0, 16, 24}, aviso = 'fim'}"},
        {"escurecer", "escurecer{quanto = 1, aviso = 'fim'}"}, {"tom", "tom{cor = {.5, .5, 1}, aviso = 'fim'}"}, {"tremer", "tremer{forca = 5, aviso = 'fim'}"}, {"chuva", "chuva{quanto = 1, aviso = 'fim'}"},
        {"poeira", "poeira('heroi')"}, {"golpe", "golpe{folha = 'arte/corte.quadros.toml', onde = 'heroi', aviso = 'fim'}"}};
    const Effects fresh;
    check(fresh.switches.size() == std::size(calls), "há uma chave para cada efeito");
    for (size_t i = 0; i < std::min(fresh.switches.size(), std::size(calls)); i++) {
        const auto& [name, call] = calls[i];
        const std::string who = name;
        check(fresh.switches[i].name == who && fresh.switches[i].on && !fresh.switches[i].about.empty(), "a chave " + who + " tem o nome da função, e nasce ligada");
        World on, off, calm, half;
        off.effects.turn(name, false), calm.effects.reduced = true;
        on.run(call), off.run(call), calm.run(call), half.run(call);
        off.step(1), calm.step(1), on.step(5), half.step(5);
        const Heard whole = who == "poeira" ? Heard{} : who == "golpe" ? Heard{"aviso", "fim"} : Heard{"fim"};
        check(off.heard == whole && off.effects.moving() == 0, who + " desligado: o aviso sai no primeiro passo");
        check((calm.effects.moving() == 0) == fresh.switches[i].moves || who == "poeira", who + " no movimento reduzido: " + (fresh.switches[i].moves ? "chega logo" : "continua"));
        check(half.heard.empty(), who + " ligado leva tempo");
        half.effects.turn(name, false), half.step(1);
        check(half.heard == whole && half.effects.moving() == 0, who + " desligado no meio acaba no passo seguinte");
        on.step(120), off.step(124), calm.step(124);
        check(on.heard == whole && calm.heard == whole, who + ": os mesmos avisos de todo jeito");
        check(on.editor.scene() == off.editor.scene() && on.editor.scene() == calm.editor.scene(), who + ": a cena acaba igual, ligado ou não");
        if (who == "chuva") { off.draw(), calm.draw(), on.draw(); check(on.drawn("#efeitos", 0) > 0 && off.drawn("#efeitos", 0) == 0 && calm.drawn("#efeitos", 0) == 0, "desligada, a chuva não aparece"); }
        else check(on.picture() == off.picture() && on.picture() == calm.picture(), who + ": e a tela acaba igual");
    }
    World dust, none;
    none.effects.turn("poeira", false);
    dust.run("poeira('heroi')"), none.run("poeira('heroi')"), dust.step(), none.step();
    check(dust.effects.dust() == 12 && none.effects.dust() == 0, "desligada, a poeira não sobe");
    World quiet("tremer(10, 1)"), shaken("tremer(10, 1)");
    quiet.effects.turn("tremer", false);
    float most = 0;
    for (int i = 0; i < 60; i++) { quiet.step(), shaken.step(); Camera2D a, b; quiet.effects.aim(a), shaken.effects.aim(b); check(a.at.x == 0 && a.at.y == 0, "desligado, a câmera não treme"); most = std::max({most, std::fabs(b.at.x), std::fabs(b.at.y)}); check(std::fabs(b.at.x) <= 10 && std::fabs(b.at.y) <= 10, "treme até a força pedida"); }
    Camera2D still;
    shaken.effects.aim(still);
    check(most > 4 && still.at.x == 0 && still.at.y == 0, "treme de verdade, e para no lugar");
    check(!dust.effects.turn("nao-ha", false), "chave que não há é dita");
}

// Movimentos sorteados, pedidos em horas sorteadas, uns esperando por outros: o fim é o mesmo, ligados ou não, e vale sempre o último pedido.
static void mixed() {
    uint32_t dice = 5;
    const auto pick = [&](int n) { return int((dice = dice * 1664525 + 1013904223) >> 16) % n; };
    const auto some = [&] { return std::to_string(pick(5)); };
    int wrong = 0, lost = 0;
    for (int round = 0; round < 400; round++) {
        World on, off;
        for (auto& s : off.effects.switches) s.on = false;
        const bool mirrored = pick(3) == 0;
        if (mirrored) on.run("mudar('carta', 'lugar.escala', {-1, 1})"), off.run("mudar('carta', 'lugar.escala', {-1, 1})");
        std::string all = mirrored ? "espelhada\n" : "";
        std::string wanted[9];                              // de cada valor, o do último pedido, escrito como no script: lugar, giro, tamanho, cor, opacidade, escuro, tom, pedaço e arquivo
        for (int id = 1; id <= 8; id++) {
            const std::string kinds[] = {"deslizar{em = {" + some() + ", 1}", "rodar{giro = " + some(), "crescer{escala = 1." + some(), "colorir{cor = {0." + some() + ", 1, 1}", "opacidade{quanto = 0." + some(), "escurecer{quanto = 0." + some(), "tom{cor = {0." + some() + ", 1, 1}",
                "virar{pedaco = {" + some() + ", 0, 16, 24}", "virar{arquivo = '" + some() + ".png'", "virar{pedaco = {" + some() + ", 0, 16, 24}, arquivo = '" + some() + ".png'", "crescer{escala = 2." + some()};
            const int k = pick(round % 2 ? 11 : 4) + (round % 2 ? 0 : 7);  // metade das vezes, só viradas e tamanho
            std::string call = kinds[k] + ", segundos = 0." + some() + ", aviso = 'fim" + std::to_string(id) + "'" + (k == 5 || k == 6 ? "" : ", peca = 'carta'");
            const auto said = [&](const char* name) { const size_t at = kinds[k].find(name); return at == kinds[k].npos ? std::string() : kinds[k].substr(at + std::string(name).size()); };
            if (k < 7) wanted[k] = said(" = ");
            else if (k == 10) wanted[2] = said(" = ");
            else for (const auto& [slot, name] : {std::pair{7, "pedaco = "}, {8, "arquivo = "}}) if (!said(name).empty()) wanted[slot] = said(name);
            if (id > 1 && pick(2)) call += ", depois = " + std::to_string(1 + pick(id - 1));
            all += call + "}\n";
            on.run(call + "}"), off.run(call + "}");
            const int wait = pick(12);
            on.step(wait), off.step(wait);
        }
        on.step(300), off.step(300);
        on.draw();
        const auto number = [](const std::string& s) { return std::stod(s.substr(s.find_first_of("0123456789"))); };
        const float dark = on.drawn("#escuro", 0) ? on.sprites.list.back().color.a : 0;
        const auto is = [&](int slot, double got, double otherwise) { return near(got, wanted[slot].empty() ? otherwise : number(wanted[slot]), 1e-6); };
        const auto first = [&](const char* name, double otherwise) { return on.field("carta", name) ? on.at("carta", name) : otherwise; };
        const bool right = is(0, on.at("carta", "lugar.em"), 10) && is(1, first("lugar.giro", 0), 0) && is(2, first("lugar.escala", 1) * (mirrored ? -1 : 1), 1) && is(3, first("imagem.cor", 1), 1) && is(4, first("imagem.opacidade", 1), 1) && is(5, double(dark), 0) && is(6, double(on.sprites.list[0].color.r), 1)
            && is(7, on.at("carta", "imagem.pedaco"), 0) && (wanted[8].empty() ? !on.field("carta", "imagem.arquivo") : *on.field("carta", "imagem.arquivo") == Value(wanted[8].substr(1, 5)));
        if (!right && !lost++) check(false, "não fica o último pedido:\n" + all + on.editor.scene().write());
        std::sort(on.heard.begin(), on.heard.end()), std::sort(off.heard.begin(), off.heard.end());
        if (on.editor.scene() == off.editor.scene() && on.picture() == off.picture() && on.heard == off.heard && on.heard.size() == 8) continue;
        if (!wrong++) check(false, "ligado e desligado acabam diferentes:\n" + all + "ligado:\n" + on.editor.scene().write() + "desligado:\n" + off.editor.scene().write());
    }
    check(!wrong, "em 400 sequências sorteadas, o fim muda em " + std::to_string(wrong));
    check(!lost, "e não fica o último pedido em " + std::to_string(lost));
}

static void screen() {
    const auto cover = [](World& w) { w.draw(); return w.drawn("#escuro", 0) ? w.sprites.list.back().color : Color{0, 0, 0, 0}; };
    World w("escurecer{quanto = 1, segundos = 1, curva = 'reta', aviso = 'escuro'}\nfunction clareia() escurecer(0, 1, 'reta') end");
    w.step(30);
    check(near(cover(w).a, .5, .01), "no meio do tempo, a tela está meio escura");
    w.step(30);
    check(cover(w).a == 1 && w.sprites.list.back().size.x > std::hypot(320, 180), "no fim, tapa a tela inteira, mesmo girada");
    w.script->send("clareia"), w.step(60);
    check(cover(w).a == 0 && w.sprites.list.size() == 1, "e, clara, não desenha nada a mais");
    World named("escurecer(1, 0)");
    named.sprites.add_layer({.name = "escuro", .order = -5}), named.sprites.add_layer({.name = "efeitos", .order = -5}), named.step(), named.draw();
    check(named.sprites.layers[size_t(named.sprites.list.back().layer)].order > 0, "uma camada do jogo chamada escuro não esconde o escuro da tela");
    World red("escurecer{quanto = .5, cor = {1, 0, 0}, segundos = 1, curva = 'reta'}\nfunction clareia() escurecer(0, 1, 'reta') end");
    red.step(30);
    check(cover(red).r == 1 && near(cover(red).a, .25, .01), "a cor do escuro não passa por outra no caminho");
    red.step(30), red.script->send("clareia"), red.step(30);
    check(cover(red).r == 1 && near(cover(red).a, .25, .01), "nem na volta");

    // Um script que tenta piscar a cada passo, com o efeito ligado ou não: a tela vai e volta devagar.
    for (const bool on : {true, false}) {
        World flash("local lado = 0\nfunction passo() lado = 1 - lado escurecer{quanto = lado, segundos = 0, cor = {1, 1, 1}} tom({lado, lado, lado}, 0) end");
        flash.effects.turn("escurecer", on), flash.effects.turn("tom", on), flash.step(3);
        float most = 0, before = cover(flash).a, tone = flash.sprites.list[0].color.r;
        for (int i = 0; i < 60; i++) { flash.step(); const float a = cover(flash).a, t = flash.sprites.list[0].color.r; most = std::max({most, std::fabs(a - before), std::fabs(t - tone)}), before = a, tone = t; }
        check(most > 0 && most <= Effects::Swing * Step + 1e-4f, on ? "a tela nunca pisca forte e rápido" : "nem com o efeito desligado");
    }
    World next("escurecer(1, 0)");
    next.step(40);
    next.effects.start(next.editor);
    check(cover(next).a == 1, "ao trocar de cena, o escuro não some antes do primeiro passo");
    next.step(1);
    check(cover(next).a == 0, "e some nele, se o script novo não pediu de novo");

    World hop;
    int jumps = 0;
    float before = 0;
    for (int i = 0; i < 60; i++) {
        hop.effects.start(hop.editor), hop.run(i % 2 ? "escurecer(1, 0)" : ""), hop.step();
        const float a = cover(hop).a;
        jumps += std::fabs(a - before) > Effects::Swing * Step + 1e-4f, before = a;
    }
    check(jumps <= 2, "nem abrindo uma cena a cada passo, em um segundo: " + std::to_string(jumps));

    World night("tom({.5, .25, 1}, 0)\ngolpe('arte/corte.quadros.toml', {5, 6})");
    night.step(), night.draw();
    check(night.sprites.list[0].color.r == .5f && night.sprites.list[0].color.g == .25f && night.sprites.list[0].color.b == 1, "o tom multiplica a cor de tudo o que está na lista");
    check(night.sprites.list.back().image == 1 && night.sprites.list.back().color.r == 1 && night.sprites.list.back().at.x == 5, "e o golpe brilha por cima, sem ele");
}

static void weather() {
    const char* text = "chuva(1, 0)\npoeira({0, 0}, 40)\ntremer(6, 3)";
    World a(text, 7), b(text, 7), other(text, 8);
    a.step(20), b.step(20), other.step(20);
    const std::string shot = a.picture();
    check(shot.size() > 100 * sizeof(Sprites::Quad) && shot == b.picture(), "a mesma semente dá a mesma imagem, ponto por ponto");
    check(shot != other.picture(), "e outra semente, outra");
    other.effects.start(other.editor), other.run(text), other.step(20);
    World same(text, 8);
    same.step(20);
    check(other.picture() == same.picture(), "cada cena recomeça o sorteio");
    World luck("dizer(math.random(1000000))"), rainy(std::string("chuva(1, 0)\npoeira('heroi', 99)\n") + "dizer(math.random(1000000))");
    check(luck.said == rainy.said, "o sorteio dos efeitos não mexe no do jogo");
    a.step(1);
    check(shot != a.picture(), "a chuva cai");
    struct View { int w, h; float zoom, turn; };
    for (const auto& [w, h, zoom, turn] : {View{320, 180, 1, 0}, View{3840, 2160, 1, 0}, View{3840, 2160, .25f, 30}, View{1080, 2400, 2, 0}}) {
        a.camera.zoom = zoom, a.camera.turn = turn, a.camera.at = {1234, -567}, a.draw(w, h);
        const size_t n = a.drawn("#efeitos", 0);
        check(n >= 160 && n <= Effects::MostDrops + Effects::MostDust, "a chuva cabe no teto numa tela de " + std::to_string(w) + ": " + std::to_string(n));
        // Em cada canto da tela também chove.
        int seen[2][2] = {};
        for (const Sprite& s : a.sprites.list) { const Vec2 p = a.camera.to_screen(s.at, a.sprites.layers[size_t(s.layer)], w, h); if (p.x > 0 && p.y > 0 && p.x < float(w) && p.y < float(h)) seen[p.x > float(w) / 2][p.y > float(h) / 2]++; }
        check(seen[0][0] > 8 && seen[0][1] > 8 && seen[1][0] > 8 && seen[1][1] > 8, "e chove na tela inteira");
    }
    World dusty("function passo() poeira('heroi', 200) end");
    dusty.step(30);
    check(dusty.effects.dust() <= Effects::MostDust && dusty.effects.dust() > Effects::MostDust - 200, "a poeira para no teto");
    dusty.run(""), dusty.step(60);
    check(dusty.effects.dust() == 0, "e assenta");
}

static void strikes() {
    World w("golpe{folha = 'arte/corte.quadros.toml', onde = 'inimigo', aviso = 'fim', escala = 2}\nfunction aviso(nome) dizer(nome) end");
    const auto shown = [&] { w.draw(); return w.sprites.list.back(); };
    w.step(3);
    check(shown().image == 1 && shown().region == cell(0, 4, 32, 32) && shown().at.x == 50 && shown().at.y == 10 && shown().size.x == 64, "o primeiro quadro, em cima da peça e no tamanho pedido");
    w.editor.run("mover peca=\"inimigo\" em=[80, 10]");
    w.step(12);
    check(shown().region == cell(2, 4, 32, 32) && shown().at.x == 80 && w.said == Heard{"acertou"} && w.heard == Heard{"aviso"}, "o quadro certo para o tempo, atrás da peça, com o aviso do quadro marcado");
    w.step(9);
    check(w.heard == Heard{"aviso", "fim"} && shown().image == 2, "acabou: avisa e some");
    World inside("prender('heroi', 'inimigo')\nmover('heroi', {5, 5})\nmudar('inimigo', 'lugar.escala', 2)\ngolpe('arte/corte.quadros.toml', 'heroi')");
    inside.step(), inside.draw();
    check(inside.sprites.list.back().at.x == 60 && inside.sprites.list.back().at.y == 20, "numa peça dentro de outra, no lugar em que ela aparece");
}

static void refuses() {
    World w;
    const auto wrong = [&](const std::string& call, const std::string& why) {
        w.script->load(call, "erro.lua");
        const std::string got = w.script->error() ? w.script->error()->say() : "nada";
        check(got.find(why) != got.npos && got.find("erro.lua, linha 1") == 0, call + " diz: " + got);
    };
    wrong("deslizar('ninguem', {1, 2})", "deslizar: peca: não há peça ninguem");
    wrong("deslizar('heroi', {1, 2, 3})", "deslizar: em: é uma lista de 2 números");
    wrong("deslizar('heroi', {1, 2}, -1)", "deslizar: segundos: -1 passa do limite");
    wrong("deslizar('heroi', {1, 2}, 1, 'torta')", "deslizar: curva: é reta, comeco-suave, fim-suave ou mola, e não torta");
    wrong("deslizar{peca = 'heroi', para = {1, 2}}", "deslizar: não usa para");
    wrong("deslizar{peca = 'heroi', em = {1, 2}, depois = 1}", "deslizar: depois: ainda não há o movimento 1");
    wrong("rodar('heroi', 9) golpe{folha = 'arte/corte.quadros.toml', onde = 'heroi', depois = 7}", "golpe: depois: ainda não há o movimento 7");
    w.run("cancelar_movimento()");
    wrong("crescer('heroi', 0)", "crescer: escala: 0 passa do limite");
    wrong("crescer('heroi', 'grande')", "crescer: escala: é uma lista de 2 números");
    wrong("virar('carta', {1, 2})", "virar: pedaco: é uma lista de 4 números");
    wrong("tom({2, 0, 0})", "tom: cor: 2 passa do limite");
    wrong("escurecer(2)", "escurecer: quanto: 2 passa do limite");
    wrong("poeira('ninguem')", "poeira: onde: não há peça ninguem");
    wrong("poeira(3)", "poeira: onde: é uma lista de 2 números");
    wrong("golpe('nao-ha', 'heroi')", "golpe: folha: não há a folha de quadros nao-ha");
    wrong("golpe('arte/corte.quadros.toml', 'heroi', 'soco')", "golpe: toca: a folha arte/corte.quadros.toml não tem a animação soco");
    wrong("golpe('arte/corte.quadros.toml', 'heroi', 'gira')", "repete sem fim");
    wrong("for i = 1, 2000 do deslizar('heroi', {i, 0}) end", "deslizar: já há 1000 movimentos andando");
    check(w.effects.moving() == Effects::MostMoves, "o teto de movimentos vale");
    World ok("cancelar_movimento(77)\napressar_movimento(77, 2)\ncancelar_movimento()\napressar_movimento()");
    Effects early;
    std::vector<ScriptFunction> list;
    early.offer(list);
    check(list[0].run({}).wrong == "deslizar: a cena ainda não começou", "antes de start, a função diz por que não dá");
    Editor solid;                                           // a cena que nasce sem dizer o tipo é 3D
    solid.run("criar nome=\"Cubo\" numero=\"cubo\"");
    early.start(solid);
    check(list[0].run({{"peca", "cubo"}, {"em", Value::Numbers{1, 2}}}).wrong == "deslizar: peca: só numa cena 2D", "numa cena 3D, o erro diz que é só para 2D");
}

// O guia: cada função e cada argumento na tabela, e cada exemplo em Lua roda como está.
static void guide(const std::string& path) {
    const auto bytes = load_file(path);
    const std::string page(bytes.begin(), bytes.end());
    Effects e;
    std::vector<ScriptFunction> list;
    e.offer(list);
    for (const auto& f : list) {
        const size_t at = page.find("| `" + f.name + "` |");
        const std::string row = at == page.npos ? "" : page.substr(at, page.find('\n', at) - at);
        check(!row.empty(), "o guia conta a função " + f.name);
        const bool usual = std::any_of(f.rules.begin(), f.rules.end(), [](const Rule& r) { return r.name == "curva"; });
        for (const Rule& r : f.rules) if (!usual || (r.name != "segundos" && r.name != "curva" && r.name != "aviso" && r.name != "depois")) check(row.find("`" + r.name + "`") != row.npos, "e o argumento " + r.name + " de " + f.name);
    }
    int count = 0;
    for (size_t at = page.find("```lua\n"); at != page.npos; at = page.find("```lua\n", at + 1)) {
        const std::string code = page.substr(at + 7, page.find("```", at + 7) - at - 7);
        if (code.starts_with("-- scripts/")) continue;      // são do jogo do exemplo: quem os confere é o teste game_effects_example
        World w;
        w.run(code), w.script->send(Script::Start), w.step(600);
        check(!w.script->error() && w.effects.moving() == 0, "o exemplo do guia roda e acaba: " + (w.script->error() ? w.script->error()->say() : code.substr(0, 60)));
        count++;
    }
    check(count >= 4, "o guia tem exemplos");
}

static void timed() {
    World w("for i = 1, 1000 do deslizar(criar{nome = 'p', numero = 'p' .. i}, {i, i}, 100) end");
    double best = 1e9;
    for (int i = 0; i < 30; i++) {
        const auto start = std::chrono::steady_clock::now();
        w.effects.before(Step);
        best = std::min(best, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    printf("mil peças deslizando: %.3f ms por passo\n", best);
    World scene("tom({.35, .4, .8}, 0)");
    scene.step();
    std::vector<Sprite> many(10000, {.image = 2, .size = {8, 8}});
    double with_tone = 1e9;
    for (int i = 0; i < 30; i++) {
        scene.sprites.list = many;
        const auto start = std::chrono::steady_clock::now();
        scene.effects.draw(scene.sprites, scene.camera, 1920, 1080, 0);
        with_tone = std::min(with_tone, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    check(scene.sprites.list[9999].color.r == .35f, "o tom alcança a última imagem");
    printf("o tom em dez mil imagens: %.3f ms por quadro\n", with_tone);
    check(best < 8, "mil peças deslizando cabem em meio quadro");
}

// Sequências sorteadas de escuro e tom, com uma tela que prende aberta num passo qualquer, contra a mesma cena sem tela.
// O que se vê com ela não depende da conta de dentro: sai de outras duas cenas, a que não para e a que não recebe mais pedidos depois daquele passo.
struct Dice {
    uint64_t state;
    int operator()(int n) { state = state * 6364136223846793005u + 1442695040888963407u; return int((state >> 33) % uint64_t(n)); }
};
struct Ask { int at; std::string line; int channel = -1; bool queued = false, zero = false, hurry = false; double dark = 0; };  // `dark`: aonde leva o escuro
static std::vector<Ask> asks(Dice& dice) {
    std::vector<Ask> list;
    const char* times[] = {"0", "0", ".1", ".3", ".8"};
    const int count = 2 + dice(6);
    int at = 0;
    for (int i = 0; i < count; i++) {
        at += dice(3) ? dice(25) : 0;
        const std::string me = "m[" + std::to_string(i) + "]", other = i ? "m[" + std::to_string(dice(i)) + "]" : "";
        const int what = dice(10);
        if (what >= 8 && i) {
            const bool hurry = what == 8;
            list.push_back({at, me + " = " + other + (hurry ? " apressar_movimento(" : " cancelar_movimento(") + other + (hurry && dice(2) ? ", 3)" : ")"), -1, false, false, true});
            continue;
        }
        const int channel = what == 7 ? -1 : dice(2), level = dice(3), time = dice(5);
        const bool queued = i && dice(2);
        const std::string last = std::string(", segundos = ") + times[time] + (queued ? ", depois = " + other : "") + ", aviso = 'fim'}";
        const char* tones[] = {"{1, 1, 1}", "{.7, 1, 1}", "{.4, 1, 1}"};
        const char* veils[] = {"0", ".5", "1"};
        list.push_back({at, me + " = " + (channel < 0 ? "deslizar{peca = 'heroi', em = {9, 9}" : channel ? std::string("tom{cor = ") + tones[level] : std::string("escurecer{quanto = ") + veils[level]) + last, channel, queued, time < 2, false, channel ? level * .3 : level * .5});
    }
    return list;
}
static std::string told(const std::vector<Ask>& list, int until) {
    std::string text = "m, n = {}, 0\nlocal function pede()\n";
    for (const Ask& a : list) if (a.at <= until) text += "  if n == " + std::to_string(a.at) + " then " + a.line + " end\n";
    return text + "end\npede()\nfunction passo() n = n + 1 pede() end\n";
}
static std::array<double, 2> dark(World& w) {               // quanto o escuro cobre, e quanto o tom tira
    w.draw();
    double veil = 0;
    for (const Sprite& s : w.sprites.list) if (w.sprites.layers[size_t(s.layer)].name == "#escuro") veil = double(s.color.a);
    return {veil, 1 - double(w.sprites.list[0].color.r)};
}
static void held() {
    constexpr int Count = 4000, Long = 420, Wait = 40, Lag = 16;  // `Lag`: em tantos passos a tela alcança qualquer valor
    constexpr double Near = .003, Most = double(Effects::Swing * Step) + Near;
    Dice dice{99};
    int wrong = 0, clears = 0, stays = 0, queues = 0, zeros = 0;
    for (int one = 0; one < Count && wrong < 6; one++) {
        const std::vector<Ask> list = asks(dice);
        const int open = dice(3) ? list[size_t(dice(int(list.size())))].at + dice(2) : dice(list.back().at + 30);
        World straight(told(list, 1000)), quiet(told(list, open)), paused(told(list, 1000));
        std::vector<std::array<double, 2>> s{dark(straight)}, q{dark(quiet)}, h, p;
        for (int i = 0; i < Long; i++) straight.step(), s.push_back(dark(straight)), quiet.step(), q.push_back(dark(quiet));
        paused.step(open), h.push_back(dark(paused));
        const Scene still = paused.editor.scene();
        const size_t heard = paused.heard.size();
        for (int i = 0; i < Wait; i++) paused.effects.idle(Step), h.push_back(dark(paused));
        std::string flaw;
        const auto must = [&](bool ok, const std::string& what) { if (!ok && flaw.empty()) flaw = what; };
        must(paused.editor.scene() == still && paused.heard.size() == heard, "a cena andou na espera");
        p.push_back(h.back());
        for (int i = open; i < Long; i++) paused.step(), p.push_back(dark(paused));
        must(paused.heard == straight.heard && paused.editor.scene() == straight.editor.scene(), "os avisos ou a cena acabam diferentes");
        for (size_t c = 0; c < 2; c++) {
            const std::string who = c ? "o tom " : "o escuro ";
            const size_t k = size_t(open);
            bool chained = false, pushed = false;
            double zero = 0;                                // o mais escuro que um pedido de zero segundo leva
            const Ask* last = nullptr;
            size_t next = Long;                             // o primeiro pedido depois da tela: dali em diante a cena pode escurecer de novo
            for (const Ask& a : list) if (a.at > open) next = std::min(next, size_t(a.at)); else {
                pushed |= a.channel < 0 && a.line.find("_movimento") != a.line.npos;
                if (a.channel != int(c)) continue;
                chained |= a.queued, last = &a;
                if (a.zero) zero = std::max(zero, a.dark);
            }
            if (pushed) for (const Ask& a : list) if (a.at <= open && a.channel == int(c)) zero = std::max(zero, a.dark);  // apressado, acaba na hora
            const double at_open = h[0][c], end = h.back()[c];
            size_t fall = k;                                // até onde a cena parada de pedidos só clareia
            while (fall + 1 < q.size() && q[fall + 1][c] <= q[fall][c] + 1e-9) fall++;
            const double low = q[fall][c];
            double top = at_open;
            for (size_t i = k; i <= k + Lag; i++) top = std::max(top, q[i][c]);
            if (q[k + 1][c] - q[k][c] > Most - 3 * Near) top = 1;  // vinha atrás de um valor mais escuro, e na espera o alcança
            for (const auto& v : h) must(v[c] <= std::max(at_open, std::min(zero, top)) + Near, who + "escureceu na espera");
            if (last && last->zero && !last->queued && !pushed) zeros++, must(near(end, last->dark, Near), who + "não atendeu já o pedido de zero segundo");
            for (size_t i = 1; i < h.size(); i++) must(std::fabs(h[i][c] - h[i - 1][c]) <= Most, who + "saltou na espera");
            for (size_t i = open ? 1 : 2; i < p.size(); i++) must(std::fabs(p[i][c] - p[i - 1][c]) <= Most, who + "saltou ao soltar");
            const bool lightens = q[k + 1][c] < at_open - 1e-6 && fall > k + 3;  // em menos, é um movimento superado no passo em que começou, e a tela indo atrás
            bool flat = true, never = true;                 // parada por um tempo, que é quem está na fila; ou nunca mais clara do que agora
            for (size_t i = k; i < q.size(); i++) flat &= i > k + Lag || near(q[i][c], at_open, 1e-9), never &= q[i][c] >= at_open - 1e-6;
            const bool holds = flat || (never && std::max(q[k + 1][c], q[k + 2][c]) <= at_open + 1e-9);  // se escurece, a tela pode vir atrasada, e o valor já ser mais claro
            if (lightens) {
                clears++;
                must(end <= q[k + 1][c] + Near, who + "ia clarear, e não clareou");
                if (!chained) must(end <= low + Near, who + "não clareou até o fim");
                if (low < 1e-6) for (size_t i = k; i < std::min(fall, next); i++) must(p[i - k][c] <= end + Near, who + "voltou a escurecer ao soltar");
            }
            if (holds) stays++, must(end >= at_open - Near, who + "clareou sem ser a vez");
            queues += chained;
            for (size_t i = k; i + Lag < s.size(); i++) {
                double most = end;
                for (size_t j = i; j <= i + Lag; j++) most = std::max(most, s[j][c]);
                must(p[i - k][c] <= most + std::max(0., end - at_open) + Near, who + "escureceu mais do que a cena pede");
            }
            must(near(p.back()[c], s.back()[c], Near), who + "acaba diferente");
        }
        if (!flaw.empty()) wrong++, check(false, "sequência " + std::to_string(one) + ", tela no passo " + std::to_string(open) + ": " + flaw + "\n" + told(list, 1000));
    }
    check(!wrong, "a tela que prende não muda o fim, não salta, só escurece com um pedido de zero segundo, e deixa clarear");
    check(clears > Count / 10 && stays > Count / 10 && queues > Count / 10 && zeros > Count / 10, "o sorteio passa por todo caso: " + std::to_string(clears) + ", " + std::to_string(stays) + ", " + std::to_string(queues));
    printf("%d sequências com uma tela que prende: %d clareiam, %d ficam, %d têm fila, %d de zero segundo\n", Count, clears, stays, queues, zeros);
}

int main(int, char** argv) {
    curves(), moves(), order(), stops(), flips(), together(), pairs(), switches(), mixed(), screen(), weather(), strikes(), refuses(), guide(argv[1]), held(), timed();
    printf("%d conferências, %d erro(s)\n", done, errors);
    return errors != 0;
}
