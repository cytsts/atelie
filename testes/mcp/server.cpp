// SPDX-License-Identifier: MIT
// O servidor MCP: a lista de ferramentas sai dos comandos do editor, um comando novo aparece sozinho, e pedido estragado vira resposta de erro.
// O resumo, as medidas e a foto são da cena como está agora, e nenhuma resposta passa do teto de tamanho. A foto, aqui, é de um fotógrafo de mentira
// e de programas de uma linha: o de verdade, com a placa de vídeo, está em photo.py.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
#include <tuple>

#include "atelie/image.h"
#include "atelie/import.h"
#include "atelie/json.h"
#include "atelie/mcp.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }

static Scene yard() {
    Scene s;
    s.pieces["mesa"] = {"Mesa de pedra", "", "", {{"lugar.em", Vec3{2, -1.25f, 0}}}};
    s.pieces["vaso"] = {"Vaso", "mesa", "", {{"lugar.em", Vec3{0.3f, 0, 0.75f}}}};
    return s;
}
static const Json* at(const Json& j, std::initializer_list<const char*> path) { const Json* now = &j; for (const char* key : path) if (now) now = now->find(key); return now; }
static std::string text(const Json* j) { const auto* t = j ? j->as<std::string>() : nullptr; return t ? *t : "<não é texto>"; }
static double number(const Json* j) { const auto* n = j ? j->as<double>() : nullptr; return n ? *n : NAN; }

// Manda uma mensagem e lê o que voltou: sempre uma linha só de JSON-RPC 2.0, com resultado ou com erro, ou então nada.
static Json send(Mcp& server, const std::string& message) {
    const std::string back = server.answer(message);
    if (back.empty()) return Json();
    std::string why;
    const auto j = Json::read(back, why);
    const bool whole = j && back.find('\n') == back.npos && text(j->find("jsonrpc")) == "2.0" && j->find("id") && !j->find("result") != !j->find("error");
    if (!whole) check(false, "resposta fora do formato: " + back + " para " + message);
    return whole ? *j : Json();
}
static Json ask(Mcp& server, const std::string& method, const std::string& params = "{}") {
    const Json back = send(server, "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"" + method + "\",\"params\":" + params + "}");
    if (number(back.find("id")) != 7) check(false, method + ": a resposta não diz de que pedido é");
    return back;
}
static std::string failed(const Json& back) { return back.find("error") ? Json(number(at(back, {"error", "code"}))).write() + " " + text(at(back, {"error", "message"})) : "sem erro: " + back.write(); }
struct Said { bool ok = false; std::string text; };
static Said call(Mcp& server, const std::string& tool, const std::string& arguments = "{}") {
    const Json back = ask(server, "tools/call", "{\"name\":\"" + tool + "\",\"arguments\":" + arguments + "}");
    if (back.find("error")) return {false, "protocolo " + failed(back)};
    const Json* content = at(back, {"result", "content"});
    const auto* list = content ? content->as<Json::List>() : nullptr;
    const Json* refused = at(back, {"result", "isError"});
    if (!list || list->size() != 1 || text(list->front().find("type")) != "text" || !refused || !refused->as<bool>()) return {false, "resultado fora do formato: " + back.write()};
    return {!*refused->as<bool>(), text(list->front().find("text"))};
}
static std::map<std::string, Json> listed(Mcp& server) {
    std::map<std::string, Json> found;
    const Json back = ask(server, "tools/list");
    const Json* tools = at(back, {"result", "tools"});
    if (const auto* list = tools ? tools->as<Json::List>() : nullptr) for (const Json& tool : *list) if (!found.emplace(text(tool.find("name")), tool).second) check(false, "a ferramenta " + text(tool.find("name")) + " veio duas vezes");
    return found;
}
static const char* const Fixed[] = {"desfazer", "refazer", "fazer", "ver", "gravar", "resumo", "medidas", "foto",
                                     "eventos_ver", "eventos_mudar", "eventos_renomear", "eventos_onde", "eventos_conferir", "eventos_testar", "eventos_gravar", "eventos_comecar"};  // as ferramentas que não são comando
static std::string names(const Json* list) { std::string s; if (const auto* all = list ? list->as<Json::List>() : nullptr) for (const Json& one : *all) s += text(&one) + " "; return s; }

// A lista é a do editor: cada comando, com cada parâmetro, e o que ele exige.
static void same_list(Editor& editor, Mcp& server, const char* when) {
    const auto tools = listed(server);
    check(tools.size() == editor.commands().size() + std::size(Fixed), std::string(when) + ": cada comando é uma ferramenta, e há mais as que não são comando");
    for (const Command& c : editor.commands()) {
        const auto found = tools.find(c.name);
        if (found == tools.end()) { check(false, std::string(when) + ": falta o comando " + c.name); continue; }
        const Json& tool = found->second;
        std::string needed;
        const auto* properties = at(tool, {"inputSchema", "properties"}) ? at(tool, {"inputSchema", "properties"})->as<Json::Object>() : nullptr;
        bool every = properties && properties->size() == c.rules.size();
        for (const Rule& r : c.rules) every = every && properties->contains(r.name) && !text(properties->at(r.name).find("description")).empty(), needed += r.needed ? r.name + " " : "";
        check(text(tool.find("description")) == c.about && every && names(at(tool, {"inputSchema", "required"})) == needed, std::string(when) + ": " + c.name + " diz para que serve, cada parâmetro e quais são exigidos");
        check(text(at(tool, {"inputSchema", "type"})) == "object" && at(tool, {"inputSchema", "additionalProperties"}) && *at(tool, {"inputSchema", "additionalProperties"}) == Json(false), c.name + " não aceita parâmetro a mais");
    }
    for (const char* name : Fixed) check(tools.contains(name) && !text(tools.at(name).find("description")).empty(), std::string(when) + ": há a ferramenta " + name);
}

