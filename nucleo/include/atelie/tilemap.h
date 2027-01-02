// SPDX-License-Identifier: MIT
// O mapa de azulejos: uma grade por camada, que cresce para qualquer lado, o conjunto de azulejos e os tipos de terreno, que acertam a borda
// sozinhos; e o que o jogo pergunta: se dá para passar, o que machuca, que região é e aonde a porta leva. Aqui só há dado e conta, sem placa de vídeo; quem desenha é `Sprites`, com o que `show` escolhe. O arquivo é texto, como o da cena.
// Guia em docs/mapa-de-azulejos.md.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "atelie/scene.h"
#include "atelie/sprites.h"

namespace atelie {
constexpr int NoTile = -1;                                  // o lugar vazio
constexpr int MostTile = 999999;                            // o maior número de azulejo
constexpr int MapReach = 1000000;                           // os lugares vão de -MapReach a MapReach - 1, para os dois lados
constexpr size_t MostAtOnce = 4000000;                      // quantos lugares uma operação alcança de uma vez
constexpr int MostHarm = 999999, MostZone = 999;            // o maior dano, e o maior número de região
constexpr double MostParallax = 10;
constexpr size_t MostPassages = 1000;                       // de um mapa: cada uma se confere com todas as outras, a cada comando
constexpr int MostAround = 2048;                            // quantos lugares `show` enche, em cada sentido em que o mapa dá a volta: cabe uma tela 4K com azulejo de dois pontos
constexpr size_t MostTiles = size_t(1) << 21;                // quantos azulejos cabem num quadro, em todas as camadas e mapas juntos: uma tela 4K com azulejo de dois pontos. As listas pedem até 480 MB, e a placa, 400

// Os quatro lados de um lugar, na ordem dos bits de `TileRules::shut`: cima 1, direita 2, baixo 4, esquerda 8.
inline constexpr std::string_view SideNames[] = {"cima", "direita", "baixo", "esquerda"};
int side_named(std::string_view name);                      // de 0 a 3; -1 se não é um lado

// O que um azulejo, ou um terreno, quer dizer para o jogo.
struct TileRules {
    uint8_t shut = 0;                                       // os lados que não se atravessam, nem para entrar nem para sair; 15 é parede
    int harm = 0;                                           // quanto machuca quem está nele; de quanto em quanto tempo, o jogo decide
    bool counter = false;                                   // balcão: quem fala de um lado alcança o outro, com `TileMap::ahead`
    bool ladder = false;                                    // escada: quem está nela sobe e desce
    std::string mark;                                       // uma palavra livre, que só o jogo entende, como "gelo"
    void join(const TileRules& other);                      // soma: fecha o que um dos dois fecha, e vale o maior dano; a marca daqui fica, se há
    bool operator==(const TileRules&) const = default;
};

// O conjunto de azulejos: uma folha em grade. O número do azulejo é o de `cell`, da esquerda para a direita e de cima para baixo.
struct Tileset {
    std::string file;                                       // a folha, a partir da pasta do projeto, como "arte/chao.png"
    int width = 16, height = 16;                            // de um azulejo, em pontos da folha; na cena ele ocupa o mesmo tanto
    int columns = 1, margin = 0, gap = 0;                   // quantos por fileira, a beira da folha e o espaço entre dois vizinhos
    Region region(int tile) const { return cell(tile, columns, width, height, margin, gap); }
    bool operator==(const Tileset&) const = default;
};

// Um tipo de terreno, como grama, água ou parede: um grupo de azulejos seguidos na folha, que se escolhem pelos vizinhos.
struct Terrain {
    enum Rule : uint8_t { One, Sides, Around };             // um azulejo só; 16, pelos 4 lados; 47, pelos 8 vizinhos
    std::string name;
    Rule rule = Sides;
    int first = 0;                                          // o primeiro azulejo do grupo; a ordem dos outros está em `sides_index` e `around_index`
    bool solid = false;                                     // fecha os quatro lados: para quem anda, `TileMap::solid`; na física em 2D, `add_solids`
    TileRules rules{};                                      // de todos os azulejos do grupo; o que um deles diz por si se soma
    int tiles() const { return rule == One ? 1 : rule == Sides ? 16 : 47; }
    bool has(int tile) const { return tile >= first && tile < first + tiles(); }
    bool operator==(const Terrain&) const = default;
};
inline constexpr std::string_view RuleNames[] = {"um", "lados", "vizinhos"};  // como cada regra se escreve, no arquivo e nos comandos
// Os vizinhos do mesmo terreno, um bit cada, a partir de cima e no sentido do relógio: em cima 1, em cima à direita 2, à direita 4, embaixo à
// direita 8, embaixo 16, embaixo à esquerda 32, à esquerda 64, em cima à esquerda 128. Daqui sai a posição do azulejo dentro do grupo.
int sides_index(unsigned neighbours);                       // de 0 a 15: em cima 1, à direita 2, embaixo 4, à esquerda 8; os cantos não contam
int around_index(unsigned neighbours);                      // de 0 a 46: o canto só conta quando os dois lados dele também são do terreno
unsigned around_mask(int index);                            // o contrário de `around_index`, para quem desenha a folha: os vizinhos do azulejo `index`

struct Cells {                                              // um retângulo de lugares, com os dois cantos dentro; o de sempre é vazio
    int x0 = 0, y0 = 0, x1 = -1, y1 = -1;
    bool empty() const { return x1 < x0 || y1 < y0; }
    bool has(int x, int y) const { return x >= x0 && x <= x1 && y >= y0 && y <= y1; }
    size_t count() const { return empty() ? 0 : size_t(x1 - x0 + 1) * size_t(y1 - y0 + 1); }
    bool operator==(const Cells&) const = default;
};

// Uma camada: a grade, guardada em pedaços de 16 × 16. Pedaço vazio não existe, e por isso ela cresce para qualquer lado sem custo.
class TileLayer {
public:
    static constexpr int Span = 16;                         // o lado de um pedaço; no arquivo, cada linha é uma fileira de um pedaço
    struct Chunk {
        std::array<int32_t, Span * Span> tiles;
        int used = 0;                                       // quantos lugares dele não estão vazios
        Chunk() { tiles.fill(NoTile); }
        bool operator==(const Chunk&) const = default;
    };
    std::string name;                                       // como a pessoa a chama
    int order = 0;                                          // a maior fica na frente, como em `Layer`
    bool visible = true;
    std::array<double, 2> parallax{1, 1};                   // quanto da câmera ela acompanha, como em `Layer`. Diferente de 1, é fundo, ou frente: não barra nem machuca
    bool in_world() const { return parallax[0] == 1 && parallax[1] == 1; }

