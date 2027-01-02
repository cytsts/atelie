// SPDX-License-Identifier: MIT
// As cenas do projeto, para uma entrar dentro da outra: a peça pronta. Muda a original, mudam todas as cópias.
#pragma once
#include <functional>
#include <set>

#include "atelie/scene.h"

namespace atelie {

class Library {
public:
    explicit Library(std::string folder) : root(std::move(folder)) {}  // a pasta do projeto: os caminhos contam a partir dela
    std::string path(const std::string& file) const { return root.empty() ? file : root + "/" + file; }  // onde ele está no disco
    const Scene* find(const std::string& file, std::string& why);      // lê do disco na primeira vez; nulo se não deu
    Forbids forbids;                                                   // perguntada antes de cada leitura do disco
    void put(const std::string& file, Scene scene) { read.insert_or_assign(file, std::move(scene)); }  // a que está aberta vale mais que a do disco
    void forget(const std::string& file) { read.erase(file); }         // lê de novo na próxima vez
    std::function<bool(const std::string&)> allows;                    // se aquele caminho se pode ler do disco; sem ela, pode. O jogo recusa o que sai da pasta

    // Uma peça como ela fica, também a de dentro ("porta/trinco"). `original` é sem o que esta cópia mudou, e só há para as de dentro.
    std::optional<Piece> piece(const Scene& scene, std::string_view id);
    std::optional<Piece> original(const Scene& scene, std::string_view id);

    // A cena com todas as de dentro no lugar, para desenhar e medir. Não é para gravar. O que falta vai em `flaws`, e o resto aparece.
    Scene whole(const Scene& scene, const std::string& file, Flaws& flaws);
    std::string refuses(const Scene& scene, const std::string& file, const std::string& source);  // por que `source` não pode entrar na cena, que é a de `file`
    // Todo caminho é a partir da pasta do projeto e escrito de um jeito só: sem ./, sem .. e sem barra dobrada.

private:
    struct Build;
    Scene build(const Scene& scene, Flaws& flaws, Build& b, int depth);
    bool reaches(const std::string& from, const std::string& to, std::set<std::string>& seen);
    std::string root;
    std::map<std::string, Scene> read;
};

Piece difference(const Piece& now, const Piece& was);       // só o que `now` tem de outro jeito, ou a mais

}  // namespace atelie