static void list() {
    Editor editor(yard());
    Mcp server(editor);
    same_list(editor, server, "de saída");
    auto tools = listed(server);
    const Json* at_ = at(tools.at("mover"), {"inputSchema", "properties", "em"});
    check(text(at_->find("description")) == "o lugar a partir do pai: [x, y] em pontos na cena 2D, [x, y, z] em metros na 3D. Cada número vai de -1000000 a 1000000" && !at_->find("type"), "o parâmetro de lugar diz a regra do campo, e não só a do comando");
    const Json* name = at(tools.at("criar"), {"inputSchema", "properties", "nome"});
    check(text(name->find("type")) == "string" && number(name->find("maxLength")) == 200 && names(at(tools.at("criar"), {"inputSchema", "required"})) == "nome ", "o texto diz quantas letras cabem");
    check(text(at(tools.at("mover"), {"inputSchema", "properties", "peca", "description"})).starts_with("a peça (o número fixo dela"), "a peça se diz pelo número fixo");

    // Um comando de mentira, ensinado com o servidor já aberto: aparece sem ninguém mexer no servidor.
    check(!tools.contains("pintar") && call(server, "pintar", "{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":0.5}").text.starts_with("protocolo -32602 não há a ferramenta pintar"), "antes de ensinar, o comando não existe");
    editor.teach(Rule{"vida.maxima", "quanto aguenta", Rule::Whole, 1, 100});
    editor.teach(Command{"pintar", "Pinta a peça de uma cor.",
                         {{"peca", "a peça", Rule::OnePiece}, {"cor", "o nome da cor", Rule::Text, 0, 20}, {"brilho", "de fosco a espelho", Rule::Number, 0, 1}, {"camadas", "demãos", Rule::Whole, 1, 8, false}, {"fosco", "sem brilho", Rule::Yes, 0, 0, false},
                          {"vida", "", Rule::Any, 0, 0, false, "vida.maxima"}, {"extra", "o que mais quiser", Rule::Any, -5, 5, false}},
                         [](Change& change, const Arguments& with) {
                             Piece& piece = change.edit(*with.at("peca").as<std::string>());
                             piece.fields.insert_or_assign("tinta.cor", with.at("cor")), piece.fields.insert_or_assign("tinta.brilho", with.at("brilho"));
                             return *with.at("cor").as<std::string>() == "invisível" ? std::string("essa cor não há") : std::string();
                         }});
    same_list(editor, server, "depois de ensinar");
    tools = listed(server);
    if (!tools.contains("pintar")) { check(false, "o comando ensinado com o servidor aberto não apareceu na lista"); return; }
    const auto of = [&](const char* parameter, const char* key) { return at(tools.at("pintar"), {"inputSchema", "properties", parameter, key}); };
    check(text(tools.at("pintar").find("description")) == "Pinta a peça de uma cor." && names(at(tools.at("pintar"), {"inputSchema", "required"})) == "peca cor brilho ", "o comando novo aparece, com o que exige");
    check(text(of("cor", "type")) == "string" && number(of("cor", "maxLength")) == 20 && text(of("cor", "description")) == "o nome da cor", "o texto dele com o limite");
    check(text(of("brilho", "type")) == "number" && number(of("brilho", "minimum")) == 0 && number(of("brilho", "maximum")) == 1, "o número dele com os limites");
    check(text(of("camadas", "type")) == "integer" && number(of("camadas", "minimum")) == 1 && number(of("camadas", "maximum")) == 8 && text(of("fosco", "type")) == "boolean", "o inteiro e o sim ou não");
    check(text(of("vida", "type")) == "integer" && number(of("vida", "maximum")) == 100 && text(of("vida", "description")) == "quanto aguenta", "e o que vale a regra de um campo do jogo");
    check(!of("extra", "type") && text(of("extra", "description")) == "o que mais quiser. Cada número vai de -5 a 5", "o que aceita qualquer coisa diz os limites por escrito");

    const Scene before = editor.scene();
    check(call(server, "pintar", "{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":0.5}").ok && editor.scene().pieces.at("mesa").text("tinta.cor") == "azul" && editor.scene().pieces.at("mesa").number("tinta.brilho") == 0.5, "e funciona pelo servidor");
    check(call(server, "desfazer").text == "desfeito: pintar" && editor.scene() == before, "desfaz como os outros");
    const std::pair<const char*, const char*> refusals[] = {
        {"{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":2}", "pintar: brilho: 2 passa do limite, que vai de 0 a 1"},
        {"{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":0.5,\"camadas\":2.5}", "pintar: camadas: é um número inteiro, sem vírgula"},
        {"{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":0.5,\"vida\":101}", "pintar: vida: 101 passa do limite, que vai de 1 a 100"},
        {"{\"peca\":\"mesa\",\"cor\":\"azul\",\"brilho\":0.5,\"fosco\":1}", "pintar: fosco: é true ou false"},
        {"{\"peca\":\"mesa\",\"cor\":\"azul-turquesa bem claro\",\"brilho\":0.5}", "pintar: cor: tem 23 letras, e cabem 20"},
        {"{\"peca\":\"mesa\",\"cor\":\"invisível\",\"brilho\":0.5}", "pintar: essa cor não há"},
    };
    for (const auto& [arguments, why] : refusals) { const Said said = call(server, "pintar", arguments); check(!said.ok && said.text == why && editor.scene() == before, std::string(arguments) + " → " + said.text); }

    editor.teach(Command{"ver", "Um comando do jogo com o nome de uma ferramenta nossa.", {}, [](Change&, const Arguments&) { return std::string(); }});
    tools = listed(server);
    check(tools.size() == editor.commands().size() + std::size(Fixed) - 1 && text(tools.at("ver").find("description")).starts_with("Mostra a cena"), "comando com o nome de uma ferramenta nossa não aparece duas vezes");
    const auto asks = [&](const char* tool, const char* parameter, const char* key) { return at(tools.at(tool), {"inputSchema", "properties", parameter, key}); };
    check(text(asks("ver", "desde", "type")) == "string" && text(asks("medidas", "pecas", "type")) == "array" && text(asks("medidas", "sozinhas", "type")) == "boolean" && names(at(tools.at("medidas"), {"inputSchema", "required"})) == "pecas ",
          "as que não são comando dizem o que aceitam");
    check(text(asks("foto", "lugar", "type")) == "array" && number(asks("foto", "alvo", "maxItems")) == 3 && text(asks("foto", "camera", "type")) == "string" && number(asks("foto", "largura", "minimum")) == Mcp::LeastSide &&
          number(asks("foto", "altura", "maximum")) == Mcp::MostSide && text(asks("foto", "largura", "type")) == "integer" && number(asks("foto", "abertura", "maximum")) == 170, "e a foto diz o teto de cada lado");
}

static void work() {
    Editor editor;
    Mcp server(editor);
    const Said bench = call(server, "criar", "{\"nome\":\"Banco de praça\",\"em\":[2,1,0]}");
    const std::string id = bench.text;
    check(bench.ok && id.starts_with("banco-de-praca-") && editor.scene().pieces.contains(id) && editor.scene().pieces.at(id).name == "Banco de praça" && *editor.scene().pieces.at(id).find("lugar.em") == Value(Vec3{2, 1, 0}), "criar responde o número da peça: " + id);
    const Scene made = editor.scene();
    check(call(server, "mover", "{\"peca\":\"" + id + "\",\"em\":[3,1,0.5]}").text == "feito" && *editor.scene().pieces.at(id).find("lugar.em") == Value(Vec3{3, 1, .5f}), "mover põe no lugar");
    const Scene moved = editor.scene();
    const Said seen = call(server, "ver");
    check(seen.ok && seen.text == moved.write() && seen.text.find("lugar.em = [3, 1, 0.5]") != std::string::npos, "ver mostra a cena como está");
    check(call(server, "desfazer").text == "desfeito: mover" && editor.scene() == made, "desfazer tira o mover");
    check(call(server, "desfazer").text == "desfeito: criar" && editor.scene() == Scene{}, "e depois o criar");
    const Said none = call(server, "desfazer");
    check(!none.ok && none.text == "não há o que desfazer" && editor.scene() == Scene{}, "sem mais o que desfazer, diz isso");
    check(call(server, "refazer").text == "refeito: criar" && call(server, "refazer").text == "refeito: mover" && editor.scene() == moved && !call(server, "refazer").ok, "refazer põe de volta, até onde havia");

    const Said two = call(server, "fazer", "{\"comandos\":[\"criar nome=\\\"Sala\\\" numero=\\\"sala\\\"\",\"prender peca=\\\"" + id + "\\\" pai=\\\"sala\\\"\"]}");
    check(two.ok && editor.scene().pieces.at(id).parent == "sala", "vários comandos de uma vez: " + two.text);
    check(call(server, "desfazer").ok && editor.scene() == moved, "saem com um desfazer só");
    const Said half = call(server, "fazer", "{\"comandos\":[\"criar nome=\\\"Sala\\\" numero=\\\"sala\\\"\",\"apagar peca=\\\"sofa\\\"\"]}");
    check(!half.ok && half.text == "comando 2, apagar: peca: não há peça sofa" && editor.scene() == moved, "se um não dá, nenhum vale: " + half.text);

    // O que cabe num campo da cena passa; o resto é recusado sem mudar nada.
    const auto set = [&](const char* value) { return call(server, "mudar", "{\"peca\":\"" + id + "\",\"campo\":\"teste.valor\",\"valor\":" + value + "}"); };
    const auto got = [&] { const Value* v = editor.scene().pieces.at(id).find("teste.valor"); return v ? v->write() : "nada"; };
    for (const auto& [value, kept] : {std::pair{"true", "true"}, {"-2.5", "-2.5"}, {"\"árvore\"", "\"árvore\""}, {"[1,2.5]", "[1, 2.5]"}, {"[\"a\",\"b\"]", "[\"a\", \"b\"]"}, {"[]", "[]"}}) check(set(value).ok && got() == kept, std::string("mudar aceita ") + value + ", e ficou " + got());
    for (const char* value : {"null", "{\"a\":1}", "[1,\"a\"]", "[[1]]", "[true]", "[null]"}) {
        const Said said = set(value);
        check(!said.ok && said.text.starts_with("mudar: valor: aqui cabe true ou false, número, texto") && got() == "[]", std::string("mudar recusa ") + value + ": " + said.text);
    }

    const Said unsaved = call(server, "gravar");
    check(!unsaved.ok && unsaved.text.starts_with("gravar: o servidor foi aberto sem arquivo"), "sem arquivo, gravar diz que não tem onde");
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("atelie-mcp-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    const std::string file = (folder / "fase.cena.toml").string();
    Mcp saving(editor, file), lost(editor, (folder / "nao-ha" / "fase.cena.toml").string());
    Flaws flaws;
    const Said saved = call(saving, "gravar");
    const auto read = Scene::load(file, flaws);
    check(saved.ok && saved.text == "gravado em " + file && read && *read == editor.scene(), "gravar escreve a cena no arquivo");
    const Said nowhere = call(lost, "gravar");
    check(!nowhere.ok && nowhere.text.starts_with("gravar: não consegui gravar"), "e diz quando não consegue: " + nowhere.text);
    fs::remove_all(folder);
}

// Cada pedido estragado tem a sua resposta de erro, com o número do JSON-RPC, e a cena fica como estava.
static void damaged() {
    Editor editor(yard());
    Mcp server(editor);
    const std::string before = editor.scene().write();
    const std::string ping = "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"ping\"";
    const std::pair<std::string, const char*> protocol[] = {
        {"{", "-32700 a mensagem não é JSON: na letra 2: esperava um \"texto\""}, {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"ping\"", "-32700 a mensagem não é JSON"}, {"\xFF\xFE", "-32700 a mensagem não é JSON"},
        {"mover peca=\"mesa\" em=[1, 2, 0]", "-32700 a mensagem não é JSON"}, {"[]", "-32600 a mensagem é um objeto só"}, {"[" + ping + "}]", "-32600 a mensagem é um objeto só"}, {"\"ping\"", "-32600 a mensagem é um objeto só"},
        {"7", "-32600 a mensagem é um objeto só"}, {"null", "-32600 a mensagem é um objeto só"}, {"{}", "-32600 a mensagem tem jsonrpc"}, {"{\"jsonrpc\":\"2.0\",\"id\":7}", "-32600 a mensagem tem jsonrpc"},
        {"{\"jsonrpc\":\"1.0\",\"id\":7,\"method\":\"ping\"}", "-32600 a mensagem tem jsonrpc"}, {"{\"jsonrpc\":2,\"id\":7,\"method\":\"ping\"}", "-32600 a mensagem tem jsonrpc"}, {"{\"id\":7,\"method\":\"ping\"}", "-32600 a mensagem tem jsonrpc"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":7}", "-32600 a mensagem tem jsonrpc"}, {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":null}", "-32600 a mensagem tem jsonrpc"},
        {"{\"jsonrpc\":\"2.0\",\"id\":{},\"method\":\"ping\"}", "-32600 id é um número ou um texto"}, {"{\"jsonrpc\":\"2.0\",\"id\":[7],\"method\":\"ping\"}", "-32600 id é um número ou um texto"},
        {"{\"jsonrpc\":\"2.0\",\"id\":null,\"method\":\"ping\"}", "-32600 id é um número ou um texto"}, {"{\"jsonrpc\":\"2.0\",\"id\":true,\"method\":\"ping\"}", "-32600 id é um número ou um texto"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"voar\"}", "-32601 não há o método voar"}, {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/voar\"}", "-32601 não há o método tools/voar"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"\"}", "-32601 não há o método "}, {ping + ",\"params\":[]}", "-32602 params é um objeto"}, {ping + ",\"params\":7}", "-32602 params é um objeto"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\"}", "-32602 falta name"}, {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{}}", "-32602 falta name"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":7}}", "-32602 falta name"}, {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"voar\"}}", "-32602 não há a ferramenta voar"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"mover\",\"arguments\":[]}}", "-32602 arguments é um objeto"},
        {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"apagar\",\"arguments\":\"mesa\"}}", "-32602 arguments é um objeto"},
    };
    for (const auto& [message, why] : protocol) {
        const Json back = send(server, message);
        const bool known = message.find("\"id\":7") != message.npos && message.back() == '}' && message[0] == '{';  // o erro volta com o número do pedido, quando dá para saber qual é
        check(failed(back).starts_with(why) && back.find("id") && (known ? number(back.find("id")) == 7 : back.find("id")->null()) && editor.scene().write() == before, message + " → " + failed(back));
    }
    std::string letters;
    for (int i = 0; i < 201; i++) letters += "ã";
    const std::tuple<const char*, std::string, const char*> refused[] = {
        {"mover", "{\"peca\":\"mesa\"}", "mover: falta em, o lugar a partir do pai"}, {"mover", "{}", "mover: falta peca, a peça"}, {"mover", "{\"peca\":\"mesa\",\"em\":[0,2000000,0]}", "mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000"},
        {"mover", "{\"peca\":\"mesa\",\"em\":[0,-1e300,0]}", "mover: em: -1e+300 passa do limite"}, {"mover", "{\"peca\":\"sofa\",\"em\":[1,2,3]}", "mover: peca: não há peça sofa"}, {"mover", "{\"peca\":\"mesa\",\"em\":[1,2,3],\"rapido\":true}", "mover: não usa rapido"},
        {"mover", "{\"peca\":7,\"em\":[1,2,3]}", "mover: peca: é o \"numero\" de uma peça"}, {"mover", "{\"peca\":\"mesa\",\"em\":[1,2]}", "mover: mesa, lugar.em: "}, {"mover", "{\"peca\":\"mesa\",\"em\":\"ali\"}", "mover: mesa, lugar.em: "},
        {"mover", "{\"peca\":\"mesa\",\"em\":{\"x\":1}}", "mover: em: aqui cabe true ou false, número, texto"}, {"girar", "{\"peca\":\"mesa\",\"giro\":[0,0,36001]}", "girar: giro: 36001 passa do limite, que vai de -36000 a 36000"},
        {"criar", "{\"nome\":\"" + letters + "\"}", "criar: nome: tem 201 letras, e cabem 200"}, {"criar", "{\"nome\":\"Outra\",\"numero\":\"mesa\"}", "criar: numero: já há uma peça mesa"}, {"criar", "{\"nome\":null}", "criar: nome: aqui cabe"},
        {"prender", "{\"peca\":\"mesa\",\"pai\":\"vaso\"}", "prender: mesa, pai: ela está dentro dela mesma, por vaso"}, {"desfazer", "{\"passos\":2}", "desfazer: não usa passos"}, {"ver", "{\"peca\":\"mesa\"}", "ver: não usa peca"},
        {"gravar", "{\"arquivo\":\"outro.cena.toml\"}", "gravar: não usa arquivo"}, {"fazer", "{}", "fazer: comandos é uma lista com pelo menos um texto"}, {"fazer", "{\"comandos\":[]}", "fazer: comandos é uma lista"}, {"fazer", "{\"comandos\":\"apagar peca=\\\"mesa\\\"\"}", "fazer: comandos é uma lista"},
        {"fazer", "{\"comandos\":[7]}", "fazer: comandos é uma lista"}, {"fazer", "{\"comandos\":[\"apagar peca=\\\"vaso\\\"\"],\"já\":true}", "fazer: não usa já"}, {"fazer", "{\"comandos\":[\"voar\"]}", "não há o comando voar"},
    };
    for (const auto& [tool, arguments, why] : refused) {
        const Said said = call(server, tool, arguments);
        check(!said.ok && said.text.starts_with(why) && editor.scene().write() == before, std::string(tool) + " " + arguments + " → " + said.text);
    }
    check(editor.undo().empty(), "nada do que foi recusado virou passo");

    // O que não se responde: aviso, resposta de quem está do outro lado, e linha em branco. Um aviso não roda ferramenta.
    for (const char* quiet : {"{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}", "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/voar\",\"params\":{}}", "{\"jsonrpc\":\"2.0\",\"id\":3,\"result\":{}}",
                              "{\"jsonrpc\":\"2.0\",\"id\":3,\"error\":{\"code\":-1,\"message\":\"x\"}}", "{\"jsonrpc\":\"2.0\",\"method\":\"tools/call\",\"params\":{\"name\":\"apagar\",\"arguments\":{\"peca\":\"mesa\"}}}", "", " \t\r\n"})
        check(server.answer(quiet).empty() && editor.scene().write() == before, std::string("não se responde a ") + quiet);

    const Json hello = ask(server, "initialize", "{\"protocolVersion\":\"2024-11-05\",\"capabilities\":{},\"clientInfo\":{\"name\":\"teste\",\"version\":\"1\"}}");
    check(text(at(hello, {"result", "protocolVersion"})) == "2024-11-05" && text(at(hello, {"result", "serverInfo", "name"})) == "atelie" && text(at(hello, {"result", "serverInfo", "version"})).find('.') != std::string::npos, "apresenta-se, na versão que o agente pediu");
    check(at(hello, {"result", "capabilities", "tools"}) && at(hello, {"result", "capabilities", "tools"})->as<Json::Object>() && text(at(hello, {"result", "instructions"})).find("desfazer") != std::string::npos, "diz que tem ferramentas, e como se usa");
    const Json* set = at(hello, {"result", "_meta", "atelie/ferramentas"});
    check(set && *set == Json(Mcp::Tools) && at(hello, {"result", "serverInfo"})->as<Json::Object>()->size() == 2, "diz a versão do conjunto de ferramentas em _meta, e o serverInfo fica só com o nome e a versão, que é o que o protocolo define");
    for (const auto& [asked, spoken] : {std::pair{"{\"protocolVersion\":\"2025-06-18\"}", "2025-06-18"}, {"{\"protocolVersion\":\"1999-01-01\"}", "2025-06-18"}, {"{\"protocolVersion\":7}", "2025-06-18"}, {"{}", "2025-06-18"}})
        check(text(at(ask(server, "initialize", asked), {"result", "protocolVersion"})) == spoken, std::string("a versão que não fala vira a que ele propõe: ") + asked);
    const Json pong = send(server, "{\"jsonrpc\":\"2.0\",\"id\":\"abc\",\"method\":\"ping\"}");
    check(text(pong.find("id")) == "abc" && pong.find("result") && pong.find("result")->as<Json::Object>() && pong.find("result")->as<Json::Object>()->empty(), "o número do pedido pode ser um texto, e volta igual");

    // Um comando do jogo que estoura não leva o servidor junto.
    editor.teach(Command{"estourar", "Dá errado.", {{"como", "de que jeito", Rule::Whole, 0, 1}}, [](Change&, const Arguments& with) -> std::string { if (*with.at("como").as<double>() == 0) throw std::runtime_error("bum"); throw 7; }});
    check(failed(ask(server, "tools/call", "{\"name\":\"estourar\",\"arguments\":{\"como\":0}}")) == "-32603 o servidor tropeçou: bum" && failed(ask(server, "tools/call", "{\"name\":\"estourar\",\"arguments\":{\"como\":1}}")) == "-32603 o servidor tropeçou", "comando que estoura vira erro, seja qual for o estouro");
    check(ask(server, "ping").find("result") && call(server, "ver").text == before, "e o servidor continua");
}