    int at(int x, int y) const;                             // `NoTile` onde não há nada
    bool set(int x, int y, int tile, int* was = nullptr);   // diz se mudou; lugar ou azulejo fora do alcance não muda nada
    const std::unordered_map<uint64_t, Chunk>& chunks() const { return held; }
    static uint64_t key(int chunk_x, int chunk_y) { return uint64_t(uint32_t(chunk_y)) << 32 | uint32_t(chunk_x); }
    static int chunk_x(uint64_t key) { return int(uint32_t(key)); }
    static int chunk_y(uint64_t key) { return int(uint32_t(key >> 32)); }
    bool operator==(const TileLayer&) const = default;

private:
    std::unordered_map<uint64_t, Chunk> held;
};

struct Edit { int x, y, was, now; };                        // um lugar que mudou
using Edits = std::map<std::string, std::vector<Edit>>;     // por camada, na ordem em que foram feitas: é o que basta para desfazer
inline const std::string OnZones;                           // em `Edits`, o nome vazio é o das regiões: nenhuma camada se chama assim

struct Zone {                                               // uma região, que se pinta por cima do mapa: mata, pântano, área do chefe
    std::string name;
    std::vector<std::string> encounters;                    // quem aparece nela; o nome repetido sai mais vezes. Quem sorteia é o jogo
    bool operator==(const Zone&) const = default;
};
struct Passage {                                            // uma porta, ou uma beira do mapa: quem pisa em `from` vai para outro lugar
    Cells from;                                             // pode passar da emenda do mapa que dá a volta
    std::string to;                                         // o mapa, a partir da pasta do projeto; vazio, é este mesmo
    int x = 0, y = 0;                                       // onde se chega nele
    int facing = -1;                                        // para que lado se chega olhando, de 0 a 3; -1, como estava
    bool operator==(const Passage&) const = default;
};

class TileMap {
public:
    static constexpr int Format = 1;                        // a versão do arquivo que este Ateliê grava. Só sobe em mudança que quebra, e o leitor segue lendo as anteriores: docs/formatos.md
    std::string heading;                                    // os comentários do topo do arquivo, como o da licença
    std::string name, note;
    Tileset tiles;
    std::map<std::string, Terrain, std::less<>> terrains;   // pelo número fixo de cada um, como as peças da cena
    std::map<std::string, TileLayer, std::less<>> layers;
    std::string parent;                                     // o mapa que fica por cima deste na árvore, a partir da pasta do projeto: atelie/map_tree.h
    Cells area;                                             // o tamanho do mapa, para quem anda não sair dele; vazio, não tem beira
    bool loops_x = false, loops_y = false;                  // quem sai por um lado de `area` entra pelo outro
    std::map<int, TileRules> rules;                         // pelo número do azulejo; só os que dizem alguma coisa
    std::map<int, Zone> zones;                              // pelo número da região, de 1 a MostZone
    TileLayer zoned;                                        // que região é cada lugar; só a grade dela conta
    std::map<std::string, Passage, std::less<>> passages;

