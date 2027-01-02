// SPDX-License-Identifier: MIT
// A partida: os sorteios, que se repetem com a mesma semente, e o relógio do jogo, que para com ele. O guia é docs/sorteio-e-conta-longa.md.
#pragma once
#include <cmath>

#include "atelie/save.h"
#include "atelie/script.h"

namespace atelie {

// Um sorteio: o SplitMix64, só com contas inteiras, para dar igual em qualquer máquina. Guardar `state` é guardar o sorteio inteiro.
struct Dice {
    uint64_t state = 0;
    uint64_t next() {
        uint64_t z = state += 0x9E3779B97F4A7C15u;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9u;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBu;
        return z ^ (z >> 31);
    }
    int64_t between(int64_t least, int64_t most);           // de `least` a `most`, contando os dois, todos com a mesma chance
};

// O tempo do jogo. Só anda quando o jogo manda, e nunca lê a hora da máquina.
struct Clock {
    int64_t nanoseconds = 0;                                // inteiro: somar muitos passos não perde nada
    bool paused = false;
    void step(double seconds) { if (!paused) nanoseconds += std::llround(seconds * 1e9); }
    double seconds() const { return double(nanoseconds) / 1e9; }
};

uint64_t fresh_seed();                                      // a semente de uma partida nova: outra a cada vez, e pequena o bastante para `semear` a repetir

struct Match {
    static constexpr size_t Most = 256;                     // quantos sorteios com nome cabem
    explicit Match(uint64_t s = 0) : seed(s) {}
    // O sorteio com este nome nasce na primeira vez em que se pede. Cada nome tem o seu: tirar carta de um não mexe no dado do outro.
    Dice& dice(std::string_view name = {});
    void sow(uint64_t s) { seed = s, all.clear(); }         // todos os sorteios recomeçam desta semente

    uint64_t seed;
    Clock clock;
    std::map<std::string, Dice, std::less<>> all;
};

// O que o script chama: sortear, embaralhar, semear e relogio. Junte à lista de `script_functions`. A partida vive mais que ela.
std::vector<ScriptFunction> match_functions(Match& match);

// Guardar a partida inteira e abri-la: guardar, recuperar e espacos. Vão a tabela do script e, junto, os sorteios e o relógio de `match`, que voltam ao
// recuperar: a partida aberta no meio sorteia o que sortearia. As duas vivem mais que a lista.
constexpr const char* GameTable = "jogo.tabela";            // o campo da partida guardada em que fica a tabela
constexpr const char* GameMatch = "jogo.sorteios";          // e o da semente, dos sorteios e do relógio
// O que vai na partida sem ser do script, como os eventos: `put` junta os campos dele ao guardar, e `take` os lê de volta e diz por que não deu, ou nada.
struct SaveMore { std::function<void(Piece&)> put; std::function<std::string(const Piece&)> take; };
std::vector<ScriptFunction> save_functions(Saves& saves, Match& match, const SaveMore* more = nullptr);  // `more` também vive mais que a lista

}  // namespace atelie
