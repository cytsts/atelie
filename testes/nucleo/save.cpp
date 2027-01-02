// SPDX-License-Identifier: MIT
// A partida guardada: volta igual, converte o formato antigo, acusa o arquivo estragado ou cortado e nunca perde a partida de antes.
#include <sys/resource.h>

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <random>

#include "atelie/image.h"
#include "atelie/save.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string slurp(const std::string& file) { const auto b = load_file(file); return {b.begin(), b.end()}; }
static void spill(const std::string& file, std::string_view text) { if (!save_file(file, text.data(), text.size())) check(false, "o teste não gravou " + file); }
static bool has(const std::string& text, std::string_view part) { return text.find(part) != text.npos; }

// A soma feita aqui, bit a bit e sem tabela: se o código e o guia não falarem da mesma CRC-32, aparece.
static uint32_t crc(std::string_view text) {
    uint32_t c = ~0u;
    for (const char b : text) { c ^= uint8_t(b); for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1; }
    return ~c;
}
static std::string sealed(const std::string& rest) {
    char b[32];
    snprintf(b, sizeof b, "soma = \"%08x\"\n", crc(rest));
    return b + rest;
}
static Piece sample(const char* name = "Antes do chefe") {  // a mesma de partida-1.toml e partida-2.toml
    return {name, "", "", {{"chefe.vencido", false}, {"fase.nome", "Torre do relógio"}, {"heroi.habilidades", Value::Texts{"pulo duplo", "gancho"}}, {"heroi.moedas", 128}, {"heroi.vida", 2.5},
                           {"lugar.em", Vec3{12, -3.5f, 0}}, {"portas.abertas", Value::Texts{"torre-1", "torre-2"}}}};
}

static void text() {
    std::string why;
    int format = 0;
    const Piece game = sample();
    const std::string file = write_game(game);
    check(crc("123456789") == 0xCBF43926 && file == sealed(file.substr(file.find('\n') + 1)), "a primeira linha é a CRC-32 de todas as outras");
    auto back = read_game(file, why, &format);
    check(back && *back == game && format == 2 && why.empty(), "a partida volta igual, e diz que está no formato 2");
    const Piece odd{"Aspas \" e barra \\", "", "linha 1\nlinha 2\tfim \x01 \x7F \r", {{"a.acento", "ação # não é comentário = nem campo"}, {"a.colchete", Value::Texts{"[dados]", "soma = \"0\"", ""}},
        {"a.grande", 1.7976931348623157e308}, {"a.lista", Value::Numbers{0.1, -0.0, 1e21, -1e-300, 5e-324}}, {"a.nao", false}, {"a.texto", ""}, {"a.vazia", Value::Numbers{}}}};
    back = read_game(write_game(odd), why);
    check(back && *back == odd, "aspas, quebras de linha, letras de controle e os sinais do próprio formato voltam iguais");
    back = read_game(write_game({}), why);
    check(back && *back == Piece{}, "a partida vazia também");

    const auto flaw = [](const char* field, Value value) { Piece p = sample(); p.fields.insert_or_assign(field, std::move(value)); return game_flaw(p); };
    check(game_flaw(game).empty() && game_flaw(odd).empty(), "partida boa não tem defeito");
    check(has(flaw("heroi.vida", std::nan("")), "heroi.vida: não é um número") && has(flaw("heroi.vida", Value::Numbers{1, HUGE_VAL}), "heroi.vida: há na lista"), "número sem fim não se grava");
    check(has(flaw("heroi.nome", "\xFF"), "UTF-8") && has(flaw("heroi.nome", Value::Texts{"a", "\xC3"}), "UTF-8") && has(game_flaw({"\xFF"}), "nome: ") && has(game_flaw({"", "", "\xFF"}), "nota: "), "nem texto que não é UTF-8");
    for (const char* field : {"vida", "Heroi.vida", "heroi.vida.agora", "heroi vida", "nome", ""}) check(has(flaw(field, 1), "parte.campo"), std::string("o campo se escreve parte.campo, e não ") + field);
    check(has(game_flaw({"", "mundo"}), "não tem pai"), "a partida não tem pai");
}

