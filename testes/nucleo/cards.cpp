// SPDX-License-Identifier: MIT
// As fichas do jogo: lê o exemplo dos quatro tipos, grava igual, recusa o que está errado dizendo o arquivo, a linha, a ficha, o campo e o motivo,
// muda por comandos que se desfazem, e abre duas mil fichas de cada tipo dentro do teto.
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>

#include "atelie/commands.h"
#include "atelie/image.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }

using Files = std::map<std::string, std::string>;
static Files sample_files(const std::string& folder) {
    Files all;
    for (const auto& entry : fs::directory_iterator(folder)) {
        const auto bytes = load_file(entry.path().string());
        all[entry.path().filename().string()] = std::string(bytes.begin(), bytes.end());
    }
    return all;
}
static std::vector<Cards::File> listed(const Files& files) { std::vector<Cards::File> all; for (const auto& [name, text] : files) all.push_back({name, text}); return all; }
static std::optional<Cards> read(const Files& files, Flaws& flaws) { return Cards::read(listed(files), flaws); }
// A linha em que `part` aparece pela primeira vez, contando de 1; zero se não aparece.
static int line_of(const std::string& text, std::string_view part) {
    const size_t at = text.find(part);
    return at == text.npos ? 0 : 1 + int(std::count(text.begin(), text.begin() + long(at), '\n'));
}
// O exemplo com um trecho de um arquivo trocado por outro.
static Files swapped(Files files, const std::string& file, std::string_view from, std::string_view to) {
    std::string& text = files[file];
    const size_t at = text.find(from);
    check(at != text.npos, "o exemplo mudou, e o teste não acha mais em " + file + ": " + std::string(from));
    if (at != text.npos) text.replace(at, from.size(), to);
    return files;
}
// Recusado com um defeito nesse arquivo, nessa ficha e nesse campo, que diz `says`; se `line` não é zero, nessa linha. Todo defeito diz o arquivo.
static bool refused(const Files& files, std::string_view file, std::string_view card, std::string_view field, std::string_view says, int line = 0) {
    Flaws flaws;
    if (read(files, flaws) || flaws.empty()) return false;
    const bool found = std::any_of(flaws.begin(), flaws.end(), [&](const Flaw& f) { return f.file == file && f.piece == card && f.field == field && has(f.what, says) && (!line || f.line == line) && has(f.say(), f.file + ": "); });
    if (!found) for (const Flaw& f : flaws) printf("  veio: %s\n", f.say().c_str());
    return found && std::all_of(flaws.begin(), flaws.end(), [](const Flaw& f) { return !f.file.empty() || f.what.starts_with("e mais "); });
}

static Cards sample(const std::string& folder, const Files& files) {
    Flaws flaws;
    const auto cards = Cards::load(folder, flaws);
    check(cards && flaws.empty(), "o exemplo é aceito");
    for (const Flaw& f : flaws) printf("  %s\n", f.say().c_str());
    if (!cards) return {};
    std::string types, columns;
    for (const auto& [id, type] : cards->types) types += id + ":" + type.name + " ";
    for (const CardField& f : cards->types.at("heroi").fields) columns += f.id + " ";
    check(types == "habilidade:Habilidades heroi:Heróis inimigo:Inimigos item:Itens ", "há os quatro tipos, cada um com o nome que a pessoa vê: " + types);
    check(columns == "nome oficio vida ataque arma habilidades ", "os campos vêm na ordem do arquivo, que é a das colunas: " + columns);
    const CardType& hero = cards->types.at("heroi");
    const CardField *life = hero.find("vida"), *job = hero.find("oficio"), *weapon = hero.find("arma"), *skills = hero.find("habilidades"), *spends = cards->types.at("item").find("gasta"), *force = cards->types.at("habilidade").find("forca");
    check(life && life->kind == CardField::Whole && life->least == 1 && life->most == 9999 && life->otherwise == Value(100) && life->name == "Vida" && life->limit() == "inteiro, de 1 a 9999", "o campo traz tipo, limites, padrão e o nome que a pessoa vê");
    check(job && job->kind == CardField::Choice && job->options == Value::Texts{"ferreira", "curandeiro", "batedora"} && job->otherwise == Value("ferreira"), "o limite da escolha é a lista");
    check(weapon && weapon->kind == CardField::One && weapon->points == "item" && weapon->otherwise == Value("") && skills && skills->kind == CardField::Many && skills->points == "habilidade" && skills->most == 8, "o campo que aponta diz para que tipo");
    check(spends && spends->kind == CardField::Yes && force && force->kind == CardField::Number && force->about == "por quanto multiplica o ataque de quem usa" && hero.find("nome")->kind == CardField::Text && !hero.find("sorte"), "cada tipo de campo é lido");
    check(cards->count("heroi") == 2 && cards->count("habilidade") == 4 && cards->count("item") == 3 && cards->count("inimigo") == 2 && cards->count("nada") == 0, "cada tipo tem as fichas dele");
    const Card* lia = cards->find("heroi", "lia");
    check(lia && lia->size() == 5 && lia->at("vida") == Value(120) && lia->at("habilidades") == Value(Value::Texts{"corte"}) && !cards->find("heroi", "corte") && !cards->find("nada", "lia"), "a ficha guarda só o que ela diz");
    const Value *said = cards->value("heroi", "lia", "vida"), *usual = cards->value("heroi", "lia", "oficio"), *none = cards->value("item", "espada-curta", "usa");
    check(said && *said == Value(120) && usual && *usual == Value("ferreira") && none && *none == Value(""), "o valor é o que a ficha diz ou, se não diz, o padrão do tipo");
    check(!cards->value("heroi", "lia", "sorte") && !cards->value("heroi", "ninguem", "vida") && !cards->value("nada", "lia", "vida"), "e não há valor do que não existe");
    for (const auto& [id, type] : cards->types) check(cards->write(id) == files.at(id + Cards::CardsFile), "gravar " + id + " dá o mesmo arquivo que foi lido");
    check(cards->flaws().empty() && cards->flaw("heroi", "lia").empty() && cards->pointed("item", "espada-curta") == "lia, de heroi, aponta para ela em arma" && cards->pointed("item", "nada").empty(), "a base lida não tem defeito, e sabe quem aponta para quem");

    Cards other = *cards;
    other.cards["heroi"]["lia"].insert_or_assign("vida", 121);
    std::string before = cards->write("heroi"), after = other.write("heroi");
    check(after == std::string(before).replace(before.find("vida = 120"), 10, "vida = 121") && other.write("item") == cards->write("item") && !(other == *cards), "mudar um campo de uma ficha muda uma linha de um arquivo");
    check(life->show(120) == "120" && skills->show(Value::Texts{"cura", "brasa"}) == "cura, brasa" && skills->show(skills->otherwise).empty() && spends->show(true) == "sim" && job->show("batedora") == "batedora", "numa célula, o valor aparece sem aspas nem colchetes");
    check(life->read(" 95 ") == Value(95) && force->read("1,5") == Value(1.5) && life->read("muita") == Value("muita") && skills->read("cura, brasa ,") == Value(Value::Texts{"cura", "brasa"}) && skills->read("") == skills->otherwise && spends->read("não") == Value(false) &&
              spends->read("sim") == Value(true) && job->read("batedora") == Value("batedora"), "e o que se escreve nela vira o valor do campo");
    return *cards;
}

