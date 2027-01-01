// SPDX-License-Identifier: MIT
// A tabela das fichas, sem janela: o que aparece, o que um toque abre, o que se escreve numa célula e vira comando, a recusa com o motivo, criar e apagar
// linha, e rolar duas mil fichas montando e desenhando só as que aparecem.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>

#include "atelie/card_table.h"
#include "atelie/image.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static const Rect Body{100, 50, 1200, 400};                 // cabem onze linhas, e quatro colunas além da do nome
static std::vector<char32_t> letters(std::u32string_view text) { return {text.begin(), text.end()}; }
static const CardTable::Cell* cell(const CardTable& t, std::string_view card, std::string_view field) {
    for (const CardTable::Cell& c : t.cells()) if (c.card == card && c.field == field) return &c;
    return nullptr;
}
static std::string text(const CardTable& t, std::string_view card, std::string_view field) { const auto* c = cell(t, card, field); return c ? c->text : "<não aparece>"; }
static bool tap(CardTable& t, Rect r) { return t.tap(r.x + r.w / 2, r.y + r.h / 2); }
static bool tap(CardTable& t, std::string_view card, std::string_view field) { const auto* c = cell(t, card, field); return c && tap(t, c->rect); }
static std::string names(const CardTable& t) { std::string s; for (const CardTable::Row& r : t.rows()) s += r.card + " "; return s; }
static std::string heads(const CardTable& t) { std::string s; for (const CardTable::Column& c : t.columns()) s += (c.id.empty() ? "-" : c.id) + " "; return s; }