static void converts(const std::string& folder) {
    std::string why;
    int format = 0;
    const std::string one = slurp(folder + "/partida-1.toml"), two = slurp(folder + "/partida-2.toml");
    const auto old = read_game(one, why, &format);
    check(old && format == 1 && *old == sample(), "a partida do formato 1 é lida, e diz que era do 1");
    check(old && write_game(*old) == two, "convertida, sai igual, byte a byte, à do formato 2");
    const auto now = read_game(two, why, &format);
    check(now && format == 2 && *now == sample(), "que dá a mesma partida");
    // O formato 1 tinha o nome e os campos juntos, sem partes, sem nota e sem soma.
    const std::pair<const char*, const char*> wrong[] = {
        {"formato = 1\n[dados]\nheroi.vida = 1\n", "linha 2: não conheço a parte [dados]"}, {"formato = 1\nnome = \"A\"\nnota = \"B\"\n", "linha 3: não conheço o campo nota"},
        {"formato = 1\nnome = 3\n", "linha 2: nome: é um \"texto\""}, {"formato = 1\nvida = 3\n", "não conheço o campo vida"}, {"formato = 1\nheroi.vida = 1\nheroi.vida = 1\n", "linha 3: o campo heroi.vida está duas vezes"},
        {"formato = 1\nheroi.vida = [1, 2\n", "linha 2: heroi.vida: falta o ] da lista"}, {"formato = 1\nheroi.vida\n", "linha 2: não entendi a linha"}};
    for (const auto& [text, say] : wrong) {
        const bool refused = !read_game(text, why) && has(why, say);  // antes de montar a mensagem, que mostra o motivo deste caso, e não o do anterior
        check(refused, std::string("no formato 1, recusa dizendo: ") + say + "; disse: " + why);
    }
    check(!read_game(sealed(one), why) && has(why, "não tinha soma"), "formato 1 com soma não existe");
    check(read_game("formato = 1\nnome = \"A\"\n# solto\n\nheroi.vida = 1\n", why) && read_game("formato = 1\n", why), "linha vazia e comentário passam");

    const std::string guide = slurp(folder + "/../../docs/salvar.md");
    check(has(guide, "```toml\n" + two + "```") && has(guide, "```toml\n" + one + "```"), "o guia mostra os dois formatos como eles são");
}

