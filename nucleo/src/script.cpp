// SPDX-License-Identifier: MIT
// O que o motor oferece aos scripts, numa lista só. Nada aqui sabe em que linguagem o script foi escrito.
#include "atelie/script.h"

#include <cmath>
#include <cstdio>
#include <filesystem>

#include "atelie/language.h"
#include "atelie/save.h"

#include "map_words.h"

namespace atelie {
static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }

std::vector<ScriptFunction> script_functions(Editor& editor, std::function<void(const std::string&)> said) {
    using Gives = std::optional<Value>;
    std::vector<ScriptFunction> list;
    for (const Command& c : editor.commands())
        list.push_back({c.name, c.about, c.rules, c.name == "criar" || c.name == "usar" || c.name == "copiar" ? "o número da peça nova" : "", [&editor, name = c.name](const Arguments& with) {
                            const Answer a = editor.run(name, with);
                            if (!a.ok) return ScriptReply{std::nullopt, a.said};
                            return ScriptReply{a.said.empty() ? Gives() : Gives(a.said), ""};
                        }});
    // As perguntas não mudam a cena, e por isso não são comandos. Passam pela mesma conferência.
    const auto ask = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<Gives(const Arguments&)> answer) {
        list.push_back({name, about, rules, gives, [&editor, name = std::string(name), rules, answer = std::move(answer)](const Arguments& with) {
                            if (const std::string wrong = editor.check(rules, with); !wrong.empty()) return ScriptReply{std::nullopt, name + ": " + wrong};
                            return ScriptReply{answer(with), ""};
                        }});
    };
    const Rule piece{"peca", "a peça, ou cena", Rule::PieceOrScene};
    ask("ler", "Diz o valor de um campo da peça, ou da cena. Também serve para nome, pai e nota.", {piece, {"campo", "parte.campo, como lugar.em", Rule::Text, 0, 80}}, "o valor, ou nada se ela não tem o campo",
        [&editor](const Arguments& with) -> Gives {
            const auto p = editor.piece(text(with, "peca"));
            const std::string field = text(with, "campo");
            if (!p) return {};
            if (field == "nome") return Value(p->name);
            if (field == "pai") return Value(p->parent);
            if (field == "nota") return Value(p->note);
            const Value* v = p->find(field);
            return v ? Gives(*v) : Gives();
        });
    ask("achar", "Procura uma peça pelo nome que a pessoa deu.", {{"nome", "como a pessoa a chama", Rule::Text, 0, 200}}, "o número da primeira com esse nome, ou nada",
        [&editor](const Arguments& with) -> Gives {
            for (const auto& [id, p] : editor.scene().pieces) if (p.name == text(with, "nome")) return Value(id);
            return {};
        });
    ask("filhas", "Diz as peças que estão dentro de outra.", {{"pai", "a outra; sem isto, as que estão soltas na cena", Rule::OwnPiece, 0, 0, false}}, "a lista dos números",
        [&editor](const Arguments& with) -> Gives { return Value(Value::Texts(editor.scene().children(text(with, "pai")))); });
    const Rule type{"tipo", "o tipo da ficha, como \"heroi\"", Rule::Text, 0, 40};
    ask("ficha", "Diz o valor de um campo de uma ficha do jogo: o que ela diz ou, se não diz, o padrão do tipo.", {type, {"nome", "o nome fixo da ficha", Rule::Text, 0, 80}, {"campo", "o campo, como vida", Rule::Text, 0, 40}},
        "o valor, ou nada se não há a ficha ou o campo", [&editor](const Arguments& with) -> Gives {
            const Value* v = editor.cards().value(text(with, "tipo"), text(with, "nome"), text(with, "campo"));
            return v ? Gives(*v) : Gives();
        });
    ask("fichas", "Diz as fichas de um tipo.", {type}, "a lista dos nomes, em ordem", [&editor](const Arguments& with) -> Gives {
        Value::Texts names;
        if (const auto table = editor.cards().cards.find(text(with, "tipo")); table != editor.cards().cards.end()) for (const auto& [name, card] : table->second) names.push_back(name);
        return Value(std::move(names));
    });
    ask("dizer", "Escreve um recado para quem está fazendo o jogo.", {{"recado", "um texto, ou qualquer valor", Rule::Any, -1e300, 1e300}}, "",
        [said = std::move(said)](const Arguments& with) -> Gives {
            const Value& v = with.find("recado")->second;
            const std::string line = v.as<std::string>() ? *v.as<std::string>() : v.write();
            if (said) said(line); else std::printf("%s\n", line.c_str());
            return {};
        });
    return list;
}