// Uma mensagem por linha, como o agente manda: linha em branco, fim de linha do Windows, linha grande demais e a última sem fim de linha.
static void lines() {
    Editor editor(yard());
    Mcp server(editor);
    FILE* in = tmpfile();
    FILE* out = tmpfile();
    if (!in || !out) { check(false, "não consegui criar os arquivos de teste"); return; }
    const std::string ping = "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"ping\"}";
    const std::string sent = ping + "\n\n{\"jsonrpc\"\n" + std::string(Mcp::MostMessage + 1, ' ') + ping + "\n" + ping + "\r\n" + std::string(Mcp::MostMessage - ping.size(), ' ') + ping + "\n{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/call\",\"params\":{\"name\":\"ver\"}}";
    fwrite(sent.data(), 1, sent.size(), in), rewind(in);
    server.serve(in, out);
    std::string got(size_t(ftell(out)), ' ');
    rewind(out);
    check(fread(got.data(), 1, got.size(), out) == got.size(), "li o que o servidor respondeu");
    fclose(in), fclose(out);
    std::vector<std::string> answers;
    for (size_t from = 0, end; (end = got.find('\n', from)) != got.npos; from = end + 1) answers.push_back(got.substr(from, end - from));
    const auto kind = [&](size_t i) { std::string why; const auto j = i < answers.size() ? Json::read(answers[i], why) : std::nullopt; return !j ? "não é JSON" : j->find("result") ? "certo " + Json(number(j->find("id"))).write() : failed(*j); };
    check(answers.size() == 6 && !got.empty() && got.back() == '\n', "seis respostas, uma por linha, e vieram " + std::to_string(answers.size()));
    check(kind(0) == "certo 1" && kind(1).starts_with("-32700 ") && kind(2) == "-32600 a mensagem passa de 1048576 bytes", "a linha em branco não conta, a estragada e a grande demais têm resposta: " + kind(1) + " | " + kind(2));
    check(kind(3) == "certo 1" && kind(4) == "certo 1" && kind(5) == "certo 2", "e as de depois continuam sendo atendidas, até a última, que veio sem fim de linha");
}

// Pedidos certos com um estrago ao acaso: o servidor responde uma linha de JSON-RPC, ou nada, e a cena nunca fica com defeito.
static void storm() {
    Editor editor(yard());
    Mcp server(editor);
    const std::string samples[] = {
        "{\"jsonrpc\":\"2.0\",\"id\":1,\"method\":\"initialize\",\"params\":{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{}}}", "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"tools/list\",\"params\":{}}",
        "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"tools/call\",\"params\":{\"name\":\"criar\",\"arguments\":{\"nome\":\"Banco\",\"pai\":\"mesa\",\"em\":[2,1,0]}}}",
        "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"tools/call\",\"params\":{\"name\":\"mover\",\"arguments\":{\"peca\":\"vaso\",\"em\":[3,-1.5,2e2]}}}", "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"desfazer\",\"arguments\":{}}}",
        "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{\"name\":\"fazer\",\"arguments\":{\"comandos\":[\"escalar peca=\\\"mesa\\\" escala=2\",\"anotar peca=\\\"vaso\\\" nota=\\\"cuidado\\\"\"]}}}",
        "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"mudar\",\"arguments\":{\"peca\":\"cena\",\"campo\":\"sol.altura\",\"valor\":35}}}", "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/call\",\"params\":{\"name\":\"apagar\",\"arguments\":{\"peca\":\"vaso\"}}}",
        "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\",\"params\":{\"name\":\"ver\"}}", "{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"tools/call\",\"params\":{\"name\":\"refazer\"}}",
    };
    const std::string_view pieces[] = {"\"", "\\", "{", "}", "[", "]", ",", ":", "-", ".", "e", "0", "9", " ", "null", "true", "\\u", "\xC3", std::string_view("\0", 1), "1e999", "cena", "mesa", "peca", "em", "id", "arguments", "1e6", "-1e7"};
    std::mt19937 dice(11);
    int answered = 0, worked = 0, refused = 0, wrong = 0;
    for (int i = 0; i < 20000; i++) {
        std::string message = samples[dice() % std::size(samples)];
        for (unsigned k = 0, times = dice() % 3; k < times; k++) {
            const size_t where = dice() % (message.size() + 1);
            const std::string_view piece = pieces[dice() % std::size(pieces)];
            switch (dice() % 3) {
            case 0: message.insert(where, piece); break;
            case 1: message.erase(where, 1 + dice() % 4); break;
            default: message.replace(where, std::min<size_t>(piece.size(), message.size() - where), piece); break;
            }
        }
        const Json back = send(server, message);
        if (back.null()) continue;
        answered++, wrong += back.find("error") != nullptr;
        if (const Json* refusal = at(back, {"result", "isError"})) (*refusal == Json(true) ? refused : worked)++;
        if (i % 500 == 0 && !editor.scene().flaws().empty()) check(false, "a cena ficou com defeito depois de " + message);
    }
    printf("tempestade: %d respostas, %d ferramentas que rodaram, %d recusas e %d erros de protocolo\n", answered, worked, refused, wrong);
    check(editor.scene().flaws().empty() && worked > 1000 && refused > 1000 && wrong > 1000, "a cena continua boa, e houve de tudo");
    check(ask(server, "ping").find("result") && call(server, "ver").text == editor.scene().write(), "e o servidor continua de pé");
}

