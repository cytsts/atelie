// SPDX-License-Identifier: MIT
// A cena em texto: volta igual, muda só onde se mexe, serve a 2D e 3D, e recusa dizendo a linha.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <limits>
#include <random>

#include "atelie/image.h"
#include "atelie/scene.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool near(Vec3 a, Vec3 b) { return length(a - b) < 1e-3f; }

static std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> v;
    for (size_t at = 0; at < s.size();) { const size_t end = std::min(s.find('\n', at), s.size()); v.push_back(s.substr(at, end - at)), at = end + 1; }
    return v;
}
// O trecho que mudou de um texto para o outro, como o git o mostraria: sem o começo e o fim iguais.
static std::pair<std::vector<std::string>, std::vector<std::string>> changed(const std::string& a, const std::string& b) {
    auto x = lines(a), y = lines(b);
    while (!x.empty() && !y.empty() && x.back() == y.back()) x.pop_back(), y.pop_back();
    size_t same = 0;
    while (same < x.size() && same < y.size() && x[same] == y[same]) same++;
    x.erase(x.begin(), x.begin() + long(same)), y.erase(y.begin(), y.begin() + long(same));
    return {x, y};
}

static void samples(const std::string& folder) {
    Flaws f;
    for (const char* name : {"praca.cena.toml", "patio.cena.toml", "rua.cena.toml", "poste.cena.toml"}) {
        const auto file = load_file(folder + "/" + name);
        const auto s = Scene::load(folder + "/" + name, f);
        check(s && f.empty() && s->write() == std::string(file.begin(), file.end()), std::string(name) + " volta igual, letra por letra");
    }
    const auto flat = *Scene::load(folder + "/praca.cena.toml", f), deep = *Scene::load(folder + "/patio.cena.toml", f);
    check(flat.flat && !deep.flat && flat.self.number("ceu.hora") == 18.5 && deep.self.name == "Pátio", "o mesmo formato diz 2D ou 3D");
    const Piece& hero = flat.pieces.at("heroi");
    check(hero.note.find('\n') != std::string::npos && hero.find("fala.linhas")->as<Value::Texts>()->at(1) == "Você viu o \"gato\"?" && hero.number("vida.maxima") == 3, "texto com quebra, aspas e acento chega inteiro");
    check(flat.pieces.at("arvore-2").yes("imagem.espelhada") && hero.text("vida.maxima", "?") == "?" && hero.number("nada.aqui", 7) == 7, "o que falta, ou é de outro tipo, fica com o valor de reserva");
    check(near(flat.place("arvore-2").apply({10, 0, 0}), {310.5f, -132, 0}), "em 2D, a peça gira, encolhe e anda com o pai");
    const float r = std::sqrt(.5f);
    check(near(deep.place("vaso").at, {2 + .3f * r, -1.25f + .3f * r, .75f}) && near(deep.place("vaso").apply({1, 0, 0}) - deep.place("vaso").at, {1.5f * r, 1.5f * r, 0}), "em 3D também");
    check(near(deep.place("placa").apply({0, 0, 2}), {0, 3, 2.6f}) && near(deep.place("ninguem").at, {}), "cada lado tem a escala dele");
    Scene turned;
    turned.pieces["a"].fields = {{"lugar.giro", Vec3{90, 0, 90}}};
    check(near(turned.place("a").apply({0, 1, 0}), {0, 0, 1}) && near(turned.place("a").apply({1, 0, 0}), {0, 1, 0}), "o giro é primeiro em x e por último em z");
    check(flat.children("fundo") == std::vector<std::string>{"arvore-1", "arvore-2"} && flat.children("").size() == 3, "a peça sabe o que está nela");
    Scene less = flat;
    const auto out = less.remove("fundo");
    check(out.size() == 3 && less.pieces.size() == 2 && less.flaws().empty(), "tirar uma peça leva o que está nela");
    less.pieces.insert(out.begin(), out.end());
    check(less == flat && less.write() == flat.write(), "e pôr de volta dá o mesmo arquivo");
}