static void small(const Cards& start) {
    Editor e({}, nullptr, {}, start);
    CardTable t(e);
    t.place(Body);
    std::string types;
    for (const CardTable::Type& one : t.types()) types += one.id + ":" + one.title + ":" + std::to_string(one.count) + (one.chosen ? "* " : " ");
    check(types == "habilidade:Habilidades:4* heroi:Heróis:2 inimigo:Inimigos:2 item:Itens:3 ", "os tipos ficam de um lado, com o nome e quantas fichas, e o primeiro já vem escolhido: " + types);
    check(tap(t, t.types()[1].rect) && t.type() == "heroi" && t.types()[1].chosen && !t.types()[0].chosen && heads(t) == "- nome oficio vida ataque " && names(t) == "lia tomas " && t.total() == 2, "um toque escolhe o tipo, e as fichas dele vêm em linhas, com um campo por coluna: " + heads(t));
    check(text(t, "lia", "") == "lia" && text(t, "lia", "vida") == "120" && text(t, "tomas", "oficio") == "curandeiro" && text(t, "lia", "oficio") == "ferreira" && t.cells().size() == 10, "cada célula mostra o valor, e o padrão onde a ficha não diz");
    const Rect life = cell(t, "lia", "vida")->rect;
    check(life.y == Body.y + t.line && life.x == Body.x + t.types_width + t.remove_width + t.name_width + 2 * t.column_width && Body.has(life.x + life.w - 1, life.y + life.h - 1) && !t.tap(5, 5) && !t.editing(), "as células ficam dentro do miolo, e toque fora dele não é da tabela");

    // Editar uma célula é o mesmo comando do script e do agente.
    check(tap(t, "lia", "vida") && t.editing() && t.typing() == "120" && cell(t, "lia", "vida")->open && !cell(t, "lia", "nome")->open, "um toque abre a célula, com o valor dela para escrever");
    t.write(letters(U"\b5"));
    check(t.typing() == "125" && text(t, "lia", "vida") == "125" && *e.cards().value("heroi", "lia", "vida") == Value(120) && t.changes == 0, "escrever muda só o que está na célula, e ainda não a ficha");
    t.press(CardTable::Key::Enter);
    check(!t.editing() && *e.cards().value("heroi", "lia", "vida") == Value(125) && text(t, "lia", "vida") == "125" && t.changes == 1 && t.message.empty() && e.undo() == "mudar_ficha" && e.redo() == "mudar_ficha", "Enter manda o comando mudar_ficha, que se desfaz como os outros");
    tap(t, "lia", "vida"), t.press(CardTable::Key::Enter);
    check(!t.editing() && t.changes == 1 && e.undo() == "mudar_ficha" && e.undo().empty() && !e.redo().empty(), "abrir e fechar sem mudar nada não vira comando, nem passo de desfazer");

    // A recusa aparece com o motivo, e a célula continua aberta para consertar.
    const Cards before = e.cards();
    tap(t, "lia", "vida"), t.write(letters(U"0000")), t.press(CardTable::Key::Enter);
    check(t.editing() && t.refused && t.message == "mudar_ficha: lia, vida: 1250000 passa do limite, que vai de 1 a 9999" && e.cards() == before && t.typing() == "1250000" && t.changes == 1, "valor fora do limite é recusado com o motivo, e nada muda: " + t.message);
    check(tap(t, "tomas", "oficio") && cell(t, "lia", "vida")->open && !cell(t, "tomas", "oficio")->open && t.typing() == "1250000" && !t.message.empty(), "com a recusa à vista, o toque noutra célula não larga a que está errada");
    t.write(letters(U"\b\b\b\b\b\b\bmuita")), t.press(CardTable::Key::Enter);
    check(t.editing() && t.message == "mudar_ficha: lia, vida: é um número" && e.cards() == before, "texto onde vai número: " + t.message);
    t.press(CardTable::Key::Escape);
    check(!t.editing() && t.message.empty() && !t.refused && text(t, "lia", "vida") == "125" && e.cards() == before, "Esc desiste, e a célula volta a mostrar o que a ficha tem");
    tap(t, "lia", "vida"), t.write(letters(U"\b\b\b90")), tap(t, "tomas", "oficio");
    check(*e.cards().value("heroi", "lia", "vida") == Value(90) && cell(t, "tomas", "oficio")->open && t.typing() == "curandeiro", "tocar noutra célula manda o comando da que estava aberta, e abre a outra");
    t.write(letters(U"\b\b\b\b\b\b\b\b\b\bmaga")), t.press(CardTable::Key::Enter);
    check(t.editing() && t.message == "mudar_ficha: tomas, oficio: \"maga\" não está nas opções, que são [\"ferreira\", \"curandeiro\", \"batedora\"]", "a escolha fora da lista é recusada dizendo as opções: " + t.message);
    t.press(CardTable::Key::Escape);

    // A célula tem um teto, e diz quando chega nele.
    tap(t, "lia", "nome"), t.write(std::vector<char32_t>(1997, U'a'));
    check(t.typing().size() == 2000 && !t.refused && t.message.empty(), "cabem dois mil bytes na célula");
    t.write(letters(U"b"));
    check(t.typing().size() == 2000 && t.refused && t.message == "a célula está cheia, com 2000 bytes: texto maior se escreve no arquivo", "a letra que não cabe é recusada com o motivo: " + t.message);
    t.press(CardTable::Key::Escape);

    // O campo que aponta para outra ficha, a lista de fichas, e o nome fixo.
    check(heads(t) == "- nome oficio vida ataque " && !cell(t, "lia", "arma"), "a coluna que não cabe não é montada");
    t.press(CardTable::Key::Right), t.press(CardTable::Key::Right), t.press(CardTable::Key::Right);
    check(heads(t) == "- vida ataque arma habilidades " && text(t, "tomas", "habilidades") == "cura, brasa", "a seta para o lado traz as outras colunas, e para na última: " + heads(t));
    tap(t, "lia", "arma"), t.write(letters(U"\b\b\b\b\b\b\b\b\b\b\b\bmachado")), t.press(CardTable::Key::Enter);
    check(t.editing() && t.message == "mudar_ficha: lia, arma: não há a ficha machado em item", "apontar para ficha que não há é recusado: " + t.message);
    t.press(CardTable::Key::Escape), tap(t, "lia", "habilidades"), t.write(letters(U", cura")), t.press(CardTable::Key::Enter);
    check(!t.editing() && e.cards().find("heroi", "lia")->at("habilidades") == Value(Value::Texts{"corte", "cura"}), "a lista de fichas se escreve com vírgulas");
    t.press(CardTable::Key::Left), t.press(CardTable::Key::Left), t.press(CardTable::Key::Left), t.press(CardTable::Key::Left);
    tap(t, "lia", "nome"), t.write(letters(U" Ébano")), t.press(CardTable::Key::Enter);
    check(heads(t) == "- nome oficio vida ataque " && e.cards().find("heroi", "lia")->at("nome") == Value("Lia Ébano"), "o texto aceita acento");
    tap(t, "lia", "nome"), t.write(letters(U"é\b\b")), t.press(CardTable::Key::Enter);
    check(!t.editing() && e.cards().find("heroi", "lia")->at("nome") == Value("Lia Éban"), "e apagar tira a letra inteira, e não meio acento: " + t.message);
    tap(t, "lia", ""), t.write(letters(U"-2")), t.press(CardTable::Key::Enter);
    check(!t.editing() && names(t) == "lia-2 tomas " && e.cards().find("heroi", "lia-2") && !e.cards().find("heroi", "lia"), "na coluna do nome fixo, o comando é nomear_ficha");
    tap(t, "lia-2", ""), t.write(letters(U"\b\b\b\b\btomas")), t.press(CardTable::Key::Enter);
    check(t.editing() && t.message == "nomear_ficha: novo: já há a ficha tomas em heroi" && names(t) == "lia-2 tomas ", "nome repetido é recusado: " + t.message);
    t.press(CardTable::Key::Escape);

    // Sim ou não troca no toque; criar e apagar linha.
    tap(t, t.types()[3].rect);
    check(t.type() == "item" && text(t, "pocao-pequena", "gasta") == "sim" && tap(t, "pocao-pequena", "gasta") && !t.editing() && text(t, "pocao-pequena", "gasta") == "não" && e.cards().find("item", "pocao-pequena")->at("gasta") == Value(false), "o campo de sim ou não troca no toque");
    const int changes = t.changes;
    check(tap(t, t.add()) && t.editing() && t.typing() == "nova" && names(t) == "cajado-de-cedro espada-curta nova pocao-pequena " && e.cards().find("item", "nova") && t.changes == changes + 1, "o botão cria uma ficha, já aberta para escrever o nome: " + names(t));
    t.write(letters(U"\b\b\b\banel")), t.press(CardTable::Key::Enter);
    check(!t.editing() && names(t) == "anel cajado-de-cedro espada-curta pocao-pequena " && text(t, "anel", "preco") == "10", "e o nome escrito fica, com o padrão nos campos");
    check(tap(t, t.add()) && tap(t, t.add()) && e.cards().find("item", "nova") && e.cards().find("item", "nova-2") && t.typing() == "nova-2", "duas novas seguidas ganham nomes diferentes");
    t.press(CardTable::Key::Escape);
    const auto remove = [&](std::string_view card) { for (const CardTable::Row& r : t.rows()) if (r.card == card) return tap(t, r.remove); return false; };
    check(remove("nova-2") && !e.cards().find("item", "nova-2") && names(t) == "anel cajado-de-cedro espada-curta nova pocao-pequena ", "o × apaga a linha");
    check(remove("espada-curta") && t.refused && t.message == "apagar_ficha: espada-curta, lia-2, de heroi, aponta para ela em arma" && e.cards().find("item", "espada-curta"), "a ficha para onde outra aponta não se apaga, e a recusa diz quem: " + t.message);
    t.undo();
    check(e.cards().find("item", "nova-2") && t.message == "desfeito: apagar_ficha" && !t.refused, "desfazer devolve a linha apagada");
    t.redo();
    check(!e.cards().find("item", "nova-2") && t.message == "refeito: apagar_ficha", "e refazer a tira de novo");
    tap(t, "anel", "preco"), e.undo(), e.undo(), e.undo(), e.undo(), t.place(Body);
    check(!e.cards().find("item", "anel") && !t.editing() && !cell(t, "anel", "preco"), "se a ficha da célula aberta some por outro caminho, a célula fecha");
    check(e.cards().flaws().empty(), "depois de tudo, as fichas continuam certas");
}

