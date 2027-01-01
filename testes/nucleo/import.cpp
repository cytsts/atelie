// SPDX-License-Identifier: MIT
// Trazer um modelo de fora e dar material a ele: o que entra fica inteiro na pasta do projeto, o estragado é recusado sem mudar a cena nem
// deixar sobra, e o material é um texto com limites.
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <stdexcept>
#include <tuple>

#include "atelie/import.h"
#include "atelie/material.h"
#include "atelie/model.h"
#include "glb.h"

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static fs::path outside, project;                           // de onde os modelos vêm, e a pasta do projeto
static void write(const fs::path& path, std::string_view text) { fs::create_directories(path.parent_path()), save_file(path.string(), text.data(), text.size()); }
static void write(const fs::path& path, const std::vector<uint8_t>& bytes) { fs::create_directories(path.parent_path()), save_file(path.string(), bytes.data(), bytes.size()); }
static std::string read(const fs::path& path) { const auto b = load_file(path.string()); return {b.begin(), b.end()}; }
static std::string listing(const fs::path& folder) {        // tudo o que há na pasta, com o tamanho: para ver que nada entrou nem sobrou
    std::vector<std::string> all;
    for (const auto& entry : fs::recursive_directory_iterator(folder)) all.push_back(entry.path().lexically_relative(folder).generic_string() + (entry.is_directory() ? "/" : " " + std::to_string(entry.file_size())));
    std::sort(all.begin(), all.end());
    std::string out;
    for (const std::string& line : all) out += line + "\n";
    return out;
}
static Scene room() { Scene s; s.pieces["sala"] = {"Sala", "", "", {}}; return s; }
static std::string quoted(const fs::path& path) { return Value(path.string()).write(); }

static const std::string Node = "\"nodes\":[{\"mesh\":0}]";
static const std::string OneFace = "\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"indices\":1}]}],";
// Uma mesa de três partes: o tampo, os pés e um trecho que veio sem material.
static void table(const fs::path& path, float metal = 0) {
    Glb g;
    g.put(Corners, 5126, "VEC3", 3), g.put(Two, 5123, "SCALAR", 1);
    g.save(path.string(), "\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0},\"indices\":1},{\"material\":1,\"attributes\":{\"POSITION\":0},\"indices\":1},{\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node +
                                ",\"materials\":[{\"name\":\"Tampo\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[0.8,0.1,0.1,1],\"metallicFactor\":" + Value(metal).write() + "}},{\"name\":\"P\u00e9s\"}]");
}
// Um banco em .gltf, com os dados e a imagem em arquivos ao lado dele; `buffer` e `image` são como o arquivo os chama.
static void bench(const fs::path& path, const std::string& buffer, const std::string& image) {
    std::string bytes(reinterpret_cast<const char*>(Corners.data()), Corners.size() * 4);
    bytes.append(reinterpret_cast<const char*>(Two.data()), Two.size() * 2);
    const std::string json = "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":60,\"uri\":\"" + buffer + "\"}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":48},{\"buffer\":0,\"byteOffset\":48,\"byteLength\":12}],"
                             "\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":4},{\"bufferView\":1,\"componentType\":5123,\"type\":\"SCALAR\",\"count\":6}],"
                             "\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node + ",\"images\":[{\"uri\":\"" + image + "\"}],\"textures\":[{\"source\":0}],"
                             "\"materials\":[{\"name\":\"Madeira\",\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}]}";
    write(path, json);
    if (buffer == "banco.bin" || buffer == "dados/banco.bin") write(path.parent_path() / buffer, bytes);
}
static std::vector<uint8_t> picture(int width, int height = 1) { return encode_png(std::vector<uint8_t>(size_t(width) * size_t(height) * 4, 200).data(), width, height, 4); }

