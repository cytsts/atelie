// SPDX-License-Identifier: MIT
// Lê o contrato de uma ferramenta e diz o que entendeu, ou por que o recusa. Com medida=valor, diz com que valores ela rodaria.
#include <cstdio>

#include "atelie/tool.h"

using namespace atelie;

int main(int argc, char** argv) {
    if (argc < 2 || std::string_view(argv[1]).starts_with("--"))
        return fprintf(stderr, "uso: ferramenta ARQUIVO.ferramenta.toml [medida=valor...]\n     o valor se escreve como no arquivo: largura=5 porta=false material='\"tijolo\"'\n"), 2;
    Flaws flaws;
    const auto tool = Tool::load(argv[1], flaws);
    Values given;
    for (int i = 2; tool && i < argc; i++) {
        const std::string_view arg = argv[i];
        const size_t cut = arg.find('=');
        const std::string id(arg.substr(0, cut));
        std::string_view rest = cut == arg.npos ? "" : arg.substr(cut + 1);
        std::string why;
        const auto value = Value::read(rest, why);
        if (cut == arg.npos || id.empty() || id.find_first_of(" \t") != id.npos) flaws.push_back({std::string(arg), "", "escreva medida=valor, sem espaço antes do ="});  // o argumento inteiro: sem nome, não haveria o que dizer
        else if (!value || !rest.empty()) flaws.push_back({id, "", value ? "sobrou algo depois do valor" : why});
        else if (!given.emplace(id, *value).second) flaws.push_back({id, "", "veio duas vezes"});
    }
    const auto values = tool && flaws.empty() ? tool->fill(given, flaws) : std::nullopt;
    for (const Flaw& f : flaws) printf("%s: %s\n", argv[1], f.say().c_str());
    if (!values) return 1;
    const size_t count = tool->measures.size();
    printf("%s: certa, %s, roda %s, %zu %s\n# %s\n", argv[1], Value(tool->name).write().c_str(), Value(tool->script).write().c_str(), count, count == 1 ? "medida" : "medidas", Value(tool->about).write().c_str());
    printf("# a peça sai %s\n", tool->promise.say().c_str());
    for (const Measure& m : tool->measures) {               // cada linha é TOML: o valor com que a medida vai, e o limite dela no comentário
        std::string limit = m.kind_name();
        if (m.kind == Measure::Choice) limit += ", uma de " + Value(m.options).write();
        else if (m.kind != Measure::Yes) limit += ", de " + Value(m.least).write() + " a " + Value(m.most).write() + (m.step > 0 ? ", de " + Value(m.step).write() + " em " + Value(m.step).write() : "");
        printf("%s = %s  # %s\n", m.id.c_str(), values->at(m.id).write().c_str(), limit.c_str());
    }
    return 0;
}