static void refusals(const std::string& folder) {
    std::string why;
    int format = 0;
    const std::string two = slurp(folder + "/partida-2.toml");
    const std::pair<std::string, const char*> wrong[] = {
        {"", "não é uma partida"}, {"lixo", "não é uma partida"}, {"formato = 2\n[partida]\n[dados]\n", "falta a soma"}, {"soma = ", "a soma não bate"}, {two.substr(0, two.find('\n')), "a soma não bate"},
        {"soma = \"00000000\"\n" + two.substr(two.find('\n') + 1), "a soma não bate"}, {two + "\n", "a soma não bate"}, {sealed("formato = 2"), "linha 2: falta o formato"}, {sealed("formato = x\n"), "falta o formato"},
        {sealed("formato = 0\n"), "falta o formato"}, {sealed("formato = 2 \n"), "falta o formato"}, {sealed("formato = 99999999999999999999\n"), "falta o formato"}, {sealed(""), "falta o formato"},
        {sealed("formato = 2\n[partida]\n[outra]\n"), "linha 4: não conheço a parte [outra]"}, {sealed("formato = 2\n[dados]\n[dados]\n"), "linha 4: não conheço a parte [dados], ou ela está duas vezes"},
        {sealed("formato = 2\n[dados]\nheroi.vida = 1\nheroi.vida = 2\n"), "linha 5: o campo heroi.vida está duas vezes"}, {sealed("formato = 2\n[dados]\nheroi.vida = \n"), "linha 4: heroi.vida: não entendi o valor"},
        {sealed("formato = 2\n[dados]\nheroi.vida = 1 2\n"), "sobrou algo depois do valor"}, {sealed("formato = 2\n[dados]\nheroi.vida = 1 # um\n"), "sobrou algo depois do valor"},
        {sealed("formato = 2\n[dados]\nheroi.vida=1\n"), "não entendi a linha"}, {sealed("formato = 2\n[partida]\nnome = 3\n"), "nome: é um \"texto\""}, {sealed("formato = 2\n[partida]\nnota = [\"a\"]\n"), "nota: é um \"texto\""},
        {sealed("formato = 2\n[partida]\nheroi.vida = 3\n"), "não conheço o campo heroi.vida"}, {sealed("formato = 2\nheroi.vida = 3\n"), "linha 3: não conheço o campo heroi.vida"},
        {sealed("formato = 2\n[dados]\nnome = \"A\"\n"), "não conheço o campo nome"}, {sealed("formato = 2\n[dados]\nheroi.nome = \"\xFF\"\n"), "heroi.nome: o texto não é UTF-8"},
        {sealed("formato = 2\n[dados]\nheroi.vida = 1e999\n"), "não entendi o valor"}, {sealed("formato = 2\r\n[dados]\r\n"), "falta o formato"}};
    for (const auto& [text, say] : wrong) {
        const bool refused = !read_game(text, why) && has(why, say);  // antes de montar a mensagem, como em `converts`
        check(refused, std::string("recusa dizendo: ") + say + "; disse: " + why);
    }
    check(!read_game(sealed("formato = 3\n<partida nome='de um jeito que ainda não existe'/>\n"), why, &format) && format == 3 && has(why, "mais novo do que este, que lê até o formato 2"), "partida de um Ateliê mais novo é recusada pelo motivo certo, e não como estragada");
    check(read_game(sealed("formato = 2\n"), why) && read_game(sealed("formato = 2\n\n# solto\n[dados]\n[partida]\n"), why), "o que falta fica vazio, e a ordem das partes não importa");
}

