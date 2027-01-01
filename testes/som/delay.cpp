// SPDX-License-Identifier: MIT
// O atraso que se mede sem placa de som: de `play` até a primeira amostra que se ouve, já misturada, e quanto a chamada segura o jogo.
//   atelie_sound_delay_test SOM.wav...
// O que falta é da placa: os pedaços que ela pede de cada vez, e o fio até o ouvido. Isso só se mede nela, com um microfone.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "atelie/sound.h"

using namespace atelie;
using Clock = std::chrono::steady_clock;
static double since(Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); }

int main(int argc, char** argv) {
    if (argc < 2) return fprintf(stderr, "uso: atelie_sound_delay_test SOM.wav...\n"), 2;
    int errors = 0;
    printf("%-36s %12s %12s %14s\n", "som", "do disco, ms", "de novo, ms", "até ouvir, ms");
    for (int i = 1; i < argc; i++) {
        Sound sound(Output::Memory);
        sound.mix(.05);                                     // já andava quando a bola bateu
        auto start = Clock::now();
        if (!sound.play(argv[i])) { printf("ERRO: %s: %s\n", argv[i], sound.error().c_str()), errors++; continue; }
        const double cold = since(start);
        sound.stop_all(0), sound.mix(.05);
        double warm = 0;
        for (int again = 0; again < 20; again++) { start = Clock::now(), sound.play(argv[i]), warm = std::max(warm, since(start)), sound.stop_all(0), sound.mix(.05); }
        sound.play(argv[i]);
        const auto heard = sound.mix(.1);
        float most = 0;
        for (const float v : heard) most = std::max(most, std::fabs(v));
        size_t first = 0;
        while (first < heard.size() && std::fabs(heard[first]) < most / 10) first++;  // um décimo do mais forte: dali em diante se ouve
        const double silent = double(first / 2) * 1000 / Sound::Rate;
        printf("%-36s %12.2f %12.3f %14.2f\n", argv[i], cold, warm, silent);
        if (most <= 0 || silent > 2) printf("ERRO: %s: o som só se ouve %.2f ms depois de pedido; num jogo de batida, até 2\n", argv[i], silent), errors++;
    }
    return errors != 0;
}
