// SPDX-License-Identifier: MIT
// Um programa ao lado, em outro processo, que roda scripts e devolve peças: sobe, atende, volta se cair e fecha junto com quem o abriu. Hoje é o Blender sem janela, e o guia é docs/programa-ao-lado.md.
#pragma once
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "atelie/mesh.h"
#include "atelie/tool.h"

namespace atelie {

// O canal: um soquete local que o programa herda, com o número em ATELIE_CANAL. Cada mensagem é o tamanho em algarismos, uma quebra de linha e
// esse tanto de bytes de texto. Serve a qualquer programa que fale assim: o formato inteiro está no guia.
namespace wire {
constexpr int Version = 2;                                  // muda quando uma mensagem muda de formato; a 2 trouxe as peças
constexpr size_t Most = size_t(16) << 20;                   // teto de uma mensagem, em bytes: são pequenas, e o que é grande vai por outro caminho
constexpr size_t MostPieces = 64;                           // teto de peças numa resposta: cada uma é um bloco de memória, entregue junto com ela
std::string pack(std::string_view body);
// Tira de `buffer` a primeira mensagem, se já chegou inteira. `broken` quando o que chegou não é mensagem: dali em diante não há como se entender.
std::optional<std::string> unpack(std::string& buffer, bool& broken);
// "Rode este script com estas medidas". `file` é o nome que aparece no erro.
std::string request(std::string_view script, std::string_view file, const Values& values);
}  // namespace wire

struct SidecarReply {
    enum What { Done, Failed, Down };                       // deu certo; o script errou, e o programa segue de pé; o programa não respondeu
    What what = Down;
    std::string output;                                     // o que o script imprimiu, também até a linha do erro
    std::vector<Mesh> pieces;                               // as peças que o script entregou, na ordem, já conferidas e prontas para desenhar: veja mesh_block.h
    double reading = 0;                                     // os segundos gastos aqui para ler e conferir as peças
    std::string file, why;                                  // `why` é a mensagem do erro, ou por que o programa não respondeu
    int line = 0;                                           // do script; zero quando não se sabe
    bool ok() const { return what == Done; }
    std::string say() const;                                // parede.py, linha 12: ...
};

struct SidecarSetup {
    std::string name;                                       // como o programa aparece nos erros
    std::vector<std::string> command;                       // o programa e os argumentos dele; sem barra, é procurado no PATH
    std::string least;                                      // a versão mais velha que serve, como "4.2"; vazio aceita qualquer uma
    double start_seconds = 60;                              // para subir e dizer que está pronto
    double stop_seconds = 5;                                // para sair depois de receber "sair"; passou, é derrubado
    int attempts = 3;                                       // subidas seguidas sem nenhum pedido respondido; depois disso não sobe mais sozinho
};

// O programa sobe no primeiro pedido e fica esperando os seguintes. Se cair, ou passar do tempo de um pedido, é derrubado e o pedido seguinte o
// sobe de novo. Um pedido por vez: quem chama de mais de uma thread organiza a vez.
// Ele morre com quem o abriu, mesmo de morte súbita. No Linux quem avisa é o sistema, e o aviso vale para a thread que o subiu: se ela acabar
// antes do programa, ele cai e sobe de novo no pedido seguinte.
class Sidecar {
public:
    explicit Sidecar(SidecarSetup setup);
    ~Sidecar();                                             // fecha, como close()
    Sidecar(const Sidecar&) = delete;
    Sidecar& operator=(const Sidecar&) = delete;

    // Roda o script com as medidas e espera a resposta por até `seconds`. Não repete o pedido que derrubou o programa: devolve Down, e o seguinte sobe outro.
    SidecarReply run(std::string_view script, const std::string& file, const Values& values = {}, double seconds = 30);
    SidecarReply run_file(const std::string& path, const Values& values = {}, double seconds = 30);  // run() com o que está no arquivo
    std::string start();                                    // sobe já, sem esperar o primeiro pedido; diz por que não subiu, ou nada
    bool close();                                           // manda sair e espera; falso se precisou derrubar. Sem programa de pé, não faz nada
    void reset();                                           // zera a conta de subidas seguidas, para quem consertou o que o derrubava

    int pid() const { return child; }                       // zero quando não está de pé
    int starts() const { return started; }                  // quantas vezes subiu, desde o começo
    const std::string& version() const { return told; }     // a que o programa disse ao subir

private:
    bool alive();                                           // também recolhe o que já acabou
    bool gone(double seconds);                              // espera o programa sair sozinho
    void kill();                                            // derruba o programa e o que ele abriu, e recolhe
    void drop();                                            // fecha os blocos que chegaram e ninguém leu

    SidecarSetup setup;
    int child = 0, channel = -1, started = 0, row = 0, status = 0;  // `row` são as subidas seguidas sem pedido respondido
    std::string buffer, told, refused;                      // `refused`: por que não sobe mais, até reset()
    std::vector<int> handed;                                // os descritores que vieram pelo canal com a resposta: um bloco de memória por peça
};

// O caminho de um programa: o próprio nome se tem barra, ou o primeiro do PATH com esse nome. Vazio se não há, ou se não roda.
std::string find_program(const std::string& name);

// O Blender sem janela, com o script de espera de pontes/blender. Acha o programa em ATELIE_BLENDER ou, sem ela, o `blender` do PATH.
// Nada, e o motivo em `why`, se não acha o programa ou o script. A versão é conferida quando ele sobe.
std::optional<SidecarSetup> blender_setup(const std::string& wait_script, std::string& why);

}  // namespace atelie