static void slots(const std::string& folder, const fs::path& tmp) {
    std::string why;
    Saves saves((tmp / "perfil" / "partidas").string());    // a pasta ainda não existe
    check(saves.list().empty() && saves.load(1).state == Saved::Empty && !saves.load(1) && has(saves.load(1).why, "não há partida"), "pasta que não existe é pasta sem partida");
    const Piece a = sample("Primeira"), b = sample("Segunda"), c = sample("Sozinha");
    check(saves.save(2, b, why) && saves.save(1, a, why) && saves.save(Saves::Auto, c, why) && why.empty(), "grava em vários espaços, e cria a pasta");
    const auto all = saves.list();
    check(all.size() == 3 && all[0].slot == Saves::Auto && all[0].game == c && all[1].slot == 1 && all[1].game.name == "Primeira" && all[2].slot == 2 && all[2].game == b, "a lista traz cada espaço com o nome e os dados, o automático primeiro");
    check(all.size() == 3 && all[2].state == Saved::Good && all[2] && all[2].format == 2 && all[2].why.empty(), "e diz que estão inteiros");
    check(saves.path(Saves::Auto).ends_with("/partidas/automatico.partida.toml") && saves.path(7).ends_with("/partidas/espaco-7.partida.toml") && Saves("").path(7) == "espaco-7.partida.toml", "cada espaço é um arquivo na pasta que veio de fora");
    check(saves.load(1).game == a && saves.load(1).game.number("heroi.moedas") == 128 && saves.load(3).state == Saved::Empty, "carrega o espaço pedido, e o vazio é vazio");
    for (const int slot : {-1, Saves::Last + 1}) check(!saves.save(slot, a, why) && has(why, "os espaços vão de 0") && !saves.load(slot) && !saves.erase(slot), "não há espaço " + std::to_string(slot));
    check(saves.save(Saves::Last, a, why) && saves.list().size() == 4 && saves.erase(Saves::Last), "o último espaço é o " + std::to_string(Saves::Last));

    Piece bad = a;
    bad.fields.insert_or_assign("heroi.vida", std::nan(""));
    check(!saves.save(1, bad, why) && has(why, "heroi.vida") && saves.load(1).game == a && !fs::exists(saves.path(1) + ".antes"), "partida que não se pode gravar é recusada com o motivo, e a do espaço fica como estava");
    check(saves.erase(2) && saves.list().size() == 2 && saves.load(2).state == Saved::Empty && saves.load(1).game == a, "apagar tira só aquele espaço");
    check(saves.save(1, b, why) && saves.erase(1) && !fs::exists(saves.path(1)) && !fs::exists(saves.path(1) + ".antes") && saves.erase(1), "e leva a cópia de segurança junto");
    // A cópia de segurança que não sai: uma pasta com algo dentro, no lugar dela. Se a partida saísse antes, parar aqui deixaria a de antes no lugar da apagada.
    check(saves.save(1, a, why) && saves.save(1, b, why) && fs::remove(saves.path(1) + ".antes") && fs::create_directories(saves.path(1) + ".antes/presa"), "o teste pôs uma pasta no lugar da cópia de segurança");
    check(!saves.erase(1) && saves.load(1).state == Saved::Good && saves.load(1).game == b, "apagar começa pela cópia de segurança: se ela não sai, a partida fica inteira");
    fs::remove_all(saves.path(1) + ".antes");
    check(saves.erase(1) && saves.load(1).state == Saved::Empty, "e, sem o que prendia, o espaço se apaga");

    // A partida gravada no formato 1 abre, e passa ao formato 2 quando se grava de novo. A antiga fica de cópia de segurança.
    const std::string one = slurp(folder + "/partida-1.toml");
    spill(saves.path(5), one);
    const Saved old = saves.load(5);
    check(old.state == Saved::Good && old.format == 1 && old.game == sample() && slurp(saves.path(5)) == one, "o espaço com partida do formato 1 carrega, e ler não mexe no arquivo");
    check(saves.save(5, old.game, why) && saves.load(5).format == 2 && saves.load(5).game == sample() && slurp(saves.path(5) + ".antes") == one, "gravada de novo, fica no formato 2, com a antiga guardada");
}

