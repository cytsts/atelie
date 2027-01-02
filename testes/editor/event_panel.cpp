// SPDX-License-Identifier: MIT
// O painel dos eventos por contas, sem janela nem placa: o pincel de verdade monta cada quadro, e as mãos são toques pelo nome do que se vê, letras e teclas.
// De um projeto sem eventos até um baú que dá um item e uma conversa em duas línguas; e o que não pode se perder, ser aceito nem passar calado.
//   atelie_event_panel_test PASTA LETRA.ttf         numa pasta que ele cria
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <fstream>
#include <random>

#include "atelie/event_forms.h"
#include "atelie/event_panel.h"
#include "atelie/save.h"
#include "atelie/screen_script.h"
#include "atelie/story.h"
#include "atelie/text_keys.h"

using namespace atelie;
namespace fs = std::filesystem;
using Key = EventPanel::Key;
using Kept = std::vector<std::string>;
static int errors = 0, done = 0;
static void check(bool right, const std::string& what) { done++; if (!right) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }
static std::string root, font;
static std::string disk(const std::string& file) { std::string why; return read_safely(root + "/" + file, why).value_or("(não há)"); }
static void write(const std::string& file, const std::string& text) { check(write_safely(root + "/" + file, text), "gravar " + file); }

constexpr const char* Scene1 = "[cena]\nformato = 1\ntipo = \"2d\"\n\n[bau-1]\nnome = \"Baú da praça\"\nlugar.em = [40, 20]\n\n[heroi]\nnome = \"Quem joga\"\nlugar.em = [10, 20]\n";
static void project() {
    fs::remove_all(root);
    write("projeto.toml", "[projeto]\nformato = 1\nnome = \"Prova\"\ncena = \"cenas/a.cena.toml\"\nidioma.base = \"pt-BR\"\n");
    write("cenas/a.cena.toml", Scene1);
    write("idiomas/pt-BR.idioma.toml", "[idioma]\nformato = 1\nnome = \"Português do Brasil\"\ngeral.oi = \"Olá!\"\n"), write("idiomas/en.idioma.toml", "[idioma]\nformato = 1\nnome = \"English\"\ngeral.oi = \"Hello!\"\n");
}
struct Hand {
    Library library{root};
    Flaws flaws;
    Editor editor;
    EventPanel panel;
    Brush brush;
    float width = 1210, height = 560;                       // o lugar que o painel tem numa janela de 1280 × 720, na unidade do pincel
    Hand() : editor(*Scene::read(disk("cenas/a.cena.toml"), flaws), &library, "cenas/a.cena.toml", fs::is_directory(root + "/fichas") ? Cards::load(root + "/fichas", flaws).value_or(Cards{}) : Cards{}), panel(editor, root, "cenas/a.cena.toml") {
        check(brush.open({font}), "a letra abre"), look();
    }
    void look() { brush.begin(1280, 720), panel.paint(brush, {300, 60, width, height}), brush.begin(1280, 720), panel.paint(brush, {300, 60, width, height}); }  // duas vezes: o campo que abre sozinho abre no segundo
    const EventPanel::Spot* spot(std::string_view id) { for (const auto& s : panel.spots()) if (s.id == id) return &s; return nullptr; }
    std::string text(std::string_view id) { const auto* s = spot(id); return s ? s->text : "(não se vê)"; }
    void tap(const std::string& id) {                       // pelo lugar em que aparece: o que está tapado, ou fora da vista, não se toca. Rola até achar
        for (int i = 0; i < 120 && !spot(id); i++) for (float x = 320; x < 300 + width; x += 60) panel.scroll(x, 300, i < 40 ? 2 : -2), i % 2 ? void() : look();
        look();
        const auto* s = spot(id);
        check(s, "há o que tocar: " + id);
        if (!s) return;
        check(panel.tap(s->box.x + s->box.w / 2, s->box.y + s->box.h / 2), "o toque é do painel: " + id), look();
    }
    void type(const std::string& s) { std::vector<char32_t> all; for (size_t i = 0; i < s.size();) { const unsigned char c = (unsigned char)s[i]; const int n = c < 128 ? 1 : c < 224 ? 2 : 3; char32_t v = n == 1 ? c : c & (n == 2 ? 31 : 15); for (int k = 1; k < n; k++) v = v << 6 | (s[i + size_t(k)] & 63); all.push_back(v), i += size_t(n); } panel.write(all), look(); }
    void press(Key k, EventPanel::Held h = {}) { panel.press(k, h), look(); }
    void fill(const std::string& id, const std::string& s) { tap(id), panel.mark_all(), type(s), press(Key::Enter); }
    void settle() { panel.update(.5f), panel.update(.6f), look(); }
    std::string file(const std::string& event) { return disk("eventos/" + event + ".evento.toml"); }
};