static void refusals(const Files& files) {
    const auto hero = [&](std::string_view from, std::string_view to) { return swapped(files, "heroi.fichas.toml", from, to); };
    const auto kind = [&](std::string_view from, std::string_view to) { return swapped(files, "heroi.tipo.toml", from, to); };
    const std::string &heroes = files.at("heroi.fichas.toml"), &declared = files.at("heroi.tipo.toml");
    // As fichas: o que o "pronto quando" pede.
    check(refused(hero("vida = 120", "sorte = 7"), "heroi.fichas.toml", "lia", "sorte", "o tipo heroi não tem este campo; tem nome, oficio, vida", line_of(heroes, "vida = 120")), "campo que não existe é recusado, com os que há");
    check(refused(hero("vida = 120", "vida = \"muita\""), "heroi.fichas.toml", "lia", "vida", "é um número", line_of(heroes, "vida = 120")), "tipo errado: texto onde vai número");
    check(refused(hero("vida = 120", "vida = 12.5"), "heroi.fichas.toml", "lia", "vida", "12.5 não é inteiro"), "número quebrado onde vai inteiro");
    check(refused(hero("vida = 120", "vida = 10000"), "heroi.fichas.toml", "lia", "vida", "10000 passa do limite, que vai de 1 a 9999", line_of(heroes, "vida = 120")), "fora do limite, para cima");
    check(refused(hero("vida = 120", "vida = 0"), "heroi.fichas.toml", "lia", "vida", "0 passa do limite"), "e para baixo");
    check(refused(hero("[tomas]", "[lia]"), "heroi.fichas.toml", "lia", "", "este nome já está na linha " + std::to_string(line_of(heroes, "[lia]")), line_of(heroes, "[tomas]")), "nome repetido é recusado, com a linha do outro");
    check(refused(hero("arma = \"espada-curta\"", "arma = \"machado\""), "heroi.fichas.toml", "lia", "arma", "não há a ficha machado em item", line_of(heroes, "arma = \"espada-curta\"")), "referência a ficha que não há");
    check(refused(hero("[\"cura\", \"brasa\"]", "[\"cura\", \"raio\"]"), "heroi.fichas.toml", "tomas", "habilidades", "não há a ficha raio em habilidade"), "também numa lista de fichas");
    check(refused(hero("arma = \"espada-curta\"", "arma = \"corte\""), "heroi.fichas.toml", "lia", "arma", "não há a ficha corte em item"), "a ficha de outro tipo não serve");
    check(refused(hero("oficio = \"curandeiro\"", "oficio = \"mago\""), "heroi.fichas.toml", "tomas", "oficio", "\"mago\" não está nas opções, que são [\"ferreira\", \"curandeiro\", \"batedora\"]"), "escolha fora da lista");
    check(refused(hero("nome = \"Lia\"", "nome = \"" + std::string(41, 'a') + "\""), "heroi.fichas.toml", "lia", "nome", "tem 41 letras, e cabem 40"), "texto comprido demais");
    check(refused(hero("nome = \"Lia\"", "nome = true"), "heroi.fichas.toml", "lia", "nome", "é um \"texto\"") && refused(hero("arma = \"espada-curta\"", "arma = 3"), "heroi.fichas.toml", "lia", "arma", "é o nome de uma ficha de item"), "cada tipo de campo diz o que cabe nele");
    check(refused(hero("habilidades = [\"corte\"]", "habilidades = \"corte\""), "heroi.fichas.toml", "lia", "habilidades", "é uma lista de nomes de fichas de habilidade") &&
              refused(hero("[\"corte\"]", "[\"corte\", \"corte\", \"corte\", \"corte\", \"corte\", \"corte\", \"corte\", \"corte\", \"corte\"]"), "heroi.fichas.toml", "lia", "habilidades", "tem 9 fichas, e cabem 8"), "a lista de fichas também tem limite");
    check(refused(swapped(files, "item.fichas.toml", "gasta = true", "gasta = 1"), "item.fichas.toml", "pocao-pequena", "gasta", "é true ou false"), "sim ou não não é número");
    check(refused(hero("[tomas]", "[Tomás]"), "heroi.fichas.toml", "Tomás", "", "o nome da ficha tem só minúsculas sem acento") && refused(hero("[tomas]", "[fichas]"), "heroi.fichas.toml", "fichas", "", "já está na linha 2"), "o nome da ficha é fixo e simples");
    // A escrita do arquivo.
    check(refused(hero("vida = 120", "vida = 120\nvida = 121"), "heroi.fichas.toml", "lia", "vida", "o campo já está na linha " + std::to_string(line_of(heroes, "vida = 120")), line_of(heroes, "vida = 120") + 1), "o mesmo campo duas vezes");
    check(refused(hero("vida = 120", "vida = 120 # muita"), "heroi.fichas.toml", "lia", "vida", "se perderia ao gravar") && refused(hero("[tomas]", "# o segundo\n[tomas]"), "heroi.fichas.toml", "lia", "", "se perderia ao gravar"), "comentário no meio das fichas é recusado, para não sumir calado");
    check(refused(hero("vida = 120", "vida: 120"), "heroi.fichas.toml", "lia", "", "não entendi a linha") && refused(hero("[tomas]", "[tomas"), "heroi.fichas.toml", "", "", "com o ] no fim") && refused(hero("vida = 120", "vida = 1_000"), "heroi.fichas.toml", "lia", "vida", "não entendi o valor"), "linha que não se entende");
    check(refused(hero("[fichas]\nformato = 1\n", ""), "heroi.fichas.toml", "", "", "falta a linha [fichas], com formato = 1", 1) && refused(hero("formato = 1\n", ""), "heroi.fichas.toml", "fichas", "formato", "falta formato = 1", 2), "sem a versão do formato, não se lê");
    check(refused(hero("formato = 1", "formato = 1\ntipo = \"heroi\""), "heroi.fichas.toml", "fichas", "tipo", "só tem formato"), "a linha [fichas] só tem a versão");
    check(refused(hero("# SPDX", "\xEF\xBB\xBF# SPDX"), "heroi.fichas.toml", "", "", "BOM", 1) && refused(hero("Lia", "L\xFF"), "heroi.fichas.toml", "lia", "", "não é UTF-8") && refused(hero("Lia", "L\x01"), "heroi.fichas.toml", "lia", "", "letra de controle") &&
              refused(hero("[tomas]", "<<<<<<< HEAD\n[tomas]"), "heroi.fichas.toml", "lia", "", "briga do git"), "o que não é texto limpo é recusado");
    {
        Flaws flaws;
        const auto newer = hero("formato = 1\n\n[lia]\nnome = \"Lia\"", "formato = 2\n\n[lia]\nnome = {novo = 1}");
        check(!read(newer, flaws) && flaws.size() == 1 && flaws[0].file == "heroi.fichas.toml" && flaws[0].field == "formato" && flaws[0].line == 3 && has(flaws[0].what, "Ateliê mais novo"), "arquivo de um formato mais novo é recusado com um motivo só");
        check(!read(kind("formato = 1", "formato = 7"), flaws) && flaws.size() == 1 && flaws[0].file == "heroi.tipo.toml" && has(flaws[0].what, "Ateliê mais novo"), "também o do tipo, e as fichas dele não ganham outro defeito");
        Files many = files;
        for (int i = 0; i < 30; i++) many["heroi.fichas.toml"] += "\n[sem-" + std::to_string(i) + "]\nsorte = 1\n";
        check(!read(many, flaws) && flaws.size() == 21 && flaws.back().what == "e mais 10" && flaws[0].line < flaws[19].line, "de muitos defeitos, vêm os vinte primeiros e quantos faltam");
        Files two = hero("vida = 120", "vida = 0");
        two["item.fichas.toml"] += "\n[anel]\npeso = 1\n";
        check(!read(two, flaws) && flaws.size() == 2 && flaws[0].file == "heroi.fichas.toml" && flaws[1].file == "item.fichas.toml" && flaws[1].say().starts_with("item.fichas.toml: linha " + std::to_string(flaws[1].line) + ", anel, peso: "), "os defeitos de dois arquivos vêm juntos, cada um com o arquivo, a linha, a ficha e o campo");
    }
    // O tipo: campo sem limite, sem padrão ou que aponta para o nada.
    const int life = line_of(declared, "[campos.vida]");
    check(refused(kind("de = 1\nate = 9999", "de = 1"), "heroi.tipo.toml", "campos.vida", "ate", "falta o limite de cima: campo sem limite é recusado", life) && refused(kind("de = 1\nate = 9999", "ate = 9999"), "heroi.tipo.toml", "campos.vida", "de", "falta o limite de baixo"), "número sem limite é recusado");
    check(refused(kind("padrao = 100", ""), "heroi.tipo.toml", "campos.vida", "padrao", "falta o padrão", life) && refused(kind("padrao = 100", "padrao = 0"), "heroi.tipo.toml", "campos.vida", "padrao", "0 passa do limite, que vai de 1 a 9999", life + 5), "campo sem padrão, ou com o padrão fora do limite");
    check(refused(kind("de = 1\nate = 9999", "de = 9999\nate = 1"), "heroi.tipo.toml", "campos.vida", "ate", "é maior que de") && refused(kind("de = 1\nate", "de = 1.5\nate"), "heroi.tipo.toml", "campos.vida", "de", "é inteiro, como o campo") &&
              refused(kind("ate = 9999", "ate = 1e12"), "heroi.tipo.toml", "campos.vida", "ate", "é um número de -1000000000 a 1000000000"), "limite que não limita");
    check(refused(kind("tipo = \"inteiro\"\nde = 1", "tipo = \"moeda\"\nde = 1"), "heroi.tipo.toml", "campos.vida", "tipo", "é sim, inteiro, numero, texto, escolha, ficha ou fichas") && refused(kind("tipo = \"inteiro\"\nde = 1", "de = 1"), "heroi.tipo.toml", "campos.vida", "tipo", "falta o tipo"), "tipo de campo que não há");
    check(refused(kind("opcoes = [\"ferreira\", \"curandeiro\", \"batedora\"]\n", ""), "heroi.tipo.toml", "campos.oficio", "opcoes", "faltam as opções") && refused(kind("\"curandeiro\", \"batedora\"]", "\"ferreira\"]"), "heroi.tipo.toml", "campos.oficio", "opcoes", "sem vazio nem repetido") &&
              refused(kind("padrao = \"ferreira\"", "padrao = \"maga\""), "heroi.tipo.toml", "campos.oficio", "padrao", "não está nas opções"), "a escolha sem lista, ou com o padrão fora dela");
    check(refused(kind("ate = 40\n", ""), "heroi.tipo.toml", "campos.nome", "ate", "falta ate, quantas letras cabem") && refused(kind("ate = 40", "ate = 0"), "heroi.tipo.toml", "campos.nome", "ate", "de 1 para cima") && refused(kind("ate = 8\n", ""), "heroi.tipo.toml", "campos.habilidades", "ate", "quantas fichas cabem"), "texto e lista também têm limite");
    check(refused(kind("aponta = \"item\"", "aponta = \"arma\""), "heroi.tipo.toml", "campos.arma", "aponta", "não há o tipo arma; há habilidade, heroi, inimigo, item", line_of(declared, "aponta = \"item\"")) && refused(kind("aponta = \"item\"\n", ""), "heroi.tipo.toml", "campos.arma", "aponta", "falta aponta"), "campo que aponta para tipo que não há");
    check(refused(kind("aponta = \"item\"", "aponta = \"item\"\npadrao = \"espada-curta\""), "heroi.tipo.toml", "campos.arma", "padrao", "não vale no tipo ficha") && refused(kind("padrao = 100", "padrao = 100\nopcoes = [\"a\"]"), "heroi.tipo.toml", "campos.vida", "opcoes", "só vale no tipo escolha") &&
              refused(kind("padrao = 100", "padrao = 100\naponta = \"item\""), "heroi.tipo.toml", "campos.vida", "aponta", "só vale nos tipos ficha e fichas") && refused(kind("ate = 40", "de = 1\nate = 40"), "heroi.tipo.toml", "campos.nome", "de", "só vale em inteiro e numero"), "o que não é do tipo do campo é recusado");
    check(refused(kind("padrao = 100", "padrao = 100\nmaximo = 5"), "heroi.tipo.toml", "campos.vida", "maximo", "o campo tem nome, sobre, tipo") && refused(kind("[campos.vida]", "[campos.Vida]"), "heroi.tipo.toml", "campos.Vida", "", "a linha é [tipo] ou [campos.nome]") &&
              refused(kind("[campos.vida]", "[vida]"), "heroi.tipo.toml", "vida", "", "a linha é [tipo] ou [campos.nome]") && refused(kind("nome = \"Heróis\"\n", ""), "heroi.tipo.toml", "tipo", "nome", "falta o nome") && refused(kind("[campos.vida]", "[campos.nome]"), "heroi.tipo.toml", "campos.nome", "", "já está na linha"), "o tipo escrito errado");
    {
        Flaws flaws;
        check(read(kind("tipo = \"inteiro\"", "tipo = \"inteiro\"  # sem casas"), flaws) && read(kind("[campos.vida]", "# quanto aguenta\n[campos.vida]  # de pé"), flaws), "no arquivo do tipo, escrito à mão, o comentário vale em qualquer linha");
        Files lone = files, named = files, odd = files;
        lone.erase("item.tipo.toml"), named["Herói.tipo.toml"] = files.at("heroi.tipo.toml"), odd["heroi.toml"] = "";
        check(refused(lone, "item.fichas.toml", "", "", "não há o tipo item: falta item.tipo.toml") && refused(named, "Herói.tipo.toml", "", "", "o arquivo se chama NOME.tipo.toml") && refused(odd, "heroi.toml", "", "", "NOME.tipo.toml, e o das fichas dele, NOME.fichas.toml"), "arquivo sem tipo, ou com nome que não serve");
        Files empty = files, bare = files;
        empty["heroi.fichas.toml"] = "", bare.erase("heroi.fichas.toml"), bare.erase("inimigo.fichas.toml");
        const auto none = read(bare, flaws);
        check(refused(empty, "heroi.fichas.toml", "", "", "falta a linha [fichas]") && none && none->count("heroi") == 0 && !none->cards.contains("heroi") && none->types.contains("heroi"), "o arquivo vazio é recusado, e o tipo sem arquivo de fichas só não tem nenhuma");
        check(!Cards::load("/nao/ha/esta/pasta", flaws) && flaws.size() == 1 && has(flaws[0].what, "não consegui ler a pasta"), "pasta que não há é recusada");
    }
}

