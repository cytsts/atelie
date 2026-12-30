// SPDX-License-Identifier: MIT
// No lugar do ReloadClient.cpp e do Network.c do motor, que recarregam sombras pela rede durante o desenvolvimento.
// Sem o servidor deles, o atalho da recarga fica na posição zero das teclas, a mesma das que o motor não conhece:
// um acento (´ ~ ^) no teclado brasileiro pedia a recarga e derrubava o jogo.
#include "Common_3/Tools/ReloadServer/ReloadClient.h"

bool platformInitReloadClient(void) { return true; }
void platformExitReloadClient() {}
void platformRequestReload() {}
bool platformGetReloadBinary(const char*, void**, uint32_t*) { return false; }
void platformUpdateReloadClient(void) {}
void platformSetupReloadClientUI(UIComponent*) {}