    const Terrain* terrain_of(int tile) const;              // nulo se o azulejo não é de terreno nenhum
    bool solid(int x, int y) const;                         // parede: o lugar está fechado dos quatro lados

    // O que o jogo pergunta. Valem todas as camadas do mundo, também as escondidas, e o lugar depois da volta. Lugar sem azulejo é livre.
    TileRules rules_of(int tile) const;                     // o que ele diz, somado ao que o terreno dele diz
    TileRules here(int x, int y) const;                     // tudo o que há no lugar, somado; a marca é a da camada mais da frente que tem uma
    bool can_go(int x, int y, int to_x, int to_y) const;    // só para um vizinho. Na diagonal, os dois caminhos em volta do canto têm de estar livres
    std::array<int, 2> ahead(int x, int y, int side) const;  // o lugar com que se fala, olhando para `side`: o da frente ou, se ele é balcão, o seguinte
    int zone_at(int x, int y) const;                        // o número da região; 0 se não há
    const Passage* passage_at(int x, int y) const;          // nulo se não há
    bool covers(const Cells&, int x, int y) const;          // se o lugar é do retângulo. No mapa que dá a volta, também numa volta dele: o que passa da emenda continua do outro lado
    bool meet(const Cells&, const Cells&) const;            // se dois retângulos têm um lugar em comum, contando as voltas
    std::vector<Cells> turned(const Cells&) const;          // o retângulo depois da volta: o mesmo, ou até quatro partes dele, todas dentro de `area`
    void wrap(int& x, int& y) const;                        // no mapa que dá a volta, o mesmo lugar dentro de `area`; nos outros, não muda nada
    TileMap outline() const;                                // o mapa sem os azulejos nem as regiões pintadas: é pequeno, e diz tudo o mais
    void set_outline(const TileMap&);                       // o contrário: fica com os azulejos que tem, e com o resto de lá

    // Os lugares sólidos juntados em retângulos, sem sobra nem repetição e sempre na mesma ordem: é o que a física recebe. Vizinhos da mesma
    // fileira ficam sempre no mesmo retângulo: no chão e no teto não há emenda em que um corpo enganche. Na parede pode haver.
    std::vector<Cells> solid_blocks() const;
    // O mesmo, de outros lugares: `says` diz o que um azulejo traz, em bits, os das camadas do mundo se somam, e entra o lugar que `want` aceita. Zero é nada.
    std::vector<Cells> blocks(const std::function<unsigned(int tile)>& says, const std::function<bool(unsigned)>& want) const;
    Cells bounds() const;                                   // o menor retângulo que guarda todos os azulejos, de todas as camadas