std::vector<ScriptFunction> map_questions(const TileMap& map) { return map_questions([&map] { return &map; }); }
std::vector<ScriptFunction> map_questions(std::function<const TileMap*()> which) {
    using Gives = std::optional<Value>;
    using Spot = std::array<int, 2>;
    std::vector<ScriptFunction> list;
    const auto spot = [](const Arguments& with, std::string_view name) -> std::optional<Spot> {
        const auto* n = with.find(name)->second.as<Value::Numbers>();
        if (!n || n->size() != 2 || (*n)[0] != std::floor((*n)[0]) || (*n)[1] != std::floor((*n)[1])) return {};
        return Spot{int((*n)[0]), int((*n)[1])};
    };
    const auto pair = [](int x, int y) { return Value(Value::Numbers{double(x), double(y)}); };
    // Confere os nomes, os limites e cada lugar, e só então pergunta: quem responde recebe os lugares já em números inteiros.
    const auto ask = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<ScriptReply(const TileMap&, const Arguments&, const std::vector<Spot>&)> answer) {
        list.push_back({name, about, rules, gives, [name = std::string(name) + ": ", rules, spot, which, answer = std::move(answer)](const Arguments& with) {
                            std::vector<Spot> spots;
                            for (const auto& [given, v] : with) if (std::none_of(rules.begin(), rules.end(), [&](const Rule& r) { return r.name == given; })) return ScriptReply{std::nullopt, name + "não usa " + given};
                            for (const Rule& r : rules) {
                                const auto v = with.find(r.name);
                                if (v == with.end()) return ScriptReply{std::nullopt, name + "falta " + r.name + ", " + r.about};
                                if (const std::string wrong = fits(r, v->second); !wrong.empty()) return ScriptReply{std::nullopt, name + r.name + ": " + wrong};
                                if (r.kind != Rule::Any) continue;
                                if (const auto s = spot(with, r.name)) spots.push_back(*s);
                                else return ScriptReply{std::nullopt, name + r.name + ": é {x, y}, um lugar na grade, com números inteiros"};
                            }
                            const TileMap* map = which();
                            if (!map) return ScriptReply{std::nullopt, name + "a cena não tem peça com mapa.arquivo"};
                            ScriptReply reply = answer(*map, with, spots);
                            if (!reply.wrong.empty()) reply.wrong = name + reply.wrong;
                            return reply;
                        }});
    };
    const Rule at{"em", "o lugar na grade: {x, y}, com y para baixo", Rule::Any, -MapReach, MapReach - 1};
    const auto named = [at](const char* name) { Rule r = at; return r.name = name, r; };
    ask("posso_ir", "Diz se dá para passar de um lugar para um vizinho dele.", {named("de"), named("ate")}, "true ou false", [](const TileMap& map, const Arguments&, const std::vector<Spot>& s) {
        return ScriptReply{Value(map.can_go(s[0][0], s[0][1], s[1][0], s[1][1])), ""};
    });
    ask("no_lugar", "Diz uma coisa de um lugar do mapa, somando todas as camadas.", {at, {"campo", "fecha, dano, balcao, escada ou marca", Rule::Text, 0, 20}}, "o valor; a marca é nada se não há", [](const TileMap& map, const Arguments& with, const std::vector<Spot>& s) {
        const TileRules r = map.here(s[0][0], s[0][1]);
        const std::string field = text(with, "campo");
        if (field == "fecha") return ScriptReply{words::sides(r.shut), ""};
        if (field == "dano") return ScriptReply{Value(r.harm), ""};
        if (field == "balcao") return ScriptReply{Value(r.counter), ""};
        if (field == "escada") return ScriptReply{Value(r.ladder), ""};
        if (field == "marca") return ScriptReply{r.mark.empty() ? Gives() : Gives(r.mark), ""};
        return ScriptReply{std::nullopt, "campo: é \"fecha\", \"dano\", \"balcao\", \"escada\" ou \"marca\""};
    });
    ask("a_frente", "Diz com que lugar se fala, olhando para um lado: o da frente ou, se ele é balcão, o seguinte.", {at, {"lado", "para onde se olha: cima, direita, baixo ou esquerda", Rule::Text, 0, 20}}, "o lugar, {x, y}", [pair](const TileMap& map, const Arguments& with, const std::vector<Spot>& s) {
        const int side = side_named(text(with, "lado"));
        if (side < 0) return ScriptReply{std::nullopt, std::string("lado: ") + words::OneSide};
        const auto to = map.ahead(s[0][0], s[0][1], side);
        return ScriptReply{pair(to[0], to[1]), ""};
    });
    ask("regiao_em", "Diz que região é um lugar.", {at}, "o número dela, ou nada", [](const TileMap& map, const Arguments&, const std::vector<Spot>& s) {
        const int zone = map.zone_at(s[0][0], s[0][1]);
        return ScriptReply{zone ? Gives(zone) : Gives(), ""};
    });
    ask("encontros", "Diz quem aparece numa região.", {{"regiao", "o número da região", Rule::Whole, 1, MostZone}}, "a lista dos nomes", [](const TileMap& map, const Arguments& with, const std::vector<Spot>&) {
        const auto zone = map.zones.find(int(*with.find("regiao")->second.as<double>()));
        return ScriptReply{Value(zone == map.zones.end() ? Value::Texts{} : zone->second.encounters), ""};
    });
    ask("passagem_em", "Diz aonde leva a passagem que há num lugar.", {at, {"campo", "para, chega ou olha", Rule::Text, 0, 20}}, "em para, o mapa, que é vazio se for este mesmo; em chega, o lugar; em olha, o lado. Nada se ali não há passagem, ou se ela não diz o lado", [pair](const TileMap& map, const Arguments& with, const std::vector<Spot>& s) {
        const std::string field = text(with, "campo");
        if (field != "para" && field != "chega" && field != "olha") return ScriptReply{std::nullopt, "campo: é \"para\", \"chega\" ou \"olha\""};
        const Passage* p = map.passage_at(s[0][0], s[0][1]);
        if (!p) return ScriptReply{};
        if (field == "para") return ScriptReply{Value(p->to), ""};
        if (field == "chega") return ScriptReply{pair(p->x, p->y), ""};
        return ScriptReply{p->facing < 0 ? Gives() : Gives(std::string(SideNames[p->facing])), ""};
    });
    return list;
}