// ---- trazer ----
static void brings() {
    Editor e(room());
    teach_models(e, project.string());
    table(outside / "mesa.glb");
    Answer a = e.run("trazer", {{"arquivo", (outside / "mesa.glb").string()}, {"em", Vec3{1, 2, 0}}});
    check(a.ok && a.said.starts_with("mesa-") && e.scene().pieces.contains(a.said), "trazer cria a peça e diz o número dela: " + a.said);
    if (!a.ok) return;
    const Piece table_piece = e.scene().pieces.at(a.said);
    check(table_piece.name == "mesa" && table_piece.text("malha.arquivo") == "modelos/mesa.glb" && *table_piece.find("lugar.em") == Value(Vec3{1, 2, 0}) && table_piece.fields.size() == 2, "a peça aponta para o modelo, no lugar pedido, e fica com o material que veio nele");
    check(listing(project) == "modelos/\nmodelos/mesa.glb " + std::to_string(fs::file_size(outside / "mesa.glb")) + "\n" && read(project / "modelos/mesa.glb") == read(outside / "mesa.glb"), "o arquivo entra inteiro na pasta do projeto, e nada mais: " + listing(project));
    std::string why;
    const auto mesh = load_mesh((project / "modelos/mesa.glb").string(), why);
    check(mesh && mesh->materials.size() == 3 && mesh->materials[0].name == "Tampo" && mesh->materials[0].color.x == .8f, "e abre de lá, com o material dele: " + why);
    const Scene with = e.scene();
    const std::string kept = listing(project);
    check(e.undo().starts_with("trazer") && e.scene() == room() && listing(project) == kept, "desfazer tira a peça, e o arquivo fica na pasta");
    check(!e.redo().empty() && e.scene() == with, "refazer a devolve");

    a = e.run("trazer arquivo=" + quoted(outside / "mesa.glb") + " nome=\"Mesa grande\" numero=\"grande\" pai=\"sala\"");
    check(a.ok && a.said == "grande" && e.scene().pieces.at("grande").name == "Mesa grande" && e.scene().pieces.at("grande").parent == "sala" && listing(project) == kept, "o mesmo modelo, trazido de novo, vira outra peça e não se copia: " + a.said);
    a = e.run("trazer", {{"arquivo", (project / "modelos/mesa.glb").string()}, {"para", "outra"}});
    check(a.ok && e.scene().pieces.at(a.said).text("malha.arquivo") == "modelos/mesa.glb" && listing(project) == kept, "o que já está na pasta do projeto fica onde está: " + a.said);

    fs::create_directories(outside / "novo"), table(outside / "novo/mesa.glb", .5f);  // outro modelo com o mesmo nome
    const Scene before = e.scene();
    a = e.run("trazer", {{"arquivo", (outside / "novo/mesa.glb").string()}});
    check(!a.ok && a.said.find("novo/mesa.glb: já há no projeto um modelos/mesa.glb diferente") != a.said.npos && e.scene() == before && listing(project) == kept, "outro modelo com o mesmo nome não passa por cima: " + a.said);
    a = e.run("trazer", {{"arquivo", (outside / "novo/mesa.glb").string()}, {"para", "modelos/sala/de estar"}});
    check(a.ok && e.scene().pieces.at(a.said).text("malha.arquivo") == "modelos/sala/de estar/mesa.glb" && read(project / "modelos/sala/de estar/mesa.glb") == read(outside / "novo/mesa.glb"), "e entra na pasta dita em para: " + a.said);

    write(outside / "imagens/cor.png", picture(3)), bench(outside / "banco.gltf", "dados/banco.bin", "imagens/cor.png");
    a = e.run("trazer", {{"arquivo", (outside / "banco.gltf").string()}});
    check(a.ok && e.scene().pieces.at(a.said).text("malha.arquivo") == "modelos/banco.gltf", "um .gltf entra: " + a.said);
    for (const char* file : {"banco.gltf", "dados/banco.bin", "imagens/cor.png"}) check(read(project / "modelos" / file) == read(outside / file) && !read(outside / file).empty(), std::string("e leva o que fica ao lado dele: ") + file);
    const auto bench_mesh = load_mesh((project / "modelos/banco.gltf").string(), why);
    check(bench_mesh && bench_mesh->images.size() == 1 && bench_mesh->images[0].width == 3, "de lá ele abre com a imagem: " + why);
    check(bench_mesh && bench_mesh->image_files == std::vector<std::string>{(project / "modelos/imagens/cor.png").string()}, "e a malha diz de que arquivo ela veio, para quem a relê quando muda");
    check(listing(project).find(".parte") == std::string::npos, "nenhum arquivo pela metade fica na pasta");
    fs::copy_file(outside / "mesa.glb", outside / "MESA 2.GLB");
    a = e.run("trazer", {{"arquivo", (outside / "MESA 2.GLB").string()}});
    check(a.ok && e.scene().pieces.at(a.said).name == "MESA 2" && e.scene().pieces.at(a.said).text("malha.arquivo") == "modelos/MESA 2.GLB", "o nome da peça vem do arquivo, e maiúscula e espaço não atrapalham: " + a.said);

    Scene flat;
    flat.flat = true;
    Editor drawing(flat);
    teach_models(drawing, project.string());
    a = drawing.run("trazer", {{"arquivo", (outside / "mesa.glb").string()}, {"em", Vec2{10, 20}}});
    check(a.ok && drawing.scene().pieces.at(a.said).text("malha.arquivo") == "modelos/mesa.glb", "uma cena 2D também recebe modelo: " + a.said);
}