static void backup(const fs::path& tmp) {
    std::string why;
    Saves saves((tmp / "copia").string());
    const Piece a = sample("A"), b = sample("B"), c = sample("C");
    const std::string file = saves.path(1), before = file + ".antes";
    check(saves.save(1, a, why) && slurp(file) == write_game(a) && !fs::exists(before), "a primeira gravação não tem o que guardar");
    check(saves.save(1, b, why) && slurp(file) == write_game(b) && slurp(before) == write_game(a), "na segunda, a partida de antes fica guardada ao lado");
    check(saves.save(1, c, why) && slurp(file) == write_game(c) && slurp(before) == write_game(b) && saves.save(1, b, why) && saves.save(1, a, why) && saves.save(1, b, why), "e a cada gravação ela é a anterior");

    const std::string whole = slurp(file);
    bool noticed = true;
    for (size_t size = 0; size < whole.size(); size++) {
        spill(file, whole.substr(0, size));
        const Saved s = saves.load(1);
        noticed = noticed && s.state == Saved::Restored && s.game == a && !s.why.empty();
    }
    check(noticed, "cortado em qualquer ponto, o arquivo é percebido e volta a partida de antes");
    noticed = true;
    for (size_t at = 0; at < whole.size(); at++) for (int bit = 0; bit < 8; bit++) {
        std::string bad = whole;
        bad[at] = char(bad[at] ^ (1 << bit));
        spill(file, bad);
        const Saved s = saves.load(1);
        noticed = noticed && s.state == Saved::Restored && s.game == a && !s.why.empty();
    }
    check(noticed, "com um bit trocado em qualquer ponto, também");

    spill(file, whole.substr(0, whole.size() / 2));
    Saved s = saves.load(1);
    check(s.state == Saved::Restored && s && s.format == 2 && has(s.why, "a soma não bate") && saves.list().size() == 1 && saves.list()[0].state == Saved::Restored, "o estado e a lista contam que veio da cópia de segurança, e por quê");
    check(saves.save(1, c, why) && saves.load(1).state == Saved::Good && saves.load(1).game == c && slurp(before) == write_game(a), "gravar por cima do estragado não troca a cópia boa por ele");
    fs::remove(file);                                       // como se a luz caísse entre guardar a de antes e pôr a nova
    s = saves.load(1);
    check(s.state == Saved::Restored && s.game == a && !s.why.empty(), "sumiu o arquivo: volta a partida de antes");
    check(saves.save(1, b, why) && saves.load(1).state == Saved::Good && saves.load(1).game == b && slurp(before) == write_game(a), "e o espaço volta a gravar");

    spill(file, ""), s = saves.load(1);
    check(s.state == Saved::Restored && s.game == a && has(s.why, "vazio"), "arquivo vazio é arquivo estragado");
    fs::remove(file), fs::create_directory(file), s = saves.load(1);
    check(s.state == Saved::Restored && s.game == a && !saves.save(1, c, why) && has(why, "não consegui trocar") && !fs::exists(file + ".parte") && saves.load(1).game == a, "pasta no lugar do arquivo não derruba: lê a cópia, e gravar diz que não deu");
    fs::remove(file);
    spill(file, "lixo"), spill(before, whole.substr(0, 40)), s = saves.load(1);
    check(s.state == Saved::Broken && !s && s.game == Piece{} && s.format == 0 && has(s.why, "não é uma partida") && has(s.why, "a cópia de segurança: a soma não bate"), "com os dois estragados, diz o defeito de cada um e não inventa partida");
    check(saves.list().size() == 1 && saves.list()[0].state == Saved::Broken, "e a lista mostra o espaço como estragado");
    check(saves.save(1, c, why) && saves.load(1).state == Saved::Good && saves.load(1).game == c && slurp(before) == whole.substr(0, 40), "gravar de novo conserta o espaço");
}

static void torn(const fs::path& tmp) {
    std::string why;
    Saves saves((tmp / "falha").string());
    const Piece a = sample("A"), b = sample("B"), c = sample("C");
    const std::string file = saves.path(1), before = file + ".antes", part = file + ".parte";
    check(saves.save(1, a, why) && saves.save(1, b, why), "duas partidas gravadas");
    // O disco enche no meio da gravação: o sistema deixa escrever só os primeiros 64 bytes de cada arquivo.
    rlimit was{};
    getrlimit(RLIMIT_FSIZE, &was);
    rlimit tight = was;
    tight.rlim_cur = 64;
    signal(SIGXFSZ, SIG_IGN), setrlimit(RLIMIT_FSIZE, &tight);
    const bool saved = saves.save(1, c, why);
    setrlimit(RLIMIT_FSIZE, &was), signal(SIGXFSZ, SIG_DFL);
    check(!saved && has(why, "não consegui gravar"), "a gravação que para no meio é recusada com o motivo");
    check(saves.load(1).state == Saved::Good && saves.load(1).game == b && slurp(before) == write_game(a) && !fs::exists(part), "e deixa o arquivo e a cópia de segurança como estavam, sem sobra");

    spill(part, write_game(c).substr(0, 64));               // a luz caiu no meio: sobrou o pedaço
    check(saves.load(1).state == Saved::Good && saves.load(1).game == b && saves.list().size() == 1, "o pedaço de uma gravação interrompida não atrapalha a leitura");
    check(saves.save(1, c, why) && !fs::exists(part) && saves.load(1).game == c && slurp(before) == write_game(b), "nem a gravação seguinte");
    fs::remove(part), fs::create_directory(part);
    check(!saves.save(1, a, why) && has(why, "não consegui gravar") && saves.load(1).state == Saved::Good && saves.load(1).game == c && slurp(before) == write_game(b), "sem conseguir abrir o arquivo ao lado, nada muda");
    fs::remove(part);
    fs::remove(before), fs::create_directory(before);       // a partida boa não tem como virar cópia de segurança: há uma pasta no lugar
    check(!saves.save(1, a, why) && has(why, "não consegui guardar a partida de antes") && !fs::exists(part), "sem conseguir guardar a partida de antes, a gravação é recusada com o motivo, sem sobra");
    check(saves.load(1).state == Saved::Good && saves.load(1).game == c, "e a partida de antes continua no espaço, em vez de se perder sem aviso");
    fs::remove(before);
    check(saves.save(1, a, why) && saves.load(1).game == a && slurp(before) == write_game(c), "e o espaço volta a gravar");
}

