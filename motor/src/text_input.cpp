// SPDX-License-Identifier: MIT
#include "atelie/text_input.h"

#ifdef __ANDROID__
enum { XK_dead_grave = 0xFE50, XK_dead_acute, XK_dead_circumflex, XK_dead_tilde, XK_dead_diaeresis = 0xFE57 };  // os números do X11; aqui nenhuma tecla os manda
#else
#include <X11/keysym.h>
#endif

#include <cstdint>
#include <cstdio>
#include <cstdlib>

void inputGetCharInput(char32_t** letters, uint32_t* count);  // do motor

namespace atelie {
char32_t TextInput::combine(char32_t accent, char32_t c) {
    static const struct { char32_t accent; const char32_t *from, *to; } all[] = {
        {U'´', U"aeiouycAEIOUYC", U"áéíóúýçÁÉÍÓÚÝÇ"}, {U'`', U"aeiouAEIOU", U"àèìòùÀÈÌÒÙ"}, {U'^', U"aeiouAEIOU", U"âêîôûÂÊÎÔÛ"}, {U'~', U"aonAON", U"ãõñÃÕÑ"}, {U'¨', U"aeiouyAEIOU", U"äëïöüÿÄËÏÖÜ"}};
    for (auto& t : all) if (t.accent == accent) for (int i = 0; t.from[i]; i++) if (t.from[i] == c) return t.to[i];
    return c;
}
std::vector<char32_t> TextInput::decode(const std::string& s) {
    std::vector<char32_t> r;
    for (size_t i = 0; i < s.size();) {
        const auto c = uint8_t(s[i]);
        const size_t n = c < 0x80 ? 1 : c >> 5 == 6 ? 2 : c >> 4 == 14 ? 3 : c >> 3 == 30 ? 4 : 0;
        char32_t v = n == 1 ? c : n == 2 ? c & 31u : n == 3 ? c & 15u : c & 7u;
        bool whole = n && i + n <= s.size();
        for (size_t k = 1; whole && k < n; k++) whole = (uint8_t(s[i + k]) & 0xC0) == 0x80, v = v << 6 | (uint8_t(s[i + k]) & 63u);
        r.push_back(whole ? v : c), i += whole ? n : 1;
    }
    return r;
}
static bool is_dead(char32_t key) { return key >= XK_dead_grave && key <= XK_dead_diaeresis; }  // a tecla morta chega com o número dela no X11
static char32_t accent_of(char32_t key) {                    // zero para as que o português não usa, como o mácron: a letra seguinte sai sem acento
    switch (key) {
        case XK_dead_acute: return U'´';
        case XK_dead_grave: return U'`';
        case XK_dead_circumflex: return U'^';
        case XK_dead_tilde: return U'~';
        case XK_dead_diaeresis: return U'¨';
        default: return 0;
    }
}
std::vector<char32_t> TextInput::read() {
    char32_t* b = nullptr;
    uint32_t n = 0;
    inputGetCharInput(&b, &n);
    std::vector<char32_t> r;
    std::string bytes;
    for (uint32_t i = 0; i <= n; i++) {
        if (i < n && !is_dead(b[i])) { bytes += char(b[i] & 255); continue; }
        for (const char32_t c : decode(bytes)) r.push_back(c);
        bytes.clear();
        if (i < n) r.push_back(b[i]);
    }
    return compose(r);
}

std::vector<char32_t> TextInput::compose(const std::vector<char32_t>& typed) {
    std::vector<char32_t> r;
    for (char32_t c : typed) {
        if (is_dead(c)) { accent = accent_of(c); continue; }
        if (accent && c >= 32) c = c == 32 ? accent : combine(accent, c), accent = 0;
        r.push_back(c);
    }
    return r;
}

#ifdef __ANDROID__                                          // a área de cópia do Android só se alcança por Java: ainda não
std::string read_clipboard() { return {}; }
bool write_clipboard(const std::string&) { return false; }
#else
static bool on_wayland() { const char* w = getenv("WAYLAND_DISPLAY"); return w && *w; }
std::string read_clipboard() {
    std::string s;
    FILE* f = popen(on_wayland() ? "timeout 2 wl-paste -n 2>/dev/null || timeout 2 xclip -selection clipboard -o 2>/dev/null" : "timeout 2 xclip -selection clipboard -o 2>/dev/null", "r");
    if (!f) return s;
    char b[256];
    for (size_t n; s.size() < 4096 && (n = fread(b, 1, sizeof b, f));) s.append(b, n);
    pclose(f);
    return s;
}
bool write_clipboard(const std::string& s) {
    FILE* f = popen(on_wayland() ? "wl-copy >/dev/null 2>&1" : "xclip -selection clipboard >/dev/null 2>&1", "w");
    if (!f) return false;
    const bool done = fwrite(s.data(), 1, s.size(), f) == s.size();
    return pclose(f) == 0 && done;
}
#endif
}  // namespace atelie
