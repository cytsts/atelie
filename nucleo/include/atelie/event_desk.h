// SPDX-License-Identifier: MIT
// Os eventos de um projeto na mão da janela ou de um agente: os arquivos de eventos/, as chaves e as variáveis, os textos de cada idioma e os casos de teste.
// Tudo muda por comandos com nome, na mesma fila de desfazer da cena e das fichas. Não conhece janela. O guia é docs/eventos.md.
#pragma once
#include <concepts>
#include <filesystem>

#include "atelie/commands.h"
#include "atelie/event_forms.h"

namespace atelie {
class EventDesk {
public:
    // `scene`: o caminho da cena aberta, a partir da pasta do projeto; vazio se não há. `at_once`: cada mudança vai para o disco na hora, como nas fichas da
    // janela; sem isso, só com `save`. O editor e esta mesa vivem juntos: os passos dele apontam para cá.
    EventDesk(Editor&, std::string folder, std::string scene, bool at_once, Forbids forbids = {});
    EventDesk(const EventDesk&) = delete;
    EventDesk& operator=(const EventDesk&) = delete;

    const std::string folder, scene;
    const Tales& tales();                                   // como está agora, com as fichas e a cena que o editor tem na mão
    bool begun() const;                                     // há eventos/estado.toml
    size_t changes() const { return version; }              // só cresce

    // Os comandos, na ordem. `evento nome="bau"` diz de quem são os de baixo, e o cria se não há; `pagina`, `por`, `trocar` e os outros são os de
    // `EventEditor`. Valem todos ou nenhum, e um desfazer tira todos. Com `only_try` nada muda. Responde o que mudou, linha a linha.
    static const std::vector<Command>& commands();          // os de cima do evento; os de dentro dele são os de `EventEditor`
    Answer run(const std::vector<std::string>& lines, bool only_try = false, bool with_last = false);
    template <class Text> requires std::convertible_to<const Text&, std::string_view> Answer run(const Text& line) { return run(std::vector<std::string>{std::string(std::string_view(line))}); }
    // Troca o nome de uma chave, de uma variável ou de um evento, e de quem usa: eventos, estado, textos, testes, scripts e valores das peças.
    Answer rename(const std::string& kind, const std::string& from, const std::string& to, bool only_try = false);
    // O que um projeto precisa para o primeiro evento: eventos/estado.toml e, se não há nenhum tipo de ficha de item, um. Só cria o que falta, e não se desfaz.
    Answer begin(bool only_try = false);

    // Um nome que ainda não há: o que se pede, ou ele com -2, -3. `kind`: chave, variavel, evento, item, texto, ou pagina, do `event`, que começa em -2.
    std::string free_name(std::string_view kind, const std::string& like, const std::string& event = "");
    // Põe, muda ou, sem valor, tira um campo de uma página. A variável sem comparação ganha "ao menos 1", e o pedaço da figura são quatro números.
    Answer set_page(const std::string& event, const std::string& page, const std::string& field, const std::optional<Value>&);

    std::vector<EventUse> uses(std::string_view kind, std::string_view name);  // em ordem, com o arquivo e a linha
    const Flaws& check();                                   // o que não abre, e o que aponta para o que não existe; só refaz a conta se algo mudou, aqui ou no que `refresh` viu no disco
    std::vector<std::string> tests(const std::string& event);  // "arquivo: caso" de cada um que o faz
    EventReport test(const std::string& event, std::string& said);  // vazio: todos os do projeto
    std::vector<std::string> files(const std::vector<std::string>& endings, const std::string& under = "") const;  // a partir da pasta do projeto

    // O que outro programa escreveu no disco entra aqui como um passo, que se desfaz. O que foi mudado dos dois lados fica como está aqui, e `save` recusa. Diz se algo entrou.
    bool refresh();
    std::string news;                                       // o que `refresh` achou, ou o que não deu para gravar e espera aqui; quem mostra apaga
    std::vector<std::string> unsaved() const;               // os arquivos que só estão aqui
    std::string leftover() const;                           // eles inteiros, um depois do outro, para quem fecha sem conseguir gravar
    Answer save();                                          // também o que uma gravação na hora não conseguiu

private:
    using Text = std::optional<std::string>;                // nada: não há o arquivo
    struct Held { Text now, disk; std::filesystem::file_time_type stamp{}; uintmax_t size = 0; std::string broken; };  // `broken`: por que não abre; e então ninguém o muda por aqui
    using Changed = std::map<std::string, std::pair<Text, Text>>;  // o antes e o depois de cada um
    struct OnFile { Text text; std::string why; };
    struct Work;
    std::string path(const std::string& file) const { return folder + "/" + file; }
    std::vector<std::string> on_disk(const std::vector<std::string>& endings, const std::string& under) const;
    std::vector<std::string> owned() const;                 // os que são desta mesa
    OnFile read(const std::string& file) const;             // só do disco
    size_t look_around() const;
    Text text(const std::string& file) const;               // o da mão, ou o do disco
    std::string take(const std::string& file);              // do disco para a mão; por que não deu
    void parse(const std::string& file);                    // da mão para `book`
    std::string barred(const Changed&) const;
    std::string write(const std::string& file, Held&);      // por que não deu, como as duas de baixo
    std::string flush();
    std::string turn(const Changed&, bool back);
    Answer settle(Changed, const std::string& what, bool only_try, bool with_last);
    std::string command(Work&, const std::string& line);

    Editor& editor;
    bool at_once;
    Forbids forbids;
    std::map<std::string, Held> held;
    std::map<std::string, Flaws> flawed;                    // os defeitos de leitura, pelo arquivo
    Tales book;
    size_t version = 1, cards_at = size_t(-1), checked_at = 0, used_at = 0, around = 0;  // `around`: a soma do que há em volta, no disco
    Flaws found;
    std::vector<EventUse> used;
};
bool good_event(std::string_view name);                     // "bau", "vila/bau"
// O texto de um arquivo de idioma com uma chave posta, mudada ou, sem valor, tirada. O resto fica como estava, com os comentários.
std::string change_language(std::string text, const std::string& key, const std::string* value);
}  // namespace atelie