ScriptFunction text_function(const Languages& languages) {
    static constexpr const char* Places[] = {"um", "dois", "tres", "quatro"};
    std::vector<Rule> rules{{"chave", "a do arquivo do idioma, como jogo.total", Rule::Text, 1, 200}};
    for (const char* place : Places) rules.push_back({place, "o texto ou o número que entra no lugar", Rule::Any, -1e300, 1e300, false});
    return {"texto", "Dá um texto do jogo no idioma de agora.", rules, "o texto", [&languages](const Arguments& with) {
                const std::string key = *with.find("chave")->second.as<std::string>();
                if (!languages.has(key)) return ScriptReply{std::nullopt, "não há o texto " + key};
                std::vector<std::string> in;
                for (const char* place : Places) {
                    const auto v = with.find(place);
                    if (v == with.end()) break;
                    const auto* words = v->second.as<std::string>();
                    const auto* number = v->second.as<double>();
                    in.push_back(words ? *words : number ? languages.number(*number) : v->second.write());
                }
                return ScriptReply{Value(languages.text(key, in)), ""};
            }};
}

std::string ScriptError::say() const { return (file.empty() ? "script" : file) + (line ? ", linha " + std::to_string(line) : "") + ": " + what; }

ScriptFiles project_files(const std::string& folder) {
    return [folder](const std::string& file, std::string& why) -> std::optional<std::string> {
        namespace fs = std::filesystem;
        std::error_code none, lost;
        const fs::path root = fs::canonical(folder, none), path = fs::canonical(root / file, lost);  // sem atalho nenhum no caminho: é onde o arquivo está de verdade
        if (none || lost) { why = "não há esse arquivo na pasta do projeto"; return std::nullopt; }
        if (std::mismatch(root.begin(), root.end(), path.begin(), path.end()).first != root.end()) { why = "sai da pasta do projeto"; return std::nullopt; }
        return read_safely(path.string(), why, MostScript);
    };
}

bool Script::open(const std::string& path, const std::string& called) {
    std::string why;
    const auto text = read_safely(path, why, MostScript);
    const std::string name = called.empty() ? path.substr(path.rfind('/') + 1) : called;
    if (text) return load(*text, name);
    stopped = ScriptError{name, "não consegui ler o arquivo"};  // o que estava rodando para: quem pediu queria outro
    return false;
}
}  // namespace atelie