// Os comandos do editor: criar, mudar, mudar o nome e apagar, com o mesmo desfazer da cena.
static void commands(const Cards& start) {
    Editor e({}, nullptr, {}, start);
    std::vector<Cards> seen{start};
    const auto does = [&](const std::string& line) {
        const Answer a = e.run(line);
        if (!a.ok) printf("  %s\n", a.said.c_str());
        else seen.push_back(e.cards());
        return a.ok;
    };
    const auto refuses = [&](const std::string& line, std::string_view why) {
        const Cards before = e.cards();
        const Answer a = e.run(line);
        if (a.ok || a.said != why) printf("  veio: %s\n", a.said.c_str());
        return !a.ok && a.said == why && e.cards() == before;
    };
    check(does("criar_ficha tipo=\"heroi\" nome=\"rui\"") && e.cards().find("heroi", "rui") && e.cards().find("heroi", "rui")->empty() && *e.cards().value("heroi", "rui", "vida") == Value(100), "criar faz a ficha, com o padrão em cada campo");
    check(does("mudar_ficha tipo=\"heroi\" nome=\"rui\" campo=\"vida\" valor=64") && *e.cards().value("heroi", "rui", "vida") == Value(64) && e.cards().find("heroi", "lia")->at("vida") == Value(120), "mudar dá o valor ao campo dessa ficha, e só dela");
    check(does("mudar_ficha tipo=\"heroi\" nome=\"rui\" campo=\"habilidades\" valor=[\"corte\", \"mordida\"]") && does("mudar_ficha tipo=\"heroi\" nome=\"rui\" campo=\"arma\" valor=\"espada-curta\""), "também o campo que aponta para outra ficha");
    check(does("mudar_ficha tipo=\"heroi\" nome=\"rui\" campo=\"vida\"") && !e.cards().find("heroi", "rui")->contains("vida") && *e.cards().value("heroi", "rui", "vida") == Value(100), "mudar sem valor devolve o campo ao padrão");
    check(does("nomear_ficha tipo=\"habilidade\" nome=\"corte\" novo=\"talho\"") && !e.cards().find("habilidade", "corte") && e.cards().find("habilidade", "talho")->at("nome") == Value("Corte"), "mudar o nome leva a ficha inteira");
    check(e.cards().find("heroi", "lia")->at("habilidades") == Value(Value::Texts{"talho"}) && e.cards().find("heroi", "rui")->at("habilidades") == Value(Value::Texts{"talho", "mordida"}) && e.cards().find("heroi", "tomas")->at("habilidades") == Value(Value::Texts{"cura", "brasa"}), "e quem apontava para ela passa a apontar para o nome novo");
    check(does("nomear_ficha tipo=\"item\" nome=\"espada-curta\" novo=\"gladio\"") && e.cards().find("heroi", "lia")->at("arma") == Value("gladio") && e.cards().find("heroi", "tomas")->at("arma") == Value("cajado-de-cedro") && e.cards().flaws().empty(), "também no campo de uma ficha só");
    check(does("apagar_ficha tipo=\"heroi\" nome=\"rui\"") && !e.cards().find("heroi", "rui") && e.cards().count("heroi") == 2, "apagar tira a ficha");
    const size_t steps = seen.size();
    check(e.run("nomear_ficha tipo=\"heroi\" nome=\"lia\" novo=\"lia\"").ok && e.run("ver_fichas").ok && e.cards() == seen.back() && e.undo() == "apagar_ficha tipo=\"heroi\" nome=\"rui\"" && e.cards() == seen[steps - 2], "o que não muda nada não vira passo de desfazer");
    bool back = true, forth = true;
    for (size_t i = steps - 2; i-- > 0;) back = !e.undo().empty() && e.cards() == seen[i] && back;
    check(back && e.cards() == start && e.undo().empty(), "desfazer devolve as fichas idênticas, passo a passo, até o começo");
    for (size_t i = 1; i < steps; i++) forth = !e.redo().empty() && e.cards() == seen[i] && forth;
    check(forth && e.redo().empty() && e.cards().flaws().empty(), "e refazer também");

    // Recusado com o motivo, e nada muda.
    check(refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"vida\" valor=10000", "mudar_ficha: lia, vida: 10000 passa do limite, que vai de 1 a 9999"), "valor fora do limite é recusado com o motivo");
    check(refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"vida\" valor=\"muita\"", "mudar_ficha: lia, vida: é um número") && refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"vida\" valor=1.5", "mudar_ficha: lia, vida: 1.5 não é inteiro"), "tipo errado");
    check(refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"sorte\" valor=7", "mudar_ficha: lia, sorte: o tipo heroi não tem este campo; tem nome, oficio, vida, ataque, arma, habilidades"), "campo que não existe");
    check(refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"arma\" valor=\"machado\"", "mudar_ficha: lia, arma: não há a ficha machado em item") && refuses("mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"habilidades\" valor=[\"talho\", \"raio\"]", "mudar_ficha: lia, habilidades: não há a ficha raio em habilidade"), "referência a ficha que não há");
    check(refuses("mudar_ficha tipo=\"heroi\" nome=\"ninguem\" campo=\"vida\" valor=5", "mudar_ficha: nome: não há a ficha ninguem em heroi") && refuses("mudar_ficha tipo=\"vilao\" nome=\"lia\" campo=\"vida\" valor=5", "mudar_ficha: tipo: não há o tipo vilao; há habilidade, heroi, inimigo, item"), "ficha ou tipo que não há");
    check(refuses("criar_ficha tipo=\"heroi\" nome=\"lia\"", "criar_ficha: nome: já há a ficha lia em heroi") && refuses("criar_ficha tipo=\"heroi\" nome=\"Léa\"", "criar_ficha: nome: o nome da ficha tem só minúsculas sem acento, algarismos, - e _, começa por letra, tem até 80 letras e não é \"fichas\"") &&
              refuses("criar_ficha tipo=\"heroi\" nome=\"fichas\"", "criar_ficha: nome: o nome da ficha tem só minúsculas sem acento, algarismos, - e _, começa por letra, tem até 80 letras e não é \"fichas\"") && refuses("criar_ficha tipo=\"heroi\"", "criar_ficha: falta nome, o nome fixo da ficha, como \"ana\""), "nome repetido, ou que não serve");
    check(refuses("apagar_ficha tipo=\"habilidade\" nome=\"cura\"", "apagar_ficha: cura, tomas, de heroi, aponta para ela em habilidades") && refuses("apagar_ficha tipo=\"habilidade\" nome=\"mordida\"", "apagar_ficha: mordida, lobo-cinzento, de inimigo, aponta para ela em habilidades") && refuses("apagar_ficha tipo=\"item\" nome=\"gladio\"", "apagar_ficha: gladio, lia, de heroi, aponta para ela em arma") && refuses("apagar_ficha tipo=\"item\" nome=\"anel\"", "apagar_ficha: nome: não há a ficha anel em item"), "a ficha para onde outra aponta não se apaga");
    check(refuses("nomear_ficha tipo=\"heroi\" nome=\"lia\" novo=\"tomas\"", "nomear_ficha: novo: já há a ficha tomas em heroi") && refuses("nomear_ficha tipo=\"heroi\" nome=\"lia\" novo=\"Lia\"", "nomear_ficha: novo: o nome da ficha tem só minúsculas sem acento, algarismos, - e _, começa por letra, tem até 80 letras e não é \"fichas\""), "nome novo repetido, ou que não serve");
    // Vários de uma vez valem todos ou nenhum, e a cena e as fichas se desfazem no mesmo passo.
    const Cards before = e.cards();
    check(refuses("ver_fichas nome=\"lia\"", "ver_fichas: nome: diga também o tipo") && !e.run(std::vector<std::string>{"criar_ficha tipo=\"item\" nome=\"anel\"", "mudar_ficha tipo=\"item\" nome=\"anel\" campo=\"preco\" valor=-1"}).ok && e.cards() == before, "de vários comandos juntos, se um é recusado nenhum vale");
    const Answer both = e.run(std::vector<std::string>{"criar nome=\"Baú\" numero=\"bau\"", "criar_ficha tipo=\"item\" nome=\"anel\"", "mudar_ficha tipo=\"item\" nome=\"anel\" campo=\"preco\" valor=300", "mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"arma\" valor=\"anel\""});
    check(both.ok && e.scene().pieces.contains("bau") && e.cards().find("heroi", "lia")->at("arma") == Value("anel") && !e.undo().empty() && e.cards() == before && e.scene().pieces.empty(), "a cena e as fichas mudam juntas, e um desfazer tira tudo");
    // Ver, sem mudar nada: é por aqui que um agente lê as fichas.
    const Answer all = e.run("ver_fichas"), one = e.run("ver_fichas tipo=\"heroi\""), card = e.run("ver_fichas tipo=\"heroi\" nome=\"tomas\"");
    check(all.ok && has(all.said, "heroi: \"Heróis\", 2 fichas\n") && has(all.said, "  vida: inteiro, de 1 a 9999; padrão 100\n") && has(all.said, "  arma: ficha de item, ou \"\" para nenhuma\n") && has(all.said, "  forca: numero, de 0 a 10; padrão 1. por quanto multiplica"), "ver_fichas mostra os tipos, com o limite e o padrão de cada campo");
    check(one.ok && one.said.starts_with("heroi: \"Heróis\", 2 fichas\n") && one.said.ends_with(e.cards().write("heroi")) && !has(one.said, "Inimigos"), "com o tipo, mostra as fichas dele como estão no arquivo");
    check(card.ok && card.said == "[tomas]\nnome = \"Tomás\"\noficio = \"curandeiro\"\nvida = 80\nataque = 10  # o padrão\narma = \"cajado-de-cedro\"\nhabilidades = [\"cura\", \"brasa\"]\n", "com o nome, mostra uma ficha com todos os campos, também os que ela não diz");
    const Answer last = e.run("ver_fichas tipo=\"heroi\" desde=\"tomas\""), types = e.run("ver_fichas desde=\"inimigo\"");
    check(last.ok && last.said.starts_with("[tomas]\n") && one.said.ends_with(last.said) && types.ok && types.said.starts_with("inimigo: ") && all.said.ends_with(types.said) && has(types.said, "\nitem: "), "com desde, o texto começa dali");
    check(refuses("ver_fichas tipo=\"heroi\" desde=\"rui\"", "ver_fichas: desde: não há a ficha rui em heroi") && refuses("ver_fichas desde=\"vilao\"", "ver_fichas: desde: não há o tipo vilao; há habilidade, heroi, inimigo, item") &&
              refuses("ver_fichas tipo=\"heroi\" nome=\"lia\" desde=\"lia\"", "ver_fichas: desde: não vale com nome, que já diz qual é a ficha"), "e desde de quem não há, ou junto de nome, é recusado com o motivo");
    Editor bare;
    check(bare.run("ver_fichas").said.starts_with("nenhum tipo de ficha foi declarado") && bare.run("criar_ficha tipo=\"heroi\" nome=\"lia\"").said == "criar_ficha: tipo: não há o tipo heroi: nenhum tipo de ficha foi declarado" && bare.cards() == Cards{}, "sem tipo declarado, os comandos dizem isso");
    // Um comando do jogo que mexe nas fichas por conta própria passa pela mesma conferência.
    e.teach(Command{"enfraquecer", "Tira vida de um herói.", {{"nome", "o herói", Rule::Text, 0, 80}}, [](Change& c, const Arguments& a) { c.card("heroi", *a.at("nome").as<std::string>()).insert_or_assign("vida", -5); return std::string(); }});
    check(refuses("enfraquecer nome=\"lia\"", "enfraquecer: lia, vida: -5 passa do limite, que vai de 1 a 9999") && refuses("enfraquecer nome=\"Ninguém\"", "enfraquecer: Ninguém, o nome da ficha tem só minúsculas sem acento, algarismos, - e _, começa por letra, tem até 80 letras e não é \"fichas\""), "o comando do jogo não deixa passar ficha com defeito");
}