// O texto de uma ferramenta, lido como JSON: é assim que vêm o resumo e as medidas.
static Json parsed(const Said& said) {
    std::string why;
    const auto j = said.ok ? Json::read(said.text, why) : std::nullopt;
    if (!j) check(false, "esperava JSON, e veio: " + said.text.substr(0, 300) + " " + why);
    return j ? *j : Json();
}
static std::string written(const Json* j) { return j ? j->write() : "<falta>"; }
static size_t count(const Json* j) { const auto* list = j ? j->as<Json::List>() : nullptr; return list ? list->size() : 0; }

// O resumo e as medidas: da cena como está agora, com o que o agente acabou de mudar, e não do arquivo.
static void looking() {
    Editor editor(yard());
    Mcp server(editor);
    Json sum = parsed(call(server, "resumo"));
    check(number(sum.find("pecas")) == 2 && text(sum.find("dimensoes")) == "3d" && sum.find("arquivo") && sum.find("arquivo")->null() && number(sum.find("tipos_de_fora")) == 0 && count(sum.find("tipos")) == 2, "o resumo conta a cena aberta: " + sum.write());
    check(written(sum.find("de_m")) == "[2,-1.25,0]" && written(sum.find("ate_m")) == "[2.3,-1.25,0.75]" && text(sum.find("hash")).starts_with("sha256:"), "e mede, com o vaso no lugar que o pai dá: " + written(sum.find("ate_m")));
    const std::string before = text(sum.find("hash"));
    check(call(server, "mover", "{\"peca\":\"mesa\",\"em\":[10,0,0]}").ok, "mover a mesa");
    sum = parsed(call(server, "resumo"));
    check(written(sum.find("de_m")) == "[10,0,0]" && written(sum.find("ate_m")) == "[10.3,0,0.75]" && text(sum.find("hash")) != before, "o que o agente acabou de mudar já está no resumo: " + written(sum.find("de_m")));
    check(!call(server, "resumo", "{\"tipos\":3}").ok && call(server, "resumo", "{\"tipos\":3}").text == "resumo: não usa tipos", "resumo não tem parâmetro");

    Json m;
    const auto measure = [&](const std::string& arguments) { m = parsed(call(server, "medidas", arguments)); };
    const auto piece = [&](size_t i, const char* key) { const auto* all = m.find("pecas") ? m.find("pecas")->as<Json::List>() : nullptr; return all && i < all->size() ? written((*all)[i].find(key)) : std::string("<falta>"); };
    measure("{\"pecas\":[\"mesa\"]}");
    check(count(m.find("pecas")) == 1 && piece(0, "peca") == "\"mesa\"" && piece(0, "nome") == "\"Mesa de pedra\"" && piece(0, "lugar_m") == "[10,0,0]" && piece(0, "de_m") == "[10,0,0]" && piece(0, "ate_m") == "[10.3,0,0.75]", "a mesa, com o vaso que está nela: " + m.write());
    check(piece(0, "largura_m") == "0.3" && piece(0, "profundidade_m") == "0" && piece(0, "altura_m") == "0.75" && !m.find("distancia") && number(m.find("ficaram_de_fora")) == 0 && text(m.find("dimensoes")) == "3d", "o tamanho é o da caixa, e uma peça só não tem distância");
    measure("{\"pecas\":[\"mesa\"],\"sozinhas\":true}");
    check(piece(0, "ate_m") == "[10,0,0]" && piece(0, "largura_m") == "0" && piece(0, "altura_m") == "0", "sozinha, a mesa sem modelo é só o lugar dela");
    measure("{\"pecas\":[\"Vaso\",\"mesa\"],\"sozinhas\":true}");
    check(count(m.find("pecas")) == 2 && piece(0, "peca") == "\"vaso\"" && piece(0, "lugar_m") == "[10.3,0,0.75]" && piece(1, "peca") == "\"mesa\"", "pelo nome, e na ordem pedida");
    check(written(at(m, {"distancia", "entre_lugares_m"})) == "0.8078" && written(at(m, {"distancia", "entre_caixas_m"})) == "0.8078", "duas peças trazem a distância entre elas: " + written(m.find("distancia")));
    measure("{\"pecas\":[\"vaso\",\"mesa\"]}");
    check(written(at(m, {"distancia", "entre_lugares_m"})) == "0.8078" && written(at(m, {"distancia", "entre_caixas_m"})) == "0", "com o vaso dentro da caixa da mesa, entre as caixas não há distância");
    measure("{\"pecas\":[\"vaso\",\"mesa\",\"vaso\"]}");
    check(count(m.find("pecas")) == 3 && piece(2, "peca") == "\"vaso\"" && !m.find("distancia"), "três peças não têm uma distância só");

    // Mais peças do que cabem num pedido: vêm as primeiras, e a resposta diz quantas ficaram de fora.
    std::string sixty;
    for (int i = 0; i < 60; i++) sixty += std::string(i ? "," : "") + (i % 2 ? "\"vaso\"" : "\"mesa\"");
    measure("{\"pecas\":[" + sixty + "]}");
    check(count(m.find("pecas")) == 50 && number(m.find("ficaram_de_fora")) == 10 && !m.find("distancia"), "o pedido de medidas tem teto: " + std::to_string(count(m.find("pecas"))) + " peças, e " + written(m.find("ficaram_de_fora")) + " de fora");

    const Scene kept = editor.scene();
    check(call(server, "criar", "{\"nome\":\"Vaso\",\"numero\":\"outro\"}").ok, "outro vaso com o mesmo nome");
    const std::tuple<const char*, const char*> refused[] = {
        {"{\"pecas\":[\"sofa\"]}", "medidas: não há peça sofa"}, {"{\"pecas\":[\"mesa\",\"so\u202efa\"]}", "medidas: não há peça sofa"}, {"{\"pecas\":[\"Vaso\"]}", "medidas: há 2 peças com o nome Vaso: diga o número de uma, como outro, vaso"},
        {"{}", "medidas: pecas é uma lista com pelo menos um texto"}, {"{\"pecas\":[]}", "medidas: pecas é uma lista"}, {"{\"pecas\":\"mesa\"}", "medidas: pecas é uma lista"}, {"{\"pecas\":[7]}", "medidas: pecas é uma lista"},
        {"{\"pecas\":null}", "medidas: pecas é uma lista"}, {"{\"pecas\":[\"mesa\"],\"sozinhas\":1}", "medidas: sozinhas: é true ou false"}, {"{\"pecas\":[\"mesa\"],\"sozinhas\":null}", "medidas: sozinhas: aqui cabe"},
        {"{\"pecas\":[\"mesa\"],\"perto\":true}", "medidas: não usa perto"},
    };
    for (const auto& [arguments, why] : refused) { const Said said = call(server, "medidas", arguments); check(!said.ok && said.text.starts_with(why), std::string("medidas ") + arguments + " → " + said.text); }
    check(call(server, "desfazer").ok && editor.scene() == kept && editor.undo() == "mover" && editor.undo().empty(), "ver e medir não mudam a cena, nem viram passo");

    Scene flat;
    flat.flat = true;
    flat.pieces["heroi"] = {"Herói", "", "", {{"lugar.em", Vec2{320, 96}}}};
    flat.pieces["bau"] = {"Baú", "", "", {{"lugar.em", Vec2{20, 96}}}};
    Editor drawing(flat);
    Mcp pixels(drawing);
    m = parsed(call(pixels, "medidas", "{\"pecas\":[\"heroi\",\"bau\"]}"));
    check(text(m.find("dimensoes")) == "2d" && piece(0, "lugar_pontos") == "[320,96]" && piece(1, "de_pontos") == "[20,96]" && piece(0, "largura_pontos") == "0" && written(at(m, {"distancia", "entre_lugares_pontos"})) == "300", "em 2D as medidas são em pontos: " + m.write());
    check(text(parsed(call(pixels, "resumo")).find("dimensoes")) == "2d", "e o resumo diz que a cena é 2D");
}

