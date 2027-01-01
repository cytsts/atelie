// SPDX-License-Identifier: MIT
// Os sorteios e o relógio da partida, e as funções com que o script os usa.
#include "atelie/match.h"

#include <charconv>
#include <random>

#include "atelie/data.h"

namespace atelie {
constexpr double Whole = 1e15;                              // até aqui todo inteiro cabe exato num número do script

uint64_t fresh_seed() {
    std::random_device chance;
    const uint64_t high = chance(), low = chance();
    return (high << 32 | low) % uint64_t(Whole);
}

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

// Os números daqui têm 64 bits, e vão como texto: um número do arquivo perderia o fim acima de 2^53.
static std::string write_match(const Match& match, std::string& why) {
    Data all{.table = true}, dice{.table = true};
    for (const auto& [name, one] : match.all) dice.put(name, std::to_string(one.state));
    all.put("semente", std::to_string(match.seed)), all.put("relogio", std::to_string(match.clock.nanoseconds)), all.put("sorteios", std::move(dice));
    return write_data(all, "sorteio", why);
}
static bool read_match(const std::string& text, Match& match) {  // tudo ou nada
    std::string why;
    auto all = read_data(text, why);
    const auto number = [](const Data* d, auto& out) {
        const auto* t = d ? std::get_if<std::string>(&d->one) : nullptr;
        const auto got = t ? std::from_chars(t->data(), t->data() + t->size(), out) : std::from_chars_result{nullptr, std::errc::invalid_argument};
        return t && got.ec == std::errc() && got.ptr == t->data() + t->size();
    };
    Match read;
    const Data* dice = all ? all->find("sorteios") : nullptr;
    if (!dice || !dice->table || dice->pairs.size() / 2 > Match::Most || !number(all->find("semente"), read.seed) || !number(all->find("relogio"), read.clock.nanoseconds)) return false;
    for (size_t i = 0; i < dice->pairs.size(); i += 2) {
        const auto* name = std::get_if<std::string>(&dice->pairs[i].one);
        if (!name || !number(&dice->pairs[i + 1], read.all[*name].state)) return false;
    }
    match.seed = read.seed, match.all = std::move(read.all), match.clock.nanoseconds = read.clock.nanoseconds;
    return true;
}

std::vector<ScriptFunction> save_functions(Saves& saves, Match& match, const SaveMore* more) {
    std::vector<ScriptFunction> list;
    const auto add = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<ScriptReply(const Arguments&)> run, const char* table, bool gives_table) {
        list.push_back({name, about, rules, gives, [name = std::string(name), rules, run = std::move(run)](const Arguments& with) {
                            static const Editor checker;
                            const std::string wrong = checker.check(rules, with);
                            ScriptReply reply = wrong.empty() ? run(with) : ScriptReply{std::nullopt, wrong};
                            if (!reply.wrong.empty()) reply.wrong = name + ": " + reply.wrong;
                            return reply;
                        }, table, gives_table});
    };
    const Rule slot{"espaco", "de 1 a 99; sem isto, o automático", Rule::Whole, Saves::Auto, Saves::Last, false};
    const auto place = [](const Arguments& with) { const auto i = with.find("espaco"); return i == with.end() ? Saves::Auto : int(*i->second.as<double>()); };
    add("guardar", "Guarda a partida inteira.", {{"partida", "a tabela com o estado do jogo", Rule::Text, 0, double(Data::MostText)}, slot, {"nome", "como a pessoa a chama", Rule::Text, 0, 200, false}}, "nada, se deu certo; se o disco não deixou, o motivo",
        [&saves, &match, place, more](const Arguments& with) -> ScriptReply {
            Piece game;
            std::string why;
            const std::string luck = write_match(match, why);
            if (!why.empty()) return {std::nullopt, why};
            if (const auto name = with.find("nome"); name != with.end()) game.name = *name->second.as<std::string>();
            game.fields.insert_or_assign(GameTable, with.find("partida")->second), game.fields.insert_or_assign(GameMatch, luck);
            if (more && more->put) more->put(game);
            if (saves.save(place(with), game, why)) return {};
            return {Value(why), ""};
        }, "partida", false);
    add("recuperar", "Abre a partida guardada.", {slot}, "a tabela, ou nada se o espaço está vazio ou estragado",
        [&saves, &match, place, more](const Arguments& with) -> ScriptReply {
            const Saved found = saves.load(place(with));
            if (!found) return {};
            const Value* table = found.game.find(GameTable);
            if (!table || !table->as<std::string>()) return {std::nullopt, "a partida deste espaço não foi guardada por um script"};
            std::string why;
            if (!read_data(*table->as<std::string>(), why)) return {std::nullopt, "os dados estão estragados: " + why};
            const std::string luck = found.game.text(GameMatch);
            if (!luck.empty() && !read_match(luck, match)) return {std::nullopt, "os sorteios guardados estão estragados"};
            if (more && more->take) if (const std::string wrong = more->take(found.game); !wrong.empty()) return {std::nullopt, wrong};
            return {*table, ""};
        }, "", true);
    add("espacos", "Diz as partidas guardadas, para a tela de escolher uma.", {}, "uma lista; cada uma tem espaco, nome, estado e, se houve defeito, aviso",
        [&saves](const Arguments&) -> ScriptReply {
            Data all{.table = true};
            for (const Saved& s : saves.list()) {
                Data one{.table = true};
                one.put("espaco", static_cast<long long>(s.slot)), one.put("nome", s.game.name);
                one.put("estado", std::string(s.state == Saved::Good ? "boa" : s.state == Saved::Restored ? "recuperada" : "estragada"));
                if (!s.why.empty()) one.put("aviso", s.why);
                all.put(static_cast<long long>(all.pairs.size() / 2 + 1), std::move(one));
            }
            std::string why;
            const std::string written = write_data(all, "espacos", why);
            return why.empty() ? ScriptReply{Value(written), ""} : ScriptReply{std::nullopt, why};
        }, "", true);
    return list;
}
}  // namespace atelie
