// SPDX-License-Identifier: MIT
// As opções, os idiomas e as telas dentro do jogador, sem placa nem janela: o jogo do exemplo é usado pelo dedo e pelas teclas, e cada troca vale na hora, volta ao
// reabrir e sobrevive a arquivo estragado.
//   atelie_options_test PASTA LETRA.ttf docs/opcoes-e-idiomas.md exemplos/idiomas
#include <sys/stat.h>
#include <unistd.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <numbers>
#include <set>

#include "atelie/game_options.h"
#include "atelie/image.h"
#include "atelie/keyboard.h"
#include "atelie/sound.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool right, const std::string& what) { done++; if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string all(const std::vector<std::string>& list) { std::string s; for (const auto& one : list) s += one + "\n"; return s; }
static std::string slurp(const fs::path& p) { const auto b = load_file(p.string()); return {b.begin(), b.end()}; }
static void write(const fs::path& p, const std::string& text) { fs::create_directories(p.parent_path()); check(save_file(p.string(), text.data(), text.size()), "gravar " + p.string()); }
static fs::path root, example;
static Brush brush;
static void speaks(const char* system) { setenv("LC_ALL", system, 1); }  // o idioma do computador
static fs::path persons(const std::string& game) { return root / "pessoa/atelie" / game / "opcoes.toml"; }