static void automatic(const fs::path& tmp) {
    std::string why;
    Saves saves((tmp / "automatico").string());
    const auto at = [](int frame) { Piece p = sample("Automático"); p.fields.insert_or_assign("jogo.quadro", frame); return p; };
    std::vector<int> when;
    saves.every = 30;
    for (int frame = 1; frame <= 60 * 95; frame++) if (saves.due(1. / 60)) when.push_back(frame), check(saves.save(Saves::Auto, at(frame), why), "grava no automático");
    check(when.size() == 3 && when[0] / 2 == 900 && (when[1] - when[0]) / 2 == 900 && (when[2] - when[1]) / 2 == 900, "em 95 segundos de jogo, com um a cada 30, grava três vezes, de 30 em 30");  // 1800 quadros, ou um a mais pela soma de frações
    check(when.size() == 3 && saves.load(Saves::Auto).game == at(when[2]) && slurp(saves.path(Saves::Auto) + ".antes") == write_game(at(when[1])), "o automático também guarda a partida de antes");
    check(saves.list().size() == 1 && saves.list()[0].slot == Saves::Auto && saves.load(1).state == Saved::Empty, "e fica num espaço só dele");
    check(!saves.due(24) && saves.save(Saves::Auto, at(1), why) && !saves.due(29) && saves.due(2), "gravar no automático por conta própria recomeça a conta");
    check(!saves.due(29) && saves.save(1, at(1), why) && saves.due(2), "gravar em outro espaço, não");
    check(!saves.due(-40) && !saves.due(0) && !saves.due(std::nan("")) && !saves.due(29) && saves.due(2), "tempo que não anda não conta");
    saves.every = 0;
    check(!saves.due(1e9) && !saves.due(1e9), "zero desliga");
    saves.every = 30;
    check(!saves.due(29) && saves.due(2), "e religado, conta do começo");
}

static void limits(const fs::path& tmp) {
    std::string why;
    Saves saves((tmp / "tamanho").string());
    Piece huge = sample();
    huge.fields.insert_or_assign("mundo.mapa", std::string(Saves::MostBytes, 'a'));
    check(!saves.save(1, huge, why) && has(why, "grande demais") && saves.list().empty(), "partida grande demais não se grava: depois não haveria como abrir");
    const Piece a = sample("A"), b = sample("B");
    check(saves.save(1, a, why) && saves.save(1, b, why), "duas partidas gravadas");
    fs::resize_file(saves.path(1), Saves::MostBytes + 1);
    const Saved s = saves.load(1);
    check(s.state == Saved::Restored && s.game == a && has(s.why, "grande demais"), "arquivo grande demais nem é aberto");
}

