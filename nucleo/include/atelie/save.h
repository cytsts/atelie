// SPDX-License-Identifier: MIT
// A partida guardada: vários espaços e um automático, em arquivo com versão e soma, que não se perde quando a gravação falha. O guia está em docs/salvar.md.
#pragma once
#include "atelie/scene.h"

namespace atelie {

// A partida é uma peça sem pai: nome, nota e campos "parte.campo". O que está numa peça da cena vai para a partida e volta sem tradução.
std::string game_flaw(const Piece& game);                   // por que ela não pode ser gravada; vazio se pode
std::string write_game(const Piece& game);                  // no formato de hoje, com a soma na primeira linha
// Lê qualquer formato que este Ateliê conheça: a partida antiga já sai convertida, e `format` diz em qual estava. Texto estragado dá nada, e o motivo.
std::optional<Piece> read_game(std::string_view text, std::string& why, int* format = nullptr);

struct Saved {                                              // o que há num espaço
    enum State { Empty, Good, Restored, Broken } state = Empty;  // Restored: o arquivo sumiu ou estragou, e esta é a partida de antes dele
    int slot = 0, format = 0;                               // formato menor que o de hoje: foi convertida ao ler, e o arquivo muda na próxima gravação
    Piece game;
    std::string why;                                        // o defeito do arquivo, quando há
    explicit operator bool() const { return state == Good || state == Restored; }  // há partida para jogar
};

// Grava tudo ou nada: se a máquina cai no meio, fica o arquivo de antes. Cria a pasta se ela falta.
bool write_safely(const std::string& path, std::string_view text);
// O texto de um arquivo que alguém pôs na pasta do projeto: só arquivo comum, e até `most` bytes. De um cano, a leitura não voltaria. Nada, e o motivo, se não serve.
constexpr uintmax_t MostScript = uintmax_t(16) << 20;       // de um script: o que o jogo abre, e por isso o que toda conferência lê
std::optional<std::string> read_safely(const std::string& path, std::string& why, uintmax_t most = uintmax_t(4) << 20);

class Saves {
public:
    static constexpr int Format = 2;                        // a versão do arquivo que este Ateliê grava; lê dela para trás, e converte: docs/formatos.md
    static constexpr int Auto = 0, Last = 99;               // o espaço do salvamento automático, e o último dos que a pessoa escolhe
    static constexpr size_t MostBytes = 64u << 20;          // arquivo maior que isto não é partida: não se grava nem se abre
    explicit Saves(std::string folder) : root(std::move(folder)) {}  // quem chama diz a pasta: o núcleo não sabe onde cada sistema guarda os dados do jogo
    double every = 60;                                      // segundos entre dois salvamentos automáticos; zero desliga

    bool save(int slot, const Piece& game, std::string& why);  // tudo ou nada; a partida boa que estava no espaço vira a cópia de segurança
    Saved load(int slot) const;                             // não muda nada no disco, e o estado conta o que houve
    std::vector<Saved> list() const;                        // os espaços em que há arquivo, o automático primeiro
    bool erase(int slot);                                   // a partida e a cópia de segurança dela
    bool due(double seconds);                               // some aqui o tempo de cada quadro: diz quando é hora de gravar no automático, e recomeça a contar
    std::string path(int slot) const;                       // o arquivo do espaço; a cópia de segurança é ele mais ".antes"

private:
    std::string root;
    double waited = 0;
};

}  // namespace atelie