// Duas mil fichas: só as linhas que aparecem são montadas e desenhadas.
static void big(const Cards& start, const std::string& font) {
    Cards many = start;
    for (int i = 0; i < 2000; i++) {
        char name[32];
        snprintf(name, sizeof name, "bicho-%04d", i);
        many.cards["inimigo"][name] = {{"nome", "Bicho " + std::to_string(i)}, {"vida", 10 + i}, {"habilidades", Value::Texts{"mordida"}}};
    }
    Editor little({}, nullptr, {}, start), e({}, nullptr, {}, many);
    CardTable few(little), t(e);
    few.place(Body), few.choose("inimigo"), t.place(Body), t.choose("inimigo");
    check(t.total() == 2002 && t.rows().size() == 11 && t.cells().size() == 55 && t.first() == 0 && names(t).starts_with("bicho-0000 bicho-0001 ") && few.rows().size() == 2, "de duas mil e duas fichas, a tabela monta as onze linhas que cabem");
    t.scroll(3);
    check(t.first() == 3 && t.rows()[0].card == "bicho-0003" && t.rows()[0].remove.y == Body.y + t.line && text(t, "bicho-0003", "vida") == "13", "rolar troca as linhas que aparecem, no mesmo lugar");
    t.press(CardTable::Key::PageDown), t.press(CardTable::Key::Down);
    check(t.first() == 15 && t.rows().size() == 11, "uma página são as linhas que cabem, e a seta anda uma");
    t.scroll(1000000);
    check(t.first() == 1991 && t.rows().back().card == "vespa-do-brejo" && t.rows().back().row == 2001, "no fim, a última ficha é a última linha");
    t.press(CardTable::Key::PageUp), t.press(CardTable::Key::Up), t.scroll(-1000000);
    check(t.first() == 0 && t.rows()[0].card == "bicho-0000", "e de volta ao começo, sem passar dele");
    tap(t, "bicho-0004", "vida"), t.press(CardTable::Key::Down), t.press(CardTable::Key::PageDown);
    check(t.editing() && t.first() == 0, "escrevendo numa célula, as setas não a tiram de debaixo de quem escreve");
    t.press(CardTable::Key::Escape), t.scroll(900), tap(t, t.add());
    check(t.editing() && t.typing() == "nova" && t.rows().back().row == 2001 && t.rows().back().card == "nova" && t.first() == 1991 && t.total() == 2003, "a ficha nova aparece, mesmo que nasça longe de onde se estava");
    t.press(CardTable::Key::Escape);

    Brush brush;
    check(brush.open({font}), "a letra abre");
    const auto paint = [&](CardTable& table) { brush.begin(1920, 1080), table.place(Body), draw_cards(brush, table); return brush.quads.size(); };
    const size_t of_few = paint(few), of_many = paint(t);
    bool inside = true;
    for (const Brush::Quad& q : brush.quads) inside = inside && q.center[0] - q.size[0] / 2 >= Body.x - 1 && q.center[0] + q.size[0] / 2 <= Body.x + Body.w + 1 && q.center[1] - q.size[1] / 2 >= Body.y - 1 && q.center[1] + q.size[1] / 2 <= Body.y + Body.h + 1;
    check(of_few > 50 && of_many > of_few && of_many < 1500 && inside, "o pincel recebe só as linhas que aparecem, e nada fora do miolo: " + std::to_string(of_few) + " e " + std::to_string(of_many) + " retângulos");
    t.scroll(-1000000), tap(t, "bicho-0002", "vida"), t.write(letters(U"0000")), t.press(CardTable::Key::Enter);
    const size_t refused = paint(t);
    t.press(CardTable::Key::Escape);
    check(t.message.empty() && refused > paint(t) + 40, "a recusa é desenhada, com o motivo: " + std::to_string(refused) + " retângulos com ela");
    t.scroll(0);
    const size_t calm = paint(t);
    const bool failed = !t.save("/nao/ha/esta/pasta");      // as duas mil só existem aqui: há o que gravar, e não há onde
    t.press(CardTable::Key::Escape);
    check(failed && t.message.empty() && paint(t) > calm + 40, "o que não foi gravado continua dito no rodapé, depois do Esc");
    const auto began = std::chrono::steady_clock::now();
    for (int i = 0; i < 200; i++) t.scroll(i % 2 ? 700 : -650), paint(t);
    const double each = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() / 200;
    printf("montar e desenhar a tabela de duas mil fichas: %.3f ms por quadro\n", each);
    check(each < 4, "montar e desenhar a tabela cabe num quarto de quadro");
}

