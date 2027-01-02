// SPDX-License-Identifier: MIT
// Pede uma pasta, ou um nome para guardar, e diz a resposta: para `system_dialog.py`, que faz as vezes do portal do sistema.
//   atelie_system_dialog_test pasta|guardar <título> <pasta de começo> <nome>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "atelie/system_dialog.h"

int main(int argc, char** argv) {
    if (argc < 5) return 2;
    using Reply = atelie::SystemDialog::Reply;
    atelie::SystemDialog dialog;
    const auto kind = std::string(argv[1]) == "pasta" ? atelie::SystemDialog::Folder : atelie::SystemDialog::Save;
    if (!dialog.ask(kind, argv[2], argv[3], argv[4], 0xabc) || (!getenv("ATELIE_SEM_CAIXA") && dialog.ask(kind, "outra"))) return 3;  // uma por vez
    std::optional<Reply> reply;
    for (int i = 0; i < 1000 && !(reply = dialog.poll()); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    if (!reply || dialog.busy()) return 4;
    printf("%s %s\n", reply->what == Reply::Chosen ? "escolheu" : reply->what == Reply::Cancelled ? "desistiu" : "falta", reply->what == Reply::Chosen ? reply->path.c_str() : reply->why.c_str());
    return 0;
}
