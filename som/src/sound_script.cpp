// SPDX-License-Identifier: MIT
#include "atelie/sound_script.h"

#include <algorithm>
#include <array>
#include <filesystem>

namespace atelie {
namespace {
constexpr std::array Names{"tudo", "musica", "ambiente", "vinheta", "efeito"};  // na ordem de Bus

template <class T> T value(const Arguments& with, std::string_view name, T otherwise) { const auto i = with.find(name); const T* v = i == with.end() ? nullptr : i->second.as<T>(); return v ? *v : otherwise; }

std::optional<Bus> bus(const std::string& name) {
    for (size_t i = 0; i < Names.size(); i++) if (name == Names[i]) return Bus(i);
    return {};
}
bool inside(const std::filesystem::path& folder, const std::string& file) {  // só o que está na pasta do jogo, também depois de seguir os atalhos
    const std::filesystem::path p(file);
    if (file.empty() || file.find('\0') != file.npos || p.is_absolute() || std::find(p.begin(), p.end(), "..") != p.end()) return false;
    std::error_code bad;
    const auto home = std::filesystem::canonical(folder, bad);
    if (bad) return false;
    const auto real = std::filesystem::weakly_canonical(home / p, bad);
    return !bad && std::mismatch(home.begin(), home.end(), real.begin(), real.end()).first == home.end();
}
bool strange(const std::filesystem::path& path) {           // há algo ali, e não é arquivo comum: abrir um cano pararia o jogo, à espera de quem escreva
    std::error_code bad;
    const auto what = std::filesystem::status(path, bad);
    return std::filesystem::exists(what) && !std::filesystem::is_regular_file(what);
}
}  // namespace

std::vector<ScriptFunction> sound_functions(const Editor& editor, Sound& sound, std::string folder) {
    using Reply = ScriptReply;
    std::vector<ScriptFunction> list;
    const auto add = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<Reply(const Arguments&)> run) {
        list.push_back({name, about, rules, gives, [&editor, name = std::string(name), rules, run = std::move(run)](const Arguments& with) {
                            if (const std::string wrong = editor.check(rules, with); !wrong.empty()) return Reply{std::nullopt, name + ": " + wrong};
                            Reply reply = run(with);
                            if (!reply.wrong.empty()) reply.wrong = name + ": " + reply.wrong;
                            return reply;
                        }});
    };
    if (folder.empty()) folder = ".";                       // senão, o caminho começaria na raiz do disco
    const auto no = [](std::string why) { return Reply{std::nullopt, std::move(why)}; };
    const auto outside = [](const std::string& file) { return "arquivo: " + file.substr(0, file.find('\0')) + " não serve: o caminho é a partir da pasta do jogo, sem .. e sem atalho para fora"; };
    const Rule group{"grupo", "musica, ambiente, vinheta, efeito ou tudo", Rule::Text, 0, 20}, one{"som", "o número que tocar devolveu", Rule::Whole, 0, 9e15}, seconds{"segundos", "em quanto tempo", Rule::Number, 0, 60, false};
    const Rule file{"arquivo", "o som, a partir da pasta do jogo", Rule::Text, 0, 400};
    Rule mine = group;
    mine.needed = false, mine.about = "de que volume ele depende; sem isto, efeito";

    add("tocar", "Toca um som.", {file, mine, {"repetir", "volta ao começo, sem parar", Rule::Yes, 0, 0, false}, {"volume", "1 é como está no arquivo", Rule::Number, 0, 4, false}, {"em", "o lugar no mundo, [x, y] ou [x, y, z]; sem isto, toca igual dos dois lados", Rule::Any, -1e6, 1e6, false}},
        "o número do som, ou nada se já há sons demais tocando", [&sound, folder, no, outside](const Arguments& with) {
            const std::string path = value<std::string>(with, "arquivo", ""), name = value<std::string>(with, "grupo", "efeito");
            if (!inside(folder, path)) return no(outside(path));
            if (strange(folder + "/" + path)) return no("arquivo: " + path + " não é um arquivo comum");
            const auto b = bus(name);
            if (!b || *b == Bus::All) return no("grupo: não há " + name + "; é musica, ambiente, vinheta ou efeito");
            Play how{.bus = *b, .repeat = value(with, "repetir", false), .volume = float(value(with, "volume", 1.))};
            if (const auto at = with.find("em"); at != with.end()) {
                const auto* n = at->second.as<Value::Numbers>();
                if (!n || n->size() < 2 || n->size() > 3) return no("em: é [x, y] ou [x, y, z]");
                how.at = Vec3{float((*n)[0]), float((*n)[1]), n->size() > 2 ? float((*n)[2]) : 0};
            }
            const Voice v = sound.play(folder + "/" + path, how);
            return v ? Reply{Value(double(v.id)), ""} : no(sound.error());
        });
    add("parar", "Faz um som sumir. Se ele já acabou, nada acontece.", {one, seconds}, "", [&sound](const Arguments& with) {
        sound.stop({uint64_t(value(with, "som", 0.))}, float(value(with, "segundos", .02)));
        return Reply{};
    });
    add("tocando", "Diz se um som ainda toca.", {one}, "sim ou não", [&sound](const Arguments& with) { return Reply{Value(sound.playing({uint64_t(value(with, "som", 0.))})), ""}; });
    Rule song = file;
    song.about = "a música, a partir da pasta do jogo; vazio só tira a que toca";
    add("musica", "Troca a música: a de antes some enquanto esta chega. Ela se repete.", {song, seconds}, "", [&sound, folder, no, outside](const Arguments& with) {
        const std::string path = value<std::string>(with, "arquivo", "");
        if (!path.empty() && !inside(folder, path)) return no(outside(path));
        if (!path.empty() && strange(folder + "/" + path)) return no("arquivo: " + path + " não é um arquivo comum");
        return sound.music(path.empty() ? path : folder + "/" + path, float(value(with, "segundos", 2.))) ? Reply{} : no(sound.error());
    });
    add("volume", "Muda o volume de um grupo de sons.", {group, {"quanto", "de 0, que é mudo, a 4; 1 é o de sempre. Sem isto, só diz", Rule::Number, 0, 4, false}}, "o volume do grupo", [&sound, no](const Arguments& with) {
        const std::string name = value<std::string>(with, "grupo", "");
        const auto b = bus(name);
        if (!b) return no("grupo: não há " + name + "; é musica, ambiente, vinheta, efeito ou tudo");
        if (with.contains("quanto")) sound.volume(*b, float(value(with, "quanto", 1.)));
        return Reply{Value(sound.volume(*b)), ""};
    });
    return list;
}
}  // namespace atelie