// Cem comandos sorteados: as fichas continuam certas a cada um, e desfazer tudo volta ao começo.
static void hundred(const Files& sample, const Cards& start, unsigned seed) {
    std::mt19937 dice(seed);
    const auto roll = [&](int n) { return int(dice() % unsigned(n)); };
    Editor e({}, nullptr, {}, start);
    const std::vector<std::string> types{"heroi", "item", "habilidade", "inimigo"};
    const auto some = [&](const std::string& type) -> std::string {
        const auto table = e.cards().cards.find(type);
        if (table == e.cards().cards.end()) return "nada";
        return std::next(table->second.begin(), roll(int(table->second.size())))->first;
    };
    int changed = 0;
    for (int tries = 0; changed < 100 && tries < 5000; tries++) {
        const std::string type = types[size_t(roll(4))], name = some(type);
        const Cards before = e.cards();
        Answer a;
        switch (roll(8)) {
        case 0: case 1: a = e.run("criar_ficha", {{"tipo", type}, {"nome", "nova-" + std::to_string(roll(30))}}); break;
        case 2: a = e.run("apagar_ficha", {{"tipo", type}, {"nome", name}}); break;
        case 3: a = e.run("nomear_ficha", {{"tipo", type}, {"nome", name}, {"novo", "outra-" + std::to_string(roll(30))}}); break;
        case 4: a = e.run("mudar_ficha", {{"tipo", type}, {"nome", name}, {"campo", "nome"}, {"valor", "Nome " + std::to_string(roll(99))}}); break;
        case 5: a = e.run("mudar_ficha", {{"tipo", roll(2) ? "heroi" : "inimigo"}, {"nome", some(roll(2) ? "heroi" : "inimigo")}, {"campo", "vida"}, {"valor", roll(12000)}}); break;
        case 6: a = e.run("mudar_ficha", {{"tipo", "heroi"}, {"nome", some("heroi")}, {"campo", "arma"}, {"valor", roll(3) ? some("item") : ""}}); break;
        case 7: a = e.run("mudar_ficha", {{"tipo", "inimigo"}, {"nome", some("inimigo")}, {"campo", "habilidades"}, {"valor", Value::Texts{some("habilidade"), some("habilidade")}}}); break;
        }
        if (!a.ok) { if (!(e.cards() == before)) check(false, "recusado, e mudou: " + a.said); continue; }
        changed += !(e.cards() == before);
        if (!e.cards().flaws().empty()) check(false, "um comando deixou passar um defeito: " + e.cards().flaws()[0].say());
    }
    Flaws flaws;
    Files written = sample;
    for (const auto& [id, type] : e.cards().types) written[id + Cards::CardsFile] = e.cards().write(id);
    const Cards end = e.cards();
    const auto again = read(written, flaws);
    check(changed == 100, "cem comandos que mudam as fichas");
    check(again && *again == end && end.types == start.types, "o texto gravado, lido de novo, dá as mesmas fichas" + (flaws.empty() ? "" : ": " + flaws[0].say()));
    int undone = 0;
    while (!e.undo().empty()) undone++;
    check(undone == 100 && e.cards() == start, "desfeitos os cem, as fichas são as do começo");
    while (!e.redo().empty()) {}
    check(e.cards() == end, "e refeitos, as do fim");
}

