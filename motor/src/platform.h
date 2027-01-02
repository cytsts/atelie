// SPDX-License-Identifier: MIT
// O que muda de um sistema para outro. Cada um tem o seu arquivo, platform_linux.cpp e platform_android.cpp, e o CMake escolhe qual entra.
#pragma once
#include "atelie/program.h"

#include "Common_3/Application/Interfaces/IApp.h"
#include "Common_3/OS/Interfaces/IOperatingSystem.h"

struct _XDisplay;
namespace atelie::platform {
extern const bool HasTerminal;                              // quem abriu o programa vê o que ele escreve; sem isto, todo erro da abertura ganha uma caixa na tela
extern const bool HasCursor;                                // a posição do mouse vale mesmo sem botão apertado
_XDisplay* display(const WindowDesc*);                      // de onde o teclado se lê; nulo onde só o motor sabe das teclas
bool attend(WindowDesc*);                                   // atende a janela no meio de um quadro, e diz se pediram para fechar
bool push_cursor(WindowDesc*, int dx, int dy);              // empurra o cursor e diz se ele foi
void pretend_monitor(int width, int height);                // sem janela, o motor ainda pergunta pelo monitor
void choose_written_folders();                              // onde o motor escreve
int start(int argc, char** argv, IApp&, Program&);          // abre a janela e só volta no fim
}  // namespace atelie::platform