static void numbers() {
    Scene s;
    Piece& p = s.pieces["a"];
    p.fields = {{"n.a", .1f}, {"n.b", 100000}, {"n.c", -0.0}, {"n.d", 1e-9}, {"n.e", 1e300}, {"n.f", 1 / 3.}, {"n.g", Vec2{-0.f, 2.5f}}, {"n.h", Value::Texts{}}, {"n.i", 123456789}, {"n.j", 1e15}};
    const std::string t = s.write();
    check(t.ends_with("[a]\nn.a = 0.1\nn.b = 100000\nn.c = 0\nn.d = 1e-09\nn.e = 1e+300\nn.f = 0.3333333333333333\nn.g = [0, 2.5]\nn.h = []\nn.i = 123456789\nn.j = 1e+15\n"), "os números saem curtos, e como uma pessoa escreveria");
    Flaws f;
    check(Scene::read(t, f) == s, "e voltam iguais");
    for (const Value& bad : {Value(std::numeric_limits<double>::quiet_NaN()), Value(std::numeric_limits<float>::infinity()), Value(Value::Numbers{1, INFINITY, 3}), Value("\xE3"), Value(Value::Texts{"ok", "\xC0\x80"})}) {
        Scene broken = s;
        broken.pieces["a"].fields.insert_or_assign("n.a", bad);
        check(broken.flaws().size() == 1, "o que não volta do arquivo não se grava");
    }
}

static void ids() {
    Scene s;
    const std::string a = s.new_id("Árvore grande"), b = s.new_id("Árvore grande");
    check(a.starts_with("arvore-grande-") && a.size() == 19 && a != b, "o número sai do nome, sem acento, e não se repete");
    size_t last = 0;
    s.pieces["vela-00002"];
    const std::string first = s.new_id("Vela", last), second = s.new_id("Vela", last);
    check(first == "vela-00001" && second == "vela-00003" && last == 3, "em sequência, o número é o próximo livre, e o que já existe não se repete");
    s.pieces.erase("vela-00002");
    check(s.new_id("").starts_with("peca-") && s.new_id("雪 ❄").starts_with("peca-") && s.new_id("3 Çãs!").starts_with("cas-"), "nome sem letra nossa também dá número");
    for (const char* name : {"", "3", "çÇ", "a\xFF\xFE", "  --  ", "Muito comprido mesmo, com mais de quarenta letras no nome"}) { Scene one; one.pieces[s.new_id(name)]; check(one.flaws().empty(), "e sempre serve"); }
}

