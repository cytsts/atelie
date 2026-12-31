// SPDX-License-Identifier: MIT
// Provas: lugares e horas fixos de um programa, com a foto e o tempo de cada etapa. ferramentas/comparar.py usa isto para dizer o que mudou.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "atelie/gpu.h"
#include "atelie/program.h"

namespace atelie {
struct Proof { std::string name; std::function<void()> set; };  // `set` põe o programa sempre no mesmo estado
// Sem janela, dentro de `check`. Grava <pasta>/<nome>.png e <pasta>/tempos.txt, com uma linha por etapa: nome, etapa e milissegundos, separados por |.
int prove(Program&, const GpuClock&, const std::vector<Proof>&, const std::string& folder);
}  // namespace atelie
