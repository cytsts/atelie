// SPDX-License-Identifier: MIT
// As letras digitadas, já com o acento, e a área de cópia do sistema.
#pragma once
#include <string>
#include <vector>

namespace atelie {
// O motor entrega cada letra sozinha, e o acento de tecla morta (´ ~ ^ ` ¨) como uma tecla à parte. Aqui ele se junta à letra seguinte.
class TextInput {
public:
    std::vector<char32_t> read();                           // uma vez por quadro; traz também o apagar (8) e o colar (22)
    static std::vector<char32_t> decode(const std::string& bytes);  // UTF-8 ou, no que não for, Latin-1
    static char32_t combine(char32_t accent, char32_t letter);

    std::vector<char32_t> compose(const std::vector<char32_t>&);  // junta cada acento à letra seguinte, mesmo que ela só chegue depois

private:
    char32_t accent = 0;
};
std::string read_clipboard();
bool write_clipboard(const std::string&);
}  // namespace atelie
