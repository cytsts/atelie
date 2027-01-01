// SPDX-License-Identifier: MIT
// O que uma extensão em C++ inclui: os módulos, e a porta de entrada dela. É uma biblioteca .so feita fora do Ateliê, com um ou mais `Module`:
//   struct Wind : atelie::Module { ... };
//   ATELIE_EXTENSION(list) { list.push_back(std::make_unique<Wind>()); }
// Quem compila é ferramentas/extensao.py. Guia em docs/projeto.md, "Extensões".
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "atelie/brush.h"
#include "atelie/game.h"

#define ATELIE_WORDS_OF(x) #x
#define ATELIE_WORDS(x) ATELIE_WORDS_OF(x)
#ifdef __clang__
#define ATELIE_COMPILER "clang " ATELIE_WORDS(__clang_major__)
#else
#define ATELIE_COMPILER "gcc " ATELIE_WORDS(__GNUC__)
#endif

namespace atelie::native {
constexpr std::string_view Mark = "atelie-extensao: ";      // por onde o jogador acha o selo no arquivo, antes de carregar qualquer coisa dele
// O selo: a versão da interface, que sobe quando o sentido dela muda, a do Ateliê, a do compilador e a da biblioteca do C++, e as medidas das classes que os dois lados dividem.
constexpr std::string_view Words = "atelie-extensao: interface 1, Ateliê " ATELIE_GAME_VERSION ", " ATELIE_COMPILER ", ABI " ATELIE_WORDS(__GXX_ABI_VERSION) ", C++ " ATELIE_WORDS(__cplusplus) ", medidas ";
constexpr auto stamp() {
    std::array<char, Words.size() + 9> s{};
    uint32_t sum = 2166136261u;
    for (const size_t size : {sizeof(Game), sizeof(Module), sizeof(GameFrame), sizeof(GameView), sizeof(Editor), sizeof(Scene), sizeof(Piece), sizeof(Value), sizeof(Actions), sizeof(Sprites), sizeof(Brush), sizeof(ScriptFunction), sizeof(Rule), sizeof(Project), sizeof(Settings)}) sum = (sum ^ uint32_t(size)) * 16777619u;
    for (size_t i = 0; i < Words.size(); i++) s[i] = Words[i];
    for (size_t i = 0; i < 8; i++) s[Words.size() + i] = "0123456789abcdef"[sum >> (28 - 4 * i) & 15];
    return s;
}
inline constexpr auto Stamp = stamp();
using Modules = std::vector<std::unique_ptr<Module>>;
struct Card { const char* stamp; void (*make)(Modules&); };  // o selo fica sempre primeiro
constexpr const char* Entry = "atelie_extensao";
}  // namespace atelie::native

#define ATELIE_EXTENSION(list)                                                                         \
    static void atelie_make(atelie::native::Modules& list);                                            \
    extern "C" __attribute__((visibility("default"))) const atelie::native::Card* atelie_extensao() {  \
        static constexpr atelie::native::Card card{atelie::native::Stamp.data(), atelie_make};         \
        return &card;                                                                                  \
    }                                                                                                  \
    static void atelie_make(atelie::native::Modules& list)