static void from_nothing() {
    project();
    Hand h;
    check(h.spot("comecar"), "sem eventos, o painel oferece começar");
    h.tap("comecar"), check(has(disk("eventos/estado.toml"), "[estado]") && has(disk("fichas/item.tipo.toml"), "Preço"), "começar cria o estado e o tipo de item");
    h.tap("ir-pecas"), h.tap("peca-bau-1"), h.tap("cria-evento");
    check(h.panel.event() == "bau-da-praca" && h.editor.scene().pieces.at("bau-1").text("evento.nome") == "bau-da-praca" && h.editor.undoable() == 1, "criar o evento da peça já a liga, num passo só: " + h.panel.message);
    h.tap("linha-fim"), h.tap("por-dar");
    check(h.spot("metade") && !has(h.file("bau-da-praca"), "dar"), "o comando que falta completar fica à vista, e fora do arquivo");
    h.type("Erva boa"), check(h.spot("cria"), "o item que não há se cria ali mesmo: " + h.text("campo-item")), h.tap("cria");
    check(has(h.file("bau-da-praca"), "dar \"erva-boa\"") && h.panel.card_changes == 1 && h.editor.cards().cards.at("item").contains("erva-boa") && !h.spot("metade"), "escolhido, ele entra: " + h.file("bau-da-praca"));
    check(has(h.text("linha-1"), "Erva boa") && !has(h.text("linha-1"), "\""), "e a linha se lê em português: " + h.text("linha-1"));
    h.fill("campo-quantos", "3"), check(has(h.file("bau-da-praca"), "dar \"erva-boa\" quantos=3") && has(h.text("linha-1"), "3"), "o número entra");
    h.fill("campo-quantos", "-2"), check(h.panel.refused && has(h.panel.message, "Quantos") && has(h.file("bau-da-praca"), "quantos=3") && h.panel.typing(), "o que não serve é recusado com o motivo, e o campo espera: " + h.panel.message);
    h.press(Key::Escape);
    h.tap("linha-1"), h.tap("por"), h.tap("por-ligar"), h.tap("escolha-eu.aberto"), h.press(Key::Enter);
    check(has(h.file("bau-da-praca"), "ligar \"eu.aberto\""), "a chave da peça está entre as escolhas");
    h.tap("linha-1"), h.press(Key::Up), check(h.panel.at() == -1, "as setas andam pelos comandos"), h.tap("por"), h.tap("por-fala"), h.type("Achei uma erva"), h.press(Key::Enter);
    check(has(h.file("bau-da-praca"), "fala \"Achei uma erva\"\ndar"), "sem comando escolhido, o novo entra no começo: " + h.file("bau-da-praca"));
    check(h.spot("conversa"), "a fala se vê como no jogo");
    h.tap("nova-pagina"), h.type("aberto"), h.tap("escolha-eu.aberto"), h.press(Key::Enter);
    check(has(h.file("bau-da-praca"), "chave = \"eu.aberto\"") && h.panel.page() == "pagina-2", "a página nova espera a condição");
    h.tap("linha-fim"), h.tap("por-fala"), h.type("Vazio."), h.press(Key::Enter);
    write("testes/a.eventos.toml", "[teste]\nformato = 1\n\n[caso.abre]\nfaz = '''\nagir \"bau-da-praca\" peca=\"bau-1\"\nespera item=\"erva-boa\" quantos=3\nagir \"bau-da-praca\" peca=\"bau-1\"\nespera item=\"erva-boa\" quantos=3\n'''\n");
    h.settle(), h.tap("ir-testes"), h.tap("testa-todos");
    check(!h.panel.refused && has(h.panel.message, "1 caso"), "o caso passa: o baú dá três, uma vez só: " + h.panel.message);
    h.tap("ir-defeitos"), check(!h.spot("defeito-1"), "e não há defeito");
    Flaws none;
    check(h.editor.cards().save(root + "/fichas", none), "quem usa o painel grava as fichas");
}
static void parts() {                                       // pôr, mudar, tirar, mover, duplicar, copiar entre páginas, com o que está dentro
    Hand h;
    h.panel.show("bau-da-praca", "sempre"), h.look();
    const std::string was = h.file("bau-da-praca"), first = h.panel.page();
    h.tap("linha-1"), h.tap("por"), h.tap("por-escolha");
    check(has(h.file("bau-da-praca"), "escolha\nopcao"), "a escolha já nasce com as respostas: " + h.file("bau-da-praca"));
    const int at = h.panel.at();
    const std::string row = std::to_string(at + 1), inside = std::to_string(at + 2);
    h.tap("linha-" + inside), h.fill("campo-texto", "Abrir"), h.tap("por"), h.tap("por-ligar"), h.tap("escolha-eu.aberto"), h.press(Key::Enter);
    check(has(h.file("bau-da-praca"), "opcao \"Abrir\"\n  ligar \"eu.aberto\""), "o que se põe embaixo da resposta fica dentro dela: " + h.file("bau-da-praca"));
    h.tap("linha-" + row), h.tap("parte-opcao"), h.type("Ir embora"), h.press(Key::Enter);
    check(has(h.file("bau-da-praca"), "opcao \"Ir embora\"\nfim") || has(h.file("bau-da-praca"), "Ir embora"), "e mais uma resposta: " + h.file("bau-da-praca"));
    h.tap("linha-" + row), h.tap("desce");
    check(has(h.file("bau-da-praca"), "dar \"erva-boa\" quantos=3\nescolha"), "descer leva a escolha inteira: " + h.file("bau-da-praca"));
    h.tap("sobe"), h.tap("copia"), h.tap("pagina-pagina-2"), h.tap("cola");
    const std::string both = h.file("bau-da-praca");
    check(has(both.substr(both.find("[pagina.pagina-2]")), "opcao \"Abrir\""), "copiar leva de uma página à outra");
    const size_t steps = h.editor.undoable();
    h.tap("duplica"), h.tap("tira"), check(h.file("bau-da-praca") == both && h.editor.undoable() == steps + 2, "duplicar e tirar voltam ao mesmo");
    while (h.editor.undoable()) { const std::string what = h.editor.undo(); h.panel.followed(what, true), h.look(); }
    check(h.file("bau-da-praca") == was, "desfazer tudo devolve o arquivo, letra por letra: " + h.file("bau-da-praca"));
    h.panel.show("bau-da-praca", first), h.look();
}
static void talk() {                                        // a conversa: direta ou por chave, nas duas línguas, em páginas
    Hand h;
    h.panel.show("bau-da-praca", "pagina-2", 0), h.look();
    h.tap("campo-texto-chave");
    const std::string pt = disk("idiomas/pt-BR.idioma.toml"), en = disk("idiomas/en.idioma.toml");
    check(has(pt, "= \"Vazio.\"") && has(en, "= \"Vazio.\"") && has(h.file("bau-da-praca"), "fala \"@bau_da_praca.texto\""), "a fala vai para os dois idiomas, e o evento usa a chave: " + h.file("bau-da-praca") + en);
    h.fill("campo-texto-en", "Empty."), check(has(disk("idiomas/en.idioma.toml"), "\"Empty.\"") && disk("idiomas/pt-BR.idioma.toml") == pt, "cada idioma se escreve sozinho");
    std::string tale;
    for (int i = 0; i < 40; i++) tale += "Era uma vez uma ilha no meio do mar. ";
    h.fill("campo-texto-pt-BR", tale);
    check(has(h.text("fala-pagina"), "Página 1 de "), "o texto comprido se parte em páginas: " + h.text("fala-pagina"));
    h.tap("fala-depois"), check(has(h.text("fala-pagina"), "Página 2 de "), "e se vê a seguinte");
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; i++) h.look();
    const double each = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 40;
    check(each < 10, "e um quadro com ele custa pouco: " + std::to_string(each) + " ms");
    h.tap("idioma-en"), check(!h.spot("fala-pagina"), "no outro idioma cabe numa só");
    h.fill("campo-quem", "Dona Ana"), check(has(h.file("bau-da-praca"), "quem=\"Dona Ana\""), "e a fala tem nome: " + h.file("bau-da-praca"));
}
static void names() {
    Hand h;
    h.tap("ir-nomes"), h.tap("nova-chave"), h.fill("nome-nome", "porta");
    check(has(disk("eventos/estado.toml"), "porta = \"\""), "a chave nasce com o nome que se deu: " + disk("eventos/estado.toml"));
    h.panel.show("bau-da-praca", "pagina-2", 0), h.look(), h.tap("por"), h.tap("por-ligar"), h.tap("escolha-porta"), h.press(Key::Enter);
    h.tap("ir-nomes"), h.tap("chave-porta"), h.fill("nome-nome", "porta-da-casa");
    check(has(h.file("bau-da-praca"), "ligar \"porta-da-casa\"") && has(disk("eventos/estado.toml"), "porta-da-casa"), "trocar o nome troca quem usa");
    check(h.spot("uso-1"), "e mostra onde é usada"), h.tap("uso-1");
    check(h.panel.event() == "bau-da-praca" && h.panel.page() == "pagina-2" && h.panel.at() == 1, "o lugar leva ao comando: " + h.panel.page() + " " + std::to_string(h.panel.at()));
    h.tap("ir-nomes"), h.tap("procura-nome"), h.type("xyz"), check(!h.spot("chave-porta-da-casa"), "a busca esconde o que não serve"), h.press(Key::Escape);
}
static void defects() {                                     // o defeito leva ao comando; e o arquivo que muda por fora entra
    Hand h;
    std::string text = h.file("bau-da-praca");
    h.settle();
    text.replace(text.find("dar \"erva-boa\""), 14, "dar \"sumiu\"");
    write("eventos/bau-da-praca.evento.toml", text);
    h.settle(), h.settle(), h.tap("ir-defeitos");
    check(has(h.text("defeito-1"), "sumiu"), "o que outro programa gravou entra, e o defeito aparece: " + h.text("defeito-1"));
    h.tap("defeito-1"), check(h.panel.at() >= 0 && has(h.text("linha-" + std::to_string(h.panel.at() + 1)), "sumiu") && has(h.text("linha-" + std::to_string(h.panel.at() + 1)), "!"), "um toque leva ao comando, que está marcado");
    h.tap("campo-item"), h.tap("escolha-erva-boa"), h.settle(), h.tap("ir-defeitos");
    check(!h.spot("defeito-1"), "consertado ali mesmo, ele some");
}
static void own_values_in_place() {                         // "eu." só onde o jogo o entende
    Hand h;
    check(h.editor.run(std::vector<std::string>{"mudar peca=\"bau-1\" campo=\"evento.nome\" valor=\"bau-da-praca\"", "mudar peca=\"bau-1\" campo=\"valor.premio\" valor=\"erva-boa\""}).ok, "a peça tem um valor");
    const EventFile& f = h.panel.desk.tales().events.at("bau-da-praca");
    int dar = -1;
    for (const EventPage& p : f.pages) if (p.name == f.pages[0].name) for (size_t i = 0; i < p.lines.size(); i++) if (p.lines[i].name == "dar") dar = int(i);
    h.panel.show("bau-da-praca", f.pages[0].name, dar), h.look(), h.tap("campo-item");
    check(h.spot("escolha-eu.premio"), "num comando, o valor da peça está entre as escolhas"), h.tap("escolha-eu.premio");
    check(has(h.file("bau-da-praca"), "dar \"eu.premio\""), "e entra");
    h.tap("linha-0"), h.tap("pagina-item"), check(h.spot("escolha-erva-boa") && !h.spot("escolha-eu.premio"), "na condição da página, não"), h.press(Key::Escape);
    h.tap("do-evento"), h.tap("evento-rosto"), h.type("eu"), check(h.spot("escolha-eu.premio"), "no rosto do evento, sim"), h.press(Key::Escape);
    h.tap("ir-pecas"), h.panel.chosen = "bau-1", h.look(), h.fill("peca-valor-premio", "nada"), check(h.panel.desk.tales().events.size() == 1 && h.editor.scene().pieces.at("bau-1").text("valor.premio") == "nada", "e a peça diz o valor dela");
}
static void kept() {                                        // trocar de painel, desfazer e fechar não perdem o que se escreveu
    {
        Hand h;
        h.panel.show("bau-da-praca", "pagina-2", 0), h.look(), h.tap("campo-quem"), h.panel.mark_all(), h.type("Seu Zé"), h.panel.leave(), h.look();
        check(has(h.file("bau-da-praca"), "quem=\"Seu Zé\"") && !h.panel.typing(), "sair do painel usa o que se escreveu");
        h.tap("linha-1"), h.tap("por"), h.tap("por-dar"), h.press(Key::Escape), h.panel.show("bau-da-praca", "sempre"), h.panel.show("bau-da-praca", "pagina-2"), h.look();
        check(h.spot("metade"), "o comando pela metade espera, mesmo indo a outra página"), h.tap("metade"), h.press(Key::Escape), check(!h.spot("metade"), "Esc desiste dele");
    }
    Hand again;
    check(has(again.file("bau-da-praca"), "Seu Zé") && again.panel.desk.check().empty(), "aberto de novo, está tudo lá, sem defeito");
}
// ---- o campo aberto, e o mundo que muda embaixo dele ----
static void other(const std::string& file, const std::string& text) { std::ofstream(root + "/" + file, std::ios::binary) << text; }  // outro programa, que não usa provisório
constexpr const char* Chest = "[evento]\nformato = 1\nnome = \"Baú\"\n\n[pagina.sempre]\nfaz = '''\nfala \"Um\"\nfala \"Dois\"\nloja [\"erva-boa\"]\n'''\n\n[pagina.outra]\nchave = \"eu.aberto\"\n";
static void fresh() {
    fs::remove_all(root + "/eventos"), write("cenas/a.cena.toml", Scene1), write("eventos/estado.toml", "[estado]\nformato = 1\n\n[chaves]\nporta = \"\"\n\n[variaveis]\nsorte = \"\"\n");
    write("eventos/bau.evento.toml", Chest), write("eventos/outro.evento.toml", "[evento]\nformato = 1\nnome = \"Outro\"\n\n[pagina.sempre]\nfaz = '''\n'''\n");
}
static std::string swap(std::string s, const std::string& a, const std::string& b) { check(has(s, a), "há o que trocar: " + a); return s.replace(s.find(a), a.size(), b); }
static void under_the_field() {
    const auto outside = [](Hand& h, const std::string& a, const std::string& b) { write("eventos/bau.evento.toml", swap(h.file("bau"), a, b)), h.settle(), h.settle(); };
    {                                                       // 1: um comando a mais acima, e o campo vai com o comando dele; mudado o próprio, avisa antes
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-2"), h.tap("campo-quem"), h.type("Zé"), outside(h, "fala \"Um\"", "ligar \"porta\"\nfala \"Um\"");
        check(h.panel.at() == 2 && h.text("campo-quem") == "Zé", "o comando escolhido vai para onde a linha foi, com o campo aberto"), h.press(Key::Enter);
        check(has(h.file("bau"), "ligar \"porta\"\nfala \"Um\"\nfala \"Dois\" quem=\"Zé\"\nloja"), "e Enter muda o comando certo: " + h.file("bau"));
        h.tap("campo-quem"), h.panel.mark_all(), h.type("Ana"), outside(h, "fala \"Dois\" quem=\"Zé\"", "fala \"Três\" quem=\"Rui\""), h.press(Key::Enter);
        check(h.panel.refused && has(h.panel.message, "Outro programa mudou") && h.text("campo-quem") == "Ana" && has(h.file("bau"), "fala \"Três\" quem=\"Rui\""), "mudado o próprio comando, a primeira vez recusa, e guarda o texto: " + h.panel.message);
        h.press(Key::Enter), check(has(h.file("bau"), "fala \"Três\" quem=\"Ana\""), "a segunda põe só o campo, no comando de agora: " + h.file("bau"));
        h.tap("campo-quem"), h.panel.mark_all(), h.type("Bia"), outside(h, "fala \"Três\" quem=\"Ana\"\n", "");
        check(!h.panel.typing() && h.panel.aside() == Kept{"Bia"} && h.spot("guardado"), "tirado o comando, o texto fica guardado: " + h.panel.message);
        h.tap("linha-2"), h.tap("campo-quem"), h.tap("guardado"), h.press(Key::Enter), check(has(h.file("bau"), "fala \"Um\" quem=\"Bia\"") && h.panel.aside().empty(), "e entra noutro campo: " + h.file("bau"));
    }
    {                                                       // 2: a caixa de sim ou não com outro campo aberto
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-3"), h.tap("campo-nota"), h.type("abc"), h.tap("campo-vende");
        check(has(h.file("bau"), "vende=true") && has(h.file("bau"), "# abc") && !h.panel.typing(), "a caixa e o campo valem os dois: " + h.file("bau"));
    }
    {                                                       // 3: todo botão que muda de lugar usa o que se escrevia
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("do-evento"), h.tap("evento-titulo"), h.panel.mark_all(), h.type("Arca velha"), h.tap("novo-evento");
        check(has(h.file("bau"), "nome = \"Arca velha\"") && h.panel.event() == "evento-novo", "+ Novo evento: " + h.file("bau")), h.press(Key::Escape);
        h.tap("ir-pecas"), h.tap("nova-peca"), h.panel.mark_all(), h.type("Arca"), h.tap("nova-peca"), h.press(Key::Escape);
        check(has(h.editor.scene().write(), "nome = \"Arca\"") && has(h.editor.scene().write(), "nome = \"Peça nova\""), "+ Nova peça: " + h.editor.scene().write());
    }
    {                                                       // e o que se tocou é o de depois de gravar o campo
        fresh();
        Hand h;
        h.panel.show("bau", "outra"), h.look(), h.tap("linha-0"), h.tap("pagina-nome"), h.panel.mark_all(), h.type("nova"), h.tap("pagina-outra");
        check(h.panel.page() == "nova" && has(h.file("bau"), "[pagina.nova]"), "tocar na aba da página que acaba de mudar de nome não leva a outra: " + h.panel.page());
    }
    {                                                       // 4: gravar e fechar
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), h.tap("campo-quem"), h.type("Velho"), check(h.panel.keep().empty() && has(h.file("bau"), "quem=\"Velho\"") && h.panel.leftover().empty(), "gravar usa o campo aberto: " + h.panel.leftover());
        fs::create_directories(root + "/eventos/bau.evento.toml.parte/x"), h.tap("campo-quem"), h.panel.mark_all(), h.type("Novo"), h.press(Key::Enter);
        check(h.panel.refused && has(h.panel.message, "AINDA SÓ AQUI") && has(h.text("linha-1"), "Novo"), "a gravação que falha aparece, e o que se escreveu está aqui: " + h.panel.message);
        check(!h.panel.keep().empty() && has(h.panel.leftover(), "quem=\"Novo\""), "fechar sem conseguir diz o que falta"), fs::remove_all(root + "/eventos/bau.evento.toml.parte");
        check(h.panel.keep().empty() && has(h.file("bau"), "quem=\"Novo\""), "e a próxima tentativa grava");
    }
    for (const bool whole : {true, false}) {                // 5: o evento, ou a página, some com um campo aberto
        fresh();
        Hand h;
        h.panel.show("bau", "outra"), h.look();
        h.tap(whole ? "do-evento" : "linha-0"), h.tap(whole ? "evento-titulo" : "pagina-nome"), h.panel.mark_all(), h.type("sumido");
        if (whole) fs::remove(root + "/eventos/bau.evento.toml"); else write("eventos/bau.evento.toml", swap(Chest, "\n[pagina.outra]\nchave = \"eu.aberto\"\n", ""));
        h.panel.update(.5f), h.panel.update(.6f);
        check(!h.panel.typing() && h.panel.aside() == Kept{"sumido"}, "antes mesmo do quadro seguinte, o campo já não é de ninguém"), h.panel.press(Key::Enter), h.look(), h.press(Key::Escape);
        check(!h.panel.typing() && h.panel.aside() == Kept{"sumido"}, "o campo se larga, com o texto guardado: " + h.panel.message), h.tap("evento-outro"), h.press(Key::Delete);
        check(h.panel.event() == "outro" && (whole ? h.file("bau") == "(não há)" : !has(h.file("bau"), "sumido")), "e nada se recria nem cai");
    }
    {                                                       // 6: nada a desfazer
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), h.tap("campo-quem"), h.type("Z"), h.panel.followed(h.editor.undo(), true), h.look();
        check(h.text("campo-quem") == "Z" && h.panel.typing() && has(h.panel.message, "não há o que desfazer"), "o que se escrevia fica"), h.press(Key::Enter), check(has(h.file("bau"), "quem=\"Z\""), "e vale");
    }
    {                                                       // 7: com o título escolhido, nenhum comando está
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), h.tap("do-evento"), h.press(Key::Delete), h.panel.cut(), h.panel.twice(), h.look();
        check(h.file("bau") == Chest && h.panel.refused && has(h.panel.message, "Nenhum comando"), "Del, Ctrl+X e Ctrl+D não tocam no que não está marcado: " + h.panel.message);
        h.tap("linha-1"), h.tap("por"), h.type("espera"), h.press(Key::Enter), check(h.spot("metade") || has(h.file("bau"), "esperar"), "+ Comando já abre a procura, e Enter põe o primeiro: " + h.file("bau"));
    }
}
// Ao fechar, a cena não se grava: o nome que ela usa não troca, e o que se escreveu fica para o arquivo de sobras. No uso, troca, e o rodapé diz que falta gravá-la.
static void names_at_the_end() {
    struct Case { std::vector<std::string> taps; std::string field, typed, name; };
    const auto start = [] {
        fresh(), write("cenas/a.cena.toml", std::string(Scene1) + "\n[placa]\nnome = \"Placa\"\nevento.nome = \"bau\"\nvalor.texto = \"Há {v.sorte}\"\n\n[nova]\nnome = \"Nova\"\nevento.nome = \"evento-novo\"\n");
        write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "fala \"eu.texto\"")), write("eventos/evento-novo.evento.toml", "[evento]\nformato = 1\nnome = \"Evento novo\"\n\n[pagina.sempre]\n");
    };
    for (const Case& c : {Case{{"evento-bau", "do-evento"}, "evento-arquivo", "arca", "bau"}, {{"evento-evento-novo", "do-evento"}, "evento-titulo", "Arca", "evento-novo"}, {{"ir-nomes", "variavel-sorte"}, "nome-nome", "arca", "sorte"}}) for (const bool closing : {true, false}) {
        start();
        Hand h;
        const std::string scene = h.editor.scene().write(), state = disk("eventos/estado.toml"), of = c.field + " de " + c.name + ": ";
        for (const std::string& t : c.taps) h.tap(t);
        h.tap(c.field), h.panel.mark_all(), h.type(c.typed);
        const std::string why = h.panel.keep(closing), left = h.panel.leftover();
        if (closing) {
            check(has(why, "ao fechar") && has(left, "==== o campo aberto, " + c.field) && has(left, "\n" + c.typed + "\n") && has(left, "o nome continua " + c.name), of + "ao fechar não troca, e vai para as sobras: " + why + " | " + left);
            check(h.editor.scene().write() == scene && disk("eventos/estado.toml") == state && h.file("arca") == "(não há)" && h.panel.desk.behind().empty(), of + "nada no disco mudou de nome");
            if (c.field == "evento-titulo") check(has(h.file("evento-novo"), "nome = \"Arca\""), "o título, que a cena não usa, se grava: " + h.file("evento-novo"));
            continue;
        }
        check(why.empty() && h.editor.scene().write() != scene && has(left, "cenas/a.cena.toml não foi gravada") && has(left, c.name), of + "gravar troca, e quem fechar sem gravar a cena fica sabendo: " + why + " | " + left);
        int asked = 0;
        h.look(), check(h.spot("grava-cena") && has(h.panel.message, "Grave a cena"), of + "e o rodapé diz que falta gravar: " + h.panel.message), h.tap("ir-testes");
        h.panel.save_scene = [&] { asked++, write("cenas/a.cena.toml", h.editor.scene().write()); };
        check(has(h.text("grava-cena"), "no disco, o nome é outro"), of + "o aviso: " + h.text("grava-cena"));
        h.tap("grava-cena"), check(asked == 1 && !h.spot("grava-cena") && h.panel.leftover().empty(), of + "também nas outras abas; um toque a grava, e o aviso sai: " + h.panel.leftover());
        h.editor.undo(), h.look(), check(has(h.text("grava-cena"), "no disco, o nome é outro"), of + "desfeita a troca já gravada, o do disco é o novo, e o aviso continua certo: " + h.text("grava-cena"));
    }
    fresh();                                                // um campo recusado não segura o que já esperava
    Hand h;
    const std::string part = root + "/eventos/bau.evento.toml.parte";
    fs::create_directories(part + "/x"), h.tap("evento-bau"), h.tap("linha-1"), h.fill("campo-quem", "Novo"), check(!has(h.file("bau"), "Novo"), "a gravação falhou"), fs::remove_all(part);
    h.tap("do-evento"), h.tap("evento-arquivo"), h.panel.mark_all(), h.type("!");
    check(has(h.panel.keep(true), "precisa de um nome") && has(h.file("bau"), "quem=\"Novo\"") && has(h.panel.leftover(), "\n!\n"), "o campo recusado fica, e o que esperava se grava: " + h.panel.message);
    fresh();
}
// Os pontos da terceira leitura, cada um no caso em que ele aparecia.
static void after_the_reading() {
    const auto outside = [](Hand& h, const std::string& file, const std::string& a, const std::string& b) { write(file, swap(disk(file), a, b)), h.settle(), h.settle(); };
    for (const auto& [clicked, text] : {std::pair<std::string, std::string>{"linha-3", "loja"}, {"linha-2", "fala \"Dois\""}, {"linha-1", "fala \"Um\""}}) {  // 1: o comando novo entra, e a linha clicada é a que se via ali
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), h.tap("por"), h.tap("por-fala"), h.type("Nova"), h.tap(clicked);
        const auto& lines = h.panel.desk.tales().events.at("bau").pages[0].lines;
        check(has(h.file("bau"), "fala \"Um\"\nfala \"Nova\"\nfala \"Dois\"") && h.panel.at() >= 0 && lines[size_t(h.panel.at())].write().starts_with(text), "com um comando novo por gravar, clicar em " + text + " escolhe ele: " + std::to_string(h.panel.at()));
    }
    {                                                       // o nome que a peça já diz, e que ainda não há, é o do evento que nasce; num passo só, que não leva o de antes
        fresh();
        Hand h;
        h.editor.run("mudar peca=\"bau-1\" campo=\"evento.nome\" valor=\"vila/arca\""), h.look(), h.tap("ir-pecas"), h.tap("peca-bau-1"), h.tap("cria-evento");
        check(h.panel.event() == "vila/arca" && h.editor.scene().pieces.at("bau-1").text("evento.nome") == "vila/arca" && has(h.file("vila/arca"), "[evento]"), "Criar usa o nome escrito na peça: " + h.panel.event() + " " + h.panel.message);
        h.editor.undo(), h.look(), check(h.file("vila/arca") == "(não há)" && h.editor.scene().pieces.at("bau-1").text("evento.nome") == "vila/arca", "e desfazer tira só o evento");
        h.editor.undo(), h.look(), h.tap("ir-pecas"), h.tap("peca-bau-1"), h.tap("peca-nome"), h.panel.mark_all(), h.type("Arca velha"), h.tap("cria-evento"), check(h.panel.event() == "arca-velha", "sem nome de evento, vale o da peça, também o que ainda está no campo: " + h.panel.event());
    }
    for (const std::string before : {"", "bau"}) {          // o botão ao lado do evento de uma peça é o do evento que acabou de ser escrito
        fresh(), write("eventos/dois.evento.toml", Chest);
        Hand h;
        if (!before.empty()) h.editor.run(std::vector<std::string>{"mudar peca=\"bau-1\" campo=\"evento.nome\" valor=\"" + before + "\""}), h.look();
        h.tap("ir-pecas"), h.tap("peca-bau-1"), h.tap("peca-evento"), h.panel.mark_all(), h.type("dois"), h.tap(before.empty() ? "cria-evento" : "abre-evento");
        const auto& events = h.panel.desk.tales().events;
        check(h.editor.scene().pieces.at("bau-1").text("evento.nome") == "dois" && events.size() == 3, "o evento escrito fica, e nenhum outro nasce por cima");
        check(before.empty() || h.panel.event() == "dois", "e Abrir abre o escrito, e não o de antes: " + h.panel.event());
    }
    {                                                       // o mesmo, se quem mudou as linhas foi outro programa, e a janela ainda não tinha visto
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "ligar \"porta\"\nfala \"Um\"")), h.tap("linha-2"), check(h.panel.at() == 2, "clicar na segunda escolhe a que se via ali"), h.press(Key::Delete);
        check(!has(h.file("bau"), "Dois") && has(h.file("bau"), "Um"), "e Del tira essa: " + h.file("bau"));
        write("eventos/bau.evento.toml", Chest), h.settle(), h.settle(), h.tap("linha-2"), write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "ligar \"porta\"\nfala \"Um\"")), h.press(Key::Delete);
        check(has(h.file("bau"), "ligar \"porta\"\nfala \"Um\"\nloja"), "Del logo depois da mudança de fora tira a escolhida: " + h.file("bau"));
    }
    {                                                       // o uso em que se clicou, com um nome por gravar que muda a ordem deles
        fresh(), write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "chamar \"bau\"")), write("eventos/outro.evento.toml", "[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = '''\nfala \"A\"\nchamar \"bau\"\n'''\n");
        Hand h;
        h.tap("evento-bau"), h.tap("do-evento"), h.tap("evento-arquivo"), h.panel.mark_all(), h.type("zebra"), h.panel.tap(std::string_view("uso-1")), h.look();
        check(h.panel.event() == "zebra" && h.panel.at() == 0, "o uso clicado é o do próprio evento, com o nome novo: " + h.panel.event() + " " + std::to_string(h.panel.at()));
    }
    {                                                       // 2 e 3: o aviso diz o valor deste campo, e a instrução vem antes dele
        fresh(), write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "fala \"@bau.oi\""));
        const std::string pt = disk("idiomas/pt-BR.idioma.toml"), en = disk("idiomas/en.idioma.toml");
        write("idiomas/pt-BR.idioma.toml", pt + "bau.oi = \"Oi, tudo bem?\"\n"), write("idiomas/en.idioma.toml", en + "bau.oi = \"Hi there\"\n");
        Hand h;
        h.tap("evento-bau"), h.tap("linha-1"), h.tap("campo-texto-en"), h.panel.mark_all(), h.type("Hey"), outside(h, "idiomas/en.idioma.toml", "Hi there", "Hello there"), h.press(Key::Enter);
        check(h.panel.refused && has(h.panel.message, "Agora: Hello there") && !has(h.panel.message, "tudo bem"), "mudado o inglês, o aviso mostra o inglês: " + h.panel.message);
        check(h.panel.message.find("Enter põe o seu, Esc deixa o dele") < h.panel.message.find("Agora:"), "a instrução vem antes do valor, que pode não caber");
        h.press(Key::Enter), check(has(disk("idiomas/en.idioma.toml"), "\"Hey\""), "e o segundo Enter põe");
        h.tap("linha-2"), h.tap("campo-quem"), h.type("Zé"), outside(h, "eventos/bau.evento.toml", "fala \"Dois\"", "fala \"Dois\" quem=\"Rui\""), h.press(Key::Enter), check(has(h.panel.message, "Agora: Rui"), "do campo de um comando, só o valor dele: " + h.panel.message);
        h.press(Key::Escape), h.tap("campo-quem"), h.panel.mark_all(), h.type("Ana"), outside(h, "eventos/bau.evento.toml", "fala \"Dois\"", "fala \"Nove\""), h.press(Key::Enter), check(has(h.panel.message, "Nove"), "e se foi outro campo dele, a frase inteira: " + h.panel.message);
        write("idiomas/pt-BR.idioma.toml", pt), write("idiomas/en.idioma.toml", en);
    }
    {                                                       // 5: os textos guardados são uma lista, e cada um só sai dela quando um campo o grava
        fresh();
        Hand h;
        h.tap("evento-bau"), h.tap("linha-2"), h.tap("campo-quem"), h.type("Primeiro"), outside(h, "eventos/bau.evento.toml", "fala \"Dois\"\n", "");
        h.tap("linha-1"), h.tap("campo-quem"), h.type("Segundo"), outside(h, "eventos/bau.evento.toml", "fala \"Um\"\n", "fala \"Sol\" quem=\"Lua\"\nfala \"Mar\"\n");
        check(h.panel.aside() == Kept{"Primeiro", "Segundo"} && has(h.text("guardado"), "Guardado 2 de 2: Segundo"), "os dois ficam, cada um por si: " + h.text("guardado"));
        h.tap("linha-1"), h.tap("campo-quem"), h.tap("guardado"), check(h.text("campo-quem") == "Segundo", "o guardado toma o lugar do que havia: " + h.text("campo-quem"));
        h.tap("guardado"), check(h.text("campo-quem") == "Primeiro" && h.panel.aside().size() == 2, "outro toque põe o outro, e nenhum sai: " + h.text("campo-quem"));
        h.press(Key::Escape), check(h.panel.aside().size() == 2 && has(h.file("bau"), "quem=\"Lua\""), "Esc deixa o campo, e a lista, como estavam");
        h.tap("campo-quem"), h.panel.mark_all(), h.type("Dona"), h.tap("guardado"), check(h.text("campo-quem") == "Dona Primeiro", "o que já se escreveu fica, separado: " + h.text("campo-quem"));
        h.press(Key::Enter), check(has(h.file("bau"), "quem=\"Dona Primeiro\"") && h.panel.aside() == Kept{"Segundo"}, "gravado, só esse sai da lista"), h.tap("esquece"), check(h.panel.aside().empty() && !h.spot("guardado"), "e esquecer tira o que se vê");
    }
    fresh();                                                // a procura: primeiro o que começa pelo que se escreveu
    Hand h;
    h.tap("evento-bau"), h.tap("linha-1"), h.tap("por");
    const auto first = [&](const std::string& typed) {
        h.panel.mark_all(), h.type(typed);
        for (const auto& s : h.panel.spots()) if (s.id.starts_with("por-")) return s.id;
        return std::string();
    };
    check(first("dar") == "por-dar", "dar acha o comando dar, e não o título Dar uma escolha: " + first("dar"));
    int looked = 0;
    for (const EventCommand& c : event_commands()) {
        if (c.test || first(std::string(c.name)).empty() || !h.spot("por-" + std::string(c.name))) continue;  // não se oferece: é parte de outro
        for (size_t n = 2; n <= c.name.size(); n++, looked++) {
            const std::string typed(c.name.substr(0, n)), id = first(typed);
            std::string title = h.text(id);
            for (char& letter : title) letter = char(tolower(static_cast<unsigned char>(letter)));
            check(id.substr(4).starts_with(typed) || title.starts_with(typed), "quem escreve " + typed + " vê primeiro um que começa assim: " + id + ", " + title);
        }
        check(first(std::string(c.name)) == "por-" + std::string(c.name), "o nome inteiro acha o comando: " + std::string(c.name) + ", e não " + first(std::string(c.name)));
    }
    check(looked > 50, "procurou de verdade"), h.press(Key::Escape);
}
// A prévia e o jogo: o jogo de verdade roda o evento, e a cada parada a prévia do mesmo comando mostra a mesma caixa.
struct World : StoryWorld {
    std::vector<StoryAsk> asked;
    Arguments values;
    const Story* story = nullptr;
    std::string at;
    void ask(const StoryAsk& a) override { asked.push_back(a), at = story->at(); }
    void walk(const StoryRoute&) override {}
    bool walking(const std::string&) override { return false; }
    std::string go(const StoryTrip&) override { return ""; }
    std::string call(const std::string&, const Arguments&) override { return ""; }
    void tell(const std::string&, const std::vector<Value>&) override {}
    std::string save(int) override { return ""; }
    std::string load(int, bool& found) override { return found = false, ""; }
    void trouble(const std::string& why) override { check(false, "o jogo se queixa: " + why); }
    Arguments own(const std::string&) override { return values; }
};
static void same_as_the_game() {
    const std::string choice = "escolha\nopcao \"Sim, {eu.dono}\"\n  fala \"Que bom.\"\nopcao \"Não\"\nfim\n";
    for (const std::string& head : {std::string(), std::string("quem = \"Dona da casa\"\nrosto = \"arte/a.png\"\n"), std::string("quem = \"eu.dono\"\nrosto = \"eu.cara\"\n")})
        for (const std::string& lines : Kept{choice, "fala \"Oi, visita.\"\n" + choice, "fala \"Oi.\" quem=\"Ana\"\n# uma nota\n" + choice, "fala \"Oi.\" quem=\"Ana\"\nligar \"porta\"\n" + choice, "fala \"eu.frase\" quem=\"eu.dono\" rosto=\"eu.cara\"\n",
                                         std::string("numero \"Quantos, {eu.dono}?\" em=\"sorte\"\n"), std::string("fala \"Veja.\" quem=\"Rui\"\nnumero \"Quantos?\" em=\"sorte\"\n"), "fala \"A\" quem=\"Rui\"\nesperar 1\n" + choice, "se sem_chave=\"porta\"\n  fala \"Dentro.\"\nfim\nfala \"Fora.\"\n" + choice}) {
            fresh(), write("cenas/a.cena.toml", std::string(Scene1) + "\n[dona]\nnome = \"Dona\"\nevento.nome = \"bau\"\nvalor.dono = \"Zeca\"\nvalor.cara = \"arte/z.png\"\nvalor.frase = \"Sou {eu.dono}.\"\n");
            write("eventos/bau.evento.toml", "[evento]\nformato = 1\n" + head + "\n[pagina.sempre]\nfaz = '''\n" + lines + "'''\n");
            Hand h;
            const Tales& t = h.panel.desk.tales();
            World world;
            world.values = own_values(h.editor.scene().pieces.at("dona"));
            Match match(1);
            Story story(t, match, world);
            world.story = &story, story.automatic = false, story.restart(), story.arrive("a", {{"dona", "bau"}});
            check(story.start("dona"), "o evento começa: " + lines);
            std::string who, face, text;                    // a caixa do jogo: uma fala a refaz; a escolha e o número entram nela, se ainda está aberta
            bool there = false;
            size_t seen = 0;
            for (int i = 0; i < 40 && story.busy(); i++) {
                if (!story.waits()) { story.step(seen ? 1 : 0); if (!story.waits()) { there = false; continue; } }
                const StoryAsk a = world.asked.back();
                const std::string at = world.at;
                if (a.kind == StoryAsk::Say || !there) who = a.who, face = a.face, text = "";
                if (a.kind == StoryAsk::Say || !a.text.empty()) text = a.text;
                there = true, seen++;
                const int file_line = atoi(at.c_str() + at.find("linha ") + 6);
                const auto& all = t.events.at("bau").pages[0].lines;
                int row = -1;
                for (size_t k = 0; k < all.size(); k++) if (all[k].line == file_line) row = int(k);
                check(row >= 0, "a linha do jogo: " + at);
                if (row < 0) break;
                h.panel.show("bau", "sempre", row), h.look();
                const GameScreen* box = h.panel.talk_box();
                const auto is = [&](const char* id, const char* field) { const auto v = box ? box->read(id, field) : std::nullopt; const auto* s = v ? v->as<std::string>() : nullptr; return s ? *s : std::string(); };
                const auto seen_there = [&](const char* id) { const auto v = box ? box->read(id, "visivel") : std::nullopt; const bool* b = v ? v->as<bool>() : nullptr; return b && *b; };
                const auto items = box ? box->read("opcoes", "itens") : std::nullopt;
                const auto* shown = items ? items->as<Value::Texts>() : nullptr;
                if (head.find("eu.dono") != head.npos && a.kind == StoryAsk::Say && !all[size_t(row)].with.contains("quem")) check(who == "Zeca" && face == "arte/z.png", "no jogo, quem e rosto de [evento] têm o valor da peça: " + who + " " + face);
                const std::string what = head + lines + all[size_t(row)].write() + ": ";
                check(seen_there("quem") == !who.empty() && (who.empty() || is("quem", "texto") == who), what + "quem fala é \"" + who + "\", e a prévia diz \"" + (seen_there("quem") ? is("quem", "texto") : "") + "\"");
                check(seen_there("rosto") == !face.empty() && (face.empty() || is("rosto", "figura") == face), what + "o rosto é \"" + face + "\", e a prévia diz \"" + is("rosto", "figura") + "\"");
                std::string said = is("texto", "texto");
                while (said.ends_with('\n')) said.pop_back();
                check(said == text, what + "o texto é \"" + text + "\", e a prévia diz \"" + said + "\"");
                if (a.kind != StoryAsk::Say) check(seen_there("opcoes") == (a.kind == StoryAsk::Choose) && seen_there("numero") == (a.kind == StoryAsk::Number), what + "a escolha, ou o número, aparece");
                if (a.kind == StoryAsk::Choose) check(shown && *shown == a.options, what + "as respostas são as do jogo");
                story.answer(a.kind == StoryAsk::Say ? Value(true) : Value(1.0)), story.step(0);
                if (!story.waits()) there = false;
            }
            check(seen > 0, "o jogo falou: " + lines);
        }
    fresh(), write("eventos/bau.evento.toml", swap(Chest, "fala \"Um\"", "fala \"Um\" quem=\"Ana\""));
    Hand h;                                                 // um comando pela metade já se vê onde vai entrar
    h.tap("evento-bau"), h.tap("linha-1"), h.tap("por"), h.tap("por-numero");
    const auto v = h.panel.talk_box() ? h.panel.talk_box()->read("quem", "texto") : std::nullopt;
    check(v && v->as<std::string>() && *v->as<std::string>() == "Ana", "o número ainda sem variável aparece na caixa da fala de Ana");
    fresh();
}
// ---- o painel contra um modelo simples ----
// O modelo sabe só isto: dois eventos de uma página, cada fala com um nome e quem a diz; qual está escolhida; o que se escreve e ainda não vale; os textos
// guardados; e uma fila de desfazer. Depois de cada coisa que se faz, o disco, a linha escolhida, o campo e a lista do rodapé são os dele.
struct Model {
    struct Line { std::string id, who; bool operator==(const Line&) const = default; };
    using Lines = std::vector<Line>;
    std::map<std::string, Lines> all;
    std::vector<std::map<std::string, Lines>> steps;
    std::string event = "bau";
    std::string chosen;                                     // o nome da fala; vazio é a página
    enum { Nothing, Who, New } typing = Nothing;
    std::string text, of, before;                               // o que se escreve; de que fala
    int at = 0;                                             // onde o comando novo vai entrar
    bool warn = false;                                      // outro programa mudou o que há embaixo
    Kept aside, used;

