// SPDX-License-Identifier: MIT
// O servidor MCP: a lista de ferramentas sai dos comandos do editor, um comando novo aparece sozinho, e pedido estragado vira resposta de erro.
// O resumo e as medidas são da cena como está agora, e nenhuma resposta passa do teto de tamanho.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <map>
#include <random>
#include <stdexcept>
#include <tuple>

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
static const char* const Fixed[] = {"desfazer", "refazer", "fazer", "ver", "gravar", "resumo", "medidas"};  // as ferramentas que não são comando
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

int main() {
    list(), work(), damaged(), lines(), storm(), looking(), ceilings();
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
