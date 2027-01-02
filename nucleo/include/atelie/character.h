// SPDX-License-Identifier: MIT
// Personagem 2D por partes: as camadas de um arquivo de pintura viram partes que se trocam e mudam de cor, e delas sai a folha de quadros nas
// quatro direções, pronta para a animação em quadros. Só conta com pontos de imagem, em número inteiro: a mesma receita dá a mesma folha, bit a
// bit, em qualquer máquina. Não precisa de placa de vídeo. A convenção das camadas e a receita estão em docs/personagem-por-partes.md.
#pragma once
#include <array>
#include <map>
#include <optional>

#include "atelie/frames.h"
#include "atelie/image.h"
#include "atelie/painting.h"
#include "atelie/scene.h"

namespace atelie {
constexpr int character_side = 256;                         // o maior lado de um quadro, em pontos
constexpr int character_frames = 16;                        // o maior número de quadros por direção
constexpr size_t character_parts = 16;                      // quantas partes um arquivo traz
constexpr size_t character_options = 32;                    // e quantas opções cada parte traz
constexpr int character_solid = 128;                        // o alfa a partir do qual um ponto é da parte, para conferir o encaixe

enum class Facing { Down, Left, Right, Up };                // as direções, na ordem das linhas da folha: `int(Facing::Left)` é a segunda
inline constexpr std::array<const char*, 4> facing_names{"baixo", "esquerda", "direita", "cima"};

struct Rgb {
    uint8_t r = 0, g = 0, b = 0;
    bool operator==(const Rgb&) const = default;
};
int luma(Rgb);                                              // o claro e escuro de uma cor, de 0 a 255: (54 r + 183 g + 19 b + 128) / 256
// Leva um ponto da parte para a cor da receita, guardando o claro e escuro. `base` é o claro da cor em que a parte foi pintada: o ponto com esse
// claro vira exatamente `to`; o mais escuro vai dela para o preto, e o mais claro, dela para o branco, na mesma proporção. Divisões arredondadas
// para o inteiro mais perto.
Rgb retone(Rgb point, int base, Rgb to);
// A mistura normal: o ponto `over`, com a opacidade da camada dele, por cima de `under`, que fica com o resultado. Os dois em RGBA de 8 bits, com a
// transparência solta das cores. A conta é exata, e só o resultado é arredondado, para o inteiro mais perto.
void blend_over(uint8_t* under, const uint8_t* over, int opacity = 255);

struct Joint {                                              // um retângulo do quadro, em pontos
    int x = 0, y = 0, w = 0, h = 0;
    bool operator==(const Joint&) const = default;
};

// O arquivo de pintura, já entendido pela convenção `parte/opcao/direcao/quadro`.
struct PartOption {
    std::string name;
    // As camadas que desenham cada quadro, pelo número em `PartSet::layers`, da de baixo para a de cima. O quadro `frame`, contado do zero, da
    // direção `facing` está em `cels[facing * frames + frame]`.
    std::vector<std::vector<int>> cels;
    bool mirrored = false;                                  // o arquivo não traz a direita: ela é a esquerda espelhada
};
struct CharacterPart {
    std::string name;
    std::string holder;                                     // a parte que a segura; vazio: nenhuma, como o corpo
    std::vector<PartOption> options;                        // na ordem das camadas, da de baixo para a de cima
    PartOption anchor;                                      // as camadas de `parte/@quem/direcao/quadro`, que marcam o encaixe; não são desenhadas
    std::vector<Joint> joints;                              // o encaixe de cada quadro, na ordem de `cels`: a caixa dos pontos marcados
    const PartOption* find(std::string_view option) const;  // nulo se não há
};
struct PartSet {
    int width = 0, height = 0;                              // o tamanho de um quadro: é o da imagem
    int frames = 0;                                         // quantos quadros cada direção tem
    std::vector<PaintLayer> layers;                         // as do arquivo, da de baixo para a de cima
    std::vector<CharacterPart> parts;                       // na ordem em que aparecem, de baixo para cima
    size_t ignored = 0;                                     // quantas camadas ficaram de fora por terem menos de quatro nomes, como um rascunho
    const CharacterPart* find(std::string_view part) const;  // nulo se não há
};
// Em `Flaw`, `piece` é a parte, ou o nome da camada que não segue a convenção, e `field` é `opcao/direcao/quadro` até onde o defeito alcança.
std::optional<PartSet> read_parts(Layered, Flaws&);
std::optional<PartSet> load_parts(const std::string& path, Flaws&);  // hoje, só de .ora: é de onde `load_layers` tira as camadas

// A receita de um personagem: que opção de cada parte, e a cor das que mudam de cor.
struct CharacterRecipe {
    static constexpr int Format = 1;                        // a versão do arquivo, em `formato`; a mais nova do que esta é recusada
    std::string file;                                       // o arquivo de pintura, a partir da pasta da receita
    std::map<std::string, std::string> options;             // parte → opção; a parte que não está aqui não entra no personagem
    std::map<std::string, Rgb> colors;                      // parte → a cor para onde a cor de base dela vai
    float walk_seconds = .15f;                              // o tempo de cada quadro de quem anda
    std::optional<std::vector<int>> steps;                  // os quadros, contados do 1, em que o pé bate no chão e sai o aviso "passo"; sem isso, os pares
    bool operator==(const CharacterRecipe&) const = default;
};
// Em `Flaw`, `piece` é o trecho da receita (personagem, partes ou cores) e `field` é o campo; a linha vem junto.
std::optional<CharacterRecipe> read_recipe(std::string_view text, Flaws&);
std::optional<CharacterRecipe> load_recipe(const std::string& path, Flaws&);

// As partes não se soltam: confere cada quadro de cada direção, e devolve vazio quando está tudo preso. Um quadro é recusado quando a parte
//   sai do quadro, e a borda a corta;
//   não encosta em quem a segura: nenhum ponto dela é vizinho de um ponto da outra;
//   está deslocada: dentro do encaixe, ela ou quem a segura não aparece como no primeiro quadro da direção.
// `chosen` é parte → opção, como na receita. Sem ele, confere todas as opções de cada parte com todas as de quem a segura.
Flaws loose_parts(const PartSet&, const std::map<std::string, std::string>& chosen);
Flaws loose_parts(const PartSet&);

// A folha pronta: quatro linhas, na ordem de `Facing`, com um quadro por coluna, e as animações `para-baixo`, `anda-baixo` e as das outras três
// direções. `frames.image` fica vazio: quem grava diz o nome.
struct CharacterSheet {
    Pixels image;                                           // RGBA de 8 bits
    FrameSheet frames;
};
// Monta a folha na memória. Recusa, dizendo por quê, a receita que pede o que o arquivo não tem e o personagem com parte solta.
std::optional<CharacterSheet> build_character(const PartSet&, const CharacterRecipe&, Flaws&);
// Grava a folha em `png` e as animações ao lado, no mesmo nome com `.quadros.toml` no lugar de `.png`. Os mesmos pontos dão os mesmos bytes.
bool save_character(CharacterSheet, const std::string& png, Flaws&);
}  // namespace atelie