    static int find(const Lines& l, const std::string& id) { for (size_t i = 0; i < l.size(); i++) if (l[i].id == id) return int(i); return -1; }
    void step() { steps.push_back(all); }
    bool commit() {                                         // falso: o campo fica, com o aviso
        if (typing == Nothing) return true;
        Lines& l = all[event];
        if (typing == Who) {
            Line& one = l[size_t(find(l, of))];
            if (text == one.who) return typing = Nothing, true;
            if (std::exchange(warn, false)) return false;
            step(), one.who = text;
        } else step(), l.insert(l.begin() + at, {text, ""}), chosen = text;
        typing = Nothing;
        for (const std::string& u : used) if (has(text, u)) if (const auto i = std::find(aside.begin(), aside.end(), u); i != aside.end()) aside.erase(i);
        used.clear();
        return true;
    }
    void changed(const std::map<std::string, Lines>& next, bool outside) {  // de fora, ou por um desfazer: a escolhida, o campo e o comando novo seguem a linha deles
        const Lines was = all[event], is = next.at(event);
        if (typing == New) { const int to = at < int(was.size()) ? find(is, was[size_t(at)].id) : int(is.size()); at = to >= 0 ? to : std::min(at, int(is.size())); }
        if (typing == Who) {
            const int to = find(is, of);
            if (to < 0) { for (const std::string& u : used) if (has(text, u)) if (const auto i = std::find(aside.begin(), aside.end(), u); i != aside.end()) aside.erase(i); if (text != was[size_t(find(was, of))].who) aside.push_back(text); typing = Nothing, used.clear(), warn = false; }
            else if (outside && is[size_t(to)].who != was[size_t(find(was, of))].who) warn = true;
        }
        if (const int old = find(was, chosen); old >= 0 && find(is, chosen) < 0) chosen = is.empty() ? "" : is[size_t(std::min(old, int(is.size()) - 1))].id;
        all = next;
    }
};
static void against_the_model(unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](size_t n) { return size_t(dice() % unsigned(n)); };
    const auto write_out = [](const Model::Lines& l) { std::string o = "[evento]\nformato = 1\n\n[pagina.sempre]\nfaz = '''\n"; for (const auto& [id, who] : l) o += "fala \"" + id + "\"" + (who.empty() ? "" : " quem=\"" + who + "\"") + "\n"; return o + "'''\n"; };
    Model m;
    m.all = {{"bau", {{"b1", ""}, {"b2", "q0"}, {"b3", ""}}}, {"outro", {{"o1", ""}, {"o2", ""}}}};
    fresh();
    for (const auto& [e, l] : m.all) write("eventos/" + e + ".evento.toml", write_out(l));
    auto h = std::make_unique<Hand>();
    h->tap("evento-bau");
    std::string story = "modelo, semente " + std::to_string(seed) + ":";
    int n = 0;
    const auto fresh_name = [&](const char* like) { return like + std::to_string(++n) + std::string(roll(4), 'x'); };
    auto seen = m.all;                                      // o que a janela mostra: o de fora pode ainda não ter entrado
    for (int step = 0; step < 40 && !errors; step++) {
        const Model::Lines& l = m.all[m.event];
        bool look = true;
        const size_t what = roll(12);
        if (what >= 2 && what <= 5) h->panel.look_outside(), h->look();  // quem vai escrever vê antes onde
        switch (what) {
        case 0: case 1: {                                   // clicar numa linha
            const Model::Lines& there = seen[m.event];
            if (there.empty()) break;
            const size_t k = roll(there.size());
            story += " clica " + there[k].id, h->tap("linha-" + std::to_string(k + 1));
            if (m.commit() && Model::find(l, there[k].id) >= 0) m.chosen = there[k].id;
            break;
        }
        case 2: case 3: {                                   // escrever em quem fala, na escolhida
            if (m.typing != Model::Nothing || m.chosen.empty()) break;
            m.typing = Model::Who, m.of = m.chosen, m.text = fresh_name("q"), m.warn = false;
            story += " escreve " + m.text + " em " + m.of, h->tap("campo-quem"), h->panel.mark_all(), h->type(m.text);
            break;
        }
        case 4: case 5: {                                   // um comando novo, embaixo da escolhida
            if (m.typing != Model::Nothing) break;
            m.at = Model::find(l, m.chosen) + 1, m.typing = Model::New, m.text = fresh_name("n");
            story += " novo " + m.text, h->tap("por"), h->tap("por-fala"), h->type(m.text);
            break;
        }
        case 6: if (m.typing != Model::Nothing) story += " Enter", m.commit(), h->press(Key::Enter); break;  // sem campo aberto, Enter abre um
        case 7: case 8: {                                   // outro programa: põe uma linha, tira outra, ou muda quem fala; e às vezes a janela ainda não viu
            h->panel.look_outside(), h->look(), seen = m.all;  // duas mudanças que a janela visse juntas seriam um passo só
            auto next = m.all;
            const std::string e = roll(3) ? m.event : m.event == "bau" ? "outro" : "bau";
            Model::Lines& lines = next[e];
            const size_t how = roll(3), where = roll(lines.size() + 1);
            if (how == 0 || lines.empty()) lines.insert(lines.begin() + long(where), {fresh_name("f"), ""});
            else if (how == 1) lines.erase(lines.begin() + long(roll(lines.size())));
            else lines[roll(lines.size())].who = fresh_name("d");
            story += " de fora em " + e + (how == 0 ? " põe" : how == 1 ? " tira" : " muda"), other("eventos/" + e + ".evento.toml", write_out(lines));
            m.step(), m.changed(next, true), look = false;
            if (roll(3)) h->settle(), h->settle(), look = true;
            break;
        }
        case 9: {
            if (m.steps.empty()) break;
            h->panel.look_outside();
            const std::string undone = h->editor.undo();
            story += " desfaz(" + undone + ")", h->panel.followed(undone, true), h->look();
            const auto back = m.steps.back();
            m.steps.pop_back(), m.changed(back, false);
            break;
        }
        case 10: {                                          // gravar, ou fechar e abrir de novo
            const bool ends = !roll(3);
            story += ends ? " fecha" : " grava";
            const bool whole = m.commit();
            check(h->panel.keep(ends).empty() == whole, "gravar diz se um campo ficou. " + story + " | " + h->panel.message), h->look();
            if (!ends) break;
            const std::string left = h->panel.leftover();
            if (!whole) check(has(left, "\n" + m.text + "\n"), "o campo que ficou está nas sobras. " + story);
            for (const std::string& a : m.aside) check(has(left, "==== guardado\n" + a + "\n"), "o guardado está nas sobras. " + story);
            h = std::make_unique<Hand>(), h->tap("evento-bau"), m.steps.clear(), m.aside.clear(), m.used.clear(), m.typing = Model::Nothing, m.chosen.clear(), m.event = "bau", m.warn = false;
            break;
        }
        case 11: {
            if (m.typing == Model::Who && !m.aside.empty() && h->spot("guardado")) {  // pôr um guardado depois do que se escreveu
                h->tap("guardado"), story += " guardado";
                if (!m.used.empty() && m.text == m.before + m.used.back()) m.used.pop_back(); else m.before = m.text + " ";  // de novo, o seguinte toma o lugar
                std::string put;
                for (const std::string& a : m.aside) if (h->text("campo-quem") == m.before + a) put = a;
                check(!put.empty(), "o guardado entra separado, depois de " + m.before + ": " + h->text("campo-quem") + ". " + story), m.text = m.before + put, m.used.push_back(put);
                break;
            }
            const std::string e = m.event == "bau" ? "outro" : "bau";
            story += " vai a " + e, h->tap("evento-" + e);
            if (m.commit()) m.event = e, m.chosen.clear();
            break;
        }
        }
        if (!look) continue;                                // o que é de fora só se confere quando a janela o viu
        seen = m.all, h->panel.look_outside(), h->look();
        for (const auto& [e, lines] : m.all) check(h->file(e) == write_out(lines), "o disco de " + e + " não é o do modelo. " + story + "\n" + h->file(e) + "\n" + write_out(lines));
        const auto& now = h->panel.desk.tales().events.at(m.event).pages[0].lines;
        const int at = h->panel.at();
        const auto said = at >= 0 && at < int(now.size()) ? now[size_t(at)].with.find("texto") : Arguments::const_iterator();
        const std::string id = at >= 0 && at < int(now.size()) && said != now[size_t(at)].with.end() && said->second.as<std::string>() ? *said->second.as<std::string>() : "";
        check(h->panel.event() == m.event && id == m.chosen, "a escolhida é " + id + ", e no modelo " + m.chosen + ". " + story + "\n" + h->file(m.event) + h->panel.message);
        check(h->panel.aside() == m.aside, "os guardados não são os do modelo. " + story);
        check(h->panel.typing() == (m.typing != Model::Nothing), "há um campo aberto, ou não, ao contrário do modelo. " + story + " | " + h->panel.message);
        if (m.typing != Model::Nothing) check(h->text(m.typing == Model::New ? "campo-texto" : "campo-quem") == m.text, "o campo diz " + h->text("campo-quem") + ", e no modelo " + m.text + ". " + story);
    }
}
// Projetos ao acaso: escreve-se num campo qualquer, e vem um toque em qualquer coisa, outro programa, um desfazer, uma gravação que falha, ou o fim.
// O que se escreveu está gravado, na cena, à espera aqui, ainda no campo ou guardado no rodapé.
static void lottery(unsigned seed) {
    fresh();
    std::mt19937 dice(seed);
    const auto roll = [&](size_t n) { return size_t(dice() % unsigned(n)); };
    Hand h;
    std::string story = "semente " + std::to_string(seed) + ":";
    const auto saved = [&] { std::string all = h.editor.scene().write() + h.panel.desk.leftover(); for (const auto& e : fs::recursive_directory_iterator(root)) if (e.is_regular_file() && e.path().extension() == ".toml") all += disk(e.path().lexically_relative(root).generic_string()) + e.path().filename().string(); return all; };
    const auto stuck = [&](bool yes) { for (const char* f : {"bau", "outro"}) { const std::string part = root + "/eventos/" + f + ".evento.toml.parte"; if (yes) fs::create_directories(part + "/x"); else fs::remove_all(part); } };
    const auto tap_any = [&](const auto& fits) { std::vector<std::string> all; for (const auto& s : h.panel.spots()) if (s.act && fits(s.id)) all.push_back(s.id); if (all.empty()) return; const std::string id = all[roll(all.size())]; story += " " + id, h.panel.tap(std::string_view(id)), h.look(); };
    const auto never = [](const std::string& id) { return id == "esquece" || id == "desiste" || id == "cria" || id.starts_with("escolha-"); };
    for (int step = 0; step < 30 && !errors; step++) {
        for (size_t k = roll(3) + 1; k-- > 0;) tap_any([&](const std::string& id) { return !never(id) && !id.starts_with("apaga"); });
        tap_any([](const std::string& id) { return id.starts_with("campo-") || id.starts_with("pagina-") || id.starts_with("evento-") || id.starts_with("peca-") || id.starts_with("nome-"); });
        if (!h.panel.typing()) continue;
        const std::string mark = "zz" + std::to_string(seed * 1000 + unsigned(step)) + "q";
        h.panel.mark_all(), h.type(mark), story += " <" + mark + ">";
        if (!has(h.panel.leftover(), mark)) { h.press(Key::Escape); continue; }  // era um campo de procurar
        bool was_saved = false;
        for (size_t k = roll(3) + 1; k-- > 0 && !errors;) {
            bool takes = false;                             // o que pode levar o que já estava gravado
            switch (roll(8)) {
            case 0: case 1: tap_any([&](const std::string& id) { return id != "cria-evento" && id != "liga" && !never(id) && id != "tira" && !id.starts_with("tira-") && id != "guardado" && !id.starts_with("apaga"); }); break;  // os dois primeiros dão à peça outro evento, por cima do que se escreveu
            case 2: {
                takes = true;
                if (roll(2)) h.panel.look_outside();
                const std::string what = roll(3) ? h.editor.undo() : "";
                story += " desfaz(" + what + ")", h.panel.followed(what, true), h.look();
                break;
            }
            case 3: {                                       // outro programa: uma linha acima, uma linha a menos, ou o arquivo inteiro
                const std::string f = roll(2) ? "bau" : "outro", file = "eventos/" + f + ".evento.toml", now = disk(file);
                const size_t at = now.find("faz = '''\n");
                takes = true;
                if (const size_t how = roll(4); how == 0) story += " de fora apaga " + f, fs::remove(root + "/" + file);
                else if (at != now.npos && how == 1) story += " de fora tira linha de " + f, other(file, now.substr(0, at + 10) + now.substr(now.compare(at + 10, 3, "'''") ? now.find('\n', at + 10) + 1 : at + 10));
                else if (at != now.npos) story += " de fora em " + f, other(file, now.substr(0, at + 10) + "ligar \"porta\"\n" + now.substr(at + 10));
                h.panel.update(.5f), h.panel.update(.6f);
                if (roll(2)) h.look();
                break;
            }
            case 4: story += " trava", stuck(true); break;
            case 5: story += " destrava", stuck(false); break;
            case 6: story += " Enter", h.press(Key::Enter); break;
            case 7: story += " grava", h.panel.keep(), h.look(); break;
            }
            const bool is_saved = has(saved(), mark);
            check(is_saved || has(h.panel.leftover(), mark) || (was_saved && takes), mark + " sumiu. " + story + " | " + h.panel.message);
            if (!is_saved && !has(h.panel.leftover(), mark)) break;
            was_saved = is_saved;
        }
        stuck(false);
        if (h.panel.typing()) h.press(Key::Escape);
    }
    h.panel.keep();
}
static void lotteries() { for (unsigned seed = 1; seed <= 10 && !errors; seed++) lottery(seed), against_the_model(seed), against_the_model(seed + 100), against_the_model(seed + 200); fresh(); }
static void fits() {                                        // nada sai do painel, em nenhuma aba, no tamanho pequeno e num grande
    Hand h;
    for (const auto& [w, t] : {std::pair{1210.f, 560.f}, {1500.f, 900.f}, {700.f, 400.f}}) for (const char* tab : {"ir-eventos", "ir-pecas", "ir-nomes", "ir-defeitos", "ir-testes"}) {
        h.width = w, h.height = t, h.look(), h.panel.tap(std::string_view(tab)), h.look();
        for (const auto& s : h.panel.spots()) if (s.box.x < 299 || s.box.x + s.box.w > 301 + w || s.box.y < 59 || s.box.y + s.box.h > 61 + t) check(false, std::string(tab) + " em " + std::to_string(int(w)) + ": " + s.id + " sai do painel");
        check(h.brush.quads.size() < size_t(Brush::MaxQuads), "o pincel dá conta");
    }
}