static void refuses() {
    fs::remove_all(project), fs::create_directories(project / "modelos");
    table(outside / "mesa.glb"), fs::copy_file(outside / "mesa.glb", project / "modelos/ja-veio.glb");
    const std::string whole = read(outside / "mesa.glb");
    write(outside / "cortado.glb", whole.substr(0, whole.size() / 2)), write(outside / "sem-fim.glb", whole.substr(0, whole.size() - 40));
    write(outside / "texto.glb", "isto não é um modelo\n"), write(outside / "vazio.glb", ""), write(outside / "foto.png", picture(2)), fs::create_directories(outside / "pasta.glb");
    Glb g;
    g.put(Corners, 5126, "VEC3", 3), g.put(std::vector<uint16_t>{0, 1, 2, 0, 2, 9}, 5123, "SCALAR", 1);
    g.save((outside / "indice.glb").string(), OneFace + Node);
    Glb k;
    k.put(Corners, 5126, "VEC3", 3), k.put(Two, 5123, "SCALAR", 1);
    k.save((outside / "material.glb").string(), "\"meshes\":[{\"primitives\":[{\"material\":7,\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node + ",\"materials\":[{}]");
    k.save((outside / "sem-face.glb").string(), "\"meshes\":[{\"primitives\":[{\"mode\":1,\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node);
    k.save((outside / "draco.glb").string(), OneFace + Node + ",\"extensionsRequired\":[\"KHR_draco_mesh_compression\"]");
    Glb inner;
    inner.put(Corners, 5126, "VEC3", 3), inner.put(Two, 5123, "SCALAR", 1);
    const int garbage = inner.put(std::vector<uint8_t>(40, 7), 0, nullptr, 1);
    inner.save((outside / "imagem-dentro.glb").string(), "\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node + ",\"images\":[{\"bufferView\":" + std::to_string(garbage) + ",\"mimeType\":\"image/png\"}],"
                                                            "\"textures\":[{\"source\":0}],\"materials\":[{\"pbrMetallicRoughness\":{\"baseColorTexture\":{\"index\":0}}}]");
    write(outside / "ruim.png", "não é imagem"), write(outside.parent_path() / "fora.png", picture(2)), write(outside.parent_path() / "dados.bin", std::string(60, '\0'));
    bench(outside / "sem-imagem.gltf", "banco.bin", "falta.png"), bench(outside / "imagem-ruim.gltf", "banco.bin", "ruim.png"), bench(outside / "imagem-fora.gltf", "banco.bin", "../fora.png");
    bench(outside / "imagem-longe.gltf", "banco.bin", "/etc/hostname"), bench(outside / "dados-fora.gltf", "../dados.bin", "imagens/cor.png"), bench(outside / "sem-dados.gltf", "sumiu.bin", "imagens/cor.png");
    write(outside / "imagens/cor.png", picture(3)), bench(outside / "banco.gltf", "banco.bin", "imagens/cor.png");

    Editor e(room());
    teach_models(e, project.string());
    const std::string scene = e.scene().write(), folder = listing(project);
    const auto refused = [&](Editor& editor, const std::string& line, const std::string& why) {
        const Answer a = editor.run(line);
        check(!a.ok && a.said.find(why) != a.said.npos, line.substr(0, line.find('=')) + "… → " + a.said + "   (esperava: " + why + ")");
        check(editor.scene().write() == scene && listing(project) == folder && editor.undo().empty(), "recusado, a cena e a pasta ficam como estavam: " + why);
    };
    const std::pair<const char*, const char*> broken[] = {
        {"cortado.glb", "cortado.glb: não é um glTF 2.0 inteiro"},
        {"sem-fim.glb", "sem-fim.glb: não é um glTF 2.0 inteiro"},
        {"texto.glb", "texto.glb: não é um glTF 2.0 inteiro"},
        {"vazio.glb", "vazio.glb: não consegui ler, ou está vazio"},
        {"foto.png", "foto.png: o modelo é um arquivo .glb ou .gltf"},
        {"nao-existe.glb", "nao-existe.glb: não há este arquivo"},
        {"pasta.glb", "pasta.glb: não há este arquivo"},
        {"indice.glb", "indice.glb: o modelo aponta para dados que não existem"},
        {"material.glb", "material.glb: não é um glTF 2.0 inteiro"},
        {"sem-face.glb", "sem-face.glb: o modelo não tem nenhuma face"},
        {"draco.glb", "draco.glb: o modelo só se lê com KHR_draco_mesh_compression"},
        {"sem-imagem.gltf", "sem-imagem.gltf: a imagem falta.png falta, ou não é PNG nem JPEG"},
        {"imagem-ruim.gltf", "imagem-ruim.gltf: a imagem ruim.png falta, ou não é PNG nem JPEG"},
        {"imagem-dentro.glb", "imagem-dentro.glb: a imagem número 1, de dentro do arquivo, não é PNG nem JPEG"},
        {"imagem-fora.gltf", "imagem-fora.gltf: a imagem ../fora.png fica fora da pasta do modelo"},
        {"imagem-longe.gltf", "imagem-longe.gltf: a imagem /etc/hostname fica fora da pasta do modelo"},
        {"dados-fora.gltf", "dados-fora.gltf: os dados do modelo estão em ../dados.bin"},
        {"sem-dados.gltf", "sem-dados.gltf: faltam os dados do modelo"},
    };
    for (const auto& [file, why] : broken) refused(e, "trazer arquivo=" + quoted(outside / file), why);
    const std::string good = "trazer arquivo=" + quoted(outside / "mesa.glb");
    for (const auto& [rest, why] : {std::pair{" para=\"../fora\"", "trazer: para: é uma pasta do projeto"}, {" para=\"/tmp/fora\"", "trazer: para: é uma pasta do projeto"}, {" para=\"modelos/../..\"", "trazer: para: é uma pasta do projeto"}, {" para=\"\"", "trazer: para: é uma pasta do projeto"},
                                    {" em=[1]", "lugar.em"}, {" numero=\"sala\"", "trazer: numero: já há uma peça sala"}, {" pai=\"quarto\"", "trazer: pai: não há peça quarto"}, {" nome=3", "trazer: nome: é um \"texto\""}, {" rapido=true", "trazer: não usa rapido"}})
        refused(e, good + rest, why);
    refused(e, "trazer", "trazer: falta arquivo, o .glb ou .gltf");
    fs::copy_file(outside / "mesa.glb", outside / "com\\barra.glb");
    refused(e, "trazer arquivo=" + quoted(outside / "com\\barra.glb"), "barra.glb: o nome do arquivo tem letra que a cena não guarda: mude o nome");
    const Answer together = e.run(std::vector<std::string>{good + " para=\"juntos/aqui\"", "mover peca=\"quarto\" em=[0, 0, 0]"});
    check(!together.ok && together.said.starts_with("comando 2, ") && e.scene().write() == scene && listing(project) == folder, "se o comando seguinte não vale, o modelo que já tinha entrado sai, com a pasta feita para ele: " + listing(project));

    // O limite de peso conta o modelo e o que vai ao lado dele.
    const uintmax_t model = fs::file_size(outside / "mesa.glb"), bench_text = fs::file_size(outside / "banco.gltf"), beside = fs::file_size(outside / "banco.bin") + fs::file_size(outside / "imagens/cor.png");
    Editor tight(room()), tight_beside(room()), exact(room()), exact_beside(room());
    teach_models(tight, project.string(), model - 1), teach_models(tight_beside, project.string(), bench_text + beside - 1), teach_models(exact, project.string(), model), teach_models(exact_beside, project.string(), bench_text + beside);
    refused(tight, good, "mesa.glb: pesa 0.00 MB com o que vai ao lado dele, e o limite é 0.00 MB");
    refused(tight_beside, "trazer arquivo=" + quoted(outside / "banco.gltf"), "banco.gltf: pesa ");
    check(exact.run(good + " para=\"no-limite\"").ok && exact_beside.run("trazer arquivo=" + quoted(outside / "banco.gltf") + " para=\"no-limite\"").ok, "no limite exato, entra");
    fs::remove_all(project / "no-limite");
    Editor tiny(room());                                    // o peso é visto antes de abrir: um arquivo enorme nem chega a ser lido
    teach_models(tiny, project.string(), 10);
    refused(tiny, "trazer arquivo=" + quoted(outside / "texto.glb"), "texto.glb: pesa ");

    if (geteuid() != 0) {                                   // quem manda em tudo grava até onde não pode
        fs::create_directories(project / "trancada");
        fs::permissions(project / "trancada", fs::perms::owner_read | fs::perms::owner_exec);
        const std::string locked = listing(project);
        const Answer a = e.run(good + " para=\"trancada/dentro\"");
        check(!a.ok && a.said.find("mesa.glb: não consegui gravar trancada/dentro/mesa.glb") != a.said.npos && e.scene().write() == scene && listing(project) == locked, "onde não dá para gravar, diz, e não deixa sobra: " + a.said);
        fs::permissions(project / "trancada", fs::perms::owner_all), fs::remove_all(project / "trancada");
    }
}

// ---- o arquivo do material ----
static const std::string Stone = "# pedra do pátio\n[material]\nformato = 1\nnome = \"Pedra clara\"\ncor = [0.5, 0.25, 0.125]   # linear, como no glTF\naspereza = 0.75\nmetal = 0\n";
static void materials() {
    Flaws flaws;
    auto m = MaterialFile::read(Stone, flaws);
    check(m && flaws.empty() && m->look.name == "Pedra clara" && m->look.color.x == .5f && m->look.color.y == .25f && m->look.color.z == .125f && m->look.color.w == 1 && m->look.rough == .75f && m->look.metal == 0, "o material mais simples: cor, aspereza e metal");
    check(m && m->look.bump == 1 && m->look.cut == 0 && length(m->look.glow) == 0 && !m->look.two_sided && m->images[0].empty() && m->images[3].empty(), "o que falta fica no padrão: sem relevo a mais, sem recorte, sem brilho e de um lado só");
    m = MaterialFile::read("[material] # tudo\r\nformato = 1\r\ncor = [1, 0.5, 0, 0.25]\r\naspereza = 0\r\nmetal = 1\r\nrelevo = 2.5\r\nbrilho = [0, 3, 1000]\r\nrecorte = 0.5\r\ndois_lados = true\r\n"
                           "imagem.cor = \"materiais/a.png\"\r\nimagem.superficie = \"materiais/b.jpg\"\r\nimagem.relevo = \"materiais/c.png\"\r\nimagem.brilho = \"materiais/d.png\"\r\n", flaws);
    check(m && m->look.color.w == .25f && m->look.rough == 0 && m->look.metal == 1 && m->look.bump == 2.5f && m->look.glow.y == 3 && m->look.glow.z == 1000 && m->look.cut == .5f && m->look.two_sided, "todos os campos, nos dois extremos dos limites" + (flaws.empty() ? std::string() : ": " + flaws[0].say()));
    check(m && m->images[0] == "materiais/a.png" && m->images[1] == "materiais/b.jpg" && m->images[2] == "materiais/c.png" && m->images[3] == "materiais/d.png", "as quatro imagens");

    const std::string head = "[material]\nformato = 1\n", base = head + "cor = [1, 1, 1]\naspereza = 1\nmetal = 0\n";
    const std::pair<std::string, const char*> bad[] = {
        {"", "falta a linha [material], com formato = 1, cor, aspereza e metal"},
        {"# só um comentário\n", "falta a linha [material]"},
        {"[material]\ncor = [1, 1, 1]\naspereza = 1\nmetal = 0\n", "linha 1, formato: falta formato = 1"},
        {"[material]\nformato = 2\nnovidade = true\n", "linha 2, formato: foi escrito para um Ateliê mais novo do que este, que lê até o formato 1"},
        {"[material]\nformato = 1.5\n" + base.substr(head.size()), "linha 2, formato: falta formato = 1"},
        {head + "aspereza = 1\nmetal = 0\n", "linha 1, cor: falta: é uma lista de três números de 0 a 1"},
        {head + "cor = [1, 1]\naspereza = 1\nmetal = 0\n", "linha 3, cor: é uma lista de três números de 0 a 1"},
        {head + "cor = [1, 1, 1, 1, 1]\naspereza = 1\nmetal = 0\n", "linha 3, cor: é uma lista"},
        {head + "cor = [1, 1, 1.01]\naspereza = 1\nmetal = 0\n", "linha 3, cor: é uma lista"},
        {head + "cor = [1, -0.1, 1]\naspereza = 1\nmetal = 0\n", "linha 3, cor: é uma lista"},
        {head + "cor = \"vermelho\"\naspereza = 1\nmetal = 0\n", "linha 3, cor: é uma lista"},
        {head + "cor = [1, 1, 1]\naspereza = 1.5\nmetal = 0\n", "linha 4, aspereza: é um número de 0 a 1"},
        {head + "cor = [1, 1, 1]\naspereza = -0.1\nmetal = 0\n", "linha 4, aspereza: é um número de 0 a 1"},
        {head + "cor = [1, 1, 1]\nmetal = 0\n", "linha 1, aspereza: falta: é um número de 0 a 1"},
        {head + "cor = [1, 1, 1]\naspereza = 1\n", "linha 1, metal: falta: é um número de 0 a 1"},
        {head + "cor = [1, 1, 1]\naspereza = 1\nmetal = \"sim\"\n", "linha 5, metal: é um número de 0 a 1"},
        {base + "relevo = 10.5\n", "linha 6, relevo: é um número de 0 a 10"},
        {base + "recorte = 2\n", "linha 6, recorte: é um número de 0 a 1"},
        {base + "brilho = [0, 0, 1001]\n", "linha 6, brilho: é uma lista de três números de 0 a 1000"},
        {base + "brilho = [1, 1]\n", "linha 6, brilho: é uma lista de três números"},
        {base + "dois_lados = 1\n", "linha 6, dois_lados: é true ou false"},
        {base + "nome = 3\n", "linha 6, nome: é um \"texto\""},
        {base + "imagem.cor = \"../fora.png\"\n", "linha 6, imagem.cor: é o caminho de uma imagem a partir da pasta do projeto"},
        {base + "imagem.relevo = \"/etc/hostname\"\n", "linha 6, imagem.relevo: é o caminho"},
        {base + "imagem.brilho = \"a//b.png\"\n", "linha 6, imagem.brilho: é o caminho"},
        {base + "imagem.superficie = \"\"\n", "linha 6, imagem.superficie: é o caminho"},
        {base + "imagem.cor = 3\n", "linha 6, imagem.cor: é o caminho"},
        {base + "cor_de_fundo = [0, 0, 0]\n", "linha 6, cor_de_fundo: o material tem formato, nome, cor, aspereza, metal"},
        {base + "imagem.fundo = \"a.png\"\n", "linha 6, imagem.fundo: o material tem"},
        {base + "\n[outro]\ncor = [0, 0, 0]\n", "linha 7: o arquivo tem uma tabela só, que começa pela linha [material]"},
        {base + "[material]\n", "linha 6: [material] já está na linha 1"},
        {"[material] sobra\n" + base.substr(11), "linha 1: o arquivo tem uma tabela só"},
        {"[material\n" + base.substr(11), "linha 1: o arquivo tem uma tabela só"},
        {"formato = 1\n" + base, "linha 1, formato: antes dos campos vem a linha [material]"},
        {base + "metal = 1\n", "linha 6, metal: o campo já está na linha 5"},
        {"\xEF\xBB\xBF" + base, "linha 1: o arquivo começa com uma marca invisível"},
        {base + "nome = \"\xFF\"\n", "linha 6: a linha não é UTF-8"},
        {base + "nome = \"a\x01\"\n", "linha 6: há na linha uma letra de controle"},
        {base + "<<<<<<< HEAD\n", "linha 6: sobrou aqui uma briga do git"},
        {base + "aspereza 1\n", "linha 6: não entendi a linha"},
        {head + "cor = [1, 1, 1]\naspereza = 1 2\nmetal = 0\n", "linha 4, aspereza: "},
        {head + "cor = [1, 1, 1\naspereza = 1\nmetal = 0\n", "linha 3, cor: "},
        {base + "nome = 'Pedra'\n", "linha 6, nome: "},
    };
    for (const auto& [text, why] : bad) {
        const auto refused = MaterialFile::read(text, flaws);
        check(!refused && !flaws.empty() && flaws[0].say().starts_with(why), "material estragado → " + (flaws.empty() ? std::string("passou") : flaws[0].say()) + "   (esperava: " + why + ")");
    }
    check(!MaterialFile::read(head + "cor = 1\naspereza = 2\nmetal = 3\nrelevo = 99\n", flaws) && flaws.size() == 4 && flaws[0].line == 3 && flaws[3].line == 6, "os defeitos vêm todos de uma vez, na ordem das linhas");

    // No disco: o nome, o lugar e as imagens.
    fs::remove_all(project);
    write(project / "materiais/pedra.material.toml", Stone), write(project / "materiais/pedra.toml", Stone), write(project.parent_path() / "fora.material.toml", Stone);
    write(project / "materiais/cor.png", picture(4, 2)), write(project / "materiais/texto.png", "não é imagem"), write(project / "materiais/larga.png", picture(MaterialFile::Widest + 1)), write(project / "materiais/justa.png", picture(MaterialFile::Widest));
    fs::create_directories(project / "materiais/pasta.png");
    const auto with = [&](const std::string& name, const std::string& image) { write(project / ("materiais/" + name + ".material.toml"), Stone + "imagem.cor = \"materiais/" + image + "\"\n"); return "materiais/" + name + ".material.toml"; };
    std::string why;
    const std::string folder = project.string();
    check(MaterialFile::load(folder, "materiais/pedra.material.toml", why) && MaterialFile::load(folder, with("pintada", "cor.png"), why) && MaterialFile::load(folder, with("justa", "justa.png"), why), "o material se lê da pasta do projeto, com imagem até o limite: " + why);
    const std::pair<std::string, const char*> unreadable[] = {
        {"materiais/nao-ha.material.toml", "não consegui ler, ou está vazio"},
        {"materiais/pedra.toml", "o material se chama NOME.material.toml"},
        {"materiais/.material.toml", "o material se chama NOME.material.toml"},
        {"../fora.material.toml", "o material fica na pasta do projeto"},
        {(project.parent_path() / "fora.material.toml").string(), "o material fica na pasta do projeto"},
        {with("sem-imagem", "sumiu.png"), "imagem.cor: não há materiais/sumiu.png na pasta do projeto"},
        {with("texto", "texto.png"), "imagem.cor: materiais/texto.png não é PNG nem JPEG"},
        {with("larga", "larga.png"), "imagem.cor: materiais/larga.png tem 8193 × 1 pontos, e o limite é 8192 de lado"},
        {with("pasta", "pasta.png"), "imagem.cor: não há materiais/pasta.png na pasta do projeto"},
    };
    for (const auto& [file, expected] : unreadable) check(!MaterialFile::load(folder, file, why) && why.starts_with(expected), "material que não serve → " + why + "   (esperava: " + expected + ")");
    write(project / "materiais/longo.material.toml", Stone + std::string(70000, '#'));
    write(project / "materiais/ruim.material.toml", Stone + "relevo = 30\n");
    check(!MaterialFile::load(folder, "materiais/longo.material.toml", why) && why.starts_with("passa de 64 KB") && !MaterialFile::load(folder, "materiais/ruim.material.toml", why) && why.starts_with("linha 8, relevo: é um número de 0 a 10"), "texto grande demais, e o defeito com a linha: " + why);
}

// ---- revestir, e a malha que se desenha ----
static void coats() {
    fs::remove_all(project);
    table(outside / "mesa.glb");
    write(project / "materiais/pedra.material.toml", Stone), write(project / "materiais/cor.png", picture(4, 2));
    write(project / "materiais/ferro.material.toml", "[material]\nformato = 1\ncor = [0.25, 0.25, 0.25]\naspereza = 0.5\nmetal = 1\nimagem.cor = \"materiais/cor.png\"\nimagem.relevo = \"materiais/cor.png\"\n");
    write(project / "materiais/ruim.material.toml", Stone + "relevo = 30\n"), write(project / "materiais/pedra.toml", Stone);
    Editor e(room());
    teach_models(e, project.string());
    const auto does = [&](const std::string& line) { const Answer a = e.run(line); check(a.ok, line + " → " + a.said); };
    const auto field = [&](const char* name) { return e.scene().pieces.at("mesa").text(name); };
    does("trazer arquivo=" + quoted(outside / "mesa.glb") + " numero=\"mesa\"");
    std::string why;
    const std::string model = (project / "modelos/mesa.glb").string();
    const auto parts = model_parts(model, why);
    check(parts && *parts == std::vector<std::string>{"Tampo", "Pés", "sem material"}, "as partes do modelo são os materiais que vieram nele, mais o trecho que veio sem nenhum: " + why);
    const Scene bare = e.scene();
    does("revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\"");
    check(field("material.arquivo") == "materiais/pedra.material.toml" && e.scene().pieces.at("mesa").fields.size() == 2, "revestir dá o material à peça inteira");
    does("revestir peca=\"mesa\" material=\"materiais/ferro.material.toml\" parte=2");
    check(field("material.parte_2") == "materiais/ferro.material.toml" && field("material.arquivo") == "materiais/pedra.material.toml", "ou a uma parte, pelo número");
    does("revestir peca=\"mesa\" material=\"materiais/ferro.material.toml\" parte=\"Tampo\""), does("revestir peca=\"mesa\" material=\"materiais/ferro.material.toml\" parte=\"sem material\"");
    check(field("material.parte_1") == "materiais/ferro.material.toml" && field("material.parte_3") == "materiais/ferro.material.toml", "ou pelo nome do material que veio nela");
    does("revestir peca=\"mesa\" parte=\"Tampo\""), does("revestir peca=\"mesa\" parte=3");
    const Scene dressed = e.scene();
    check(field("material.parte_1").empty() && field("material.parte_3").empty() && field("material.parte_2") == "materiais/ferro.material.toml", "sem material, a parte volta ao da peça inteira");
    check(e.undo().starts_with("revestir") && e.undo().starts_with("revestir") && field("material.parte_1") == "materiais/ferro.material.toml" && field("material.parte_3") == "materiais/ferro.material.toml" && !e.redo().empty() && !e.redo().empty() && e.scene() == dressed, "revestir se desfaz e se refaz");

    const std::string before = e.scene().write(), folder = listing(project);
    const std::pair<const char*, const char*> refused[] = {
        {"revestir peca=\"sala\" material=\"materiais/pedra.material.toml\"", "revestir: sala: não tem malha.arquivo; material é para a peça que mostra um modelo"},
        {"revestir peca=\"quarto\" material=\"materiais/pedra.material.toml\"", "revestir: peca: não há peça quarto"},
        {"revestir material=\"materiais/pedra.material.toml\"", "revestir: falta peca, a peça"},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=4", "revestir: parte: 4 não é parte de modelos/mesa.glb, que tem 1 \"Tampo\", 2 \"Pés\", 3 \"sem material\""},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=0", "revestir: parte: 0 não é parte de modelos/mesa.glb"},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=1.5", "revestir: parte: 1.5 não é parte de modelos/mesa.glb"},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=\"Gaveta\"", "revestir: parte: \"Gaveta\" não é parte de modelos/mesa.glb"},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=true", "revestir: parte: true não é parte de modelos/mesa.glb"},
        {"revestir peca=\"mesa\" material=\"materiais/nao-ha.material.toml\"", "revestir: materiais/nao-ha.material.toml: não consegui ler, ou está vazio"},
        {"revestir peca=\"mesa\" material=\"materiais/ruim.material.toml\"", "revestir: materiais/ruim.material.toml: linha 8, relevo: é um número de 0 a 10"},
        {"revestir peca=\"mesa\" material=\"materiais/pedra.toml\"", "revestir: materiais/pedra.toml: o material se chama NOME.material.toml"},
        {"revestir peca=\"mesa\" material=\"../fora.material.toml\"", "revestir: ../fora.material.toml: o material fica na pasta do projeto"},
        {"revestir peca=\"mesa\" material=3", "revestir: material: é um \"texto\""},
        {"revestir peca=\"mesa\" parte=1", "revestir: material: a peça não tem material.parte_1 para tirar"},
        {"mudar peca=\"mesa\" campo=\"material.arquivo\" valor=3", "mudar: material.arquivo: é um \"texto\""},
        {"mudar peca=\"mesa\" campo=\"malha.arquivo\" valor=[1, 2]", "mudar: malha.arquivo: é um \"texto\""},
    };
    for (const auto& [line, expected] : refused) {
        const Answer a = e.run(line);
        check(!a.ok && a.said.starts_with(expected), std::string(line) + " → " + a.said);
        check(e.scene().write() == before && listing(project) == folder, std::string(line) + " não mudou nada");
    }
    Glb twins;
    twins.put(Corners, 5126, "VEC3", 3), twins.put(Two, 5123, "SCALAR", 1);
    twins.save((project / "modelos/iguais.glb").string(), "\"meshes\":[{\"primitives\":[{\"material\":0,\"attributes\":{\"POSITION\":0},\"indices\":1},{\"material\":1,\"attributes\":{\"POSITION\":0},\"indices\":1}]}]," + Node + ",\"materials\":[{\"name\":\"Liso\"},{\"name\":\"Liso\"}]");
    does("trazer arquivo=" + quoted(project / "modelos/iguais.glb") + " numero=\"iguais\"");
    Answer a = e.run("revestir peca=\"iguais\" material=\"materiais/pedra.material.toml\" parte=\"Liso\"");
    check(!a.ok && a.said.starts_with("revestir: parte: modelos/iguais.glb tem 2 partes chamadas \"Liso\": diga o número. Ele tem 1 \"Liso\", 2 \"Liso\""), "duas partes com o mesmo nome pedem o número: " + a.said);
    does("mudar peca=\"iguais\" campo=\"malha.arquivo\" valor=\"modelos/sumiu.glb\"");
    a = e.run("revestir peca=\"iguais\" material=\"materiais/pedra.material.toml\" parte=1");
    check(!a.ok && a.said.starts_with("revestir: modelos/sumiu.glb: "), "sem o modelo, não há como achar a parte: " + a.said);

    // A peça de dentro de uma peça pronta também se reveste, e a cena guarda só a escolha desta cópia.
    write(project / "pecas/porta.cena.toml", "[cena]\nformato = 1\ntipo = \"3d\"\n\n[trinco]\nnome = \"Trinco\"\nmalha.arquivo = \"modelos/mesa.glb\"\n");
    Library library(project.string());
    Editor house(room(), &library, "casa.cena.toml");
    teach_models(house, project.string());
    a = house.run(std::vector<std::string>{"usar arquivo=\"pecas/porta.cena.toml\" numero=\"porta\"", "revestir peca=\"porta/trinco\" material=\"materiais/ferro.material.toml\" parte=\"Tampo\""});
    const auto latch = house.scene().pieces.find("porta/trinco");
    check(a.ok && latch != house.scene().pieces.end() && latch->second.fields.size() == 1 && latch->second.text("material.parte_1") == "materiais/ferro.material.toml" && latch->second.name.empty(), "a peça de dentro de uma peça pronta se reveste: " + a.said);
    Flaws none;
    const Scene whole = library.whole(house.scene(), "casa.cena.toml", none);
    const auto inside = whole.pieces.find("porta/trinco");
    check(none.empty() && inside != whole.pieces.end() && chosen_material(inside->second, 0) == "materiais/ferro.material.toml" && chosen_material(inside->second, 1).empty() && inside->second.text("malha.arquivo") == "modelos/mesa.glb", "e quem desenha a cena inteira acha o modelo e a escolha");

    // A malha que se desenha: cada parte com o material que a peça escolheu.
    const auto mesh = load_mesh(model, why);
    if (!mesh) return check(false, "a mesa não abriu: " + why);
    const auto wear = [&](const Piece& piece, Mesh& out) { out = *mesh, why.clear(); return dress(out, piece, project.string(), why); };
    Mesh out;
    check(wear(bare.pieces.at("mesa"), out) && out.materials[0].color.x == .8f && out.materials[0].name == "Tampo" && out.images.empty(), "sem escolha, a peça fica com o material que veio no modelo");
    check(wear(dressed.pieces.at("mesa"), out), "a peça revestida abre: " + why);
    const Material &top = out.materials[0], &legs = out.materials[1], &rest = out.materials[2];
    check(top.color.x == .5f && top.color.y == .25f && top.rough == .75f && top.metal == 0 && top.name == "Pedra clara" && top.color_image < 0 && rest.color.x == .5f && rest.name == "Pedra clara", "o material da peça inteira vale nas partes que não escolheram");
    check(legs.color.x == .25f && legs.rough == .5f && legs.metal == 1 && legs.name == "Pés", "e a parte que escolheu fica com o dela; sem nome no arquivo, continua a se chamar como no modelo");
    check(out.images.size() == 2 && legs.color_image == 0 && legs.normal_image == 1 && legs.surface_image < 0 && out.images[0].width == 4 && out.images[0].height == 2 && out.images[0].channels == 4 && out.images[0].data[0] == 200, "as imagens do material entram na malha");
    check(out.image_files == std::vector<std::string>(2, (project / "materiais/cor.png").string()), "e com o arquivo de que cada uma veio");
    check(out.points.size() == mesh->points.size() && out.indices == mesh->indices && out.levels[0].parts.size() == 3, "a forma não muda");
    Piece odd = dressed.pieces.at("mesa");
    odd.fields.insert_or_assign("material.parte_4", "materiais/pedra.material.toml");
    check(!wear(odd, out) && why == "material.parte_4: o modelo tem 3 partes, contadas de 1", "parte que o modelo não tem: " + why);
    odd.fields.erase("material.parte_4"), odd.fields.insert_or_assign("material.parte_x", "materiais/pedra.material.toml");
    check(!wear(odd, out) && why.starts_with("material.parte_x: "), "nem parte sem número: " + why);
    odd.fields.erase("material.parte_x"), odd.fields.insert_or_assign("material.arquivo", "materiais/ruim.material.toml");
    check(!wear(odd, out) && why == "materiais/ruim.material.toml: linha 8, relevo: é um número de 0 a 10", "material estragado diz o arquivo e a linha: " + why);
    fs::remove(project / "materiais/cor.png");
    check(!wear(dressed.pieces.at("mesa"), out) && why.starts_with("materiais/ferro.material.toml: imagem.cor: não há materiais/cor.png"), "imagem que sumiu depois: " + why);
    Piece moved = dressed.pieces.at("mesa");
    moved.fields.insert_or_assign("lugar.em", Vec3{9, 9, 9}), moved.name = "Outra";
    check(dressing(moved) == dressing(dressed.pieces.at("mesa")) && dressing(bare.pieces.at("mesa")).empty() && dressing(odd) != dressing(moved), "duas peças com as mesmas escolhas são desenhadas com a mesma malha");
}

