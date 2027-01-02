// SPDX-License-Identifier: MIT
// Os movimentos e efeitos no jogo rodando, sem placa nem janela.
//   atelie_game_effects_test PASTA             monta nela cenas pequenas e confere
//   atelie_game_effects_test --exemplo PASTA   joga o que exemplos/efeitos/criar.py criou
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <set>

#include "atelie/game_effects.h"
#include "atelie/sound.h"

using namespace atelie;
static int errors = 0;
static void check(bool right, const std::string& what) { if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(double a, double b, double slack = .01) { return std::fabs(a - b) <= slack; }
static std::string root;
static void write(const std::string& name, const std::string& text) {
    std::filesystem::create_directories(std::filesystem::path(root + "/" + name).parent_path());
    check(save_file(root + "/" + name, text.data(), text.size()), "gravar " + name);
}
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static size_t count(const std::string& text, const std::string& word) { size_t n = 0; for (size_t at = text.find(word); at != text.npos; at = text.find(word, at + 1)) n++; return n; }

// Um jogo só com os efeitos, à mão, e quem põe o dedo e as teclas nele.
struct Table {
    GameEffects* module;
    std::unique_ptr<Game> game;
    Actions actions;
    std::vector<InputEnum> keys;
    std::vector<Finger> fingers;
    std::vector<std::string> said;
    int width = 320, height = 180;

    explicit Table(std::unique_ptr<Module> other = nullptr) {
        std::vector<std::unique_ptr<Module>> list;
        list.push_back(std::make_unique<GameEffects>()), module = static_cast<GameEffects*>(list[0].get());
        if (other) list.push_back(std::move(other));
        game = std::make_unique<Game>(std::move(list));
        game->says = [this](const std::string& line) { said.push_back(line); };
        game->bind(actions);
    }
    bool open(const std::string& folder) {
        std::string why;
        const bool fine = game->open(folder, why);
        check(fine, "abre " + folder + ": " + why);
        if (fine) game->show(width, height);
        return fine;
    }
    // Uma cena com as peças `a` e `b`, o script da cena e, em `more`, o resto.
    bool scene(const std::string& lua, const std::string& more = "") {
        write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Efeitos\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
        write("a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"cena.lua\"\n\n[a]\nimagem.arquivo = \"folha.png\"\n\n[b]\nlugar.em = [40, 0]\n" + more);
        write("cena.lua", lua);
        return open(root);
    }
    void frames(int times = 1) {
        for (int i = 0; i < times; i++) {
            Moment m;
            m.seconds = Game::Step, m.width = width, m.height = height, m.held = keys, m.fingers = fingers, actions.read(m);
            GameFrame f{actions, {width, height, {}}, Game::Step};
            game->update(f), game->show(width, height);
        }
    }
    void press(InputEnum key) { keys = {key}, frames(), keys.clear(), frames(); }
    void tap(const std::string& piece) {
        const Vec3 at = game->scene().place(piece).at;
        const Vec2 on = game->camera.to_screen({at.x, at.y}, game->sprites.layers[0], width, height);
        fingers = {{1, on.x, on.y}}, frames(), fingers.clear(), frames();
    }
    double number(const std::string& piece, const char* field, size_t k = 0) {
        const auto p = game->scene().pieces.find(piece);
        const Value* v = p == game->scene().pieces.end() ? nullptr : p->second.find(field);
        if (!v) return -999;
        if (const auto* n = v->as<double>()) return *n;
        return v->as<Value::Numbers>()->at(k);
    }
    // As imagens de uma camada dos efeitos, ou de um arquivo.
    std::vector<Sprite> seen(const std::string& layer, const std::string& file = "") {
        std::vector<Sprite> out;
        for (const Sprite& s : game->sprites.list) if (game->sprites.layers[size_t(s.layer)].name == layer && (file.empty() || game->pictures[size_t(s.image)].file == file)) out.push_back(s);
        return out;
    }
    float dark() { const auto s = seen("#escuro"); return s.empty() ? 0 : s[0].color.a; }
};

static void build() {
    std::filesystem::remove_all(root);
    const std::vector<uint8_t> gray(32 * 16 * 4, 128);
    const auto png = encode_png(gray.data(), 32, 16, 4);
    for (const char* name : {"folha.png", "corte.png", "#efeitos"}) write(name, std::string(png.begin(), png.end()));
    write("corte.quadros.toml", "[folha]\nformato = 1\nimagem = \"corte.png\"\ngrade.quadro = [16, 16]\ngrade.colunas = 2\n\n[corta]\nquadros = [0, 1]\ntempo = 0.1\nrepete = false\naviso.acertou = [1]\n");
    write("b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"clareia.lua\"\n");
    write("clareia.lua", "function comeco() local f = escurecer(1, 0) escurecer{quanto = 0, segundos = .5, depois = f} end\nfunction passo() if apertou('voltar') then abrir('a.cena.toml') end end");
}

static void moves_and_tells() {
    write("ouve.lua", "function chegou(p) dizer('b ouviu ' .. p) end");
    Table p;
    if (!p.scene("function comeco() deslizar('a', {60, 0}, .5, 'reta', 'chegou') end\nfunction chegou(p) dizer('cena ouviu ' .. p) end\nfunction passo() if ler('a', 'lugar.em')[1] == 60 then dizer('passo') end end", "script.arquivo = \"ouve.lua\"\n")) return;
    p.frames(15);
    check(near(p.number("a", "lugar.em"), 30), "no meio do tempo, no meio do caminho: " + std::to_string(p.number("a", "lugar.em")));
    p.frames(14);
    check(p.said.empty(), "antes do fim, nenhum aviso");
    p.frames(1);
    const std::set<std::string> heard(p.said.begin(), p.said.end());
    check(p.number("a", "lugar.em") == 60 && p.said.size() == 3 && p.said.back() == "passo" && heard == std::set<std::string>{"b ouviu a", "cena ouviu a", "passo"}, "no passo em que chega, todos os scripts ouvem, uma vez, e antes do passo deles: " + all(p.said));
    check(p.game->troubles.empty(), all(p.game->troubles));
}
static void tints() {
    Table p;
    if (!p.scene("function comeco() colorir('a', {0, 0, 1}, .5, 'reta') end", "\n[c]\nimagem.arquivo = \"folha.png\"\nimagem.cor = [1, 0.5, 0]\nimagem.ordem = 5\n")) return;
    auto s = p.seen("", "folha.png");
    check(s.size() == 2 && s[1].color.g == .5f && s[1].color.b == 0 && s[1].color.a == 1 && s[0].color.r == 1, "imagem.cor multiplica a cor da imagem, e sem ela nada muda");
    p.frames(15), s = p.seen("", "folha.png");
    check(near(s[0].color.r, .5) && s[0].color.b == 1, "e colorir a muda aos poucos: " + std::to_string(s[0].color.r));
    check(p.game->troubles.empty(), all(p.game->troubles));
    Table wrong;
    if (!wrong.scene("", "\n[c]\nimagem.cor = [1, 1]\n\n[d]\nimagem.cor = [2, 0, 0]\n")) return;
    const std::string said = all(wrong.game->troubles);
    check(count(said, "c, imagem.cor: é uma lista de 3 números") == 1 && count(said, "d, imagem.cor: ") == 1, "cor com número a menos, ou fora do limite, é avisada: " + said);
}
// A câmera treme antes de os mapas entrarem na lista: sem isso, a beira da tela ficaria sem azulejo.
static void shakes() {
    std::string rows;
    for (int y = 0; y < 40; y++) for (int x = 0; x < 64; x += 16) rows += "y" + std::to_string(y) + ".x" + std::to_string(x) + " = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]\n";
    write("chao.mapa.toml", "[mapa]\nformato = 1\nfolha.arquivo = \"folha.png\"\nfolha.azulejo = [16, 16]\nfolha.colunas = 2\nfolha.beira = 0\nfolha.espaco = 0\n\n[terreno.pedra]\nregra = \"um\"\nprimeiro = 0\n\n[camada.chao]\nordem = 0\n" + rows);
    Table p;
    if (!p.scene("function passo() if apertou('agir') then tremer(100, .5) end end", "\n[camera]\ncamera.altura = 180\nlugar.em = [512, 320]\n\n[chao]\nmapa.arquivo = \"chao.mapa.toml\"\n")) return;
    p.press(K_E);
    float most = 0, bare = 0;
    for (int i = 0; i < 30; i++) {
        p.frames();
        const Vec2 eye = p.game->camera.at;
        float left = 1e9f, right = -1e9f, top = 1e9f, low = -1e9f;
        for (const Sprite& s : p.seen("chao")) {
            const float x = s.at.x - s.anchor.x * 16, y = s.at.y - s.anchor.y * 16;
            left = std::min(left, x), right = std::max(right, x + 16), top = std::min(top, y), low = std::max(low, y + 16);
        }
        most = std::max({most, std::fabs(eye.x - 512), std::fabs(eye.y - 320)});
        bare = std::max({bare, left - (eye.x - 160), eye.x + 160 - right, top - (eye.y - 90), eye.y + 90 - low});
    }
    // A câmera encaixa em ponto inteiro da tela: até meio ponto é arredondamento.
    check(most > 30 && most <= 100, "a câmera treme, até a força pedida: " + std::to_string(most));
    check(bare <= .5f, "e o mapa cobre a tela inteira enquanto ela treme: faltaram " + std::to_string(bare) + " pontos");
    p.frames(5);
    check(p.game->camera.at.x == 512 && p.game->camera.at.y == 320, "no fim, ela volta ao lugar exato");
}
static void strikes() {
    Table p;
    if (!p.scene("function comeco() golpe{folha = 'corte.quadros.toml', onde = 'b', aviso = 'fim'} end\nfunction aviso(nome) dizer(nome) end\nfunction fim(p) dizer('fim ' .. p) end")) return;
    p.frames(2);
    const auto cut = p.seen("#efeitos", "corte.png");
    check(cut.size() == 1 && cut[0].at.x == 40 && cut[0].region == Region{0, 0, 16, 16}, "o golpe aparece por cima, na peça, com a imagem da folha dele");
    p.frames(6);
    check(p.seen("#efeitos", "corte.png").size() == 1 && p.seen("#efeitos", "corte.png")[0].region.x == 16, "e anda pelos quadros");
    p.frames(10);
    check(p.seen("#efeitos", "corte.png").empty() && p.said == std::vector<std::string>{"acertou", "fim b"} && p.game->troubles.empty(), "avisa no quadro marcado e no fim, e some: " + all(p.said) + all(p.game->troubles));
}
static void complains() {
    // O jogo põe o nome da função nos erros dela, e os efeitos já o põem: tem de sair uma vez só.
    for (const auto& [call, wrong] : {std::pair<std::string, std::string>{"virar('a', {1, 2})", "virar: pedaco: é uma lista de 4 números"}, {"deslizar('zz', {0, 0})", "deslizar: peca: "}, {"golpe('nada.quadros.toml', {0, 0})", "golpe: folha: não há a folha de quadros nada.quadros.toml"}, {"golpe('../fora.quadros.toml', {0, 0})", "golpe: folha: não há"}}) {
        Table p;
        if (!p.scene("function passo() " + call + " end")) return;
        p.frames(2);
        const std::string said = all(p.game->troubles), name = call.substr(0, call.find('(')) + ": ";
        check(count(said, "cena.lua, linha 1: " + wrong) == 1 && count(said, name) == 1, call + " diz o que falta, com o nome uma vez: " + said);
    }
}
static void changes_scene() {
    Table p;
    if (!p.scene("function comeco() chuva(1, 0) deslizar('a', {900, 0}, 100) mudar('a', 'imagem.arquivo', '#efeitos') mudar('a', 'imagem.lisa', true) end\nfunction passo() if apertou('agir') then escurecer{quanto = 1, segundos = .4, aviso = 'escuro'} end end\nfunction escuro() abrir('b.cena.toml') end")) return;
    p.frames();
    const auto rain = p.seen("#efeitos", "#efeitos");
    const auto mine = p.seen("", "#efeitos");
    check(rain.size() > 50 && mine.size() == 1 && mine[0].image != rain[0].image, "chove, e um arquivo do projeto com o mesmo nome não se confunde com a imagem feita em memória");
    const Game::Picture& art = p.game->pictures[size_t(rain[0].image)];
    check(art.width == 64 && art.height == 32 && art.made.data.size() == 64 * 32 * 4, "ela vai inteira para quem desenha");
    p.keys = {K_E}, p.frames(), p.keys.clear();
    float before = p.dark();
    bool rises = true, covered = false, falls = true;
    int left = 0;
    for (int i = 0; i < 80; i++) {
        p.frames();
        const bool there = !p.game->scene().pieces.contains("a");
        const float now = p.dark();
        if (there && !left++) covered = before > .9f && now == 1;
        if (!there) rises &= now >= before; else falls &= now <= before || left == 1;
        before = now;
    }
    check(rises && covered && falls && before == 0 && left > 30, "a tela escurece, a cena troca com ela tapada, e só então clareia: " + std::to_string(before));
    check(p.seen("#efeitos").empty() && p.module->effects.moving() == 0, "a chuva e os movimentos da cena que saiu não passam para a outra");
    p.press(K_BACKSPACE), p.frames(3);
    size_t made = 0;
    for (const auto& one : p.game->pictures) made += !one.made.data.empty();
    check(made == 1 && !p.seen("#efeitos", "#efeitos").empty(), "de volta, a chuva usa a mesma imagem, e não outra: " + std::to_string(made));
    check(p.game->troubles.empty(), all(p.game->troubles));
}
static void waits() {
    struct Wait : Module { bool on = false; void input(Game&, GameFrame& f) override { f.held |= on; } };
    auto made = std::make_unique<Wait>();
    Wait& wait = *made;
    Table p(std::move(made));
    if (!p.scene("function comeco() deslizar('a', {60, 0}, 1, 'reta') chuva(1, 0) end")) return;
    p.frames(10), wait.on = true;
    const double at = p.number("a", "lugar.em");
    const auto drops = p.seen("#efeitos");
    p.frames(10);
    const auto same = p.seen("#efeitos");
    check(p.number("a", "lugar.em") == at && drops.size() == same.size() && !drops.empty() && drops[0].at.y == same[0].at.y, "com o jogo à espera, a peça e a chuva param, e continuam à vista");
}
static void chooses() {
    Table p;
    if (!p.scene("function passo() if apertou('agir') then deslizar('a', {60, 0}, 1, 'reta', 'chegou') end if apertou('direita') then opacidade('a', 0, 1, 'reta') end end\nfunction comeco() chuva(1, 0) end\nfunction chegou() dizer('chegou') end")) return;
    const auto options = p.module->options();
    std::set<std::string> fields, names;
    bool right = options.size() == p.module->effects.switches.size() + 1 && options[0].field == GameEffects::Calm && !options[0].otherwise && options[0].about == "@efeitos.reduzido_sobre";
    for (const auto& o : options) right &= fields.insert(o.field).second && names.insert(o.name).second && p.game->settings.find(o.field) && o.field.starts_with("efeitos.") && o.name == "@" + o.field && p.game->settings.yes(o.field) == o.otherwise;
    for (const Language& l : engine_languages()) for (const auto& o : options) for (const std::string& key : {o.name, o.about}) check(key.empty() || l.texts.contains(key.substr(1)), l.code + ": falta o texto " + key);
    check(right && fields.contains("efeitos.chuva"), "cada efeito tem a sua chave nas opções, e o movimento reduzido, a primeira");
    check(!p.module->set("efeitos.nada", true) && !p.module->set("chuva", false) && !p.module->set("", false), "campo que não há é recusado");
    p.frames(2);
    check(!p.seen("#efeitos").empty(), "ligada, chove");
    p.game->settings.set("efeitos.chuva", false), p.frames();
    check(p.seen("#efeitos").empty(), "desligada, para na hora");
    p.game->settings.set("efeitos.chuva", true), p.frames();
    check(!p.seen("#efeitos").empty(), "e volta");
    p.keys = {K_E}, p.frames(), p.keys.clear(), p.frames(5), p.game->settings.set("efeitos.deslizar", false), p.frames();
    check(p.number("a", "lugar.em") == 60 && p.said == std::vector<std::string>{"chegou"}, "desligado no meio, o movimento chega no próximo passo, com o aviso");
    p.game->settings.set("efeitos.deslizar", true), p.game->settings.set(GameEffects::Calm, true), p.game->editor().run("mover", {{"peca", "a"}, {"em", Value(Value::Numbers{0, 0})}});
    p.keys = {K_E, K_D}, p.frames(), p.keys.clear(), p.frames(2);
    check(p.number("a", "lugar.em") == 60 && p.seen("#efeitos").empty() && p.number("a", "imagem.opacidade") > .9 && p.number("a", "imagem.opacidade") < 1, "com menos movimento, o que anda chega logo, não chove, e o que some aos poucos continua");
}
// Os módulos do jogador já os trazem, e as funções deles não tomam o nome das outras.
static void comes_with_the_player() {
    write("sozinho/projeto.toml", "[projeto]\nformato = 1\nnome = \"Efeitos\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write("sozinho/a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\nscript.arquivo = \"a.lua\"\n");
    write("sozinho/a.lua", "function comeco() escurecer(1, 0) end");
    setenv("XDG_DATA_HOME", (root + "/dados").c_str(), 1);
    Sound sound(Output::Memory);
    struct Names : Module {
        std::vector<std::string>* out;
        explicit Names(std::vector<std::string>* o) : out(o) {}
        void offer(Game&, std::vector<ScriptFunction>& list) override { for (const auto& f : list) out->push_back(f.name); }
    };
    std::vector<std::string> names;
    auto list = modules(sound);
    list.push_back(std::make_unique<Names>(&names));
    Game g(std::move(list));
    std::string why;
    check(g.open(root + "/sozinho", why), why);
    g.step(), g.show(320, 180);
    const int layer = g.sprites.find_layer("#escuro");
    check(layer > 0 && g.sprites.list.size() == 1 && g.sprites.list[0].layer == layer && g.sprites.list[0].color.a == 1, "a lista de módulos do jogador traz os efeitos");
    check(std::set<std::string>(names.begin(), names.end()).size() == names.size() && names.size() > 20, "nenhuma função tem o nome de outra");
}

// O jogo de exemplo, pelo dedo ou pelas teclas, com os efeitos ligados ou não: o jogo é o mesmo.
static void example(const std::string& folder) {
    for (const bool finger : {true, false}) for (const bool on : {true, false}) {
        Table p;
        p.width = 640, p.height = 360;
        const std::string how = std::string(finger ? "pelo dedo" : "pelas teclas") + (on ? "" : ", com tudo desligado") + ": ";
        if (!p.open(folder)) return;
        check(p.dark() == 1, how + "a tela já abre escura, antes do primeiro passo: quem pede escurecer(1, 0) não mostra a cena de relance");
        if (!on) for (const auto& o : p.module->options()) if (o.field != GameEffects::Calm) p.game->settings.set(o.field, false);
        const auto does = [&](const char* piece, InputEnum key) { if (finger) p.tap(piece); else p.press(key); };
        p.frames(40);
        check(p.dark() == 0, how + "a cena abre clara");
        does("carta", K_E);
        float thin = 9;
        for (int i = 0; i < 30; i++) p.frames(), thin = std::min(thin, std::fabs(p.seen("", "arte/cartas.png")[0].size.x));
        check(p.number("carta", "imagem.pedaco") == 32 && p.number("carta", "lugar.escala") == 1.5 && (thin < 5) == on, how + "a carta vira e cresce; de lado, tem " + std::to_string(thin) + " pontos");
        does("carta", K_E), p.frames(30);
        check(p.number("carta", "imagem.pedaco") == 0 && p.number("carta", "lugar.escala") == 1, how + "de novo, ela desvira");
        does("moeda", K_D);
        check((p.module->effects.dust() == 16) == on && p.game->scene().pieces.contains("moeda") == on, how + "a moeda solta poeira, e some aos poucos");
        p.frames(60);
        check(!p.game->scene().pieces.contains("moeda") && p.module->effects.dust() == 0, how + "no fim, não há moeda nem poeira");
        float most = 0;
        for (int lap = 0; lap < 2; lap++) {                 // vai e volta
            does("saida", K_BACKSPACE);
            for (int i = 0; i < 70; i++) p.frames(), most = std::max(most, p.dark());
            check(p.game->scene().pieces.contains("carta") == (lap == 1) && p.dark() == 0, how + "a porta leva à outra cena, que abre clara");
        }
        check((most == 1) == on, how + "e a tela só fica toda tapada com o efeito ligado: " + std::to_string(most));
        check(p.game->troubles.empty(), how + all(p.game->troubles));
    }
}

int main(int argc, char** argv) {
    const bool play = argc == 3 && std::string(argv[1]) == "--exemplo";
    if (argc != 2 && !play) return 2;
    root = std::filesystem::absolute(argv[argc - 1]).string();
    if (play) example(root);
    else build(), moves_and_tells(), tints(), shakes(), strikes(), complains(), changes_scene(), waits(), chooses(), comes_with_the_player();
    printf(errors ? "%d erro(s)\n" : "tudo certo\n", errors);
    return errors != 0;
}