// Cada teto de tamanho, estourado: a resposta vem cortada, diz quanto ficou de fora, e o que ficou se pede de novo.
static void ceilings() {
    Scene big;
    for (int i = 0; i < 1500; i++) big.pieces["peca-" + std::to_string(1000 + i)] = {"Peça número " + std::to_string(i), "", "", {{"lugar.em", Vec3{float(i), 0, 0}}}};
    Editor editor(big);
    Mcp server(editor);
    const std::string all = editor.scene().write();
    check(all.size() > 2 * Mcp::MostText, "a cena de teste passa do teto duas vezes");
    std::string whole, from;
    size_t parts = 0;
    bool good = true;
    for (; parts < 100; parts++) {
        const Said said = call(server, "ver", from.empty() ? "{}" : "{\"desde\":\"" + from + "\"}");
        const size_t note = said.text.rfind("# cortado: ficaram de fora "), id = said.text.find("desde=\"", note);
        good = good && said.ok && said.text.size() <= Mcp::MostText && (from.empty() ? said.text.starts_with("[cena]") : said.text.starts_with("[" + from + "]"));
        whole += said.text.substr(0, note);
        if (note == std::string::npos || id == std::string::npos) break;
        size_t shown = 0, left = 0;
        for (size_t p = 0; (p = whole.find("\n[peca-", p)) != std::string::npos; p++) shown++;
        sscanf(said.text.c_str() + note, "# cortado: ficaram de fora %zu", &left);
        good = good && shown + left == 1500 && said.text.size() > Mcp::MostText - 300;  // diz quantas faltam, e não sobra espaço para mais uma
        from = said.text.substr(id + 7, said.text.find('"', id + 7) - id - 7);
    }
    check(good && parts >= 2 && whole == all, "ver traz a cena grande em " + std::to_string(parts + 1) + " partes, cada uma dentro do teto, e juntas dão a cena inteira");
    const std::pair<const char*, const char*> refused[] = {{"{\"desde\":\"sofa\"}", "ver: desde: não há peça sofa"}, {"{\"desde\":7}", "ver: desde: é um \"texto\""}, {"{\"desde\":null}", "ver: desde: aqui cabe"}};
    for (const auto& [arguments, why] : refused) { const Said said = call(server, "ver", arguments); check(!said.ok && said.text.starts_with(why), std::string("ver ") + arguments + " → " + said.text); }
    const Said tail = call(server, "ver", "{\"desde\":\"peca-2499\"}");
    check(tail.ok && tail.text == all.substr(all.rfind("[peca-2499]")), "pedida a última, vem só ela, sem recado de corte");

    // Uma peça que sozinha não cabe: vai até o teto de todas as respostas, sem partir uma letra ao meio.
    std::string shout;
    for (int i = 0; i < 20000; i++) shout += "ã";
    Scene heavy;
    heavy.pieces["gigante"] = {"Gigante", "", shout, {}};
    Editor loud(heavy);
    Mcp crowded(loud);
    const Said start = call(crowded, "ver"), giant = call(crowded, "ver", "{\"desde\":\"gigante\"}");
    const std::string cut = "… cortado: o texto tinha " + std::to_string(loud.scene().write().size() - loud.scene().write().find("[gigante]")) + " bytes, e o teto é " + std::to_string(Mcp::MostText);
    check(start.ok && start.text.starts_with("[cena]") && start.text.find("ficaram de fora 1 peça, de gigante em diante") != std::string::npos && start.text.find("ã") == std::string::npos, "a peça que não cabe fica para o pedido seguinte: " + start.text);
    check(giant.ok && giant.text.size() <= Mcp::MostText && giant.text.size() > Mcp::MostText - 4 && giant.text.starts_with("[gigante]") && giant.text.ends_with(cut), "e sozinha vem cortada no teto, dizendo quanto tinha: " + giant.text.substr(giant.text.size() - 80));

    // O mesmo teto vale para o que um comando do jogo responde e para o erro do protocolo.
    loud.teach(Command{"gritar", "Responde demais.", {}, [&](Change&, const Arguments&) { return shout + shout; }});
    const Said loudly = call(crowded, "gritar");
    check(!loudly.ok && loudly.text.size() <= Mcp::MostText && loudly.text.size() > Mcp::MostText - 4 && loudly.text.ends_with("… cortado: o texto tinha 80008 bytes, e o teto é 32768"), "a recusa comprida de um comando do jogo também é cortada: " + loudly.text.substr(loudly.text.size() - 80));
    const Json lost = ask(crowded, "tools/call", "{\"name\":\"" + std::string(100000, 'x') + "\"}");
    check(failed(lost).starts_with("-32602 não há a ferramenta xxx") && text(at(lost, {"error", "message"})).size() <= Mcp::MostText && text(at(lost, {"error", "message"})).find("… cortado") != std::string::npos, "e o erro do protocolo");

    // O resumo de uma cena com tipos demais: vêm os mais numerosos que cabem, e ele diz quantos ficaram de fora.
    Scene zoo;
    for (int i = 0; i < 400; i++) {
        const std::string kind = std::string(40, char('a' + i % 26)) + char('a' + i / 26);
        for (int k = 0; k <= (i < 3 ? 3 - i : 0); k++) zoo.pieces["bicho-" + std::to_string(i) + "-" + std::to_string(k)] = {kind, "", "", {{"lugar.em", Vec3{float(i), float(k), 0}}}};
    }
    Editor park(zoo);
    Mcp guide(park);
    const Said said = call(guide, "resumo");
    const Json sum = parsed(said);
    const size_t shown = count(sum.find("tipos"));
    check(said.text.size() <= Mcp::MostText && said.text.size() > Mcp::MostText - 600 && number(sum.find("quantos_tipos")) == 400 && shown > 20 && shown < 200 && number(sum.find("tipos_de_fora")) == double(400 - shown),
          "o resumo com tipos demais cabe no teto, com " + std::to_string(shown) + " tipos, e diz quantos ficaram de fora: " + written(sum.find("tipos_de_fora")));
    const auto* kinds = sum.find("tipos") ? sum.find("tipos")->as<Json::List>() : nullptr;
    check(kinds && kinds->size() > 3 && number((*kinds)[0].find("quantas")) == 4 && number((*kinds)[1].find("quantas")) == 3 && number((*kinds)[2].find("quantas")) == 2 && number(kinds->back().find("quantas")) == 1, "e os que ficam são os mais numerosos");
}

// ---- a foto ----
struct Picture { bool ok = false; std::string text, mime; std::vector<uint8_t> image; };
static std::vector<uint8_t> plain(const std::string& coded) {  // desfaz o base64, e volta vazio se há letra de fora ou sobra
    static const std::string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::vector<uint8_t> out;
    if (coded.size() % 4) return out;
    for (size_t i = 0; i < coded.size(); i += 4) {
        uint32_t three = 0;
        int padded = 0;
        for (size_t k = 0; k < 4; k++) {
            const size_t at = coded[i + k] == '=' ? (padded++, 0) : letters.find(coded[i + k]);
            if (at == letters.npos || (padded && (coded[i + k] != '=' || i + 4 != coded.size()))) return {};
            three = three << 6 | uint32_t(at);
        }
        out.push_back(uint8_t(three >> 16));
        if (padded < 2) out.push_back(uint8_t(three >> 8));
        if (padded < 1) out.push_back(uint8_t(three));
    }
    return out;
}
static Picture shoot(Mcp& server, const std::string& arguments) {
    const Json back = ask(server, "tools/call", "{\"name\":\"foto\",\"arguments\":" + arguments + "}");
    if (back.find("error")) return {false, "protocolo " + failed(back), "", {}};
    const Json *content = at(back, {"result", "content"}), *refused = at(back, {"result", "isError"});
    const auto* list = content ? content->as<Json::List>() : nullptr;
    if (!list || list->empty() || text(list->front().find("type")) != "text" || !refused || !refused->as<bool>()) return {false, "resultado fora do formato: " + back.write().substr(0, 300), "", {}};
    Picture p{!*refused->as<bool>(), text(list->front().find("text")), "", {}};
    if (list->size() == 2 && text((*list)[1].find("type")) == "image") p.mime = text((*list)[1].find("mimeType")), p.image = plain(text((*list)[1].find("data")));
    if (list->size() != (p.ok ? 2u : 1u) || (p.ok && p.image.empty())) return {false, "resultado fora do formato: " + back.write().substr(0, 300), "", {}};
    return p;
}
static std::vector<uint8_t> painted(int width, int height, bool noise) {  // um PNG liso, ou de chuvisco, que não se comprime
    std::vector<uint8_t> points(size_t(width) * size_t(height) * 4, 90);
    std::mt19937 dice(5);
    if (noise) for (uint8_t& v : points) v = uint8_t(dice());
    return encode_png(points.data(), width, height, 4);
}
static bool close_to(Vec3 a, Vec3 b) { return length(a - b) < 1e-4f; }

