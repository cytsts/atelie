// SPDX-License-Identifier: MIT
// Os arquivos do projeto, para o painel Arquivos: a árvore, o que cada um é, criar, mudar o nome, ver quem o cita e mandar para a lixeira do sistema. Nada
// sai da pasta do projeto: caminho com "..", atalho para fora e nome ruim são recusados, com o motivo. Só se lê do disco a pasta que está aberta, e de
// novo quando ela muda. Não conhece janela. Guia em docs/paineis.md#os-arquivos.
//     FilesDesk desk; desk.show("meu-jogo");
//     desk.turn("cenas"), desk.rows();                     // abre a pasta; um clique de novo a fecha
//     if (desk.refresh()) ...                              // uma vez por segundo: outro programa mexeu ali
#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace atelie {
// Para a lixeira do sistema, como manda a especificação do freedesktop: a da pessoa ou, em outro disco, a daquele disco. Nunca apaga. Por que não deu, ou nada.
std::string to_trash(const std::filesystem::path& file);

class FilesDesk {
public:
    static constexpr int MostLooked = 20000;                // arquivos em que se procura quem cita outro
    enum class Kind { Folder, Scene, Map, Cards, Event, Text, Picture, Sound, Other };
    enum class New { Scene2D, Scene3D, Map, Event, Script, Text, Folder };
    struct Row { std::string file; int depth = 0; Kind kind = Kind::Other; bool open = false; };  // `file` é sempre a partir da pasta do projeto
    struct Cite { std::string file; int line = 0; bool sure = false; };  // `sure`: o caminho inteiro, entre aspas, que se troca sem risco

    void show(const std::filesystem::path& folder);         // outra pasta de projeto; vazia, nenhuma
    const std::filesystem::path& root() const { return top; }
    const std::vector<Row>& rows() const { return seen; }
    bool refresh();                                         // olha de novo as pastas abertas que mudaram; verdadeiro se algo apareceu ou sumiu
    void turn(const std::string& folder);                   // abre, ou fecha
    void reveal(const std::string& file);                   // abre as pastas de cima e o escolhe
    std::string chosen;

    static Kind kind_of(std::string_view file);             // pelo nome; pasta, só `rows` sabe
    static std::string bad_name(std::string_view name);     // de um arquivo só; por que não serve, ou nada
    // O caminho a partir da pasta do projeto do que se pediu, que pode vir inteiro. Vazio, com o motivo, se não há, ou se está fora dela.
    std::string find(const std::filesystem::path& asked, std::string& why) const;

    static std::string_view ending(New);
    std::string create(New, const std::string& folder, const std::string& name, std::string& made);  // em `made`, o arquivo; o que já existe não muda
    std::string renamed(const std::string& file, const std::string& name, std::string& to) const;  // como ficaria, na mesma pasta; por que não serve, ou nada
    std::vector<Cite> cites(const std::string& file) const;  // em ordem; de uma pasta, quem cita o que há dentro dela
    // Com `also`, troca também nos que citam com certeza; o que não deu para trocar vem no texto, e o nome já mudou.
    std::string rename(const std::string& file, const std::string& to, bool also, std::string& left);
    std::string trash(const std::string& file);

private:
    struct Entry { std::string name; bool folder = false; };
    struct Listed { std::filesystem::file_time_type stamp{}; bool settled = false; std::vector<Entry> all; };
    Listed list(const std::string& folder) const;
    void build(), build(const std::string& folder, int depth);
    std::filesystem::path top;
    std::map<std::string, Listed> opened;                   // a raiz é ""
    std::vector<Row> seen;
};
}  // namespace atelie