    // As operações. Cada uma devolve quantos lugares mudaram e, se `log` vier, junta nele o que mudou, para desfazer com `replay`.
    // Depois de qualquer uma, os vizinhos que são de terreno têm a borda acertada. Camada ou terreno que não há, e mais de `MostAtOnce`
    // lugares de uma vez: nada muda. No mapa que dá a volta, o lugar além da emenda é o do outro lado, como nas perguntas.
    size_t paint(std::string_view layer, Cells area, int tile, Edits* log = nullptr);  // o mesmo azulejo no retângulo inteiro
    size_t paint_terrain(std::string_view layer, Cells area, std::string_view terrain, Edits* log = nullptr);  // o terreno, já com a borda certa
    size_t erase(std::string_view layer, Cells area, Edits* log = nullptr) { return paint(layer, area, NoTile, log); }
    // O balde: troca o lugar e todos os que encostam nele, pelos lados, e têm o mesmo azulejo, ou o mesmo terreno. Não sai de `bounds`.
    size_t fill(std::string_view layer, int x, int y, int tile, Edits* log = nullptr);
    size_t fill_terrain(std::string_view layer, int x, int y, std::string_view terrain, Edits* log = nullptr);
    size_t paint_zone(Cells area, int zone, Edits* log = nullptr);  // 0 tira a região
    size_t fill_zone(int x, int y, int zone, Edits* log = nullptr);  // o balde, por cima da região que está ali, ou do vazio
    void replay(const Edits& edits, bool back);             // refaz o que está em `edits`, ou desfaz

    Flaws flaws() const;                                    // vazio quando o mapa pode ser gravado
    bool operator==(const TileMap&) const = default;

    std::string write() const;
    static std::optional<TileMap> read(std::string_view text, Flaws& flaws);
    bool save(const std::string& path, Flaws& flaws) const;  // recusa o mapa com defeito; o arquivo de antes fica
    static std::optional<TileMap> load(const std::string& path, Flaws& flaws);

private:
    size_t flood(std::string_view layer, int x, int y, int tile, const Terrain* land, Edits* log);
};

// O desenho: põe em `sprites.list` os azulejos que a câmera vê, e só eles. O custo é o da tela, e não o do mapa. Cada camada do mapa vai para
// a camada de `sprites` que tem o mesmo número fixo no nome; se não há, ela é criada, e segue a ordem e a
// paralaxe do mapa, também quando se troca de mapa; a que o jogo criou fica como ele quis. `image` é a folha, pelo número que
// `SpriteRenderer::add` devolveu, e `origin` é onde fica o canto do lugar 0 0, em pontos da cena: inteiro, para não abrir fresta.
// O mapa que dá a volta se repete até encher a tela, e a câmera pode seguir andando sem voltar. `around` falso mostra uma vez só. De muito longe,
// ele enche só os MostAround lugares do meio da tela, em cada sentido da volta: um mapa pequeno se repetiria sem fim.
// A lista inteira não passa de MostTiles: se passaria, todas as camadas mostram só o mesmo meio da tela. Nos dois casos `sprites.only_middle` fica
// verdadeiro; quem limpa a lista o desliga.
// Dois mapas na mesma tela com camadas de mesmo nome dividem a camada. Para um não mandar na ordem nem na paralaxe do outro, ponha em `sprites` a
// camada `own_layer(own, nome)`, com `from_map`, e diga `own`: os azulejos vão para ela.
// Devolve quantos pôs.
inline std::string own_layer(const std::string& own, const std::string& layer) { return own + " " + layer; }  // o espaço não entra em número fixo: não se confunde com outra
size_t show(const TileMap& map, Sprites& sprites, const Camera2D& camera, int width, int height, int image, Vec2 origin = {}, bool around = true, const std::string& own = {});
}  // namespace atelie