static size_t resident() {                                  // a memória que o programa ocupa agora, em bytes
    std::ifstream in("/proc/self/statm");
    size_t all = 0, now = 0;
    in >> all >> now;
    return now * size_t(sysconf(_SC_PAGESIZE));
}
// O teto: duas mil fichas de cada um dos quatro tipos, juntas, com uma apontando para a outra.
static void ceiling(const Files& files) {
    constexpr int Each = 2000;
    constexpr double MostSeconds = 0.5, MostMemory = 64 << 20;  // o teto que docs/fichas.md promete
    const fs::path folder = fs::temp_directory_path() / ("atelie-fichas-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    const auto put = [&](const std::string& name, const std::string& text) { std::ofstream(folder / name, std::ios::binary) << text; };
    const auto id = [](const char* kind, int i) { char b[40]; snprintf(b, sizeof b, "%s-%04d", kind, i); return std::string(b); };
    std::string skills = "[fichas]\nformato = 1\n", items = skills, heroes = skills, enemies = skills;
    for (int i = 0; i < Each; i++) {
        const std::string n = std::to_string(i);
        skills += "\n[" + id("golpe", i) + "]\nnome = \"Golpe " + n + "\"\ncusto = " + std::to_string(i % 1000) + "\nforca = " + Value(1 + i % 7 * .25).write() + "\nalvo = \"" + (i % 2 ? "um aliado" : "todos os inimigos") + "\"\n";
        items += "\n[" + id("coisa", i) + "]\nnome = \"Coisa " + n + "\"\npreco = " + std::to_string(i * 7) + "\ngasta = " + (i % 3 ? "true" : "false") + "\nusa = \"" + id("golpe", (i * 13) % Each) + "\"\n";
        heroes += "\n[" + id("gente", i) + "]\nnome = \"Gente " + n + "\"\noficio = \"batedora\"\nvida = " + std::to_string(1 + i) + "\nataque = " + std::to_string(i % 1000) + "\narma = \"" + id("coisa", (i * 31) % Each) + "\"\nhabilidades = [\"" + id("golpe", i) + "\", \"" +
                  id("golpe", (i + 1) % Each) + "\", \"" + id("golpe", (i * 3) % Each) + "\"]\n";
        enemies += "\n[" + id("bicho", i) + "]\nnome = \"Bicho " + n + "\"\nvida = " + std::to_string(10 + i) + "\nataque = " + std::to_string(i % 1000) + "\nvoa = " + (i % 5 ? "false" : "true") + "\nhabilidades = [\"" + id("golpe", (i * 5) % Each) + "\"]\ndeixa = \"" +
                   id("coisa", (i * 11) % Each) + "\"\nchance = " + Value(i % 100 / 100.).write() + "\n";
    }
    for (const char* type : {"habilidade", "item", "heroi", "inimigo"}) put(std::string(type) + Cards::TypeFile, files.at(std::string(type) + Cards::TypeFile));
    put("habilidade.fichas.toml", skills), put("item.fichas.toml", items), put("heroi.fichas.toml", heroes), put("inimigo.fichas.toml", enemies);
    const size_t bytes = skills.size() + items.size() + heroes.size() + enemies.size();

    Flaws flaws;
    double best = 1e9;
    size_t memory = 0;
    std::optional<Cards> cards;
    for (int turn = 0; turn < 5; turn++) {                  // a melhor de cinco: o teto é do programa, e não de quem mais está usando a máquina
        cards.reset();
        const size_t before = resident();
        const auto start = std::chrono::steady_clock::now();
        cards = Cards::load(folder.string(), flaws);
        best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
        memory = std::max(memory, resident() - std::min(resident(), before));
    }
    for (const Flaw& f : flaws) printf("  %s\n", f.say().c_str());
    printf("oito mil fichas, %.1f MB de texto: abrem em %.1f ms e ocupam %.1f MB\n", double(bytes) / (1 << 20), best * 1000, double(memory) / (1 << 20));
    check(cards && cards->count("heroi") == Each && cards->count("item") == Each && cards->count("habilidade") == Each && cards->count("inimigo") == Each, "duas mil fichas de cada um dos quatro tipos abrem juntas");
    check(best < MostSeconds && double(memory) < MostMemory, "dentro do teto de meio segundo e 64 MB");
    if (!cards) return;
    check(*cards->value("heroi", "gente-1999", "arma") == Value(id("coisa", 1999 * 31 % Each)) && cards->pointed("habilidade", "golpe-0007").starts_with("gente-"), "e cada uma aponta para a que devia");

    // Editar no meio de oito mil não confere as oito mil a cada comando, e gravar só mexe no arquivo que mudou.
    Editor e({}, nullptr, {}, *cards);
    auto start = std::chrono::steady_clock::now();
    bool ok = true;
    for (int i = 0; i < 1000; i++) ok = e.run("mudar_ficha", {{"tipo", "heroi"}, {"nome", id("gente", i * 2)}, {"campo", "vida"}, {"valor", 5000 + i}}).ok && ok;
    const double edits = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    start = std::chrono::steady_clock::now();
    const bool renamed = e.run("nomear_ficha", {{"tipo", "habilidade"}, {"nome", "golpe-0007"}, {"novo", "golpe-novo"}}).ok && !e.run("apagar_ficha", {{"tipo", "habilidade"}, {"nome", "golpe-novo"}}).ok;
    const double rename = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    printf("mil mudanças em oito mil fichas: %.1f ms; mudar um nome para o qual muitas apontam, e tentar apagá-lo: %.1f ms\n", edits, rename);
    check(ok && edits < 1000 && renamed && rename < 500 && e.cards().flaws().empty(), "mudar, mudar o nome e apagar continuam rápidos com oito mil");
    const auto stamp = [&](const char* name) { return fs::last_write_time(folder / name); };
    const auto items_before = stamp("item.fichas.toml"), heroes_before = stamp("heroi.fichas.toml");
    check(e.undo() == "nomear_ficha" && e.cards().save(folder.string(), flaws) && flaws.empty(), "as fichas mudadas se gravam");
    const auto again = Cards::load(folder.string(), flaws);
    check(again && *again == e.cards() && *again->value("heroi", "gente-0002", "vida") == Value(5001) && stamp("item.fichas.toml") == items_before && stamp("heroi.fichas.toml") != heroes_before, "lidas de novo são as mesmas, e o arquivo que não mudou não foi tocado");
    Cards bad = e.cards();
    bad.cards["heroi"]["gente-0000"].insert_or_assign("vida", 0);
    const auto kept = load_file((folder / "heroi.fichas.toml").string());
    check(!bad.save(folder.string(), flaws) && flaws.size() == 1 && flaws[0].say() == "heroi.fichas.toml: gente-0000, vida: 0 passa do limite, que vai de 1 a 9999" && load_file((folder / "heroi.fichas.toml").string()) == kept, "fichas com defeito não se gravam, e o arquivo de antes fica");
    fs::remove_all(folder);

    // Ver as duas mil vem em partes, cada uma no teto, e juntas são o texto inteiro.
    std::string joined, from;
    int parts = 0;
    bool fits = true;
    do {
        const Answer a = e.run("ver_fichas", from.empty() ? Arguments{{"tipo", "heroi"}} : Arguments{{"tipo", "heroi"}, {"desde", from}});
        const size_t note = a.said.rfind("# cortado: ficaram de fora "), next = a.said.find("desde=\"", std::min(note, a.said.size()));
        fits = fits && a.ok && a.said.size() <= MostShown && (note == a.said.npos || a.said.size() > MostShown - 1000) && (from.empty() || a.said.starts_with("[" + from + "]\n"));
        joined += a.said.substr(0, note), from = next == a.said.npos ? "" : a.said.substr(next + 7, a.said.size() - next - 9), parts++;
    } while (!from.empty() && parts < 100);
    check(fits && parts > 3 && parts < 100 && joined.starts_with("heroi: \"Heróis\", 2000 fichas\n") && joined.ends_with("\n\n" + e.cards().write("heroi")), "ver_fichas mostra as duas mil em " + std::to_string(parts) + " partes, que juntas são o arquivo inteiro");
}

// O que outro caminho escreveu no disco não se perde: o tipo que não mudou aqui não é gravado, e o que mudou dos dois lados é recusado.
static void outside(const Files& files) {
    const fs::path folder = fs::temp_directory_path() / ("atelie-fichas-por-fora-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    const auto put = [&](const std::string& name, const std::string& text) { std::ofstream(folder / name, std::ios::binary) << text; };
    const auto text = [&](const char* name) { const auto b = load_file((folder / name).string()); return std::string(b.begin(), b.end()); };
    for (const auto& [name, t] : files) put(name, t);
    Flaws flaws;
    Editor e({}, nullptr, {}, *Cards::load(folder.string(), flaws));
    const auto life = [&](int v) { return e.run("mudar_ficha", {{"tipo", "heroi"}, {"nome", "lia"}, {"campo", "vida"}, {"valor", v}}).ok; };
    const auto saves = [&] { return e.cards().save(folder.string(), flaws) && flaws.empty(); };
    const auto refuses = [&](const std::string& why) {
        const bool refused = !e.cards().save(folder.string(), flaws) && flaws.size() == 1 && flaws[0].say().starts_with(why);
        if (!refused) printf("  veio: %s\n", flaws.empty() ? "gravado" : flaws[0].say().c_str());
        return refused;
    };
    const std::string items = "# de outra mão\n" + files.at("item.fichas.toml") + "\n\n[anel]\n", heroes = "# de outra mão\n" + files.at("heroi.fichas.toml");
    put("item.fichas.toml", items);
    check(life(90) && saves() && text("item.fichas.toml") == items && has(text("heroi.fichas.toml"), "vida = 90"), "o arquivo de outro tipo, mudado por fora, continua como está");
    check(life(91) && saves() && has(text("heroi.fichas.toml"), "vida = 91"), "e o que foi gravado daqui não conta como mudado por fora");

    put("heroi.fichas.toml", heroes);
    check(life(92) && refuses("heroi.fichas.toml: mudou por fora, e nada foi gravado") && text("heroi.fichas.toml") == heroes, "o do mesmo tipo, mudado por fora, é recusado e fica intacto");
    check(e.run("criar_ficha tipo=\"inimigo\" nome=\"sapo\"").ok && refuses("heroi.fichas.toml: mudou") && text("inimigo.fichas.toml") == files.at("inimigo.fichas.toml"), "com um recusado, nenhum é gravado");
    check(!e.undo().empty() && !e.undo().empty() && saves() && text("heroi.fichas.toml") == heroes, "desfeita a mudança daqui, não há o que gravar, e a de fora fica");
    fs::remove(folder / "heroi.fichas.toml");
    check(life(93) && refuses("heroi.fichas.toml: sumiu por fora, e nada foi gravado") && !fs::exists(folder / "heroi.fichas.toml"), "o arquivo que sumiu não volta calado");
    put("heroi.fichas.toml", e.cards().write("heroi"));
    check(saves() && life(94) && saves() && has(text("heroi.fichas.toml"), "vida = 94"), "se o de fora é igual ao que se ia gravar, não há briga");

    fs::remove(folder / "heroi.fichas.toml"), fs::create_symlink("/proc/self/mem", folder / "heroi.fichas.toml");  // existe, e nem o administrador o lê do começo
    check(!Cards::load(folder.string(), flaws) && flaws.size() == 1 && flaws[0].say() == "heroi.fichas.toml: existe, mas não consegui ler", "o arquivo que não se consegue ler é dito assim, e não como vazio" + (flaws.empty() ? "" : ": " + flaws[0].say()));
    check(life(95) && refuses("heroi.fichas.toml: existe, mas não consegui ler: nada foi gravado") && fs::is_symlink(folder / "heroi.fichas.toml"), "nem é gravado por cima");
    for (const char* name : {"heroi.fichas.toml", "inimigo.fichas.toml"}) fs::remove(folder / name);
    put("item.fichas.toml", files.at("item.fichas.toml"));
    e = Editor({}, nullptr, {}, *Cards::load(folder.string(), flaws));
    put("heroi.fichas.toml", heroes);
    check(e.run("criar_ficha tipo=\"heroi\" nome=\"rui\"").ok && refuses("heroi.fichas.toml: apareceu por fora, e nada foi gravado") && text("heroi.fichas.toml") == heroes, "o arquivo que apareceu por fora é recusado e fica intacto");
    fs::remove(folder / "heroi.fichas.toml");
    check(saves() && has(text("heroi.fichas.toml"), "[rui]") && !fs::exists(folder / "inimigo.fichas.toml"), "o tipo sem arquivo ganha um ao ter ficha, e o vazio continua sem");
    fs::remove_all(folder);
}

// O programa de linha de comando, e o guia.
static void tool(const std::string& folder, const std::string& program, const Files& files) {
    const fs::path copy = fs::temp_directory_path() / ("atelie-fichas-programa-" + std::to_string(std::random_device{}()));
    fs::create_directories(copy);
    for (const auto& [name, text] : files) std::ofstream(copy / name, std::ios::binary) << text;
    const auto run = [&](const std::string& with) { return WEXITSTATUS(std::system(("'" + program + "' " + with + " > '" + (copy / "saida").string() + "' 2>&1").c_str())); };
    const auto said = [&] { const auto b = load_file((copy / "saida").string()); return std::string(b.begin(), b.end()); };
    const auto text = [&](const char* name) { const auto b = load_file((copy / name).string()); return std::string(b.begin(), b.end()); };
    check(run("'" + folder + "'") == 0 && has(said(), "heroi: certo, \"Heróis\", 6 campos, 2 fichas\n") && has(said(), "item: certo, \"Itens\", 4 campos, 3 fichas\n"), "o programa confere a pasta e diz o que entendeu: " + said());
    check(run("--fazer '" + copy.string() + "' 'mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"vida\" valor=99999'") == 1 && has(said(), "nada mudou: mudar_ficha: lia, vida: 99999 passa do limite") && text("heroi.fichas.toml") == files.at("heroi.fichas.toml"), "um comando recusado deixa os arquivos como estavam: " + said());
    check(run("--fazer '" + copy.string() + "' 'criar_ficha tipo=\"item\" nome=\"anel\"' 'mudar_ficha tipo=\"heroi\" nome=\"lia\" campo=\"arma\" valor=\"anel\"'") == 0 && has(text("item.fichas.toml"), "\n[anel]\n") && has(text("heroi.fichas.toml"), "arma = \"anel\"") &&
              text("inimigo.fichas.toml") == files.at("inimigo.fichas.toml"), "o programa faz comandos na pasta e grava: " + said());
    std::ofstream(copy / "heroi.fichas.toml", std::ios::binary) << "# SPDX-License-Identifier: MIT\n[fichas]\nformato = 1\n[tomas]\nvida = 80\n   nome = \"Tomás\"\n\n\n[lia]\n";
    check(run("--arrumar '" + copy.string() + "'") == 0 && text("heroi.fichas.toml") == "# SPDX-License-Identifier: MIT\n[fichas]\nformato = 1\n\n[lia]\n\n[tomas]\nnome = \"Tomás\"\nvida = 80\n", "arrumar grava as fichas em ordem de nome, e os campos na ordem do tipo");
    std::ofstream(copy / "heroi.fichas.toml", std::ios::binary | std::ios::app) << "\n[rui]\nvida = 0\n";
    check(run("'" + copy.string() + "'") == 1 && has(said(), ": heroi.fichas.toml: linha 12, rui, vida: 0 passa do limite, que vai de 1 a 9999\n") && run("") == 2 && run("--outra") == 2 && run("--fazer '" + copy.string() + "'") == 2, "com defeito, diz o arquivo e a linha e sai com 1; chamado errado, sai com 2: " + said());
    fs::remove_all(copy);

    const auto guide = load_file(folder + "/../../../docs/fichas.md");
    const std::string page(guide.begin(), guide.end());
    for (const char* kind : {"sim", "inteiro", "numero", "texto", "escolha", "ficha", "fichas"}) check(has(page, "| `" + std::string(kind) + "` |"), "o guia conta o tipo de campo " + std::string(kind));
    for (const char* command : {"criar_ficha", "apagar_ficha", "mudar_ficha", "nomear_ficha", "ver_fichas"}) check(has(page, "`" + std::string(command) + "`"), "e o comando " + std::string(command));
    const std::string &declared = files.at("heroi.tipo.toml"), &written = files.at("heroi.fichas.toml");
    check(has(page, declared.substr(declared.find("[tipo]"))) && has(page, written.substr(written.find("[fichas]"))), "o exemplo do guia é o que este teste lê");
    check(has(page, "meio segundo") && has(page, "64 MB"), "e o guia diz o teto que este teste confere");
}

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const std::string folder = argv[1];
    const Files files = sample_files(folder);
    const Cards cards = sample(folder, files);
    if (cards.types.empty()) return 1;
    refusals(files), commands(cards);
    for (unsigned seed = 1; seed <= 10; seed++) hundred(files, cards, seed);
    ceiling(files), outside(files), tool(folder, argv[2], files);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
