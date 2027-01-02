// SPDX-License-Identifier: MIT
// O som pelo script: o exemplo do guia roda, o que se pede errado vira erro com a linha, e o script não sai da pasta do jogo.
#include "atelie/sound_script.h"

#include <sys/stat.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <numbers>
#include <sstream>

using namespace atelie;
namespace fs = std::filesystem;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static bool has(const std::string& text, const std::string& part) { return text.find(part) != text.npos; }
static std::string read(const fs::path& path) { std::ostringstream all; all << std::ifstream(path, std::ios::binary).rdbuf(); return all.str(); }

static void tone(const fs::path& path, double pitch) {
    std::vector<float> s(48000);
    for (size_t i = 0; i < s.size(); i++) s[i] = .2f * float(std::sin(2 * std::numbers::pi * pitch * double(i) / 48000));
    const auto bytes = wav(s, 48000, 1);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}
static double loud(const std::vector<float>& s, double pitch, int side = 0) {  // só vale com um número inteiro de ondas: trechos de um décimo de segundo
    double a = 0, b = 0;
    for (size_t i = 0; i < s.size() / 2; i++) { const double at = 2 * std::numbers::pi * pitch * double(i) / 48000, v = s[i * 2 + size_t(side)]; a += v * std::cos(at), b += v * std::sin(at); }
    return std::hypot(a, b) * 4 / double(s.size());
}

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const fs::path game = fs::path(argv[2]) / "jogo";
    fs::remove_all(game), fs::create_directories(game);
    tone(game / "floresta.wav", 300), tone(game / "chuva.wav", 500), tone(game / "porta.wav", 700), tone(game / "chefe.wav", 1100), tone(game.parent_path() / "fora.wav", 900);
    fs::create_directories(game / "sons");
    fs::create_symlink(game.parent_path() / "fora.wav", game / "fuga.wav"), fs::create_directory_symlink(game.parent_path(), game / "saida"), fs::create_symlink("../porta.wav", game / "sons/atalho.wav");

    mkfifo((game / "cano.wav").c_str(), 0600);

    Editor editor;
    Sound sound(Output::Memory);
    auto list = script_functions(editor);
    for (auto& f : sound_functions(editor, sound, game.string())) list.push_back(std::move(f));
    const auto script = lua_script(list);
    const auto said = [&] { return script->error() ? ": " + script->error()->say() : std::string(); };
    check(script->open(std::string(argv[1]) + "/porta.lua") && script->send(Script::Start) && sound.size() == 2, "o exemplo do guia começa com a música e a chuva" + said());
    sound.mix(2.5);
    auto s = sound.mix(.1);
    check(std::fabs(loud(s, 300) - .2) < .01 && std::fabs(loud(s, 500) - .1) < .01, "cada um no seu volume");
    check(script->send("abriu") && loud(s = sound.mix(.1), 700, 1) > 2 * loud(s, 700, 0), "a porta range à direita, onde ela está" + said());
    check(script->send("chefe"), "o chefe chega" + said());
    sound.mix(2.5), s = sound.mix(.1);
    check(loud(s, 300) < .001 && std::fabs(loud(s, 1100) - .2) < .01 && loud(s, 500) < .001 && sound.size() == 1 && sound.volume(Bus::Ambience) == .3f, "a música mudou e a chuva parou");

    const char* wrong = R"(local function recusa(parte, f, ...)
  local ok, why = pcall(f, ...)
  assert(not ok and why:find(parte, 1, true), tostring(why))
end
recusa("tocar: não achei", tocar, "sumiu.wav")
recusa("tocar: arquivo: ../fora.wav não serve", tocar, "../fora.wav")
recusa("tocar: arquivo: /etc/hostname não serve", tocar, "/etc/hostname")
recusa("tocar: arquivo: fuga.wav não serve", tocar, "fuga.wav")
recusa("tocar: arquivo: saida/fora.wav não serve", tocar, "saida/fora.wav")
recusa("musica: arquivo: fuga.wav não serve", musica, "fuga.wav")
recusa("tocar: arquivo: cano.wav não é um arquivo comum", tocar, "cano.wav")
recusa("tocar: arquivo: cano.wav não é um arquivo comum", tocar, "cano.wav", "ambiente")
recusa("musica: arquivo: cano.wav não é um arquivo comum", musica, "cano.wav")
recusa("tocar: arquivo: sons não é um arquivo comum", tocar, "sons")
recusa("tocar: arquivo: porta.wav não serve", tocar, "porta.wav\0.txt")
assert(tocar("sons/atalho.wav"))
recusa("musica: arquivo: a/../../fora.wav não serve", musica, "a/../../fora.wav")
recusa("tocar: grupo: não há buzina", tocar, "porta.wav", "buzina")
recusa("tocar: volume: 5 passa do limite", tocar, {arquivo = "porta.wav", volume = 5})
recusa("tocar: em: é [x, y] ou [x, y, z]", tocar, {arquivo = "porta.wav", em = {1}})
recusa("volume: grupo: não há som", volume, "som", 1)
recusa("volume: quanto: 5 passa do limite", volume, "efeito", 5)
assert(volume("tudo") == 1 and volume("efeito", 0) == 0 and volume("efeito") == 0)
local um = tocar("porta.wav", "vinheta")
assert(tocando(um) and not tocando(999999))
parar(999999)
local quantos = 0
while tocar("porta.wav") do quantos = quantos + 1 end
assert(quantos > 200, quantos)
musica("floresta.wav")
musica("")
)";
    check(script->load(wrong, "errado.lua"), "o que se pede errado é recusado, e som demais só não toca" + said());
    sound.mix(2);                                           // até os de antes acabarem: cheio, tocar nem procura o arquivo
    check(!script->load("x = 1\ntocar('sumiu.wav')", "linha.lua") && script->error()->line == 2, "e o erro diz a linha");

    const std::string guide = read(argv[3]);
    for (const ScriptFunction& f : sound_functions(editor, sound, "")) {
        const size_t at = guide.find("\n| `" + f.name + "` |");
        const std::string row = at == guide.npos ? "" : guide.substr(at, guide.find('\n', at + 1) - at);
        check(!row.empty(), "o guia conta a função " + f.name);
        for (const Rule& r : f.rules) check(has(row, "`" + r.name + "`"), "e o argumento " + r.name);
    }
    std::string example = read(std::string(argv[1]) + "/porta.lua");
    example.erase(0, example.find('\n') + 1);               // sem a linha da licença
    check(!example.empty() && has(guide, example), "o exemplo do guia é o script que este teste roda");
    fs::remove_all(game), fs::remove(game.parent_path() / "fora.wav");
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
