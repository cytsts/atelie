// SPDX-License-Identifier: MIT
// A conferência de uma peça: a malha que uma ferramenta entregou tem furo, face virada, UV ou normal ruim, ou foge da grade? E duas rodadas deram a mesma? O guia é docs/conferencia-de-peca.md.
#pragma once
#include "atelie/tool.h"

namespace atelie {

// A malha como uma ferramenta a entrega, venha de onde vier: em metros, com z para cima. Um ponto é uma posição com a normal e o UV dela: onde a
// normal ou o UV mudam, como na quina de uma caixa, o ponto se repete. Quem confere junta os que estão no mesmo lugar, bit a bit.
struct Workpiece {
    std::vector<Vec3> positions;
    std::vector<Vec3> normals;                              // uma por ponto; vazia se não veio
    std::vector<Vec2> uvs;                                  // um por ponto; vazia se não veio
    std::vector<uint32_t> indices;                          // três por triângulo, no sentido contrário ao do relógio para quem olha de fora
    size_t triangles() const { return indices.size() / 3; }
};

enum class DefectRule { Size, Point, Triangle, Hole, Flipped, Uv, Normal, Grid };
std::string_view rule_name(DefectRule);                           // como o guia a chama: "tamanho", "ponto", "triângulo", "furo", "face virada", "uv", "normal" e "grade"

// Um defeito: de que regra, quantos são e onde está o primeiro.
struct Defect {
    DefectRule rule = DefectRule::Size;
    std::string what;                                       // a frase inteira: a regra, quantos, o índice do primeiro e o lugar dele em metros
    size_t count = 0;
    long triangle = -1, point = -1;                         // do primeiro; -1 quando o defeito não é de um triângulo, ou de um ponto
    Vec3 at;                                                // onde está o primeiro
};

constexpr size_t MostTriangles = 2'000'000;                 // teto de uma peça; os pontos, até três por triângulo
constexpr float NormalSlack = .02f;                         // quanto o tamanho de uma normal pode fugir de 1: cabe a que veio guardada em um byte por eixo

// Os defeitos da peça, diante do que o contrato promete. Vazio: ela pode entrar na cena. Lista, índice ou ponto que não serve encerra a conferência ali,
// porque o resto não teria em que se apoiar; triângulo sem área fica fora das outras regras.
std::vector<Defect> inspect(const Workpiece& piece, const Promise& promise = {});

// A primeira diferença entre duas peças, como as de duas rodadas com as mesmas medidas e a mesma seed; vazio se são a mesma. Com folga zero, bit a bit.
std::string first_difference(const Workpiece& a, const Workpiece& b, double slack = 0);

}  // namespace atelie
