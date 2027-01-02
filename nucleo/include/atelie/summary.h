// SPDX-License-Identifier: MIT
// O resumo de um modelo ou de uma cena, para uma IA contar e medir sem abrir o arquivo. O que há nele está em docs/resumos.md.
#pragma once
#include "atelie/library.h"

namespace atelie {

struct Box {                                                // vazia até receber o primeiro ponto
    Vec3 from{INFINITY, INFINITY, INFINITY}, to{-INFINITY, -INFINITY, -INFINITY};
    bool empty() const { return from.x > to.x; }
    [[nodiscard]] bool add(Vec3 p);                         // não, e não guarda, se não for número ou passar de um milhão de quilômetros
};

struct Model {                                              // em metros, com z para cima, na pose em que o arquivo o guarda
    Box box;
    size_t triangles = 0, vertices = 0, meshes = 0;         // uma malha que aparece duas vezes conta duas
    size_t contours = 0, crowded = 0;                       // contornos abertos, e beiradas com mais de duas faces
    size_t bones = 0, images = 0;
    std::vector<std::string> materials, animations;
    std::vector<double> seconds;                            // de cada animação
    std::string about, author, license, origin, program;    // o que o arquivo diz de si
};
std::optional<Model> measure(const std::string& path, std::string& why);  // .glb ou .gltf

inline std::string summary_name(const std::string& file) { return file + ".resumo.json"; }  // fica ao lado do arquivo
bool has_summary(std::string_view file);                    // se é modelo ou cena
std::string summarize(const std::string& file, Library& library, std::string& why);  // o texto do resumo; vazio se não deu. O caminho conta a partir da pasta do projeto

// ---- da cena que está na memória, com o que mudou desde o arquivo ----
constexpr size_t MostSummaryTypes = 200, MostMeasured = 50;  // quantos tipos cabem num resumo, e quantas peças num pedido de medidas
// O mesmo resumo, com o `hash` do texto que seria gravado. `file` é o nome da cena no projeto, ou nada. Com `most`, em bytes, entram os tipos que
// couberem, e `tipos_de_fora` diz quantos ficaram sem linha.
std::string summarize(const Scene& scene, const std::string& file, Library& library, std::string& why, size_t most);
// Onde está cada peça pedida, pelo número ou pelo nome, e a caixa em que ela cabe com tudo o que está nela; com `alone`, só com o modelo dela.
// Com duas, vem a distância entre elas. Além de `MostMeasured`, o texto diz quantas ficaram de fora. Vazio, com o motivo, se uma não há.
std::string measures(const Scene& scene, const std::string& file, Library& library, const std::vector<std::string>& pieces, bool alone, std::string& why);
// A peça que `said` diz, na cena inteira: o número fixo dela, ou o nome, se for de uma só. Nulo, com o motivo, se não há ou se são várias.
const std::string* find_piece(const Scene& all, const std::string& said, std::string& why);

}  // namespace atelie