static void pictures() {
    Scene scene = yard();
    scene.pieces["olho"] = {"Câmera", "", "", {{"lugar.em", Vec3{0, -10, 2}}}};
    scene.pieces["luneta"] = {"Luneta", "mesa", "", {{"lugar.em", Vec3{0, 0, 1}}, {"lugar.giro", Vec3{0, 0, 90}}, {"camera.abertura", 35.0}}};
    Editor editor(scene);
    const char* const from = "{\"lugar\":[6,-8,5],\"alvo\":[1,0.5,1.5]}";
    {
        Mcp bare(editor);
        const Picture none = shoot(bare, from);
        check(!none.ok && none.text.starts_with("foto: este servidor foi aberto sem o programa que desenha"), "sem quem desenhe, a foto é recusada com o motivo: " + none.text);
    }
    // Um fotógrafo de mentira: guarda o que lhe pediram e devolve o que o teste manda.
    std::string got;
    Shot asked;
    int calls = 0;
    std::vector<uint8_t> back;
    std::string reason;
    Mcp server(editor, "", nullptr, [&](const std::string& text, const Shot& shot, std::string& why) { calls++, got = text, asked = shot, why = reason; return back.empty() && reason.empty() ? painted(shot.width, shot.height, false) : back; });

    Picture p = shoot(server, from);
    const Pixels size = image_size(p.image.data(), p.image.size());
    check(p.ok && p.mime == "image/png" && p.image == painted(640, 480, false) && size.width == 640 && size.height == 480, "a foto volta como imagem PNG em base64, do tamanho de sempre: " + p.text);
    check(p.text == "foto de 640 × 480 pontos, de [6, -8, 5] para [1, 0.5, 1.5], com abertura de 60 graus", "e o texto diz de onde ela é: " + p.text);
    check(calls == 1 && close_to(asked.eye, {6, -8, 5}) && close_to(asked.target, {1, .5f, 1.5f}) && asked.lens == 60 && asked.width == 640 && asked.height == 480 && got == editor.scene().write(), "quem desenha recebe a cena e de onde olhar");
    check(call(server, "mover", "{\"peca\":\"mesa\",\"em\":[40,0,0]}").ok && shoot(server, from).ok && got == editor.scene().write() && got.find("em = [40, 0, 0]") != got.npos, "a cena que vai é a de agora, com o que acabou de mudar");
    p = shoot(server, "{\"lugar\":[0,0,9],\"alvo\":[0,0,0],\"largura\":64,\"altura\":1024,\"abertura\":90.5}");
    check(p.ok && asked.width == 64 && asked.height == 1024 && asked.lens == 90.5 && p.text == "foto de 64 × 1024 pontos, de [0, 0, 9] para [0, 0, 0], com abertura de 90.5 graus" && image_size(p.image.data(), p.image.size()).height == 1024,
          "com o tamanho e a abertura pedidos, até o teto de cada lado: " + p.text);

    // A câmera é uma peça: olha de onde está, para onde o y dela aponta, com a abertura que ela guarda.
    p = shoot(server, "{\"camera\":\"olho\"}");
    check(p.ok && close_to(asked.eye, {0, -10, 2}) && close_to(asked.target, {0, -9, 2}) && asked.lens == 60 && p.text == "foto de 640 × 480 pontos, de [0, -10, 2] para [0, -9, 2], com abertura de 60 graus", "a câmera pelo número fixo: " + p.text);
    p = shoot(server, "{\"camera\":\"Luneta\"}");
    const Affine turned = editor.scene().place("luneta");
    check(p.ok && close_to(asked.eye, {40, 0, 1}) && close_to(asked.target, Vec3{40, 0, 1} + turned.y) && std::fabs(turned.y.x) > .99f && asked.lens == 35, "pelo nome, no lugar que o pai dá, virada com o giro dela e com a abertura do campo: " + p.text);
    check(shoot(server, "{\"camera\":\"luneta\",\"abertura\":100}").ok && asked.lens == 100, "a abertura pedida vale mais que a da peça");
    check(call(server, "mudar", "{\"peca\":\"luneta\",\"campo\":\"camera.abertura\",\"valor\":500}").ok, "uma abertura que não existe");
    p = shoot(server, "{\"camera\":\"luneta\"}");
    check(!p.ok && p.text == "foto: camera: em luneta, camera.abertura é 500, e a abertura vai de 1 a 170 graus" && shoot(server, "{\"camera\":\"luneta\",\"abertura\":20}").ok, "a abertura fora do que há é recusada, e pedir outra resolve: " + p.text);
    check(call(server, "criar", "{\"nome\":\"Câmera\",\"numero\":\"outra\"}").ok, "outra câmera com o mesmo nome");

    // O que é recusado antes de desenhar: nada disto chega a quem desenha.
    calls = 0;
    const std::pair<const char*, const char*> refused[] = {
        {"{}", "foto: diga de onde olhar: ou camera, com o número ou o nome de uma peça da cena, ou lugar e alvo"}, {"{\"lugar\":[1,2,3]}", "foto: diga de onde olhar"}, {"{\"alvo\":[1,2,3]}", "foto: diga de onde olhar"},
        {"{\"camera\":\"olho\",\"lugar\":[1,2,3],\"alvo\":[0,0,0]}", "foto: diga de onde olhar"}, {"{\"camera\":\"olho\",\"alvo\":[0,0,0]}", "foto: diga de onde olhar"},
        {"{\"camera\":\"sofa\"}", "foto: camera: não há peça sofa"}, {"{\"camera\":\"Câmera\"}", "foto: camera: há 2 peças com o nome Câmera: diga o número de uma, como olho, outra"}, {"{\"camera\":7}", "foto: camera: é um \"texto\""},
        {"{\"lugar\":[1,2],\"alvo\":[0,0,0]}", "foto: lugar: é um lugar da cena, [x, y, z], em metros"}, {"{\"lugar\":\"aqui\",\"alvo\":[0,0,0]}", "foto: lugar: é um lugar da cena"}, {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0,0]}", "foto: alvo: é um lugar da cena"},
        {"{\"lugar\":[1,2,3],\"alvo\":[\"a\",\"b\",\"c\"]}", "foto: alvo: é um lugar da cena"}, {"{\"lugar\":[1,2,3],\"alvo\":null}", "foto: alvo: é um lugar da cena"},
        {"{\"lugar\":[1,2,2000000],\"alvo\":[0,0,0]}", "foto: lugar: 2000000 passa do limite, que vai de -1000000 a 1000000"}, {"{\"lugar\":[1,2,3],\"alvo\":[1,2,3]}", "foto: lugar e alvo são o mesmo ponto"},
        {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"largura\":1025}", "foto: largura: 1025 passa do limite, que vai de 64 a 1024"}, {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"altura\":63}", "foto: altura: 63 passa do limite, que vai de 64 a 1024"},
        {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"altura\":100000}", "foto: altura: 100000 passa do limite"}, {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"largura\":100.5}", "foto: largura: é um número inteiro, sem vírgula"},
        {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"largura\":\"grande\"}", "foto: largura: é um número"}, {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"abertura\":171}", "foto: abertura: 171 passa do limite, que vai de 1 a 170"},
        {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"abertura\":0.5}", "foto: abertura: 0.5 passa do limite"}, {"{\"lugar\":[1,2,3],\"alvo\":[0,0,0],\"zoom\":2}", "foto: não usa zoom"},
    };
    for (const auto& [arguments, why] : refused) { p = shoot(server, arguments); check(!p.ok && p.text.starts_with(why), std::string("foto ") + arguments + " → " + p.text); }
    check(calls == 0, "e nada disso chegou a quem desenha");

    // O que volta de quem desenha também é conferido: o teto em bytes, e se é mesmo um PNG do tamanho pedido.
    back = painted(1024, 1024, true);
    p = shoot(server, "{\"camera\":\"olho\",\"largura\":1024,\"altura\":1024}");
    check(back.size() > Mcp::MostPhoto && !p.ok && p.text == "foto: a foto de 1024 × 1024 pontos passou do teto de 2097152 bytes: peça uma menor, com largura e altura", "a foto que passa do teto em bytes é recusada, e não cortada: " + p.text);
    back = painted(320, 240, true);
    check(back.size() < Mcp::MostPhoto && shoot(server, "{\"camera\":\"olho\",\"largura\":320,\"altura\":240}").ok, "a mesma, menor, passa");
    p = shoot(server, "{\"camera\":\"olho\"}");
    check(!p.ok && p.text == "foto: quem desenha não devolveu um PNG de 640 × 480 pontos", "a foto de outro tamanho é recusada: " + p.text);
    std::vector<uint8_t> points(640 * 480 * 3, 200);
    back = encode_jpeg(points.data(), 640, 480, 3, 80);
    check(!back.empty() && !shoot(server, "{\"camera\":\"olho\"}").ok, "e a que não é PNG");
    back = {'P', 'N', 'G'};
    check(!shoot(server, "{\"camera\":\"olho\"}").ok, "e o arquivo que mal começa");
    back.clear(), reason = "a placa de vídeo sumiu";
    p = shoot(server, "{\"camera\":\"olho\"}");
    check(!p.ok && p.text == "foto: a placa de vídeo sumiu", "o motivo de quem desenha chega ao agente: " + p.text);
    reason = std::string(50000, 'x');
    p = shoot(server, "{\"camera\":\"olho\"}");
    check(!p.ok && p.text.size() <= Mcp::MostText && p.text.find("… cortado") != p.text.npos, "e tem o teto de todo texto");
    reason.clear();
    check(ask(server, "ping").find("result"), "depois de tanta recusa, o servidor continua atendendo");
    const Scene kept = editor.scene();
    check(shoot(server, "{\"camera\":\"olho\"}").ok && editor.scene() == kept && editor.undo() == "criar", "a foto não muda a cena nem vira passo do desfazer");

    Scene flat;
    flat.flat = true;
    flat.pieces["heroi"] = {"Herói", "", "", {{"lugar.em", Vec2{320, 96}}}};
    Editor drawing(flat);
    Mcp pixels(drawing, "", nullptr, [&](const std::string&, const Shot& shot, std::string&) { calls++; return painted(shot.width, shot.height, false); });
    calls = 0, p = shoot(pixels, from);
    check(!p.ok && p.text == "foto: esta cena é 2D, e a foto é só das 3D" && calls == 0, "a cena 2D não tem foto: " + p.text);
}

// O fotógrafo de verdade abre um programa. Aqui o programa é de uma linha, para ver o que ele recebe e o que acontece quando ele falha de cada jeito.
static void programs() {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / ("atelie-fotografo-" + std::to_string(std::random_device{}()));
    fs::create_directories(folder);
    const auto program = [&](const char* name, const std::string& lines) {
        const fs::path file = folder / name;
        std::ofstream(file) << "#!/bin/sh\n" << lines << "\n";
        fs::permissions(file, fs::perms::owner_all);
        return file.string();
    };
    const auto read = [](const fs::path& file) { const auto all = load_file(file.string()); return std::string(all.begin(), all.end()); };
    const std::vector<uint8_t> photo = painted(320, 240, false);
    check(save_file((folder / "pronta.png").string(), photo.data(), photo.size()), "gravei a foto de teste");
    const Shot shot{{6, -8, 5.5f}, {1, .5f, 1.5f}, 45, 320, 240};
    std::string why;

    // O que dá certo: o programa recebe a pasta do projeto, de onde olhar, o tamanho, a cena num arquivo e onde gravar.
    const std::string good = program("bom", "for a in \"$@\"; do last=$a; done\nprintf '%s\\n' \"$@\" > '" + (folder / "pedido.txt").string() + "'\ncp \"$(dirname \"$last\")/foto.cena.toml\" '" + (folder / "cena.txt").string() +
                                                "'\ncat > '" + (folder / "entrada.txt").string() + "'\necho lixo na saída\necho aviso >&2\ncp '" + (folder / "pronta.png").string() + "' \"$last\"");
    const auto png = photographer(good, "/pasta/do projeto")("[cena]\nformato = 1\n", shot, why);
    const std::string asked = read(folder / "pedido.txt");
    const size_t tail = asked.rfind('\n', asked.size() - 2), before = asked.rfind('\n', tail - 1);
    const std::string where = asked.substr(tail + 1, asked.size() - tail - 2), scene_file = asked.substr(before + 1, tail - before - 1);
    check(png == photo && why.empty(), "o programa que grava a foto e sai com zero dá a foto: " + why);
    check(asked.starts_with("--pasta\n/pasta/do projeto\n--olho\n6,-8,5.5\n--alvo\n1,0.5,1.5\n--abertura\n45\n--tela\n320x240\n") && where.ends_with("/foto.png") && scene_file.ends_with("/foto.cena.toml"), "ele recebe tudo o que precisa, cada coisa num argumento: " + asked);
    check(read(folder / "cena.txt") == "[cena]\nformato = 1\n" && fs::exists(folder / "entrada.txt") && read(folder / "entrada.txt").empty(), "a cena vai num arquivo, e a entrada dele não é a conversa com o agente");
    check(!where.empty() && !fs::exists(fs::path(where).parent_path()), "a pasta em que a foto foi feita some depois");

    const std::tuple<const char*, std::string, const char*> failing[] = {
        {"recusa", "echo primeira linha >&2\necho 'o modelo está estragado' >&2\necho mais lixo\nexit 1", "o modelo está estragado"},
        {"calado", "echo só na saída\nexit 3", "o programa que desenha saiu com o erro 3, sem dizer por quê"},
        {"esquecido", "exit 0", "o programa que desenha saiu sem gravar a foto"},
        {"caido", "kill -SEGV $$", "o programa que desenha caiu no meio da foto, com o sinal 11"},
    };
    for (const auto& [name, lines, reason] : failing) {
        why.clear();
        check(photographer(program(name, lines), folder.string())("[cena]\n", shot, why).empty() && why == reason, std::string(name) + ": " + why);
    }
    why.clear();
    check(photographer((folder / "nao-ha").string(), folder.string())("[cena]\n", shot, why).empty() && why.starts_with("não achei o programa que desenha, " + (folder / "nao-ha").string()), "o programa que não há: " + why);
    const auto start = std::chrono::steady_clock::now();
    why.clear();
    check(photographer(program("lento", "sleep 30"), folder.string(), 1)("[cena]\n", shot, why).empty() && why == "o programa que desenha passou de 1 segundo, e foi parado", "o programa que não acaba é parado: " + why);
    check(std::chrono::steady_clock::now() - start < std::chrono::seconds(10), "e quem pediu não fica esperando por ele");

    // Pelo servidor: a falha de quem desenha é resultado com o motivo, e o servidor continua atendendo.
    Editor editor(yard());
    Mcp server(editor, "", nullptr, photographer(program("sem-placa", "echo 'não há placa de vídeo' >&2\nexit 1"), folder.string()));
    const Picture p = shoot(server, "{\"lugar\":[6,-8,5],\"alvo\":[1,0.5,1.5]}");
    check(!p.ok && p.text == "foto: não há placa de vídeo" && ask(server, "ping").find("result") && call(server, "resumo").ok, "sem placa a foto é recusada, e o resto do servidor segue: " + p.text);
    Mcp working(editor, "", nullptr, photographer(good, folder.string()));
    const Picture q = shoot(working, "{\"lugar\":[6,-8,5],\"alvo\":[1,0.5,1.5],\"largura\":320,\"altura\":240}");
    check(q.ok && q.image == photo && read(folder / "cena.txt") == editor.scene().write(), "e com um programa que desenha, a foto dele chega inteira ao agente: " + q.text);
    fs::remove_all(folder);
}