// Cada defeito é recusado, na linha certa, com o que fazer.
static void refusals() {
    const std::string top = "[cena]\nformato = 1\ntipo = \"2d\"\n\n[a]\n";  // o que vem depois está na linha 6
    const auto refused = [](const std::string& text, int line, const char* says) {
        Flaws f;
        const auto s = Scene::read(text, f);
        const bool ok = !s && f.size() == 1 && f[0].line == line && f[0].say().find(says) != std::string::npos;
        check(ok, "recusa: " + text.substr(0, 90) + "\n   disse: " + (f.empty() ? "nada" : f[0].say()));
    };
    refused("", 0, "falta a linha [cena]");
    refused("[a]\nx.y = 1\n", 0, "falta a linha [cena]");
    refused("x.y = 1\n" + top, 1, "antes dos campos vem a linha [cena]");
    refused("[cena]\ntipo = \"2d\"\n", 1, "falta formato = 1");
    refused("# um\n[cena]\nformato = 1\n", 2, "\"2d\" ou \"3d\"");
    refused("\xEF\xBB\xBF" + top, 1, "marca invisível");
    refused("[cena]\nformato = 1\ntipo = \"4d\"\n", 3, "\"2d\" ou \"3d\"");
    refused("[cena]\nformato = 2\ntipo = \"2d\"\n[a]\nx = {}\n", 2, "mais novo");
    refused(top + "x.y = 1\nx.y = 2\n", 7, "já está na linha 6");
    refused(top + "[b]\n[a]\n", 7, "já é da peça da linha 5");
    refused(top + "[Casa]\nx.y = 1\n", 6, "minúsculas sem acento");
    refused(top + "[b\n", 6, "minúsculas sem acento");
    refused(top + "x = 1\n", 6, "parte.campo");
    refused(top + "x.y.z = 1\n", 6, "parte.campo");
    refused(top + "\"x\".y = 1\n", 6, "parte.campo");
    refused(top + "x.y\n", 6, "não entendi a linha");
    refused(top + "x.y = \n", 6, "não entendi o valor");
    refused(top + "x.y = 01\n", 6, "não entendi o valor");
    refused(top + "x.y = 1.\n", 6, "não entendi o valor");
    refused(top + "x.y = 1_0\n", 6, "não entendi o valor");
    refused(top + "x.y = nan\n", 6, "não entendi o valor");
    refused(top + "x.y = 1e999\n", 6, "não entendi o valor");
    refused(top + "x.y = truely\n", 6, "não entendi o valor");
    refused(top + "x.y = 1 2\n", 6, "sobrou algo");
    refused(top + "x.y = 'a'\n", 6, "não entendi o valor");
    refused(top + "x.y = \"a\n", 6, "faltou fechar");
    refused(top + "x.y = \"\\x\"\n", 6, "depois de \\");
    refused(top + "x.y = \"\\uD800\"\n", 6, "depois de \\");
    refused(top + "x.y = \"\"\"a\n", 6, "uma linha só");
    refused(top + "x.y = \"a\x01\"\n", 6, "letra de controle");
    for (const char* bad : {"\xE3", "\xE0\x80\xAF", "\xED\xA0\x80", "\xF0\x80\x80\xAF", "\xF4\x90\x80\x80", "\x80"}) refused(top + "x.y = \"" + bad + "\"\n", 6, "não é UTF-8");
    refused(top + "x.y = [1, \"a\"]\n", 6, "só de números ou só de textos");
    refused(top + "x.y = [[1]]\n", 6, "só de números ou só de textos");
    refused(top + "x.y = [1 2]\n", 6, "vírgula");
    refused(top + "x.y = [1,\n2\n", 6, "falta o ]");
    refused(top + "x.y = [1,\n[b]\n", 6, "acaba com ]");
    refused(top + "x.y = [\n1, # um\n", 6, "campo nota");
    refused(top + "x.y = [\n1,\n]\nx.z = ?\n", 9, "não entendi o valor");
    refused(top + "# aqui não\n", 6, "campo nota");
    refused(top + "x.y = 1 # aqui não\n", 6, "campo nota");
    refused(top + "<<<<<<< HEAD\n", 6, "briga do git");
    refused(top + "nome = 3\n", 6, "\"texto\"");
    refused(top + "pai = \"\"\n", 6, "tire a linha");
    refused(top + "pai = \"b\"\n", 6, "não há peça b");
    refused(top + "pai = \"cena\"\n", 6, "não há peça cena");
    refused(top + "pai = \"a\"\n", 6, "pai dela mesma");
    refused(top + "pai = \"c\"\n[b]\npai = \"a\"\n[c]\npai = \"b\"\n", 6, "dentro dela mesma, por c");
    refused(top + "lugar.em = [1, 2, 3]\n", 6, "numa cena 2D pede uma lista de 2 números");
    refused(top + "lugar.giro = [1, 2, 3]\n", 6, "numa cena 2D pede um número");
    refused(top + "lugar.escala = \"grande\"\n", 6, "um número, ou uma lista de 2");
    refused(top + "lugar.posicao = [1, 2]\n", 6, "só tem em, giro e escala");
    refused("[cena]\nformato = 1\ntipo = \"3d\"\n[a]\nlugar.em = [1, 2]\n", 5, "numa cena 3D pede uma lista de 3 números");
    const std::string ready = top + "cena.arquivo = \"b.cena.toml\"\n";
    refused(top + "[a/b]\n", 6, "vai entre aspas: [\"a/b\"]");
    for (const char* bad : {"a/", "/a", "a//b", "a/B", "a/cena", "cena/a", "a b", ""}) refused(ready + "[\"" + bad + "\"]\n", 7, "minúsculas sem acento");
    refused(ready + "[\"a/b\" ]\n", 7, "minúsculas sem acento");
    refused(ready + "[\"a/b\"]\n[\"a/b\"]\n", 8, "já é da peça da linha 7");
    refused(ready + "[\"c/b\"]\nx.y = 1\n", 7, "não há peça c");
    refused(top + "[\"a/b\"]\nx.y = 1\n", 6, "a não é uma peça pronta");
    refused(ready + "[\"a/b\"]\npai = \"a\"\n", 8, "fica onde a original a pôs");
    refused(ready + "[\"a/b\"]\ncena.arquivo = \"c.cena.toml\"\n", 8, "troque na original");
    refused(ready + "[\"a/b\"]\nlugar.em = 3\n", 8, "uma lista de 2 números");
    refused(ready + "[\"a/b\"]\n[c]\npai = \"a/b\"\n", 9, "é de dentro de uma peça pronta");
    refused(top + "cena.nome = \"b\"\n", 6, "só se diz cena.arquivo");
    refused("[cena]\nformato = 1\ntipo = \"2d\"\ncena.arquivo = \"b.cena.toml\"\n", 4, "e não a cena inteira");
    for (const char* bad : {"b.toml", ".cena.toml", "/b.cena.toml", "../b.cena.toml", "a/../b.cena.toml", "./b.cena.toml", "a//b.cena.toml", "a/.cena.toml", "a\\\\b.cena.toml", "C:/../b.cena.toml", ""}) refused(top + "cena.arquivo = \"" + bad + "\"\n", 6, "a partir da pasta do projeto");
    refused(top + "cena.arquivo = 3\n", 6, "a partir da pasta do projeto");
    refused("[cena]\npai = \"a\"\nformato = 1\ntipo = \"3d\"\n", 2, "a cena tem formato");
    Flaws f;
    check(!Scene::read(top + "x = 1\ny.z = ?\npai = \"b\"\n", f) && f.size() == 2, "os defeitos do texto vêm todos de uma vez");
    std::string many = top;
    for (int i = 0; i < 500; i++) many += "?\n";
    check(!Scene::read(many, f) && f.size() == 21 && f.back().what == "e mais 480", "mas não quinhentos");
    const auto loose = Scene::read("# um\n\n#dois\r\n [cena] \r\n\ttipo=\"2d\"\nformato = 1.0\n[b]\nx.y=[ 1\n\n ,\r\n2, \n]\n[a]\nx.y = \"\\u00e1\\U0001F3E0\"\n", f);
    check(loose && loose->write() == "# um\n\n#dois\n[cena]\nformato = 1\ntipo = \"2d\"\n\n[a]\nx.y = \"á🏠\"\n\n[b]\nx.y = [1, 2]\n", "escrita à mão, fora de ordem e com espaços, sai arrumada");
    Scene bad;
    const auto file = (std::filesystem::temp_directory_path() / "atelie-scene-test.cena.toml").string();
    check(bad.save(file, f) && Scene::load(file, f) == bad, "a cena vazia também se grava");
    bad.pieces["a"].parent = "b";
    check(!bad.save(file, f) && f.size() == 1 && Scene::load(file, f) == Scene{}, "a cena com defeito não apaga a boa");
    std::filesystem::remove(file);
    check(!Scene::load(file, f) && f[0].say().find("não consegui ler") == 0, "arquivo que falta é dito");
    bad = {}, bad.heading = "solto\n";
    check(bad.flaws().size() == 1, "no topo só vai comentário");
}

