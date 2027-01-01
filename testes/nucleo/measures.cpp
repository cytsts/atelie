// SPDX-License-Identifier: MIT
// O resumo e as medidas da cena que está na memória: o mesmo resumo do arquivo, com o que mudou depois dele, e a caixa de cada peça pedida,
// com o modelo que ela mostra e o que está nela.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <random>

#include "atelie/image.h"
#include "atelie/summary.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
static size_t times(const std::string& text, const std::string& part) { size_t n = 0; for (size_t at = 0; (at = text.find(part, at)) != text.npos; at++) n++; return n; }

// Um modelo de tamanho sabido: uma caixa de 2 × 1 × 3 m com um canto na origem. No glTF o y é que sobe, e o z vem para quem olha.
static void box_model(const std::string& folder) {
    const float wide = 2, deep = 1, tall = 3;
    std::vector<uint8_t> data;
    const auto put = [&](const void* bytes, size_t size) { data.insert(data.end(), static_cast<const uint8_t*>(bytes), static_cast<const uint8_t*>(bytes) + size); };
    for (int i = 0; i < 8; i++) { const float corner[3] = {i & 4 ? wide : 0, i & 2 ? tall : 0, i & 1 ? -deep : 0}; put(corner, sizeof corner); }
    const uint16_t faces[36] = {0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3};
    put(faces, sizeof faces);
    const std::string model = R"({"asset": {"version": "2.0"}, "buffers": [{"byteLength": 168, "uri": "caixa.bin"}],
        "bufferViews": [{"buffer": 0, "byteLength": 96}, {"buffer": 0, "byteOffset": 96, "byteLength": 72}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 8, "min": [0, 0, -1], "max": [2, 3, 0]}, {"bufferView": 1, "componentType": 5123, "type": "SCALAR", "count": 36}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1}]}], "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0})";
    check(save_file(folder + "/caixa.bin", data.data(), data.size()) && save_file(folder + "/caixa.gltf", model.data(), model.size()), "gravei o modelo de teste");
}

static Scene yard() {
    Scene s;
    s.self.name = "Pátio";
    s.pieces["caixa"] = {"Caixa", "", "", {{"lugar.em", Vec3{5, 0, 0}}, {"malha.arquivo", "caixa.gltf"}}};
    s.pieces["lampiao"] = {"Lampião", "caixa", "", {{"lugar.em", Vec3{1, 0, 4}}}};
    s.pieces["poste-1"] = {"Poste", "", "", {{"lugar.em", Vec3{10, 0, 0}}, {"cena.arquivo", "poste.cena.toml"}}};
    return s;
}

static void summary(const std::string& folder) {
    Library lib(folder);
    Scene post;
    post.pieces["lampada"] = {"Lâmpada", "", "", {{"lugar.em", Vec3{0, 0, 3}}, {"malha.arquivo", "caixa.gltf"}}};
    Flaws flaws;
    Scene scene = yard();
    check(post.save(folder + "/poste.cena.toml", flaws) && scene.save(folder + "/patio.cena.toml", flaws), "gravei as cenas de teste");
    std::string why;
    const std::string on_disk = summarize("patio.cena.toml", lib, why), live = summarize(scene, "patio.cena.toml", lib, why, SIZE_MAX);
    check(!on_disk.empty() && live == on_disk, "sem mudar nada, o resumo da cena aberta é o do arquivo: " + why);
    check(has(live, "\"pecas\": 4,") && has(live, "\"de_m\": [5, 0, 0],") && has(live, "\"ate_m\": [12, 1, 6],"), "e mede com os modelos, os de dentro da peça pronta também: " + live);

    scene.pieces.at("caixa").fields.insert_or_assign("lugar.em", Value(Vec3{-5, 0, 0}));
    const std::string moved = summarize(scene, "patio.cena.toml", lib, why, SIZE_MAX);
    check(has(moved, "\"de_m\": [-5, 0, 0],") && summarize("patio.cena.toml", lib, why) == on_disk, "mudada na memória, o resumo dela muda, e o do arquivo não");
    const auto hash = [](const std::string& text) { return text.substr(text.find("\"hash\""), 82); };
    check(hash(moved) != hash(on_disk) && has(hash(moved), "sha256:"), "o hash é o do texto que seria gravado");
    check(has(summarize(scene, "", lib, why, SIZE_MAX), "\"arquivo\": null,"), "a cena que nunca foi gravada não tem arquivo");

    // Com teto, em bytes: entram os tipos mais numerosos que couberem, inteiros, e o resumo diz quantos ficaram de fora.
    Scene zoo;
    for (int i = 0; i < 300; i++) for (int k = 0; k < (i == 7 ? 3 : 1); k++) zoo.pieces["bicho-" + std::to_string(i) + "-" + std::to_string(k)] = {std::string(30, char('a' + i % 26)) + char('a' + i / 26), "", "", {{"lugar.em", Vec3{float(i), float(k), 0}}}};
    const std::string whole = summarize(zoo, "", lib, why, SIZE_MAX);
    check(times(whole, "\n    {\"tipo\": ") == MostSummaryTypes && !has(whole, "tipos_de_fora") && has(whole, "\"quantos_tipos\": 300,"), "sem teto de bytes, vale o de sempre: duzentos tipos");
    for (const size_t most : {size_t(20000), size_t(6000), size_t(700)}) {
        const std::string cut = summarize(zoo, "", lib, why, most);
        const size_t shown = times(cut, "\n    {\"tipo\": ");
        check(!cut.empty() && cut.size() <= most && cut.size() + 500 > most && has(cut, "\"tipos_de_fora\": " + std::to_string(300 - shown) + ",") && shown < MostSummaryTypes && cut.ends_with("\"nota\": null\n}\n"),
              "com teto de " + std::to_string(most) + " bytes, ficou com " + std::to_string(cut.size()) + " e " + std::to_string(shown) + " tipos");
        check(most < 6000 || has(cut, "\"quantas\": 3,"), "e o tipo mais numeroso é o primeiro a entrar");
    }
    const std::string tiny = summarize(zoo, "", lib, why, 100);
    check(times(tiny, "\n    {\"tipo\": ") == 0 && has(tiny, "\"tipos_de_fora\": 300,") && has(tiny, "\"tipos\": [\n  ],"), "num teto em que não cabe nem o começo, não entra tipo nenhum, e o resto vem inteiro");
}