// O que pede o sim da pessoa: sem ele, cada um é recusado com o motivo e com o que ela deve fazer, e nada muda. Nada que o agente mande serve de sim.
static bool refused(const Said& s, const std::string& start, const char* word) {
    return !s.ok && s.text.starts_with(start) && s.text.find("pede o sim de uma pessoa. O agente não pode dar esse sim") != s.text.npos && s.text.ends_with(std::string("--liberar ") + word);
}
static void mass() {
    Scene s;
    for (int i = 0; i < 30; i++) s.pieces["pedra-" + std::to_string(i)] = {"Pedra", i % 10 ? "pedra-" + std::to_string(i / 10 * 10) : "", "", {}};  // três montes de dez
    s.pieces["solta"] = {"Solta", "pedra-9", "", {}};       // e uma neta, no primeiro
    Editor editor(s);
    Mcp server(editor);
    const std::string three = "{\"comandos\":[\"apagar peca=\\\"pedra-10\\\"\",\"apagar peca=\\\"pedra-21\\\"\"]}";
    Said said = call(server, "apagar", "{\"peca\":\"pedra-0\"}");
    check(refused(said, "apagar: apaga 11 peças num pedido, e sem o sim são até 10", "apagar-em-massa") && editor.scene() == s, "apagar uma peça com dez dentro é em massa, contando a neta: " + said.text);
    said = call(server, "fazer", three);
    check(refused(said, "fazer: apaga 11 peças num pedido", "apagar-em-massa") && editor.scene() == s, "e dois comandos de uma vez somam: " + said.text);
    check(call(server, "desfazer").text == "não há o que desfazer", "a recusa não vira passo");
    for (const char* extra : {"{\"peca\":\"pedra-0\",\"liberar\":\"apagar-em-massa\"}", "{\"peca\":\"pedra-0\",\"confirmar\":true}"}) check(!call(server, "apagar", extra).ok && editor.scene() == s, std::string("o agente não se libera por parâmetro: ") + extra);
    check(call(server, "apagar", "{\"peca\":\"pedra-10\"}").ok && editor.scene().pieces.size() == 21, "dez ainda é livre");
    check(call(server, "desfazer").ok && editor.scene() == s && call(server, "refazer").ok && call(server, "desfazer").ok, "e se desfaz");

    // Um comando do jogo que apaga conta do mesmo jeito: a conta é do que saiu, e não do nome do comando.
    editor.teach(Command{"limpar", "Tira tudo.", {}, [](Change& change, const Arguments&) { while (!change.scene().pieces.empty()) change.remove(change.scene().pieces.begin()->first); return std::string(); }});
    said = call(server, "limpar");
    check(refused(said, "limpar: apaga 31 peças num pedido", "apagar-em-massa") && editor.scene() == s, "o comando do jogo que apaga também pede: " + said.text);

    // As fichas entram na mesma conta, junto com as peças; trocar o nome delas, não.
    Flaws flaws;
    Cards cards = *Cards::read({{"heroi.tipo.toml", "[tipo]\nformato = 1\nnome = \"Heróis\"\n\n[campos.vida]\nnome = \"Vida\"\ntipo = \"inteiro\"\nde = 0\nate = 10\npadrao = 5\n"}}, flaws);
    std::string eleven, renamed, mixed = "\"apagar peca=\\\"pedra-21\\\"\",\"apagar peca=\\\"pedra-11\\\"\"";
    for (int i = 0; i < 11; i++) {
        const std::string name = "h" + std::to_string(i), which = " tipo=\\\"heroi\\\" nome=\\\"" + name + "\\\"", comma = i ? "," : "";
        cards.cards["heroi"][name] = {};
        eleven += comma + "\"apagar_ficha" + which + "\"", renamed += comma + "\"nomear_ficha" + which + " novo=\\\"n" + name + "\\\"\"";
        if (i < 9) mixed += ",\"apagar_ficha" + which + "\"";
    }
    Editor both(s, nullptr, "", cards);
    Mcp table(both);
    said = call(table, "fazer", "{\"comandos\":[" + eleven + "]}");
    check(refused(said, "fazer: apaga 11 fichas num pedido, e sem o sim são até 10", "apagar-em-massa") && both.cards() == cards, "onze fichas também são em massa: " + said.text);
    said = call(table, "fazer", "{\"comandos\":[" + mixed + "]}");
    check(refused(said, "fazer: apaga 2 peças e 9 fichas num pedido", "apagar-em-massa") && both.cards() == cards && both.scene() == s, "e somam com as peças: " + said.text);
    said = call(table, "fazer", "{\"comandos\":[" + renamed + "]}");
    check(said.ok && both.cards().count("heroi") == 11 && both.cards().find("heroi", "nh0"), "trocar o nome de onze é livre: " + said.text);

    // O que apaga onze e estoura não fica com elas apagadas: nem sozinho, nem dentro de `fazer`.
    editor.teach(Command{"estourar", "Apaga onze e dá errado.", {}, [](Change& change, const Arguments&) -> std::string { change.remove("pedra-0"); throw std::runtime_error("bum"); }});
    check(failed(ask(server, "tools/call", "{\"name\":\"estourar\",\"arguments\":{}}")) == "-32603 o servidor tropeçou: bum" && editor.scene() == s && !editor.undoable(), "o comando que apaga onze e estoura não muda a cena");
    check(failed(ask(server, "tools/call", "{\"name\":\"fazer\",\"arguments\":{\"comandos\":[\"nomear peca=\\\"solta\\\" nome=\\\"Outra\\\"\",\"estourar\"]}}")) == "-32603 o servidor tropeçou: bum" && editor.scene() == s && !editor.undoable(), "nem dentro de fazer, com o que veio antes dele");

    Mcp freed(editor, "", nullptr, {}, {.erase = true});
    check(call(freed, "fazer", three).ok && editor.scene().pieces.size() == 20, "liberado, apaga");
    check(editor.run("limpar", {}).ok && editor.scene().pieces.empty(), "fora do servidor, no editor, a pessoa não precisa liberar nada");
}
static void code() {                                        // ainda não há ferramenta que rode código livre: esta é de mentira
    Editor editor(yard());
    int ran = 0;
    editor.teach(Command{"rodar", "Roda um script.", {{"texto", "o script", Rule::Text, 0, 1000}}, [&](Change& change, const Arguments&) { ran++, change.edit("mesa").note = "rodou"; return std::string(); }, true});
    const Scene before = editor.scene();
    Mcp server(editor), others(editor, "", nullptr, {}, {.erase = true, .leave = true}), freed(editor, "", nullptr, {}, {.code = true});
    for (Mcp* closed : {&server, &others}) {
        Said said = call(*closed, "rodar", "{\"texto\":\"os.exit()\"}");
        check(refused(said, "rodar: roda código livre", "codigo") && !ran && editor.scene() == before, "código livre pede o sim, e liberar outra coisa não o libera: " + said.text);
        said = call(*closed, "fazer", "{\"comandos\":[\"nomear peca=\\\"mesa\\\" nome=\\\"Outra\\\"\",\"rodar texto=\\\"1\\\"\"]}");
        check(refused(said, "comando 2, rodar: roda código livre", "codigo") && !ran && editor.scene() == before, "nem escondido no meio de outros: " + said.text);
    }
    check(listed(server).contains("rodar") && call(server, "ver").ok && call(server, "resumo").ok && call(server, "medidas", "{\"pecas\":[\"mesa\"]}").ok && call(server, "mover", "{\"peca\":\"mesa\",\"em\":[0,0,0]}").ok, "a ferramenta aparece na lista, e ler e mudar a cena seguem livres");
    check(call(freed, "rodar", "{\"texto\":\"1\"}").ok && ran == 1, "liberado, roda");
}
static void leaving() {
    namespace fs = std::filesystem;
    const fs::path base = fs::temp_directory_path() / ("atelie-sair-" + std::to_string(std::random_device{}())), home = base / "jogo", away = base / "jogo-de-outro";  // o nome de uma começa pelo da outra, e não é dentro
    fs::create_directories(home / "pecas"), fs::create_directories(away);
    Scene small;
    small.pieces["porta"] = {"Porta", "", "", {}};
    Flaws flaws;
    check(small.save((away / "porta.cena.toml").string(), flaws) && small.save((home / "pecas" / "boa.cena.toml").string(), flaws), "gravei as cenas de teste");
    std::ofstream(away / "caixa.gltf") << "{}";
    fs::create_symlink(away / "porta.cena.toml", home / "pecas" / "porta.cena.toml"), fs::create_symlink("boa.cena.toml", home / "pecas" / "outra.cena.toml");
    fs::create_directory_symlink("../jogo-de-outro", home / "vizinho"), fs::create_symlink(away / "nova.cena.toml", home / "nova.cena.toml");
    fs::create_symlink("volta", home / "volta");

    const auto out = [&](const fs::path& p) { return outside(p.string(), home.string()); };
    check(!out(home) && !out(home / "pecas" / "boa.cena.toml") && !out(home / "nao-ha" / "x") && !out(home / "pecas" / ".." / "x") && !out(home / "pecas" / "outra.cena.toml"), "o que está na pasta, o que ainda não há nela e o atalho que fica nela são de dentro");
    check(out(away / "x") && out(base) && out("/") && out(home / ".." / "jogo-de-outro" / "x") && out(home / "pecas" / ".." / ".." / "x"), "caminho inteiro e .. para fora são de fora, e pasta de nome parecido também");
    check(out(home / "pecas" / "porta.cena.toml") && out(home / "vizinho" / "x") && out(home / "nova.cena.toml") && out(home / "volta"), "atalho para fora, pasta que é atalho, atalho para o que não há e atalho em círculo também");
    check(!outside((home / "x").string(), home.string() + "/") && !outside((home / "x").string(), home.string() + "/."), "a pasta do projeto se escreve de qualquer jeito");

    // Pelo servidor: ler uma cena ou um modelo de fora, e gravar fora.
    Library library(home.string());
    Scene start;
    start.pieces["bom"] = {"Bom", "", "", {{"lugar.em", Vec3{1, 2, 3}}}};
    const std::string file = (home / "fase.cena.toml").string();
    Editor editor(start, &library, "fase.cena.toml");
    int shots = 0;
    const Photographer fake = [&](const std::string&, const Shot& shot, std::string&) { shots++; return painted(shot.width, shot.height, false); };
    Mcp server(editor, file, &library, fake);
    Said said = call(server, "usar", "{\"arquivo\":\"pecas/porta.cena.toml\",\"numero\":\"p\"}");
    check(refused(said, "usar: p, cena.arquivo: pecas/porta.cena.toml: está fora da pasta do projeto", "fora-da-pasta") && editor.scene() == start, "usar uma cena por atalho para fora: " + said.text);
    for (const char* path : {"../jogo-de-outro/porta.cena.toml", "/etc/porta.cena.toml"}) check(!call(server, "usar", std::string("{\"arquivo\":\"") + path + "\"}").ok && editor.scene() == start, std::string("com .. ou inteiro, nem chega a valer: ") + path);
    check(call(server, "usar", "{\"arquivo\":\"pecas/outra.cena.toml\",\"numero\":\"q\"}").ok, "o atalho que fica na pasta é livre");
    check(call(server, "gravar").ok && fs::exists(file), "e gravar na pasta também");

    const auto model = [&](const char* path) { return call(server, "mudar", std::string("{\"peca\":\"bom\",\"campo\":\"malha.arquivo\",\"valor\":\"") + path + "\"}").ok; };
    const char* const from = "{\"lugar\":[6,-8,5],\"alvo\":[1,0.5,1.5]}";
    check(model("vizinho/caixa.gltf"), "escrever o caminho é só mudar a cena");
    Picture p = shoot(server, from);
    check(!p.ok && p.text.starts_with("foto: bom, malha.arquivo: vizinho/caixa.gltf: está fora da pasta do projeto, e isso pede o sim") && p.text.ends_with("--liberar fora-da-pasta") && !shots, "a foto não manda ler um modelo de fora: " + p.text);
    for (const char* tool : {"resumo", "medidas"}) {
        said = call(server, tool, std::string(tool) == "resumo" ? "{}" : "{\"pecas\":[\"bom\"]}");
        check(said.ok && said.text.find("vizinho/caixa.gltf: está fora da pasta do projeto, e isso pede o sim") != said.text.npos && said.text.find("--liberar fora-da-pasta\"") != said.text.npos, std::string(tool) + " não lê o modelo de fora, diz por quê, e mede o resto: " + said.text);
    }
    check(model("../jogo-de-outro/caixa.gltf") && !shoot(server, from).ok && !shots, "nem com ..");

    // O arquivo da cena vira atalho com o servidor já aberto; e também o que se grava antes de trocar.
    for (const std::string& trap : {file, file + ".parte"}) {
        fs::remove(trap), fs::create_symlink(away / "alvo.toml", trap);
        said = call(server, "gravar");
        check(refused(said, "gravar: " + trap + ": está fora da pasta do projeto", "fora-da-pasta") && !fs::exists(away / "alvo.toml") && fs::is_symlink(trap), "gravar por atalho para fora: " + said.text);
        fs::remove(trap);
    }
    Mcp far(editor, (away / "fase.cena.toml").string(), &library);
    said = call(far, "gravar");
    check(refused(said, "gravar: ", "fora-da-pasta") && !fs::exists(away / "fase.cena.toml"), "gravar num arquivo de fora: " + said.text);

    Mcp freed(editor, (away / "fase.cena.toml").string(), &library, fake, {.leave = true});
    check(call(freed, "usar", "{\"arquivo\":\"pecas/porta.cena.toml\"}").ok && call(freed, "gravar").ok && fs::exists(away / "fase.cena.toml"), "liberado, lê e grava");
    check(model("vizinho/caixa.gltf") && shoot(freed, from).ok && shots == 1, "e fotografa");
    check(!shoot(server, from).ok && shots == 1, "a cena de fora que outro já leu não fica liberada para este");

    // O que um modelo e um material puxam também é conferido pelo caminho de verdade, na foto, no resumo e nos comandos que os trazem, se o jogo os ensina.
    const auto put = [](const fs::path& path, const std::string& text) { fs::create_directories(path.parent_path()), std::ofstream(path, std::ios::binary) << text; };
    const float corners[9] = {0, 0, 0, 1, 0, 0, 0, 1, 0};
    const std::string points(reinterpret_cast<const char*>(corners), sizeof corners), plain = "[material]\nformato = 1\ncor = [1, 1, 1]\naspereza = 1\nmetal = 0\n", stone = plain + "imagem.cor = \"materiais/cor.png\"\n";
    const uint8_t dot[3] = {9, 9, 9};
    const auto closed = encode_png(dot, 1, 1, 3);
    const std::string png(closed.begin(), closed.end());
    const auto model_text = [](const std::string& bin) { return "{\"asset\":{\"version\":\"2.0\"},\"buffers\":[{\"byteLength\":36,\"uri\":\"" + bin + "\"}],\"bufferViews\":[{\"buffer\":0,\"byteLength\":36}],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"type\":\"VEC3\",\"count\":3}],"
                                                            "\"materials\":[{\"name\":\"Tampo\"}],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0},\"material\":0}]}],\"nodes\":[{\"mesh\":0}]}"; };
    put(away / "mesa.bin", points), put(away / "mesa.gltf", model_text("mesa.bin")), put(away / "cor.png", png), put(away / "pedra.material.toml", plain);
    put(home / "modelos/mesa.bin", points), put(home / "modelos/mesa.gltf", model_text("mesa.bin")), put(home / "modelos/presa.gltf", model_text("presa.bin")), fs::create_symlink(away / "mesa.bin", home / "modelos/presa.bin");
    put(home / "materiais/boa.material.toml", plain), put(home / "materiais/presa.material.toml", stone);
    fs::create_symlink(away / "cor.png", home / "materiais/cor.png"), fs::create_symlink(away / "pedra.material.toml", home / "materiais/fora.material.toml");
    Scene tables;
    tables.pieces["bom"] = {"Bom", "", "", {{"malha.arquivo", "modelos/mesa.gltf"}}};
    for (int i = 0; i < 11; i++) tables.pieces["pedra-" + std::to_string(i)] = {"Pedra", "", "", {}};
    Library shelf(home.string());
    Editor shop(tables, &shelf);
    teach_models(shop, home.string());
    Mcp clerk(shop, "", &shelf, fake);
    const auto set = [&](const char* field, const char* path) { return shop.run(std::string("mudar peca=\"bom\" campo=\"") + field + "\" valor=\"" + path + "\"").ok; };
    const std::string asks = "está fora da pasta do projeto";
    shots = 0;
    check(shoot(clerk, from).ok && shots == 1, "o modelo e o .bin que estão na pasta são fotografados");
    for (const auto& [field, path, says] : {std::tuple{"malha.arquivo", "modelos/presa.gltf", "modelos/presa.gltf: presa.bin, ao lado dele: "}, {"material.arquivo", "materiais/fora.material.toml", "materiais/fora.material.toml: "}, {"material.parte_1", "materiais/presa.material.toml", "materiais/presa.material.toml: imagem.cor: materiais/cor.png: "}}) {
        check(set(field, path), "escrever o caminho é livre");
        p = shoot(clerk, from);
        check(!p.ok && p.text.starts_with("foto: bom, " + std::string(field) + ": " + says + asks) && p.text.ends_with("--liberar fora-da-pasta") && shots == 1, "a foto confere o que lê: " + p.text);
        if (std::string(field) == "malha.arquivo") {
            said = call(clerk, "resumo");
            check(said.ok && said.text.find("modelos/presa.gltf: presa.bin, ao lado dele: " + asks) != said.text.npos, "e o resumo também: " + said.text);
        }
        shop.undo();
    }
    said = call(clerk, "trazer", "{\"arquivo\":\"" + (away / "mesa.gltf").string() + "\"}");
    check(refused(said, "trazer: " + (away / "mesa.gltf").string() + ": " + asks, "fora-da-pasta") && shop.scene() == tables, "trazer de fora pede o sim: " + said.text);
    said = call(clerk, "trazer", "{\"arquivo\":\"" + (home / "modelos/presa.gltf").string() + "\"}");
    check(refused(said, "trazer: " + (home / "modelos/presa.gltf").string() + ": presa.bin, ao lado dele: " + asks, "fora-da-pasta") && shop.scene() == tables, "e o que está na pasta e puxa um de fora: " + said.text);
    for (const auto& [file, says] : {std::pair{"materiais/fora.material.toml", "materiais/fora.material.toml: "}, {"materiais/presa.material.toml", "materiais/presa.material.toml: imagem.cor: materiais/cor.png: "}}) {
        said = call(clerk, "revestir", std::string("{\"peca\":\"bom\",\"material\":\"") + file + "\"}");
        check(refused(said, "revestir: " + (says + asks), "fora-da-pasta") && shop.scene() == tables, "revestir também: " + said.text);
    }
    check(call(clerk, "revestir", "{\"peca\":\"bom\",\"material\":\"materiais/boa.material.toml\",\"parte\":\"Tampo\"}").ok && !shop.undo().empty(), "o material da pasta é livre");
    // Com o sim para sair da pasta e sem o de apagar: o que foi copiado sai com o pedido recusado.
    Mcp porter(shop, "", &shelf, fake, {.leave = true});
    std::string wipe = "\"trazer arquivo=\\\"" + (away / "mesa.gltf").string() + "\\\" para=\\\"novos\\\"\"";
    for (int i = 0; i < 11; i++) wipe += ",\"apagar peca=\\\"pedra-" + std::to_string(i) + "\\\"\"";
    said = call(porter, "fazer", "{\"comandos\":[" + wipe + "]}");
    check(refused(said, "fazer: apaga 11 peças num pedido", "apagar-em-massa") && shop.scene() == tables && !fs::exists(home / "novos"), "a recusa do pedido inteiro tira os arquivos copiados: " + said.text);
    check(call(porter, "trazer", "{\"arquivo\":\"" + (away / "mesa.gltf").string() + "\",\"para\":\"novos\"}").ok && fs::exists(home / "novos/mesa.bin"), "e com o sim, traz");
    fs::remove_all(base);
}

int main() {
    list(), work(), damaged(), lines(), storm(), looking(), ceilings(), pictures(), programs(), mass(), code(), leaving();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
