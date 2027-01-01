// SPDX-License-Identifier: MIT
// Os eventos sem código de um projeto: confere, procura onde cada coisa é usada, e muda um arquivo por comandos.
//   eventos PASTA                                  confere tudo; sai com 1 se há defeito
//   eventos PASTA --onde chave NOME                onde ela é usada: também variavel, item, heroi, batalha, evento, cena, mapa, peca, tela, som, imagem, texto e valor
//   eventos PASTA --testar [TEXTO]                 só os testes dos eventos; `testar PASTA` roda estes e os das regras
//   eventos --comandos                             a lista dos comandos e das condições, como está no guia
//   eventos --fazer ARQUIVO COMANDO...             todos ou nenhum, e grava; o arquivo de evento que não há é criado
//   eventos --arrumar ARQUIVO                      grava como o Ateliê grava
// O guia é docs/eventos.md.
#include <cstdio>
#include <filesystem>

#include "atelie/image.h"
#include "atelie/save.h"
#include "atelie/story.h"

using namespace atelie;
namespace fs = std::filesystem;
static std::string cell(std::string s) { for (size_t i = 0; (i = s.find('|', i)) != s.npos; i += 2) s.insert(i, "\\"); return s; }
static std::string field(const EventField& f) { const std::string name = f.name + (f.main ? "" : "="); return "`" + (f.needed ? name : "[" + name + "]") + "`: " + f.about; }
static void table() {
    std::string group;
    const std::pair<const char*, const char*> titles[] = {{"conversa", "Conversa"}, {"caminho", "O caminho do evento"}, {"estado", "Chaves e variáveis"}, {"bolsa", "Bolsa e dinheiro"}, {"grupo", "O grupo"}, {"cena", "Cena, tela e batalha"}, {"som", "Som"}, {"teste", "Só nos testes"}};
    for (const auto& [id, title] : titles) {
        printf("%s**%s**\n\n| Comando | O que faz | Campos |\n|---|---|---|\n", group.empty() ? "" : "\n", title), group = id;
        for (const EventCommand& c : event_commands()) if (c.group == id) {
            std::string fields = c.conditions ? c.name == "se" ? "as [condições](#condições)" : "as [condições](#condições), e mais" : "";
            for (const EventField& f : c.rules) fields += (fields.empty() ? "" : "; ") + field(f);
            printf("| `%s` | %s | %s |\n", c.name.c_str(), cell(c.about).c_str(), cell(fields).c_str());
        }
    }
    printf("\n**Condições**\n\n| Condição | Serve quando |\n|---|---|\n");
    for (const EventField& f : event_conditions()) printf("| `%s` | %s |\n", f.name.c_str(), cell(f.about).c_str());
}
template <class Editor, class File>
static int change(const std::string& path, const std::vector<std::string>& lines, std::optional<File> file, const Flaws& flaws) {
    for (const Flaw& f : flaws) fprintf(stderr, "%s: %s\n", path.c_str(), f.say().c_str());
    if (!file) return 1;
    Editor editor(std::move(*file));
    if (!lines.empty()) if (const Answer a = editor.run(lines); !a.ok) return fprintf(stderr, "%s\n", a.said.c_str()), 1;
    const std::string text = editor.file().write();
    if (!write_safely(path, text)) return fprintf(stderr, "%s: não consegui gravar\n", path.c_str()), 1;
    return 0;
}
static int edit(const std::string& path, const std::vector<std::string>& lines) {
    Flaws flaws;
    std::error_code none;
    if (fs::path(path).filename() == StateFile::Name) return change<StateEditor>(path, lines, fs::exists(path, none) ? StateFile::load(path, flaws) : std::optional(StateFile{}), flaws);
    if (!path.ends_with(EventFile::Ending)) return fprintf(stderr, "%s: o arquivo se chama NOME.evento.toml, ou estado.toml\n", path.c_str()), 2;
    return change<EventEditor>(path, lines, fs::exists(path, none) ? EventFile::load(path, flaws) : lines.empty() ? std::nullopt : std::optional(EventFile{}), flaws);
}
static int usage() { return fprintf(stderr, "uso: eventos PASTA [--testar [TEXTO]]\n     eventos PASTA --onde chave|variavel|item|heroi|batalha|evento|cena|mapa|peca|tela|som|imagem|texto|valor NOME\n     eventos --comandos\n     eventos --fazer ARQUIVO COMANDO...\n     eventos --arrumar ARQUIVO\n"), 2; }

int main(int argc, char** argv) {
    const std::vector<std::string> a(argv + 1, argv + argc);
    if (a.empty()) return usage();
    if (a[0] == "--comandos") return table(), 0;
    if (a[0] == "--fazer") return a.size() < 3 ? usage() : edit(a[1], {a.begin() + 2, a.end()});
    if (a[0] == "--arrumar") return a.size() != 2 ? usage() : edit(a[1], {});
    if (a[0].starts_with("--") || (a.size() > 1 && a[1] != "--onde" && a[1] != "--testar")) return usage();
    Flaws flaws;
    const Tales tales = Tales::load(fs::path(a[0]).lexically_normal().string(), flaws);
    if (!tales.any) return fprintf(stderr, "%s: não há a pasta eventos/\n", a[0].c_str()), 2;
    if (a.size() > 1 && a[1] == "--onde") {
        if (a.size() != 4) return usage();
        int found = 0;
        const auto& declared = a[2] == "chave" ? tales.state.switches : tales.state.variables;
        if (const auto i = declared.find(a[3]); (a[2] == "chave" || a[2] == "variavel") && i != declared.end()) printf("eventos/%s: linha %d: %s\n", StateFile::Name, tales.state.places.find(a[2] + " " + a[3])->second, i->second.c_str()), found++;
        for (const EventUse& u : tales.uses()) if ((u.kind == a[2] || (u.kind == "nome" && (a[2] == "item" || a[2] == "heroi"))) && u.name == a[3]) printf("%s: %s\n", u.where().c_str(), u.what.c_str()), found++;
        if (!found) printf("%s %s: ninguém usa\n", a[2].c_str(), a[3].c_str());
        return found ? 0 : 1;
    }
    if (a.size() > 1) {
        EventReport all;
        std::error_code none;
        std::vector<std::string> files;
        for (const auto& e : fs::directory_iterator(a[0] + "/testes", none)) if (e.path().string().ends_with(EventTests::Ending)) files.push_back(e.path().filename().string());
        std::sort(files.begin(), files.end());
        for (const std::string& f : files) {
            printf("testes/%s\n", f.c_str());
            std::string why;
            const auto text = read_safely(a[0] + "/testes/" + f, why);
            if (!text) { printf("  CAIU  %s\n", why.c_str()), all.fell++; continue; }
            const EventReport r = run_event_tests(tales, "testes/" + f, *text, a.size() > 2 ? a[2] : "", [](const std::string& line) { printf("%s\n", line.c_str()); });
            all.ran += r.ran, all.fell += r.fell;
        }
        printf("%d testes, %d caíram\n", all.ran, all.fell);
        return all.fell || !all.ran ? 1 : 0;
    }
    for (Flaw& f : tales.check()) flaws.push_back(std::move(f));
    for (const Flaw& f : flaws) printf("%s\n", f.say().c_str());
    if (flaws.empty()) printf("%s: certo, %zu eventos\n", a[0].c_str(), tales.events.size());
    return flaws.empty() ? 0 : 1;
}
