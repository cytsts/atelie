// SPDX-License-Identifier: MIT
// Lê modelos glTF para desenhar. Para só contar e medir, veja `measure`, em `summary.h`.
#pragma once
#include <optional>

#include "atelie/mesh.h"

namespace atelie {

// Um .glb ou .gltf na pose em que está guardado, em metros, com z para cima. Os trechos de mesmo material viram um só. Sem as versões de longe.
std::optional<Mesh> load_mesh(const std::string& path, std::string& why);

}  // namespace atelie