static void pieces(const std::string& folder) {
    Library lib(folder);
    const Scene scene = yard();
    std::string why;
    const auto line = [&](const std::vector<std::string>& asked, bool alone, size_t which = 0) {  // a linha de uma das peças medidas
        const std::string text = measures(scene, "patio.cena.toml", lib, asked, alone, why);
        size_t from = text.find("\n    {");
        for (size_t i = 0; i < which && from != text.npos; i++) from = text.find("\n    {", from + 1);
        return from == text.npos ? "nada: " + why : text.substr(from + 5, text.find('\n', from + 1) - from - 5);
    };
    check(line({"caixa"}, true) == R"({"peca": "caixa", "nome": "Caixa", "lugar_m": [5, 0, 0], "largura_m": 2, "profundidade_m": 1, "altura_m": 3, "de_m": [5, 0, 0], "ate_m": [7, 1, 3]})", "a caixa sozinha tem o tamanho do modelo: " + line({"caixa"}, true));
    check(line({"caixa"}, false) == R"({"peca": "caixa", "nome": "Caixa", "lugar_m": [5, 0, 0], "largura_m": 2, "profundidade_m": 1, "altura_m": 4, "de_m": [5, 0, 0], "ate_m": [7, 1, 4]})", "e, com o lampião que está nela, fica mais alta: " + line({"caixa"}, false));
    check(line({"Lampião"}, false) == R"({"peca": "lampiao", "nome": "Lampião", "lugar_m": [6, 0, 4], "largura_m": 0, "profundidade_m": 0, "altura_m": 0, "de_m": [6, 0, 4], "ate_m": [6, 0, 4]})", "pelo nome, a peça sem modelo é só o lugar dela: " + line({"Lampião"}, false));
    check(line({"poste-1"}, false) == R"({"peca": "poste-1", "nome": "Poste", "lugar_m": [10, 0, 0], "largura_m": 2, "profundidade_m": 1, "altura_m": 6, "de_m": [10, 0, 0], "ate_m": [12, 1, 6]})", "a peça pronta conta o que veio dentro dela: " + line({"poste-1"}, false));
    check(has(line({"poste-1"}, true), R"("de_m": [10, 0, 0], "ate_m": [10, 0, 0]})") && has(line({"poste-1/lampada"}, true), R"("peca": "poste-1/lampada", "nome": "Lâmpada", "lugar_m": [10, 0, 3], "largura_m": 2, "profundidade_m": 1, "altura_m": 3,)"),
          "sozinha ela é só o lugar, e a de dentro se mede pelo número com barra: " + line({"poste-1/lampada"}, true));

    Scene turned = scene;
    turned.pieces.at("caixa").fields.insert_or_assign("lugar.giro", Value(Vec3{0, 0, 90})), turned.pieces.at("caixa").fields.insert_or_assign("lugar.escala", Value(2.0));
    const std::string big = measures(turned, "", lib, {"caixa"}, true, why);
    check(has(big, R"("largura_m": 2, "profundidade_m": 4, "altura_m": 6, "de_m": [3, 0, 0], "ate_m": [5, 4, 6]})"), "virada e com o dobro do tamanho, a caixa dela vira e cresce junto: " + big);

    const std::string two = measures(scene, "", lib, {"caixa", "lampiao"}, true, why), three = measures(scene, "", lib, {"caixa", "lampiao", "caixa"}, true, why);
    check(has(two, R"("distancia": {"entre_lugares_m": 4.1231, "entre_caixas_m": 1},)") && has(two, "\"ficaram_de_fora\": 0,") && has(two, "\"faltam\": []\n}\n") && two.starts_with("{\n  \"medidas\": 1,\n  \"aviso\": "), "duas peças trazem a distância, de lugar a lugar e de caixa a caixa: " + two);
    check(!has(three, "distancia") && times(three, "{\"peca\": ") == 3 && line({"caixa", "lampiao", "caixa"}, true, 2) == line({"caixa"}, true), "três não, e a mesma peça pode vir duas vezes");
    check(has(measures(scene, "", lib, {"caixa", "lampiao"}, false, why), R"("entre_caixas_m": 0},)"), "com o lampião dentro da caixa da outra, entre as caixas não há distância");

    // O que não dá: a peça que não há, o nome de mais de uma, e o que não se mede.
    const auto refused = [&](Scene s, const std::vector<std::string>& asked) { why.clear(); return measures(s, "", lib, asked, false, why).empty() ? why : "mediu"; };
    check(refused(scene, {"caixa", "sofa"}) == "não há peça sofa" && refused(scene, {"so\xE2\x80\xAE" "fa\n"}) == "não há peça sofa " && refused(scene, {std::string(200, 'x')}) == "não há peça " + std::string(80, 'x') + "…", "a peça que não há é recusada, com o nome limpo e curto: " + refused(scene, {"caixa", "sofa"}));
    Scene twins = scene;
    for (const char* id : {"vaso-a", "vaso-b", "vaso-c", "vaso-d"}) twins.pieces[id] = {"Vaso", "", "", {}};
    check(refused(twins, {"Vaso"}) == "há 4 peças com o nome Vaso: diga o número de uma, como vaso-a, vaso-b, vaso-c" && refused(twins, {"vaso-d"}) == "mediu", "o nome de várias pede o número de uma: " + refused(twins, {"Vaso"}));
    Scene far = scene;
    far.pieces.at("lampiao").fields.insert_or_assign("lugar.em", Value(Vec3{0, 0, 3e9f}));
    check(refused(far, {"caixa"}) == "lampiao: está num lugar que não é número, ou longe demais" && refused(far, {"poste-1"}) == "mediu", "peça longe demais não se mede, e só atrapalha quem a tem dentro: " + refused(far, {"caixa"}));
    Scene broken = scene;
    broken.pieces.at("poste-1").fields.insert_or_assign("cena.arquivo", Value("nao-ha.cena.toml"));
    check(has(refused(broken, {"caixa"}), "nao-ha.cena.toml"), "com uma peça pronta que falta, diz qual: " + refused(broken, {"caixa"}));

    Scene lost = scene;
    lost.pieces.at("lampiao").fields.insert_or_assign("malha.arquivo", Value("nao-ha.glb")), lost.pieces["fora"] = {"De fora", "", "", {{"malha.arquivo", "../caixa.gltf"}}};
    const std::string missing = measures(lost, "", lib, {"caixa", "fora"}, false, why);
    check(has(missing, "\"faltam\": [\"../caixa.gltf: está fora da pasta do projeto\", \"nao-ha.glb: ") && has(missing, R"("ate_m": [7, 1, 4]})"), "o modelo que falta é dito, e a peça fica com o lugar dela: " + missing);
    check(!has(measures(lost, "", lib, {"caixa"}, true, why), "nao-ha.glb"), "e só se lê o modelo das peças que entram na conta");

    std::vector<std::string> many(MostMeasured + 7, "caixa");
    const std::string cut = measures(scene, "", lib, many, true, why);
    check(times(cut, "{\"peca\": ") == MostMeasured && has(cut, "\"ficaram_de_fora\": 7,"), "mais peças do que cabem num pedido: vêm as primeiras, e o texto diz quantas ficaram de fora");
    many.back() = "sofa";
    check(!measures(scene, "", lib, many, true, why).empty(), "e a que ficou de fora nem é procurada");

    Scene flat;
    flat.flat = true;
    flat.pieces["heroi"] = {"Herói", "", "", {{"lugar.em", Vec2{320, 96}}, {"malha.arquivo", "caixa.gltf"}}};
    flat.pieces["bau"] = {"Baú", "heroi", "", {{"lugar.em", Vec2{-300, 4}}}};
    const std::string drawn = measures(flat, "", lib, {"heroi", "bau"}, false, why);
    check(has(drawn, R"({"peca": "heroi", "nome": "Herói", "lugar_pontos": [320, 96], "largura_pontos": 300, "altura_pontos": 4, "de_pontos": [20, 96], "ate_pontos": [320, 100]})") && has(drawn, "\"dimensoes\": \"2d\",") &&
          has(drawn, R"("distancia": {"entre_lugares_pontos": 300.0267, "entre_caixas_pontos": 0},)"), "em 2D as medidas são em pontos, e o modelo não conta: " + drawn);
}

int main() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("atelie-medidas-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    box_model(folder.string());
    summary(folder.string()), pieces(folder.string());
    fs::remove_all(folder);
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
