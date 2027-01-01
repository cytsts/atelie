// SPDX-License-Identifier: MIT
// O que o motor oferece aos scripts, numa lista só. Nada aqui sabe em que linguagem o script foi escrito.
#include "atelie/script.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace atelie {
constexpr uintmax_t MostScript = 16u << 20;                 // um arquivo de script maior que isto é engano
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

std::string ScriptError::say() const { return (file.empty() ? "script" : file) + (line ? ", linha " + std::to_string(line) : "") + ": " + what; }

ScriptFiles project_files(const std::string& folder) {
    return [folder](const std::string& file, std::string& why) -> std::optional<std::string> {
        namespace fs = std::filesystem;
        std::error_code none, lost;
        const fs::path root = fs::canonical(folder, none), path = fs::canonical(root / file, lost);  // sem atalho nenhum no caminho: é onde o arquivo está de verdade
        if (none || lost) { why = "não há esse arquivo na pasta do projeto"; return std::nullopt; }
        if (std::mismatch(root.begin(), root.end(), path.begin(), path.end()).first != root.end()) { why = "sai da pasta do projeto"; return std::nullopt; }
        if (!fs::is_regular_file(path, none) || fs::file_size(path, none) > MostScript || none) { why = "não é um arquivo, ou é grande demais"; return std::nullopt; }
        std::ifstream in(path, std::ios::binary);
        std::ostringstream all;
        if (in.peek() != std::char_traits<char>::eof()) all << in.rdbuf(); else in.clear();
        if (!in) { why = "não consegui ler o arquivo"; return std::nullopt; }
        return all.str();
    };
}

bool Script::open(const std::string& path, const std::string& called) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream all;
    all << in.rdbuf();
    const std::string name = called.empty() ? path.substr(path.rfind('/') + 1) : called;
    if (in) return load(all.str(), name);
    stopped = ScriptError{name, "não consegui ler o arquivo"};  // o que estava rodando para: quem pediu queria outro
    return false;
}
}  // namespace atelie