// A janela grava por aqui a cada mudança: a recusa de gravar também aparece no rodapé.
static void saving(const std::string& sample) {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("atelie-tabela-" + std::to_string(std::random_device{}()));
    fs::copy(sample, folder);
    const auto read = [&](const char* name) { const auto b = load_file((folder / name).string()); return std::string(b.begin(), b.end()); };
    const auto add = [&](const char* name) { std::ofstream(folder / name, std::ios::binary | std::ios::app) << "\n[de-fora]\n"; return read(name); };
    Flaws flaws;
    Editor e({}, nullptr, {}, *Cards::load(folder.string(), flaws));
    CardTable t(e);
    t.place(Body), t.choose("heroi");
    const auto life = [&](std::u32string_view typed) { tap(t, "lia", "vida"), t.write(letters(U"\b\b\b\b")), t.write(letters(typed)), t.press(CardTable::Key::Enter); return t.save(folder.string()); };
    const std::string items = add("item.fichas.toml");
    check(life(U"90") && !t.refused && t.message.empty() && read("item.fichas.toml") == items && read("heroi.fichas.toml").find("vida = 90\n") != std::string::npos, "gravar um tipo não desfaz o que outro caminho escreveu no de outro");
    const std::string heroes = add("heroi.fichas.toml");
    check(!life(U"91") && t.refused && t.message.starts_with("heroi.fichas.toml: mudou por fora, e nada foi gravado") && read("heroi.fichas.toml") == heroes && text(t, "lia", "vida") == "91", "no do mesmo tipo, a recusa aparece no rodapé e o arquivo fica intacto: " + t.message);
    const std::string why = t.message;
    t.press(CardTable::Key::Escape);
    check(t.message.empty() && t.unsaved() == why, "Esc apaga o recado, e não o aviso de que falta gravar");
    tap(t, "tomas", "oficio"), t.press(CardTable::Key::Escape), t.choose("item"), t.choose("heroi");
    check(t.message.empty() && t.unsaved() == why, "escolher outra célula e outro tipo também não");
    check(!t.save(folder.string()) && t.unsaved() == why && t.message == why, "e, com a mudança ainda por gravar, gravar de novo diz o mesmo");
    t.undo();
    check(t.unsaved() == why, "desfazer, sozinho, ainda não grava");
    check(t.save(folder.string()) && t.unsaved().empty() && !t.refused && t.message == "desfeito: mudar_ficha" && read("heroi.fichas.toml") == heroes, "desfeita a mudança, não há mais o que recusar: " + t.message);
    fs::remove_all(folder);
}

static void edges(const std::string& font) {
    Editor e;
    CardTable t(e);
    Brush brush;
    brush.open({font}), brush.begin(1920, 1080);
    t.place(Body), draw_cards(brush, t);
    check(t.types().empty() && t.type().empty() && !t.create() && tap(t, t.add()) && !t.editing() && t.cells().empty() && !brush.quads.empty(), "sem tipo nenhum, a tabela diz isso e não cria nada");
    t.place({0, 0, 0, 0}), draw_cards(brush, t), t.place({0, 0, 100, 20}), draw_cards(brush, t), t.scroll(5), t.press(CardTable::Key::Enter), t.write(letters(U"a")), t.undo();
    check(t.rows().empty() && t.message == "não há o que desfazer" && t.refused, "num miolo em que nada cabe, nada é montado");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    Flaws flaws;
    const auto cards = Cards::load(argv[1], flaws);
    for (const Flaw& f : flaws) printf("%s\n", f.say().c_str());
    if (!cards) return 2;
    small(*cards), saving(argv[1]), big(*cards, argv[2]), edges(argv[2]);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
