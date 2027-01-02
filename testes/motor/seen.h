// SPDX-License-Identifier: MIT
// Responde a quem bate as teclas de um teste: "visto 3" quer dizer que o programa já viu tudo o que foi batido antes da terceira pergunta.
#pragma once

#include <poll.h>
#include <unistd.h>

#include <cstdio>

class Seen {
public:
    // No fim de cada quadro. A pergunta lida agora só se responde no fim do próximo: ele começa depois dela, e por isso vê o que veio antes.
    void end_of_frame() {
        if (answered != asked) printf("visto %d\n", answered = asked);
        fflush(stdout);
        pollfd input{0, POLLIN, 0};
        char each[64];
        for (ssize_t n; poll(&input, 1, 0) > 0 && (n = ::read(0, each, sizeof each)) > 0;) asked += int(n);  // cada letra que chega é uma pergunta
    }

private:
    int asked = 0, answered = 0;
};