// ---- os textos ----
static Language language(const char* code, const std::string& texts) {
    Flaws f;
    auto l = Language::read("[idioma]\nformato = 1\nnome = \"" + std::string(code) + "\"\n" + texts, f);
    check(l.has_value(), std::string(code) + " se lê: " + (f.empty() ? "" : f[0].say()));
    if (!l) return {};
    l->code = code;
    return *l;
}
static void texts() {
    Languages w;
    w.all = {language("en", "a.um = \"One {2}, {1}\"\na.conta = \"{1}\"\n"), language("pt-BR", "a.um = \"Um {1}, {2}\"\na.so = \"Só aqui\"\na.conta = \"{1}\"\nacao.pular = \"Saltar\"\n")};
    const auto uses = [&](const char* wanted) { w.use(wanted); return w.code(); };
    check(uses("en-US") == "en" && uses("en") == "en" && uses("pt-PT") == "pt-BR" && uses("fr") == "pt-BR" && uses("") == "pt-BR", "o idioma pedido, um da mesma língua ou o de base");
    w.use("en");
    check(w.text("a.um", {"x", "y"}) == "One y, x" && w.text("a.um", {"x"}) == "One {2}, x", "cada idioma põe o que entra no lugar dele");
    check(w.text("a.um", {"{2}", "y"}) == "One y, {2}", "o que entra não é lido de novo");
    check(w.text("a.so") == "Só aqui" && w.text("a.nada") == "a.nada" && !w.has("a.nada"), "o que falta aparece no de base, e o que não há, como está escrito");
    check(w.say("@a.um|João|2") == "One 2, João" && w.say("@@casa") == "@casa" && w.say("a@b") == "a@b" && w.say("") == "" && w.say("@") == "", "na tela, @ é uma chave, e @@ é arroba");
    check(w.text("opcoes.voltar") == "Back" && w.text("acao.pular") == "Jump", "os textos das Opções vêm no idioma do jogo, e não no de base dele");
    check(w.number(2.5) == "2.5" && w.number(3) == "3", "o número em inglês");
    w.use("pt-BR");
    check(w.number(-2.5) == "-2,5" && w.text("acao.pular") == "Saltar" && w.text("opcoes.voltar") == "Voltar", "em português, e com o texto que o jogo trocou");

    const auto says = [&](const std::string& part, const std::string& what) { const std::string got = all(w.wrong()); check(has(got, part), what + ": " + got); };
    says("idiomas/en.idioma.toml: falta a.so, que em pt-BR é \"Só aqui\"", "a conferência aponta a tradução que falta");
    check(w.wrong().size() == 1, "e só ela: " + all(w.wrong()));
    w.all[0].texts["a.so"] = "x", w.all[0].texts["a.mais"] = "x", w.all[0].texts["a.conta"] = "none";
    says("idiomas/en.idioma.toml: a.mais não existe em pt-BR", "a que sobra");
    says("idiomas/en.idioma.toml: a.conta: os lugares como {1} não são os mesmos", "e os lugares diferentes");
    w.all.push_back(language("fr", "a.um = \"{1}{2}\"\na.so = \"x\"\na.conta = \"{1}\"\n"));
    says("idiomas/fr.idioma.toml: o Ateliê não traz a tela de Opções neste idioma", "e o que falta da tela de Opções");
    w.base = "de";
    says("falta o idioma de base, de", "e o de base que não há");
    const auto& ours = engine_languages();
    check(ours.size() == 2 && ours[0].code == "pt-BR" && ours[1].code == "en" && !ours[0].texts.empty(), "o Ateliê traz dois idiomas");
    for (const auto& [key, text] : ours[0].texts) check(ours[1].texts.contains(key), "em inglês falta " + key);
    for (const auto& [key, text] : ours[1].texts) check(ours[0].texts.contains(key), "em português falta " + key);

    const auto refused = [](const std::string& text, const std::string& why) { Flaws f; const bool no = !Language::read(text, f); check(no && !f.empty() && has(f[0].say(), why), "recusa com \"" + why + "\": " + (f.empty() ? "passou" : f[0].say())); };
    refused("[idioma]\nformato = 1\na.b = \"x\"\n", "nome: falta");
    refused("[idioma]\nformato = 1\nnome = \"X\"\nfrase = \"x\"\n", "linha 4, idioma, frase: a chave se escreve parte.nome");
    refused("[idioma]\nformato = 1\nnome = \"X\"\na.b = 3\n", "linha 4, idioma, a.b: é um \"texto\"");
    refused("[idioma]\nformato = 1\nnome = \"X\"\na.b = \"x\"\na.b = \"y\"\n", "linha 5, idioma, a.b: o campo veio duas vezes");
    refused("[idioma]\nnome = \"X\"\n", "falta formato = 1");
    refused("a.b = \"x\"\n", "antes dos campos vem a linha [idioma]");
    refused("[idioma]\nformato = 1\nnome = \"\xff\"\n", "não é UTF-8");

    unsetenv("LC_ALL"), unsetenv("LC_MESSAGES"), setenv("LANG", "pt_BR.UTF-8", 1);
    check(computer_language() == "pt-BR", "o idioma do computador, de LANG");
    setenv("LC_MESSAGES", "en_GB.UTF-8@euro", 1), check(computer_language() == "en-GB", "LC_MESSAGES vale mais");
    setenv("LC_ALL", "C", 1), check(computer_language().empty(), "LC_ALL vale mais que os dois, e C não diz idioma");
}
static void finds_missing() {
    const fs::path game = root / "faltando";
    fs::remove_all(game);
    check(language_flaws(example.string()).empty(), "no exemplo nada falta: " + all(language_flaws(example.string())));
    write(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"F\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\nidioma.base = \"en\"\n");
    write(game / "idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"E\"\na.um = \"1\"\na.dois = \"2\"\n");
    write(game / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.um = \"1\"\n");
    write(game / "telas/t.tela.toml", "[tela]\nformato = 1\n\n[x]\ntipo = \"texto\"\ntexto = \"@a.tela|3\"\n\n[y]\ntipo = \"texto\"\ntexto = \"@a.um\"\n");
    write(game / "scripts/s.lua", "dizer(texto(\"a.script\"))\ndizer(texto{\"a.dois\"})\nlocal x = \"@a.pedaco\" .. 1\nler(eu, \"a.campo\")\ncontexto(\"a.outra\")\n");
    const auto got = language_flaws(game.string());
    check(got == std::vector<std::string>{"idiomas/pt-BR.idioma.toml: falta a.dois, que em en é \"2\"", "scripts/s.lua, linha 1: não há o texto a.script", "telas/t.tela.toml, linha 6: não há o texto a.tela"}, "a conferência diz o que falta, com o arquivo e a linha:\n" + all(got));
    write(game / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\na.um = 1\n");
    check(has(all(language_flaws(game.string())), "idiomas/pt-BR.idioma.toml: linha 3, idioma, a.um"), "e o arquivo que não abre");
    write(game / "grande.lua", "-- " + std::string(size_t(5) << 20, 'x') + "\ndizer('@nao.ha')\n"), write(game / "enorme.lua", "--"), fs::resize_file(game / "enorme.lua", uintmax_t(5) << 30);
    check(has(all(language_flaws(game.string())), "grande.lua, linha 2: não há o texto nao.ha") && has(all(language_flaws(game.string())), "enorme.lua: o arquivo é grande demais"), "o script que o jogo abre se lê inteiro, e o que não se lê é dito");
}

// ---- as opções, sem jogo ----
static void chooses() {
    Settings s;
    s.offer({"som.geral", "", Rule::Number, 0, 100}, 80), s.offer({"video.nivel", "", Rule::Text, 0, 20}, "", "baixo alto"), s.offer(Settings::Switch{"efeitos.tremer", "Treme", "", true});
    const size_t at = s.changes();
    check(s.number("som.geral") == 80 && s.yes("efeitos.tremer") && s.text("video.nivel").empty(), "começam no padrão");
    check(!s.set("som.geral", 101).empty() && !s.set("som.geral", "alto").empty() && !s.set("video.nivel", "médio").empty() && !s.set("video.nivel", "baixo alto").empty() && !s.set("som.nada", 1).empty() && s.changes() == at, "o que não cabe é recusado, e nada muda");
    check(s.set("som.geral", 80).empty() && s.changes() == at && s.set("som.geral", 35).empty() && s.changes() > at && s.number("som.geral") == 35, "só a mudança de verdade conta");
    Flaws f;
    check(s.read("[opcoes]\nformato = 1\noutro.modulo = [1, 2]\nsom.geral = 500\nefeitos.tremer = false\n", f) && s.number("som.geral") == 80 && !s.yes("efeitos.tremer"), "do arquivo, o valor que não cabe não vale");
    const auto said = s.mend();
    check(said.size() == 1 && has(said[0], "som.geral: 500 passa do limite") && !has(s.write(), "som.geral") && has(s.write(), "outro.modulo = [1, 2]"), "ele sai, com aviso, e o de um módulo que não abriu fica: " + all(said) + s.write());
    const std::string before = s.write();
    check(!s.read("[opcoes]\nformato = 1\nsom.geral 3\n", f) && s.write() == before, "arquivo com defeito não muda nada");
    s.reset("efeitos."), check(s.yes("efeitos.tremer") && has(s.write(), "outro.modulo"), "volta ao padrão só o que se pediu");
}

// ---- o jogo, usado como quem joga ----
struct Shaker : Module {                                    // o módulo do guia
    bool on = true;
    void offer(Game& game, std::vector<ScriptFunction>&) override { game.settings.offer({"efeitos.tremer", "A tela treme", "Nas batidas e nas explosões.", true}); }
    void input(Game& game, GameFrame&) override { on = game.settings.yes("efeitos.tremer"); }
};
struct Speaker : Module {                                   // o do som, com a linha do guia
    Sound sound{Output::Memory};
    void input(Game& game, GameFrame&) override { sound.person(person_volumes(game.settings)); }
};
struct Person {
    Shaker* shaker;
    Speaker* speaker;
    GameScreens* screens;
    std::unique_ptr<Game> g;
    Actions actions;
    std::vector<InputEnum> keys;
    std::vector<Finger> fingers;
    std::vector<std::string> said;
    int w = 1280, h = 720;
    bool lost = false;
    explicit Person(const fs::path& folder, bool effects = true, std::unique_ptr<Module> more = nullptr) {
        std::vector<std::unique_ptr<Module>> list;
        auto one = std::make_unique<Shaker>();
        auto two = std::make_unique<Speaker>();
        auto three = std::make_unique<GameScreens>();
        auto four = std::make_unique<GameOptions>(*three);
        shaker = one.get(), speaker = two.get(), screens = three.get();
        if (effects) list.push_back(std::move(one));
        if (more) list.push_back(std::move(more));          // depois do outro: o que ele oferece com o mesmo campo fica
        list.push_back(std::move(two)), list.push_back(std::move(three)), list.push_back(std::move(four));
        g = std::make_unique<Game>(std::move(list)), g->says = [this](const std::string& s) { said.push_back(s); };
        std::string why;
        check(g->open(folder.string(), why), "o jogo abre: " + why);
        g->bind(actions);
    }
    GameFrame frame(float seconds = Game::Step) {
        Moment m;
        m.seconds = seconds, m.width = w, m.height = h, m.held = keys, m.fingers = fingers, m.lost = lost, actions.read(m);
        GameFrame f{actions, {w, h, {}, m.mm, &brush}, seconds};
        g->update(f);
        return f;
    }
    void tap(InputEnum k) { keys = {k}, frame(), keys = {}, frame(), frame(); }
    Screens::Spot spot(const std::string& id) { for (const auto& s : screens->screens.shown()) if (const auto* p = s.find(id); p && p->seen.w > 0) return *p; check(false, "não aparece " + id); return {}; }
    void press(float x, float y) { const float s = screens->screens.space.scale; fingers = {{1, x * s, y * s}}, frame(), frame(), fingers = {}, frame(), frame(); }
    void press(const std::string& id) { const Region r = spot(id).seen; press(r.x + r.w / 2, r.y + r.h / 2); }
    void tab(const std::string& id) { for (const auto& [name, r] : spot("partes").tabs) if (name == id) return press(r.x + r.w / 2, r.y + r.h / 2); check(false, "não há a aba " + id); }
    void row(const std::string& list, int n) { const auto s = spot(list); press(s.view.x + 20, s.view.y + s.row * (float(n) - .5f)); }
    bool slide(const std::string& id, double to) {             // arrasta até o fim ou o começo, e as setas acertam
        const auto value = [&] { return *screens->screens.find("opcoes")->read(id, "valor")->as<double>(); };
        for (int i = 0; i < 40 && value() != to; i++) tap(value() > to ? K_LEFTARROW : K_RIGHTARROW);
        return value() == to;
    }
    std::string written(const std::string& screen, const std::string& id) { return screens->screens.say(*screens->screens.find(screen)->read(id, "texto")->as<std::string>()); }
    std::string shown(const std::string& id) { std::string o; for (const std::string& l : spot(id).lines) o += (o.empty() ? "" : " ") + l; return o; }
};

static void plays() {
    speaks("pt_BR.UTF-8"), fs::remove_all(root / "pessoa");
    const fs::path file = persons("Os-limões");
    {
        Person p(example);
        const GameFrame first = p.frame();
        check(p.screens->screens.top() == "inicio" && p.shown("nome") == "A ilha dos limões" && p.shown("total") == "Ana, você já tem 0 limões.", "a tela do projeto abre pelo script, no idioma do computador");
        check(p.frame().taken && first.held, "e prende a entrada");
        p.press("colher"), p.press("colher");
        check(p.shown("total") == "Ana, você já tem 2 limões." && p.said == std::vector<std::string>{"Ana, você já tem 1 limões.", "Ana, você já tem 2 limões."}, "o que foi acionado chega ao script, e o número e o nome entram no texto: " + all(p.said));
        p.press("opcoes");
        check(p.screens->screens.top() == "opcoes" && !fs::exists(file), "uma chamada abre as Opções, e ninguém mudou nada: não há arquivo");

        // imagem
        check(p.screens->screens.find("opcoes")->read("video-nivel", "escolhido") == Value(3) && p.g->settings.text("video.nivel").empty(), "sem escolha, a lista mostra o nível em que o programa está");
        p.press("video-cheia"), p.press("video-sincronia"), p.row("video-nivel", 1);
        check(p.g->settings.yes("video.cheia") && !p.g->settings.yes("video.sincronia") && p.g->settings.text("video.nivel") == "celular", "a imagem muda pela tela");

        // som
        std::vector<float> wave;
        for (int i = 0; i < 48000; i++) wave.push_back(.5f * std::sin(float(i) * 2 * std::numbers::pi_v<float> * 300 / 48000));
        const auto bytes = wav(wave, 48000, 1);
        save_file((root / "tom.wav").string(), bytes.data(), bytes.size());
        Sound& sound = p.speaker->sound;
        const auto loud = [&] { sound.mix(.1); float most = 0; for (const float s : sound.mix(.1)) most = std::max(most, std::fabs(s)); return most; };
        check(bool(sound.play((root / "tom.wav").string(), {.bus = Bus::Music, .repeat = true})) && std::fabs(loud() - .5f) < .01f, "a música toca inteira: " + sound.error());
        p.tab("som");
        check(p.screens->screens.find("opcoes")->read("som-musica", "valor") == Value(100), "o volume começa inteiro");
        p.press("som-musica");
        check(p.slide("som-musica", 40), "as setas acertam o volume");
        p.press("som-geral");
        check(p.slide("som-geral", 50), "e o geral");
        const auto v = person_volumes(p.g->settings);
        check(std::fabs(v[0] - .5f) < .001f && std::fabs(v[1] - .4f) < .001f && v[2] == 1 && v[3] == 1 && v[4] == 1, "o volume da música só mexe nela");
        check(std::fabs(loud() - .5f * .4f * .5f) < .005f, "a que já tocava baixa na hora: " + std::to_string(loud()));
        check(sound.volume(Bus::Music) == 1, "e o que o jogo escolheu fica como estava");

        // idioma, com a tela aberta
        p.tab("idioma");
        check(p.screens->screens.find("opcoes")->read("idioma-atual", "itens") == Value(Value::Texts{"English", "Português do Brasil"}) && p.screens->screens.find("opcoes")->read("idioma-atual", "escolhido") == Value(2), "a lista tem os idiomas pelo nome deles");
        p.row("idioma-atual", 1);
        check(p.shown("titulo") == "Options" && p.shown("total") == "You have 2 lemons, Ana." && p.shown("nome") == "Lemon Island", "trocar o idioma muda na hora as duas telas abertas: " + p.shown("titulo") + ", " + p.shown("total"));
        check(!fs::exists(file), "ainda não gravou: espera parar de mudar");
        for (int i = 0; i < 70; i++) p.frame();
        check(fs::exists(file), "um segundo depois da última mudança, gravou");
        p.tap(K_ESCAPE);
        check(p.screens->screens.top() == "inicio", "Esc volta para a tela de baixo");
        p.press("colher");
        check(p.said.back() == "You have 3 lemons, Ana.", "e o script também fala o outro: " + p.said.back());
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
    {
        Person p(example);
        p.frame(), p.frame();
        check(p.shown("nome") == "Lemon Island" && p.g->settings.yes("video.cheia") && !p.g->settings.yes("video.sincronia") && p.g->settings.text("video.nivel") == "celular" && p.g->settings.number("som.musica") == 40, "aberto de novo, tudo volta: " + slurp(file));
        const std::string before = slurp(file);
        check(before.ends_with("[opcoes]\nformato = 1\nidioma.atual = \"en\"\nsom.geral = 50\nsom.musica = 40\nvideo.cheia = true\nvideo.nivel = \"celular\"\nvideo.sincronia = false\n"), "no arquivo só está o que mudou:\n" + before);
    }
}

// Cada tecla trocada vale no jogo, e a que escolheu não faz mais nada.
static fs::path field(const std::string& name) {            // um jogo com um herói que pula, e uma tela que o script abre
    const fs::path game = root / name;
    fs::remove_all(game), fs::remove_all(persons(name).parent_path());
    write(game / "projeto.toml", "[projeto]\nformato = 1\nnome = \"" + name + "\"\ncena = \"a.cena.toml\"\npontos_por_metro = 16\n");
    write(game / "a.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[heroi]\nscript.arquivo = \"heroi.lua\"\n");
    write(game / "b.cena.toml", "[cena]\nformato = 1\ntipo = \"2d\"\n\n[outro]\nlugar.em = [0, 0]\n");
    write(game / "heroi.lua", R"(
function passo()
  for _, nome in ipairs{"esquerda", "direita", "cima", "baixo", "pular", "agir", "voltar"} do
    if apertou(nome) then dizer(nome) end
  end
  if apertou("voltar") then abrir_opcoes() end
end
function acionou(nome, valor, tela) dizer(tela .. "." .. nome) end
)");
    return game;
}
static void rebinds() {
    speaks("pt_BR.UTF-8");
    const fs::path game = field("teclas");
    const auto heard = [](Person& p, InputEnum k) { p.said.clear(), p.tap(k); return all(p.said); };
    {
        Person p(game);
        p.frame();
        check(heard(p, K_SPACE) == "pular\n" && heard(p, GPAD_A) == "pular\n" && heard(p, K_J).empty() && heard(p, K_UPARROW) == "cima\n", "as teclas de sempre");
        p.tap(K_BACKSPACE), p.frame();
        for (int i = 0; i < 40 && p.screens->screens.shown()[0].focus != "voltar"; i++) p.tap(K_DOWNARROW);
        check(heard(p, K_SPACE).empty() && !p.screens->screens.is_open("opcoes") && heard(p, K_SPACE) == "pular\n", "o espaço que fecha a tela não faz o herói pular; o seguinte faz: " + all(p.said));
        p.tap(K_BACKSPACE), p.tab("teclas");
        check(p.screens->screens.is_open("opcoes") && p.written("opcoes", "teclas-pular") == "Espaço" && p.written("opcoes", "botoes-pular") == "A" && p.written("opcoes", "teclas-esquerda") == "A", "a tela diz as de agora");
        p.press("teclas-pular");
        check(p.written("opcoes", "teclas-pular") == "Aperte a nova", "o botão espera");
        p.keys = {K_J};
        const GameFrame f = p.frame();
        p.frame(), p.keys = {}, p.frame();
        check(f.taken && f.held && p.written("opcoes", "teclas-pular") == "J" && p.written("opcoes", "botoes-pular") == "A" && !p.screens->screens.find("opcoes")->find("teclas-aviso")->seen(), "a tecla nova fica, e não há repetida");
        // com o teclado: o Enter que aciona o botão não é a tecla nova
        p.press("teclas-pular"), p.tap(K_ESCAPE);
        check(p.written("opcoes", "teclas-pular") == "J" && p.screens->screens.is_open("opcoes"), "Esc desiste, sem fechar a tela");
        p.keys = {K_ENTER}, p.frame(), p.frame(), p.frame();
        check(p.written("opcoes", "teclas-pular") == "Aperte a nova", "o Enter ainda apertado não é a nova");
        p.keys = {}, p.frame(), p.tap(K_ENTER);
        check(p.written("opcoes", "teclas-pular") == "Enter", "solto e apertado, é");
        p.press("teclas-pular"), p.tap(K_F11);
        check(p.written("opcoes", "teclas-pular") == "Aperte a nova", "F11 não se escolhe, e continua a esperar");
        p.press("teclas-padrao");
        check(p.written("opcoes", "teclas-pular") == "Enter" && p.g->settings.text("teclas.pular") == "K_ENTER", "um toque desiste, e só isso");
        p.press("teclas-pular"), p.tap(GPAD_Y), check(p.written("opcoes", "teclas-pular") == "Enter", "botão do controle não serve de tecla");
        p.press("botoes-pular"), p.tap(GPAD_START), check(p.written("opcoes", "botoes-pular") == "A", "Start não se escolhe");
        p.press("botoes-pular"), p.lost = true, p.frame(), p.lost = false, p.frame(), p.tap(GPAD_Y);
        check(p.written("opcoes", "botoes-pular") == "A", "perder a janela desiste");
        p.press("botoes-pular"), p.tap(GPAD_Y), check(p.written("opcoes", "botoes-pular") == "Y", "botão do controle");
        p.press("teclas-pular"), p.tap(K_UPARROW), p.frame();
        check(!p.screens->screens.find("opcoes")->find("teclas-aviso")->seen(), "a seta que só era a outra de cima não conta como repetida");
    }
    {
        Person p(game);
        p.frame();
        check(heard(p, K_UPARROW) == "pular\n" && heard(p, K_W) == "cima\n" && heard(p, K_SPACE).empty() && heard(p, GPAD_Y) == "pular\n" && heard(p, GPAD_A).empty() && heard(p, K_LEFTARROW) == "esquerda\n", "aberto de novo, valem as novas; a seta dada a pular sai de cima, e as outras ficam");
        p.tap(K_BACKSPACE), p.tab("teclas"), p.press("teclas-pular"), p.tap(K_W), p.frame();
        check(p.shown("teclas-aviso") == "W está em duas ações: Cima e Pular.", "a tecla repetida é dita: " + p.shown("teclas-aviso"));
        p.said.clear(), p.tap(K_ESCAPE);
        check(heard(p, K_W) == "cima\npular\n", "e vale nas duas");
        p.tap(K_BACKSPACE), p.frame();
        for (int i = 0; i < 40 && p.screens->screens.shown()[0].focus != "teclas-padrao"; i++) p.tap(K_DOWNARROW);
        p.tap(K_ENTER), p.frame();
        check(p.g->settings.text("teclas.pular") == "K_SPACE" && p.g->settings.text("botoes.pular") == "GPAD_A" && !p.screens->screens.find("opcoes")->find("teclas-aviso")->seen(), "voltar ao padrão desfaz todas, pelo teclado");
        p.tap(K_ESCAPE), check(heard(p, K_SPACE) == "pular\n" && heard(p, K_UPARROW) == "cima\n" && heard(p, K_E) == "agir\n", "e elas valem");
        check(p.g->troubles.empty(), all(p.g->troubles));
    }
}

// O arquivo da pessoa: estragado, de um Ateliê mais novo, com um valor que não serve, e com o de um módulo que não abriu.
static void survives() {
    speaks("pt_BR.UTF-8");
    const fs::path game = field("arquivo"), file = persons("arquivo"), old = file.string() + ".antes";
    for (const std::string& bad : {std::string("[opcoes]\nformato = 1\nsom.geral = 30\nlixo"), std::string(), std::string("\0\0\0\0", 4), std::string("[opcoes]\nformato = 9\n")}) {
        write(file, bad), fs::remove(old);
        Person p(game);
        p.frame();
        check(p.g->settings.number("som.geral") == 100 && p.g->troubles.size() == 1 && has(p.g->troubles[0], "As opções voltaram ao padrão"), "arquivo estragado volta ao padrão, com aviso: " + all(p.g->troubles));
        check(slurp(old) == bad && has(slurp(file), "[opcoes]\nformato = 1\n"), "o estragado fica ao lado, e o novo já está gravado");
        Person again(game);
        check(again.g->troubles.empty(), "e da vez seguinte não há aviso: " + all(again.g->troubles));
    }
    write(file, "[opcoes]\nformato = 1\nfuturo.coisa = 7\nidioma.atual = \"xx\"\nsom.geral = 30\nteclas.pular = \"K_NADA\"\n");
    {
        Person p(game);
        p.frame();
        check(p.g->settings.number("som.geral") == 30 && p.g->settings.text("teclas.pular") == "K_SPACE" && p.g->troubles.size() == 1 && has(p.g->troubles[0], "teclas.pular: não conheço K_NADA"), "só o valor que não serve volta: " + all(p.g->troubles));
    }
    check(has(slurp(file), "futuro.coisa = 7") && !has(slurp(file), "K_NADA"), "e o que é de outro módulo continua no arquivo");
    fs::remove_all(file.parent_path()), write(file.parent_path(), "um arquivo no lugar da pasta");
    {
        Person p(game);
        check(p.g->settings.set("som.geral", 20).empty(), "muda");
        for (int i = 0; i < 70; i++) p.frame();
        check(p.g->troubles.size() == 1 && has(p.g->troubles[0], "Não consegui guardar as opções"), "pasta em que não se grava dá aviso, e o jogo segue: " + all(p.g->troubles));
    }
    fs::remove(file.parent_path());
}

// As chaves de um módulo, a tela do projeto no lugar da pronta, e as figuras, a cena e as funções do script.
static void hosts() {
    speaks("pt_BR.UTF-8");
    const fs::path game = field("casa");
    {
        Person p(game);
        p.frame(), p.tap(K_BACKSPACE), p.tab("efeitos");
        check(p.written("opcoes", "efeitos-tremer") == "A tela treme" && p.shown("sobre-efeitos-tremer") == "Nas batidas e nas explosões." && p.shaker->on, "a chave do módulo aparece, com o nome, a explicação e o estado");
        p.press("efeitos-tremer");
        check(!p.shaker->on, "e o módulo a recebe na hora");
        const auto& tabs = p.spot("partes").tabs;
        check(std::none_of(tabs.begin(), tabs.end(), [](const auto& t) { return t.first == "idioma"; }), "sem dois idiomas, não há aba para eles");
        check(std::none_of(p.said.begin(), p.said.end(), [](const std::string& s) { return s.starts_with("opcoes."); }), "o que é das Opções, também a troca de aba, não vai para o script: " + all(p.said));
    }
    {
        Person p(game, false);
        p.frame();
        check(!p.g->settings.find("efeitos.tremer") && !p.screens->screens.find("opcoes")->find("efeitos"), "sem o módulo, não há a aba");
        p.g->settings.set("som.geral", 10);
    }
    check(has(slurp(persons("casa")), "efeitos.tremer = false"), "e a escolha dela continua guardada");

    // a do projeto
    write(game / "telas/opcoes.tela.toml", "[tela]\nformato = 1\nvolta = \"voltar\"\n\n[q]\ntipo = \"caixa\"\n\n[som-geral]\ntipo = \"deslizante\"\nem = \"q\"\npasso = 10\n\n[botoes-pular]\ntipo = \"botao\"\nem = \"q\"\n\n[creditos]\ntipo = \"botao\"\nem = \"q\"\n\n[voltar]\ntipo = \"botao\"\nem = \"q\"\n");
    {
        Person p(game);
        p.frame(), p.tap(K_BACKSPACE);
        check(p.screens->screens.find("opcoes")->controls().size() == 5 && p.screens->screens.find("opcoes")->read("som-geral", "valor") == Value(10) && p.written("opcoes", "botoes-pular") == "A", "a tela do projeto toma o lugar da pronta, e mostra o que vale");
        p.said.clear(), p.press("creditos");
        check(p.said == std::vector<std::string>{"opcoes.creditos"}, "o botão que não é de opção avisa o script: " + all(p.said));
        p.press("som-geral"), check(p.slide("som-geral", 70) && p.g->settings.number("som.geral") == 70, "e o de opção muda a opção");
        p.press("voltar"), check(!p.screens->screens.is_open("opcoes"), "voltar fecha");
        check(p.g->troubles.empty(), all(p.g->troubles));
    }

    // a figura do projeto, a que falta, e a que fica fora da pasta; o placar, que não prende; e a troca de cena
    std::vector<uint8_t> red;
    for (int i = 0; i < 64; i++) for (const uint8_t c : {200, 20, 20, 255}) red.push_back(c);
    const auto png = encode_png(red.data(), 8, 8, 4);
    fs::create_directories(game / "arte"), save_file((game / "arte/fruta.png").string(), png.data(), png.size()), save_file((root / "fora.png").string(), png.data(), png.size());
    write(game / "telas/placar.tela.toml", "[tela]\nformato = 1\nprende = false\nfundo = 0\n\n[q]\ntipo = \"caixa\"\nancora = \"cima-esquerda\"\nlargura = 300\n\n[fruta]\ntipo = \"imagem\"\nem = \"q\"\nfigura = \"arte/fruta.png\"\n\n[pausa]\ntipo = \"botao\"\nem = \"q\"\n");
    write(game / "telas/torta.tela.toml", "[tela]\nformato = 1\n\n[x]\ntipo = \"xis\"\n");
    write(game / "heroi.lua", R"(
function comeco() abrir_tela("placar") end
function passo() if apertou("pular") then dizer("pula") end; if apertou("agir") then abrir("b.cena.toml") end end
function acionou(nome, valor, tela) dizer(tela .. "." .. nome); mudar_na_tela("fruta", "figura", "arte/nao.png") end
)");
    Person p(game);
    check(p.g->troubles.size() == 1 && has(p.g->troubles[0], "telas/torta.tela.toml: linha 4, x: o tipo"), "a tela com defeito é dita, com a linha, e as outras abrem: " + all(p.g->troubles));
    const GameFrame f = p.frame();
    p.frame();
    check(!f.taken && !f.held && p.screens->screens.is_open("placar"), "o placar não prende o jogo");
    check(p.screens->screens.figure("arte/fruta.png") && brush.has_picture(p.screens->screens.figure("arte/fruta.png")->picture) && brush.picture_size(p.screens->screens.figure("arte/fruta.png")->picture).x == 8, "a figura do projeto é achada pelo nome");
    p.press("pausa"), check(p.said == std::vector<std::string>{"placar.pausa"}, "o dedo no botão do placar é dele, e o herói não pula: " + all(p.said));
    p.fingers = {{1, 1000, 600}}, p.frame(), p.fingers = {}, p.frame(), p.frame();
    check(p.said.size() == 2 && p.said.back() == "pula", "fora dele, é do jogo: " + all(p.said));
    brush.begin(1280, 720), p.g->paint(brush, {1280, 720, {}, 96 / 25.4f, &brush});
    check(!brush.quads.empty() && has(all(p.g->troubles), "arte/nao.png: não consegui abrir a imagem"), "a que falta é dita");
    check(!p.screens->screens.figure("../fora.png") && has(all(p.g->troubles), "../fora.png: fica fora da pasta do projeto"), "e a de fora da pasta não abre");
    p.screens->screens.find("placar")->change("pausa", "texto", "mudado"), p.tap(K_E);
    check(p.screens->screens.shown().empty() && p.screens->screens.find("placar")->read("pausa", "texto") == Value(""), "trocar de cena fecha as telas, e o arquivo é lido de novo");
}
static void scripted() {
    speaks("en_US.UTF-8");
    const fs::path game = field("script");
    write(game / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.b = \"Oi, {1}: {2} e {3}\"\n");
    write(game / "idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"E\"\na.b = \"Hi, {1}: {2} and {3}\"\n");
    write(game / "idiomas/fr_FR.idioma.toml", "[idioma]\nformato = 1\nnome = \"F\"\n");
    write(game / "heroi.lua", R"(
function comeco()
  dizer(texto("a.b", "Zé", 2.5, 3))
  mudar_opcao("idioma.atual", "pt-BR")
  mudar_opcao("som.geral", 30)
  dizer(opcao("som.geral") .. " " .. tostring(opcao("video.cheia")))
end
local n = 0
function passo()
  n = n + 1
  if n == 2 then dizer(texto("a.b", "Zé", 2.5, 3)) end
  local casos = {function() opcao("nada.disso") end, function() mudar_opcao("som.geral", 101) end, function() mudar_opcao("som.geral") end, function() texto("a.c") end}
  if casos[n] then local ok, why = pcall(casos[n]); dizer(tostring(ok) .. " " .. why) end
end
)");
    Person p(game);
    for (int i = 0; i < 6; i++) p.frame();
    const std::string got = all(p.said);
    check(p.said.size() == 7 && p.said[0] == "Hi, Zé: 2.5 and 3" && p.said[1] == "30 false", "o script lê e muda opções, e pede o texto: " + got);
    check(has(got, "Oi, Zé: 2,5 e 3"), "depois da troca, no outro idioma, com a vírgula dele: " + got);
    for (const char* why : {"opcao: não há a opção nada.disso", "mudar_opcao: som.geral: 101 passa do limite", "mudar_opcao: falta valor", "texto: não há o texto a.c"}) check(has(got, why), std::string("o engano é dito: ") + why + "\n" + got);
    check(p.g->troubles.size() == 1 && has(p.g->troubles[0], "idiomas/fr_FR.idioma.toml: o arquivo tem o código do idioma"), "o nome de arquivo que não é um código: " + all(p.g->troubles));
}

// Uma atualização do jogo traz o arquivo de um idioma com defeito, e a seguinte o conserta: a escolha da pessoa continua lá.
static void keeps_language() {
    speaks("pt_BR.UTF-8");
    const fs::path game = field("idioma"), file = persons("idioma");
    const std::string english = "[idioma]\nformato = 1\nnome = \"E\"\na.b = \"one\"\n";
    write(game / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\na.b = \"um\"\n"), write(game / "idiomas/en.idioma.toml", english + "torto\n");
    write(file, "[opcoes]\nformato = 1\nidioma.atual = \"en\"\nteclas.pular = \"K_NADA\"\n");
    { Person p(game); check(p.g->languages.text("a.b") == "um", "sem o arquivo do idioma escolhido, vale o padrão"); }
    check(has(slurp(file), "idioma.atual = \"en\"") && !has(slurp(file), "K_NADA"), "e a escolha não se apaga, mesmo quando o arquivo é regravado: " + slurp(file));
    write(game / "idiomas/en.idioma.toml", english);
    { Person p(game); check(p.g->languages.text("a.b") == "one", "consertado, ela volta a valer"); }
    write(game / "idiomas/en.idioma.toml", english + "torto\n"), write(game / "heroi.lua", "function comeco() mudar_opcao(\"idioma.atual\", \"\") end\n");
    { Person p(game); p.frame(); }
    check(!has(slurp(file), "\"en\""), "mas quem pede o do computador, com ele indisponível, larga a escolha: " + slurp(file));
}
static void tries_again() {                                 // o disco encheu, e depois abriu espaço
    const fs::path game = field("disco"), file = persons("disco");
    write(file.parent_path(), "um arquivo no lugar da pasta");
    {
        Person p(game);
        p.g->settings.set("som.geral", 20);
        for (int i = 0; i < 70; i++) p.frame();
        check(p.g->troubles.size() == 1, "não gravou, e avisou uma vez: " + all(p.g->troubles));
        fs::remove(file.parent_path());
    }
    check(has(slurp(file), "som.geral = 20"), "ao fechar, tenta de novo e grava");
    for (const bool change : {true, false}) {
        fs::remove_all(file.parent_path()), write(file.parent_path(), "um arquivo no lugar da pasta");
        Person p(game);
        p.g->settings.set("som.geral", 30);
        for (int i = 0; i < 3; i++) p.frame(1);
        fs::remove(file.parent_path());
        for (int i = 0; i < 30; i++) p.frame(1);
        check(p.g->troubles.size() == 1 && !fs::exists(file), "depois da falha, não insiste a cada quadro");
        if (change) p.g->settings.set("som.geral", 40);
        for (int i = 0; i < (change ? 3 : 32); i++) p.frame(1);
        check(has(slurp(file), change ? "som.geral = 40" : "som.geral = 30"), change ? "a mudança seguinte grava, sem esperar o minuto" : "sem mudança nenhuma, um minuto depois grava");
    }
}
static void spares_damaged() {                              // o estragado não pôde ir para o lado: ninguém grava por cima dele
    const fs::path game = field("preso"), file = persons("preso");
    write(file, "lixo"), write(file.string() + ".antes/ocupado", "uma pasta no lugar");
    {
        Person p(game);
        check(p.g->troubles.size() == 1 && has(p.g->troubles[0], "não serão guardadas"), "o aviso diz que não guarda: " + all(p.g->troubles));
        p.g->settings.set("som.geral", 20);
        for (int i = 0; i < 70; i++) p.frame();
    }
    check(slurp(file) == "lixo", "e o arquivo fica como estava: " + slurp(file));
}
static void refuses_names() {
    struct Bad : Module { void offer(Game& g, std::vector<ScriptFunction>&) override { g.settings.offer({"efeitos.Câmera lenta", "Lenta", "", true}), g.settings.offer({"zoom", "", Rule::Number, 0, 9}, 1); } };
    std::vector<std::unique_ptr<Module>> list;
    auto screens = std::make_unique<GameScreens>();
    auto options = std::make_unique<GameOptions>(*screens);
    list.push_back(std::make_unique<Bad>()), list.push_back(std::move(screens)), list.push_back(std::move(options));
    Game g(std::move(list));
    std::string why;
    check(g.open(field("nomes").string(), why) && g.settings.switches().empty() && !g.settings.find("zoom") && !g.settings.set("zoom", 2).empty(), "a opção com nome que o arquivo não aceita não entra");
    check(g.troubles.size() == 2 && has(g.troubles[0], "\"efeitos.Câmera lenta\": o nome de uma opção se escreve parte.campo"), "e o jogo avisa: " + all(g.troubles));
}
static void limits_files() {
    const fs::path game = field("tetos");
    const std::string good = "[idioma]\nformato = 1\nnome = \"E\"\n";
    write(game / "idiomas/en.idioma.toml", good + "#" + std::string(Language::Most - good.size() - 1, 'x')), write(game / "idiomas/fr.idioma.toml", good + "#" + std::string(Language::Most - good.size(), 'x'));
    fs::create_directories(game / "idiomas/de.idioma.toml");
    check(mkfifo((game / "idiomas/es.idioma.toml").c_str(), 0600) == 0, "faz um cano");
    alarm(10);                                              // quem o abre para ler não volta: o teste acaba aqui, e não prende a bateria
    Languages l;
    const auto said = l.load(game.string());
    alarm(0);
    check(l.all.size() == 1 && l.all[0].code == "en", "no teto, abre; um byte a mais, não");
    check(said.size() == 3 && has(said[0], "de.idioma.toml: não é um arquivo comum") && has(said[1], "es.idioma.toml: não é um arquivo comum") && has(said[2], "fr.idioma.toml: o arquivo é grande demais: cabem 4 MB"), "e cada um diz por quê: " + all(said));
}
static void translates_switches() {                         // o nome e a explicação da chave de um módulo, pela chave do texto
    struct Keyed : Module { void offer(Game& g, std::vector<ScriptFunction>&) override { g.settings.offer({"efeitos.tremer", "@efeitos.tremer", "@efeitos.sobre_tremer", true}); } };
    speaks("pt_BR.UTF-8");
    const fs::path game = field("traduz");
    write(game / "idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"P\"\nefeitos.tremer = \"Treme\"\nefeitos.sobre_tremer = \"Nas batidas\"\n");
    write(game / "idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"E\"\nefeitos.tremer = \"Shakes\"\nefeitos.sobre_tremer = \"On hits\"\n");
    Person p(game, true, std::make_unique<Keyed>());
    p.frame(), p.tap(K_BACKSPACE), p.tab("efeitos");
    check(p.written("opcoes", "efeitos-tremer") == "Treme" && p.shown("sobre-efeitos-tremer") == "Nas batidas", "a chave do módulo aparece no idioma de agora");
    p.g->settings.set("idioma.atual", "en"), p.frame(), p.frame();
    check(p.written("opcoes", "efeitos-tremer") == "Shakes" && p.shown("sobre-efeitos-tremer") == "On hits", "e muda com ele, com a tela aberta: " + p.shown("sobre-efeitos-tremer"));
}
// O script põe um botão na tela pronta, ou faz outra no lugar dela: o que é dele chega em acionou.
static void hears_added() {
    const fs::path game = field("botao");
    write(game / "heroi.lua", R"(
function comeco() por_na_tela{tela = "opcoes", nome = "creditos", tipo = "botao", em = "quadro", texto = "Créditos"}; abrir_opcoes() end
function passo() end
function acionou(nome, valor, tela) dizer(tela .. "." .. nome) end
)");
    {
        Person p(game);
        p.frame(), p.tab("som"), p.press("creditos");
        check(p.said == std::vector<std::string>{"opcoes.creditos"}, "na pronta, o botão do script chega a ele, e a troca de aba não: " + all(p.said));
    }
    write(game / "heroi.lua", R"(
function comeco()
  criar_tela("opcoes")
  por_na_tela{tela = "opcoes", nome = "q", tipo = "caixa"}
  por_na_tela{tela = "opcoes", nome = "partes", tipo = "abas", em = "q"}
  por_na_tela{tela = "opcoes", nome = "um", tipo = "aba", em = "partes", texto = "Um"}
  por_na_tela{tela = "opcoes", nome = "dois", tipo = "aba", em = "partes", texto = "Dois"}
  por_na_tela{tela = "opcoes", nome = "creditos", tipo = "botao", em = "q", texto = "Créditos"}
  abrir_opcoes()
end
function passo() end
function acionou(nome, valor, tela) dizer(tela .. "." .. nome) end
)");
    Person p(game);
    p.frame(), p.tab("dois"), p.press("creditos");
    check(p.said == std::vector<std::string>{"opcoes.partes", "opcoes.creditos"}, "na que o script fez no lugar, tudo chega, também a aba: " + all(p.said) + all(p.g->troubles));
}
// ---- o guia ----
static void guide(const std::string& path) {
    const std::string text = slurp(path);
    for (const char* name : {"idiomas/pt-BR.idioma.toml", "idiomas/en.idioma.toml", "telas/inicio.tela.toml", "scripts/limoes.lua"}) {
        const size_t at = text.find("\n`" + std::string(name) + "`\n"), from = text.find('\n', text.find("```", at)) + 1, to = text.find("```", from);
        check(at != text.npos && text.substr(from, to - from) == slurp(example / name), "o exemplo do guia é o arquivo " + std::string(name) + " de exemplos/idiomas, o que o teste roda");
    }
    const size_t at = text.find("### A tela do seu jogo"), from = text.find("```toml\n", at) + 8;
    Flaws f;
    const auto own = GameScreen::read_file(text.substr(from, text.find("```", from) - from), f);
    check(own.has_value(), "a tela do guia serve: " + (f.empty() ? "" : f[0].say()));
    speaks("pt_BR.UTF-8");
    const fs::path game = field("guia");
    write(game / "telas/opcoes.tela.toml", text.substr(from, text.find("```", from) - from));
    Person p(game);
    p.frame(), p.tap(K_BACKSPACE), p.frame();
    check(p.written("opcoes", "som-geral") == "Volume geral" && p.written("opcoes", "teclas-pular") == "Espaço" && p.g->troubles.empty(), "e funciona no jogo: " + all(p.g->troubles));
    const size_t kept = text.find("```toml\n", text.find("## Onde fica")) + 8;
    Settings s;
    check(s.read(text.substr(kept, text.find("```", kept) - kept), f), "o arquivo da pessoa do guia também");
    for (const char* field : {"video.cheia", "video.sincronia", "video.nivel", "som.geral", "som.musica", "som.efeitos", "teclas.pular", "botoes.pular", "idioma.atual"}) check(p.g->settings.find(field) && has(text, "`" + std::string(field) + "`"), std::string("o guia diz a opção ") + field);
    for (const auto& [key, words] : engine_languages()[0].texts) check(has(text, "\n" + key + " = " + Value(words).write() + "\n"), "o guia diz o texto " + key + " da tela de Opções");
    for (const char* rule : {"tenta de novo na mudança seguinte, a cada minuto e ao fechar", "Outro nome é recusado, com aviso na tela"}) check(has(text, rule), std::string("o guia diz: ") + rule);
    for (const char* name : {"abrir_opcoes()", "opcao(nome)", "mudar_opcao(nome, valor)", "texto(chave, um, dois, tres, quatro)"}) check(has(text, "| `" + std::string(name) + "` |"), std::string("o guia diz a função ") + name);
}
// As letras que o guia promete. A medida de uma letra que não há é a do quadrado vazio, a mesma para todas.
static void letters() {
    brush.begin(1920, 1080);
    std::set<float> empty;
    for (const char* no : {"ع", "ש", "अ", "ก", "漢", "한", "→"}) empty.insert(brush.measure(no, 200).x);
    check(empty.size() == 1, "o que a letra não tem sai como o mesmo quadrado");
    int same = 0;
    for (const char* yes : {"ã", "ç", "ñ", "ß", "œ", "ř", "ł", "ğ", "ı", "ő", "ẽ", "ỹ", "ế", "ư", "Ω", "Ж", "ї", "ђ", "€", "“", "…", "º"}) same += empty.contains(brush.measure(yes, 200).x);
    check(same == 0, "e as que o guia promete aparecem: " + std::to_string(same) + " não");
}

int main(int argc, char** argv) {
    if (argc != 5) return 2;
    root = fs::absolute(argv[1]), example = fs::absolute(argv[4]);
    fs::remove_all(root), fs::create_directories(root);
    setenv("XDG_DATA_HOME", (root / "pessoa").c_str(), 1);
    check(brush.open({argv[2]}), "a letra abre");
    texts(), finds_missing(), chooses(), plays(), rebinds(), survives(), hosts(), scripted(), keeps_language(), tries_again(), spares_damaged(), refuses_names(), limits_files(), translates_switches(), hears_added(), guide(argv[3]), letters();
    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