// ---- quem atende um agente confere os caminhos ----
static void watched() {
    fs::remove_all(project), fs::create_directories(project);
    write(outside / "imagens/cor.png", picture(3)), bench(outside / "banco.gltf", "dados/banco.bin", "imagens/cor.png");
    write(project / "materiais/cor.png", picture(2)), write(project / "materiais/pedra.material.toml", Stone + "imagem.cor = \"materiais/cor.png\"\n");
    Editor e(room());
    teach_models(e, project.string());
    const Arguments bring{{"arquivo", (outside / "banco.gltf").string()}, {"numero", "banco"}};
    std::string closed;
    std::vector<std::string> asked;
    const Forbids forbids = [&](const std::string& path) { asked.push_back(path); return path == closed ? std::string("fechado") : std::string(); };
    e.watch({.forbids = forbids});
    const Scene before = e.scene();
    const std::string kept = listing(project);
    for (const auto& [path, says] : {std::pair{outside / "banco.gltf", ": fechado"}, {outside / "dados/banco.bin", ": dados/banco.bin, ao lado dele: fechado"}, {outside / "imagens/cor.png", ": imagens/cor.png, ao lado dele: fechado"},
                                     {project / "modelos/banco.gltf", ": modelos/banco.gltf: fechado"}, {project / "modelos/banco.gltf.parte", ": modelos/banco.gltf.parte: fechado"},
                                     {project / "modelos/dados/banco.bin", ": modelos/dados/banco.bin: fechado"}, {project / "modelos/imagens/cor.png.parte", ": modelos/imagens/cor.png.parte: fechado"}}) {
        closed = path.string();
        const Answer a = e.run("trazer", bring);
        check(!a.ok && a.said == "trazer: " + (outside / "banco.gltf").string() + says && e.scene() == before && listing(project) == kept, "trazer pergunta por " + path.filename().string() + " antes: " + a.said);
    }
    // O que já foi copiado sai da pasta se o pedido não vale: por quem confere no fim, por outro comando, ou por uma exceção.
    closed.clear();
    e.watch({.after = [&](const Change&) { return std::string(listing(project) == kept ? "não copiou" : "no fim, não"); }, .forbids = forbids});
    Answer a = e.run("trazer", bring);
    check(a.said == "no fim, não" && e.scene() == before && listing(project) == kept, "a recusa do fim tira os arquivos: " + a.said);
    e.watch({.forbids = forbids});
    e.teach(Command{"estourar", "Dá errado.", {}, [](Change&, const Arguments&) -> std::string { throw std::runtime_error("bum"); }});
    const std::string line = "trazer arquivo=" + quoted(outside / "banco.gltf");
    bool thrown = false;
    try { e.run(std::vector<std::string>{line, "estourar"}); } catch (const std::runtime_error&) { thrown = true; }
    check(thrown && e.scene() == before && listing(project) == kept, "a exceção do comando seguinte também");
    check(e.run("trazer", bring).ok && fs::exists(project / "modelos/dados/banco.bin"), "sem nada fechado, traz");

    const Scene with = e.scene();
    const std::string dress = "revestir peca=\"banco\" material=\"materiais/pedra.material.toml\"";
    for (const auto& [path, command, says] : {std::tuple{project / "materiais/pedra.material.toml", dress, "materiais/pedra.material.toml: fechado"}, {project / "materiais/cor.png", dress, "materiais/pedra.material.toml: imagem.cor: materiais/cor.png: fechado"},
                                              {project / "modelos/banco.gltf", dress + " parte=1", "modelos/banco.gltf: fechado"}, {project / "modelos/dados/banco.bin", dress + " parte=1", "modelos/banco.gltf: dados/banco.bin, ao lado dele: fechado"}}) {
        closed = path.string(), a = e.run(command);
        check(!a.ok && a.said == "revestir: " + std::string(says) && e.scene() == with, "revestir pergunta por " + path.filename().string() + " antes: " + a.said);
    }
    closed.clear();
    check(e.run(dress + " parte=1").ok, "e sem nada fechado, reveste");
}

