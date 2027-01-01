// SPDX-License-Identifier: MIT
// Lê modelos glTF para desenhar e para conferir. Para só contar e medir, veja `measure`, em `summary.h`.
#pragma once
#include <optional>

#include "atelie/animation.h"
#include "atelie/scene.h"
#include "atelie/workpiece.h"

namespace atelie {

bool is_model(std::string_view file);                       // pelo nome: acaba em .glb ou .gltf, em maiúsculas ou não

// Um .glb ou .gltf na pose em que está guardado, em metros, com z para cima. Os trechos de mesmo material viram um só. Sem as versões de longe.
std::optional<Mesh> load_mesh(const std::string& path, std::string& why);

// Os nomes dos materiais do modelo, na ordem de `Mesh::materials`: são as partes a que se dá um material do projeto, em `material.h`.
std::optional<std::vector<std::string>> model_parts(const std::string& path, std::string& why);

// O modelo conferido para entrar num projeto: tem de abrir inteiro, com toda imagem que um material usa, e nada dele pode estar fora da
// pasta em que ele está. Devolve os arquivos ao lado dele de que precisa, a partir dessa pasta, como "mesa.bin" e "imagens/cor.png".
std::optional<std::vector<std::string>> model_files(const std::string& path, std::string& why);

// Por que `forbids` barra o modelo, ou um arquivo ao lado que ele puxa, como "mesa.bin"; nada se não barra. Pergunta antes de ler cada um, e só lê o modelo.
std::string barred_model(const std::string& path, const Forbids& forbids);

// O mesmo arquivo como personagem: a malha parada, com os ossos que puxam cada ponto, todos os ossos e os movimentos. Toda peça do arquivo vira
// um osso, e a que não é pele vai inteira com o dela. Parado, fica igual ao que `load_mesh` lê. A troca de forma da malha (morph) não se lê.
std::optional<Figure> load_figure(const std::string& path, std::string& why);

// O mesmo arquivo para a conferência de peça, em `workpiece.h`: as posições, as normais e o primeiro UV como estão escritos, sem juntar pontos, arredondar
// nem inventar a normal que falta. Os trechos vêm um depois do outro. Se um deles não tem normal, ou UV, a peça não tem.
std::optional<Workpiece> load_workpiece(const std::string& path, std::string& why);

}  // namespace atelie
