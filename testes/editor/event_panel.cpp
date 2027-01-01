// SPDX-License-Identifier: MIT
// O painel dos eventos por contas, sem janela nem placa: o pincel de verdade monta cada quadro, e as mãos são toques pelo nome do que se vê, letras e teclas.
// De um projeto sem eventos até um baú que dá um item e uma conversa em duas línguas; e o que não pode se perder, ser aceito nem passar calado.
//   atelie_event_panel_test PASTA LETRA.ttf         numa pasta que ele cria
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>

#include "atelie/event_forms.h"
#include "atelie/event_panel.h"
#include "atelie/save.h"
#include "atelie/screen_script.h"
#include "atelie/text_keys.h"

using namespace atelie;
namespace fs = std::filesystem;
using Key = EventPanel::Key;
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
    Hand() : editor(*Scene::read(Scene1, flaws), &library, "cenas/a.cena.toml", fs::is_directory(root + "/fichas") ? Cards::load(root + "/fichas", flaws).value_or(Cards{}) : Cards{}), panel(editor, root, "cenas/a.cena.toml") {
        check(brush.open({font}), "a letra abre"), look();
    }
    void look() { brush.begin(1280, 720), panel.paint(brush, {300, 60, width, height}), brush.begin(1280, 720), panel.paint(brush, {300, 60, width, height}); }  // duas vezes: o campo que abre sozinho abre no segundo
    const EventPanel::Spot* spot(std::string_view id) { for (const auto& s : panel.spots()) if (s.id == id) return &s; return nullptr; }
    std::string text(std::string_view id) { const auto* s = spot(id); return s ? s->text : "(não se vê)"; }
    void tap(const std::string& id) {                       // pelo lugar em que aparece: o que está tapado, ou fora da vista, não se toca. Rola até achar
        for (int i = 0; i < 40 && !spot(id); i++) for (float x = 320; x < 300 + width; x += 60) panel.scroll(x, 300, 2), i % 2 ? void() : look();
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
    from_nothing();
    using Part = void (*)();
    for (const Part p : {parts, talk, names, defects, own_values_in_place, kept, fits, many}) if (!errors) p();
    printf("%d conferências, %d erros\n", done, errors);
    return errors > 0;
}