// ---- com cenas sorteadas ----
using Dice = std::mt19937;
static size_t roll(Dice& d, size_t n) { return std::uniform_int_distribution<size_t>(0, n - 1)(d); }
static std::string any_text(Dice& d) {
    static const std::vector<std::string> bits{"a", "Zé", "\"", "\\", "\n", "\t", "\x01", "\x7F", "#", "]", "=", "🏠", " ", "'", "ção", "\\n", "\r"};
    std::string s;
    for (size_t n = roll(d, 6); n--;) s += bits[roll(d, bits.size())];
    return s;
}
static double any_number(Dice& d) {
    const double v = std::uniform_real_distribution<double>(-1, 1)(d);
    switch (roll(d, 4)) { case 0: return double(roll(d, 2000)) - 1000; case 1: return v * std::pow(10., double(roll(d, 40)) - 20); case 2: return double(float(v)); default: return std::round(v * 1000) / 100; }
}
static Value any_value(Dice& d) {
    switch (roll(d, 6)) {
        case 0: return Value(roll(d, 2) == 1);
        case 1: return Value(any_text(d));
        case 2: { Value::Texts t; for (size_t n = roll(d, 4); n--;) t.push_back(any_text(d)); return Value(t); }
        case 3: { Value::Numbers t; for (size_t n = roll(d, 5); n--;) t.push_back(any_number(d)); return Value(t); }
        default: return Value(any_number(d));
    }
}
static void change(Dice& d, Scene& s, const std::string& id) {
    static const char* fields[] = {"malha.arquivo", "malha.cor", "som.volume", "vida.total", "a.b", "a_b.c", "ab.c"};
    Piece& p = s.pieces[id];
    switch (roll(d, 5)) {
        case 0: p.name = any_text(d); break;
        case 1: p.note = any_text(d); break;
        case 2: p.fields.insert_or_assign("lugar.em", s.flat ? Value(Vec2{float(any_number(d)), 1}) : Value(Vec3{1, float(any_number(d)), 2})); break;
        case 3: p.fields.erase(fields[roll(d, std::size(fields))]); break;
        default: p.fields.insert_or_assign(fields[roll(d, std::size(fields))], any_value(d));
    }
}
static Scene any_scene(Dice& d, size_t size) {
    Scene s;
    s.flat = roll(d, 2);
    std::vector<std::string> ids;
    for (size_t i = 0; i < size; i++) {
        const std::string id = "p" + std::to_string(roll(d, 1000000));
        s.pieces[id];
        for (size_t n = roll(d, 6); n--;) change(d, s, id);
        if (!ids.empty() && roll(d, 2) && std::find(ids.begin(), ids.end(), id) == ids.end()) s.pieces[id].parent = ids[roll(d, ids.size())];
        ids.push_back(id);
    }
    return s;
}
static void random_scenes() {
    Dice d(7);
    bool same = true, only = true, moved = true;
    for (int round = 0; round < 400; round++) {
        Scene s = any_scene(d, 1 + roll(d, 60));
        const std::string text = s.write();
        Flaws f;
        const auto back = Scene::read(text, f);
        same &= back == s && back->write() == text;
        if (!f.empty()) printf("   %s\n", f[0].say().c_str());
        auto at = s.pieces.begin();
        std::advance(at, long(roll(d, s.pieces.size())));
        const std::string id = at->first, mark = "[" + id + "]";
        const auto block = [&](const std::string& t) { const size_t a = t.find("\n" + mark + "\n") + 1, b = t.find("\n\n[", a); return t.substr(a, b == t.npos ? b : b - a + 1); };
        const std::string before = block(text);
        change(d, s, id);
        const std::string now = s.write(), after = block(now);
        only &= now.size() - after.size() == text.size() - before.size() && now.substr(0, now.find("\n" + mark + "\n")) == text.substr(0, text.find("\n" + mark + "\n"));
        const auto [out, in] = changed(text, now);
        only &= out.size() <= 1 && in.size() <= 1;          // um campo é uma linha
        const auto gone = s.pieces.extract(id);
        const auto [lost, nothing] = changed(now, s.write());
        moved &= nothing.empty() && lost.size() == lines(after).size() + 1;  // o bloco dela e a linha em branco
    }
    check(same, "gravar, ler e gravar de novo dá o mesmo arquivo, em 400 cenas sorteadas");
    check(only, "mudar um campo de uma peça muda uma linha, e é dela");
    check(moved, "tirar uma peça só tira as linhas dela");
}
static void damaged() {
    Dice d(11);
    int read = 0;
    bool stable = true;
    for (int round = 0; round < 20000; round++) {
        static std::string text;
        if (round % 50 == 0) text = any_scene(d, 5).write();
        std::string t = text;
        for (size_t n = 1 + roll(d, 3); n-- && !t.empty();) {
            const size_t at = roll(d, t.size()), size = std::min(roll(d, 12), t.size() - at);
            switch (roll(d, 4)) {
                case 0: t.erase(at, size); break;
                case 1: t[at] = char(roll(d, 256)); break;
                case 2: t.insert(at, t.substr(roll(d, t.size()), size)); break;
                default: t.resize(at);
            }
        }
        Flaws f;
        const auto s = Scene::read(t, f);
        stable &= s.has_value() == f.empty();
        if (s) read++, stable &= Scene::read(s->write(), f) == s;
    }
    check(stable && read > 500 && read < 19000, "arquivo estragado não derruba, e o que se lê dele se grava igual: " + std::to_string(read) + " lidos");
}
static void big() {
    Dice d(3);
    Scene s;
    for (int i = 0; i < 10000; i++) {
        Piece& p = s.pieces[s.new_id("Pedra")];
        p.name = "Pedra " + std::to_string(i), p.fields = {{"lugar.em", Vec3{float(i), 2.25f, -1}}, {"lugar.giro", Vec3{0, 0, float(i % 360)}}, {"malha.arquivo", "modelos/pedra.glb"}};
    }
    std::string above;
    for (auto& [id, p] : s.pieces) p.parent = above, above = id;  // uma dentro da outra, o pior caso
    const auto now = [] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    Flaws f;
    const double a = now();
    const std::string text = s.write();
    const double b = now();
    const auto back = Scene::read(text, f);
    const double c = now();
    check(back == s, "dez mil peças, uma dentro da outra, voltam iguais");
    check(s.remove(s.pieces.begin()->first).size() == 10000 && s.pieces.empty(), "e saem todas com a primeira");
    printf("dez mil peças, %.1f MB: grava em %.0f ms, lê e confere em %.0f ms\n", double(text.size()) / 1e6, b - a, c - b);
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    samples(argv[1]), numbers(), ids(), refusals(), random_scenes(), damaged(), big();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