// ---- a ferramenta, e o guia ----
static void tool(const std::string& docs, const std::string& program) {
    fs::remove_all(project);
    table(outside / "mesa.glb");
    write(project / "materiais/pedra.material.toml", Stone), write(project / "fase.cena.toml", "[cena]\nformato = 1\ntipo = \"3d\"\n");
    const auto run = [&](const std::string& with) { return std::system(("cd '" + project.string() + "' && '" + program + "' " + with + " > saida.txt 2>&1").c_str()) == 0; };
    check(run("--fazer fase.cena.toml 'trazer arquivo=" + quoted(outside / "mesa.glb") + " numero=\"mesa\"' 'revestir peca=\"mesa\" material=\"materiais/pedra.material.toml\" parte=\"Tampo\"'"), "a ferramenta traz e reveste num arquivo: " + read(project / "saida.txt"));
    check(read(project / "fase.cena.toml") == "[cena]\nformato = 1\ntipo = \"3d\"\n\n[mesa]\nnome = \"mesa\"\nmalha.arquivo = \"modelos/mesa.glb\"\nmaterial.parte_1 = \"materiais/pedra.material.toml\"\n" && fs::exists(project / "modelos/mesa.glb"), "e a cena guarda as duas escolhas, uma por linha");
    const std::string before = read(project / "fase.cena.toml");
    write(outside / "texto.glb", "isto não é um modelo\n");
    check(!run("--fazer fase.cena.toml 'trazer arquivo=" + quoted(outside / "texto.glb") + "'") && read(project / "fase.cena.toml") == before && read(project / "saida.txt").find("texto.glb: não é um glTF 2.0 inteiro") != std::string::npos && !fs::exists(project / "modelos/texto.glb"), "o estragado é recusado com o arquivo e o motivo: " + read(project / "saida.txt"));
    check(run("--comandos") && read(project / "saida.txt").find("trazer arquivo= [nome=] [numero=] [pai=] [em=] [para=]") != std::string::npos && read(project / "saida.txt").find("revestir peca= [material=] [parte=]") != std::string::npos, "e a lista de comandos traz os dois");

    Editor editor;
    teach_models(editor, project.string());
    const std::string commands = read(docs + "/comandos.md"), guide = read(docs + "/materiais.md");
    check(!commands.empty() && !guide.empty(), "os guias estão em " + docs);
    for (const Command& c : editor.commands()) if (c.name == "trazer" || c.name == "revestir") {
        const size_t at = commands.find("| `" + c.name + "` |");
        const std::string row = at == std::string::npos ? "" : commands.substr(at, commands.find('\n', at) - at);
        check(!row.empty() && guide.find("`" + c.name + "`") != std::string::npos, "os guias contam o comando " + c.name);
        for (const Rule& r : c.rules) check(row.find("`" + r.name + "`") != std::string::npos && guide.find("`" + r.name + "`") != std::string::npos, "e o parâmetro " + r.name + " de " + c.name);
    }
    for (const char* field : {"formato", "nome", "cor", "aspereza", "metal", "relevo", "brilho", "recorte", "dois_lados", "imagem.cor", "imagem.superficie", "imagem.relevo", "imagem.brilho", "material.arquivo", "material.parte_2", "malha.arquivo"})
        check(guide.find("`" + std::string(field) + "`") != std::string::npos, "o guia dos materiais conta o campo " + std::string(field));
    // O exemplo do guia é um material que se lê.
    const size_t from = guide.find("```toml\n", guide.find("## O material")), to = guide.find("```", from + 8);
    Flaws flaws;
    check(from != std::string::npos && MaterialFile::read(guide.substr(from + 8, to - from - 8), flaws), "o exemplo do guia se lê" + (flaws.empty() ? std::string() : ": " + flaws[0].say()));
}

int main(int count, char** words) {
    if (count != 4) return 2;
    const fs::path here = fs::path(words[1]) / ("atelie-trazer-" + std::to_string(fs::file_time_type::clock::now().time_since_epoch().count()));
    outside = here / "fora/baixados", project = here / "projeto";
    fs::create_directories(outside), fs::create_directories(project);
    brings(), refuses(), materials(), coats(), watched(), tool(words[2], words[3]);
    std::error_code bad;
    fs::remove_all(here, bad);
    printf("%d conferências, %d erros\n", done, errors);
    return errors != 0;
}
