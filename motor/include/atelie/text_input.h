// SPDX-License-Identifier: MIT
// As letras digitadas, já com o acento, e a área de cópia do sistema.
#pragma once
#include <string>
#include <vector>

struct _XDisplay;
namespace atelie {
// O motor entrega cada letra sozinha: o acento de tecla morta (´ ~ ^ ` ¨) se perde. Aqui ele é visto no teclado e junto à letra seguinte.
class TextInput {
public:
    std::vector<char32_t> read(_XDisplay*);                 // uma vez por quadro; traz também o apagar (8) e o colar (22)
    static std::vector<char32_t> decode(const std::string& bytes);  // UTF-8 ou, no que não for, Latin-1
    static char32_t combine(char32_t accent, char32_t letter);

    std::vector<char32_t> compose(std::vector<char32_t>);   // junta o acento guardado às letras que chegaram
    char32_t accent = 0;

private:
    [[maybe_unused]] char before[32] = {};
};
std::string read_clipboard();
bool write_clipboard(const std::string&);
}  // namespace atelie