static void many() {                                        // seis mil chaves, seis mil variáveis e 25 páginas: cada aba se desenha sem engasgar
    std::string state = "[estado]\nformato = 1\n\n[chaves]\n", names = "\n[variaveis]\n", event = "[evento]\nformato = 1\n";
    for (int i = 0; i < 6000; i++) state += "chave-" + std::to_string(i) + " = \"Aconteceu a coisa " + std::to_string(i) + "\"\n", names += "conta-" + std::to_string(i) + " = \"\"\n";
    for (int i = 0; i < 25; i++) event += "\n[pagina.p" + std::to_string(i) + "]\nchave = \"chave-" + std::to_string(i) + "\"\nvariavel = \"conta-7\"\nao_menos = 1\nfaz = \'\'\'\nligar \"chave-5999\"\nvariavel \"conta-3\" soma=1\n\'\'\'\n";
    write("eventos/estado.toml", state + names), write("eventos/grande.evento.toml", event);
    Hand h;
    const auto frame = [&](const std::string& what) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < 10; i++) h.look();
        const double each = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / 20;
        check(each < 10, what + ": um quadro em " + std::to_string(each) + " ms");
    };
    h.panel.show("grande", "p24"), h.look(), frame("a página, com as condições"), h.tap("linha-1"), frame("um comando");
    h.tap("campo-chave"), h.panel.mark_all(), h.type("5998"), check(h.spot("escolha-chave-5998"), "de seis mil, a busca acha a certa"), frame("com as escolhas abertas"), h.press(Key::Escape);
    h.tap("ir-nomes"), frame("as chaves e as variáveis");
}

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    root = std::string(argv[1]) + "/prova", font = argv[2];
    if (argc > 3) {                                         // com um número no fim, só o sorteio, e tantos projetos
        project();
        for (unsigned seed = 1000; seed < 1000 + unsigned(atoi(argv[3])) && !errors; seed++) { if (argc > 4) against_the_model(seed); else lottery(seed); }
        return printf("%d conferências, %d erros\n", done, errors), errors > 0;
    }
    from_nothing();
    using Part = void (*)();
    for (const Part p : {parts, talk, names, defects, own_values_in_place, kept, fits, many, under_the_field, names_at_the_end, after_the_reading, same_as_the_game, lotteries}) if (!errors) p();
    printf("%d conferências, %d erros\n", done, errors);
    return errors > 0;
}
