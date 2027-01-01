// SPDX-License-Identifier: MIT
// Lê modelos glTF para desenhar. Para só contar e medir, veja `measure`, em `summary.h`.
#pragma once
#include <optional>

#include "atelie/animation.h"

namespace atelie {

// Um .glb ou .gltf na pose em que está guardado, em metros, com z para cima. Os trechos de mesmo material viram um só. Sem as versões de longe.
std::optional<Mesh> load_mesh(const std::string& path, std::string& why);

// O mesmo arquivo como personagem: a malha parada, com os ossos que puxam cada ponto, todos os ossos e os movimentos. Toda peça do arquivo vira
// um osso, e a que não é pele vai inteira com o dela. Parado, fica igual ao que `load_mesh` lê. A troca de forma da malha (morph) não se lê.
std::optional<Figure> load_figure(const std::string& path, std::string& why);

}  // namespace atelie