// Sorteia partidas, e depois estraga o miolo de cada uma e refaz a soma: o que a soma não segura, a leitura tem de segurar.
static void fuzz() {
    std::mt19937 dice(58);
    const auto pick = [&](size_t n) { return std::uniform_int_distribution<size_t>(0, n - 1)(dice); };
    static constexpr std::string_view Bits[] = {"a", "é", "\"", "\\", "\n", "\t", "\r", " = ", "[", "]", "#", ",", "\x01", "\x7F", "😀", " ", "soma", "true", "1e5"};
    static constexpr double Amounts[] = {0, -0.0, 1, -1.5, 0.1, 1e-7, 1e21, 123456789.125, -3e-300, 1.7976931348623157e308, 2.2250738585072014e-308, 5e-324};
    const auto words = [&] { std::string s; for (size_t n = pick(8); n--;) s += Bits[pick(std::size(Bits))]; return s; };
    const auto amount = [&] { return Amounts[pick(std::size(Amounts))]; };
    const auto game = [&] {
        Piece p{words(), "", words(), {}};
        for (size_t n = pick(7); n--;) {
            const std::string field = std::string(1, char('a' + pick(26))) + "." + char('a' + pick(26)) + std::to_string(pick(10));
            const size_t kind = pick(5), size = pick(4);
            Value::Numbers numbers;
            Value::Texts texts;
            for (size_t i = 0; i < size; i++) numbers.push_back(amount()), texts.push_back(words());
            p.fields.insert_or_assign(field, kind == 0 ? Value(pick(2) == 1) : kind == 1 ? Value(amount()) : kind == 2 ? Value(words()) : kind == 3 ? Value(numbers) : Value(texts));
        }
        return p;
    };
    std::string why;
    bool same = true, safe = true, junk = true;
    int read = 0, refused = 0;
    for (int round = 0; round < 3000; round++) {
        const Piece p = game();
        const std::string file = write_game(p);
        const auto back = read_game(file, why);
        same = same && game_flaw(p).empty() && back && *back == p;

        std::string rest = file.substr(file.find('\n') + 1);
        for (size_t hits = 1 + pick(3); hits--;) {
            const size_t at = pick(rest.size());
            switch (pick(4)) {
                case 0: rest[at] = char(pick(256)); break;
                case 1: rest.erase(at, 1 + pick(4)); break;
                case 2: rest.insert(at, 1, char(pick(256))); break;
                default: rest.insert(at, rest.substr(pick(rest.size()), pick(20)));
            }
        }
        if (const auto odd = read_game(sealed(rest), why)) {
            const auto again = read_game(write_game(*odd), why);
            read++, safe = safe && game_flaw(*odd).empty() && again && *again == *odd;
        } else refused++, safe = safe && !why.empty();

        std::string noise(pick(120), ' ');
        for (char& c : noise) c = char(pick(256));
        for (const std::string& text : {noise, "soma = " + noise, "formato = 1\n" + noise, sealed("formato = 2\n" + noise)}) if (const auto odd = read_game(text, why)) junk = junk && game_flaw(*odd).empty();
    }
    printf("de 3000 arquivos estragados com a soma refeita, %d foram recusados e %d deram partida\n", refused, read);
    check(same, "três mil partidas sorteadas voltam iguais");
    check(safe && read > 100 && refused > 1000, "estragado com a soma refeita, o arquivo é recusado com o motivo ou dá uma partida que se grava de novo");
    check(junk, "e lixo puro não derruba nem vira partida com defeito");
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string folder = argv[1];
    const fs::path tmp = fs::temp_directory_path() / ("atelie-salvar-" + std::to_string(std::random_device{}()));
    text(), converts(folder), refusals(folder), slots(folder, tmp), backup(tmp), torn(tmp), automatic(tmp), limits(tmp), fuzz();
    fs::remove_all(tmp);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
