// SPDX-License-Identifier: MIT
// A cena: peças com nome, pai e campos, num texto que serve a 2D e a 3D. O formato está em docs/formato-da-cena.md.
#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "atelie/base.h"

namespace atelie {

// O que cabe num campo: sim ou não, número, texto, lista de números ou lista de textos.
class Value {
public:
    using Numbers = std::vector<double>;
    using Texts = std::vector<std::string>;
    Value(bool v) : held(v) {}
    Value(double v) : held(plain(v)) {}
    Value(float v);                                         // .1f vira 0.1, e não 0.10000000149
    Value(int v) : held(double(v)) {}
    Value(const char* v) : held(std::string(v)) {}
    Value(std::string v) : held(std::move(v)) {}
    Value(Vec2 v);
    Value(Vec3 v);
    Value(Numbers v);
    Value(Texts v);
    template <class T> const T* as() const { return std::get_if<T>(&held); }  // nulo se for de outro tipo
    bool operator==(const Value&) const = default;
    std::string write() const;                              // como sai no arquivo
    std::string flaw() const;                               // por que não se pode gravar, como um número sem fim; vazio se pode
    static std::optional<Value> read(std::string_view& text, std::string& why);  // tira o valor do começo do texto

private:
    static double plain(double v) { return v == 0 ? 0 : v; }  // sem o zero negativo, que mudaria o texto à toa
    std::variant<bool, double, std::string, Numbers, Texts> held;
};

bool good_field(std::string_view name);                     // parte.campo, com minúsculas sem acento, números e _

struct Piece {
    std::string name, parent, note;                         // sem pai, fica direto na cena
    std::map<std::string, Value, std::less<>> fields;       // "parte.campo", como "lugar.em"
    const Value* find(std::string_view field) const { const auto i = fields.find(field); return i == fields.end() ? nullptr : &i->second; }
    double number(std::string_view field, double otherwise = 0) const;  // `otherwise` quando falta ou é de outro tipo
    std::string text(std::string_view field, std::string_view otherwise = "") const;
    bool yes(std::string_view field, bool otherwise = false) const;
    const std::string* original() const { const Value* v = find("cena.arquivo"); return v ? v->as<std::string>() : nullptr; }  // a cena que entra aqui, se for uma peça pronta
    bool operator==(const Piece&) const = default;
};

struct Flaw {                                               // o que está errado, onde, e o que fazer
    std::string piece, field, what;
    int line = 0;                                           // zero quando a cena não veio de um arquivo
    std::string file = {};                                  // só quando se leem vários de uma vez, como as fichas; aí `say` começa por ele
    std::string say() const;
};
using Flaws = std::vector<Flaw>;
// Por que o arquivo que está em `path` não pode ser lido nem gravado, ou nada. Quem atende um agente a preenche; sem ela, tudo vale.
using Forbids = std::function<std::string(const std::string& path)>;

// O lugar da peça a partir do pai, sem contar o dele. Giro de 90 em 90 graus sai exato: os eixos só trocam de lugar e de sinal.
Affine own_place(const Piece&, bool flat);

class Scene {
public:
    static constexpr int Format = 1;                        // a versão do arquivo que este Ateliê grava. Só sobe em mudança que quebra, e o leitor segue lendo as anteriores: docs/formatos.md
    bool flat = false;                                      // 2D: em pontos, com y para baixo. 3D: em metros, com z para cima
    std::string heading;                                    // os comentários do topo do arquivo, como o da licença
    Piece self;                                             // o que é da cena inteira
    std::map<std::string, Piece, std::less<>> pieces;       // pelo número fixo de cada uma, que não muda quando o nome muda
                                                            // "porta/trinco" guarda só o que esta porta tem de diferente da original

    std::string new_id(std::string_view name) const;        // "Árvore grande" vira algo como "arvore-grande-k3f9q", que ninguém usa
    std::string new_id(std::string_view name, size_t& last) const;  // sem sorteio: "arvore-grande-00008", o primeiro livre depois de `last`, que anda até ele
    std::vector<std::string> children(std::string_view id) const;  // "" dá as que não têm pai
    std::map<std::string, Piece, std::less<>> remove(const std::string& id);  // ela e tudo o que está nela; devolve o que saiu
    Affine place(std::string_view id) const;                // na cena, com o lugar dos pais; em graus no arquivo, aqui já girado
    Flaws flaws() const;                                    // vazio quando a cena pode ser gravada
    Flaws flaws(const std::vector<std::string>& changed) const;  // só destas peças, para não conferir a cena inteira a cada mudança
    bool operator==(const Scene&) const = default;

    std::string write() const;
    static std::optional<Scene> read(std::string_view text, Flaws& flaws);
    bool save(const std::string& path, Flaws& flaws) const;  // recusa a cena com defeito; o arquivo de antes fica
    static std::optional<Scene> load(const std::string& path, Flaws& flaws);
};

}  // namespace atelie
