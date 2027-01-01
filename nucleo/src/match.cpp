// SPDX-License-Identifier: MIT
// Os sorteios e o relógio da partida, e as funções com que o script os usa.
#include "atelie/match.h"

namespace atelie {
constexpr double Whole = 1e15;                              // até aqui todo inteiro cabe exato num número do script

int64_t Dice::between(int64_t least, int64_t most) {
    const uint64_t many = uint64_t(most) - uint64_t(least) + 1;
    if (!many) return int64_t(next());                      // todos os números de 64 bits
    const uint64_t uneven = (0 - many) % many;              // a sobra que daria mais chance aos primeiros: quem cai nela sorteia de novo
    uint64_t r = next();
    while (r < uneven) r = next();
    return int64_t(uint64_t(least) + r % many);
}
Dice& Match::dice(std::string_view name) {
    if (const auto i = all.find(name); i != all.end()) return i->second;
    uint64_t hash = 0xcbf29ce484222325u;                    // FNV-1a do nome
    for (const char c : name) hash = (hash ^ uint8_t(c)) * 0x100000001b3u;
    return all.emplace(std::string(name), Dice{Dice{seed ^ hash}.next()}).first->second;
}

std::vector<ScriptFunction> match_functions(Match& match) {
    std::vector<ScriptFunction> list;
    const auto add = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<ScriptReply(const Arguments&)> run) {
        list.push_back({name, about, rules, gives, [name, rules, run = std::move(run)](const Arguments& with) {
                            static const Editor checker;    // só para conferir os limites: não muda, e por isso serve a mais de uma thread
                            ScriptReply reply;
                            if (std::string wrong = checker.check(rules, with); !wrong.empty()) reply.wrong = std::move(wrong);
                            else reply = run(with);
                            if (!reply.wrong.empty()) reply.wrong = std::string(name) + ": " + reply.wrong;
                            return reply;
                        }});
    };
    const auto dice = [&match](const Arguments& with) -> Dice* {  // nulo se já há sorteios demais
        const auto i = with.find("sorteio");
        const std::string name = i == with.end() ? "" : *i->second.as<std::string>();
        return match.all.size() < Match::Most || match.all.contains(name) ? &match.dice(name) : nullptr;
    };
    const ScriptReply crowded{std::nullopt, "sorteio: já há " + std::to_string(Match::Most) + " sorteios com nome, e não cabe mais um"};
    const auto number = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<double>(); };
    const Rule which{"sorteio", "o nome do sorteio; sem isto, o da partida", Rule::Text, 0, 80, false};
    add("sortear", "Tira um número inteiro, com a mesma chance para todos.", {{"de", "o menor que pode sair", Rule::Whole, -Whole, Whole}, {"ate", "o maior que pode sair", Rule::Whole, -Whole, Whole}, which}, "o número",
        [=](const Arguments& with) -> ScriptReply {
            const double least = number(with, "de"), most = number(with, "ate");
            if (least > most) return {std::nullopt, "de é maior que ate"};
            Dice* d = dice(with);
            return d ? ScriptReply{Value(double(d->between(int64_t(least), int64_t(most)))), ""} : crowded;
        });
    add("embaralhar", "Põe uma lista em ordem sorteada.", {{"lista", "só de números ou só de textos", Rule::Any, -1e300, 1e300}, which}, "a lista nova; a que veio fica como estava",
        [=](const Arguments& with) -> ScriptReply {
            Value v = with.find("lista")->second;
            Dice* d = dice(with);
            if (!d) return crowded;
            const auto shuffle = [&](auto list) { for (size_t i = list.size(); i > 1; i--) std::swap(list[i - 1], list[size_t(d->between(0, int64_t(i) - 1))]); return ScriptReply{Value(std::move(list)), ""}; };
            if (const auto* numbers = v.as<Value::Numbers>()) return shuffle(*numbers);
            if (const auto* texts = v.as<Value::Texts>()) return shuffle(*texts);
            return {std::nullopt, "lista: é uma lista, como {1, 2, 3}"};
        });
    add("semear", "Recomeça todos os sorteios desta semente.", {{"semente", "um número inteiro", Rule::Whole, 0, Whole}}, "", [=, &match](const Arguments& with) -> ScriptReply { match.sow(uint64_t(number(with, "semente"))); return {}; });
    add("relogio", "Diz quanto tempo de jogo já passou. Para quando o jogo para.", {}, "os segundos", [&match](const Arguments&) { return ScriptReply{Value(match.clock.seconds()), ""}; });
    return list;
}
}  // namespace atelie
