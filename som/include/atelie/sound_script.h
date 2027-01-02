// SPDX-License-Identifier: MIT
// O som nos scripts: tocar, parar, tocando, musica e volume.
#pragma once
#include "atelie/script.h"
#include "atelie/sound.h"

namespace atelie {

// Para juntar à lista de script_functions(). `folder` é a pasta do jogo: o script só alcança o que está nela. O editor e o som vivem mais que a lista.
std::vector<ScriptFunction> sound_functions(const Editor& editor, Sound& sound, std::string folder);

}  // namespace atelie
