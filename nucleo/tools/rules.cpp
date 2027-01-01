// SPDX-License-Identifier: MIT
// Testa as regras de um jogo sem tela: roda os testes em Lua e os dos eventos da pasta testes/ de um projeto, ou de uma extensão dele, e repete as partidas gravadas, no script de verdade e com os tetos dele.
//   testar PASTA                roda tudo; sai com 1 se algo caiu
//   testar PASTA --so TEXTO     só os que têm isto no nome
//   testar PASTA --longos      os de testes/longos/, que demoram, e só eles
//   testar PASTA --gravar       grava de novo o fim de cada partida, depois de uma regra mudar de propósito
//   testar PASTA --um ARQUIVO NOME   um só, pelo arquivo, como testes/regras.lua, e pelo nome inteiro
//   testar PASTA --lista        não roda nenhum: diz os que há
//   testar PASTA --andamento    diz também qual está rodando, para a janela do editor
// O guia é docs/testar-o-jogo.md.
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>

#include "atelie/cards.h"
#include "atelie/data.h"
#include "atelie/extension.h"
#include "atelie/image.h"
#include "atelie/language.h"
#include "atelie/match.h"
#include "atelie/project.h"
#include "atelie/story.h"

using namespace atelie;
namespace fs = std::filesystem;
namespace {
// O que um arquivo de teste ganha. Vai na primeira linha dele, sem quebra, para o erro dizer a linha certa; por isso aqui não há comentário de Lua.
constexpr const char* Ahead = R"lua(do
local all = {}
local function differ(got, wanted, at)
  if type(got) == "table" and type(wanted) == "table" then
    for key, value in pairs(wanted) do
      local wrong = differ(got[key], value, at .. (type(key) == "number" and "[" .. key .. "]" or "." .. key))
      if wrong then return wrong end
    end
    for key in pairs(got) do if wanted[key] == nil then return at .. ": sobrou " .. tostring(key) end end
  elseif got ~= wanted or math.type(got) ~= math.type(wanted) then
    return at .. ": veio " .. tostring(got) .. ", e era " .. tostring(wanted)
  end
end
function teste(name, run)
  if type(name) ~= "string" or type(run) ~= "function" then error("teste: é teste(\"o que se espera\", function() ... end)", 2) end
  all[#all + 1] = {name, run}
end
function repetir(name, run, start)
  if type(name) ~= "string" or type(run) ~= "function" then error("repetir: é repetir(\"nome\", function(partida) ... return fim end)", 2) end
  local _, here = pcall(error, "", 3)
  all[#all + 1] = {"partida " .. name, function()
    local ok, game = pcall(partida_gravada, name, start)
    if not ok then error(here .. tostring(game), 0) end
    local wanted = game.fim
    game.fim = nil
    local got = run(game)
    if type(got) ~= "table" then error(here .. "repetir: a função devolve uma tabela, com o fim da partida, e devolveu " .. type(got), 0) end
    coroutine.yield()
    local done, kept = pcall(gravar_fim, name, got)
    if not done then error(here .. tostring(kept), 0) end
    if kept then return end
    local wrong = differ(got, wanted, "fim")
    if wrong then error(here .. "a partida acabou diferente da gravada: " .. wrong, 0) end
  end}
end
function rodar_teste(number)
  local one = all[number]
  if one and comecar_teste(one[1]) then one[2]() end
end
end )lua";

// O que é de um teste vai recuado, cada linha: é assim que a janela do editor sabe que não é o nome de outro.
static void inner(std::string text) {
    for (size_t at = 0; (at = text.find('\n', at)) != text.npos; at += 9) text.insert(at + 1, 8, ' ');
    printf("        %s\n", text.c_str());
}
struct Runner {
    std::string folder, only, where = "testes";
    bool record = false, list = false, tells = false;
    std::string scratch;                                    // --temporaria: onde cada teste guarda partidas; sem ela, na do sistema
    std::string one_file, one_name;                         // --um
    // Se este teste foi pedido. Com --lista nenhum roda, e com --andamento ele se anuncia.
    bool wants(const std::string& file, const std::string& name) {
        const bool asked = one_file.empty() ? name.find(only) != name.npos : file == one_file && name == one_name;
        if (asked && list) listed++;
        if (asked && (list || tells)) printf("  %s  %s\n", list ? "há  " : "roda", name.c_str()), fflush(stdout);
        return asked && !list;
    }
    bool skips(const std::string& file) const { return !one_file.empty() && file != one_file; }
    int ran = 0, fell = 0, recorded = 0, listed = 0;
    Cards cards;                                            // as da pasta fichas/ do projeto, como no jogador. Cada teste recebe a sua cópia

    Languages languages;                                    // e os textos de idiomas/, no idioma em que o jogo foi escrito

    // Onde o arquivo está de verdade, seguindo os atalhos, é dentro do projeto? O que ainda não há vale pela pasta em que vai nascer.
    bool inside(const fs::path& file) const {
        std::error_code none, lost;
        const fs::path root = fs::canonical(folder, none);
        const bool there = fs::symlink_status(file, lost).type() != fs::file_type::not_found;
        const fs::path path = there ? fs::canonical(file, lost) : fs::weakly_canonical(file, lost);
        return !none && !lost && std::mismatch(root.begin(), root.end(), path.begin(), path.end()).first == root.end();
    }
    std::string place(const std::string& name) const { return "testes/partidas/" + name + ".partida.toml"; }
    // A partida como está no arquivo, que é o que `guardar` faz. `game` fica com o resto dele: o nome e os sorteios.
    std::optional<Data> fetch(const std::string& name, Piece& game, std::string& why) const {
        const auto text = project_files(folder)(place(name), why);
        auto read = text ? read_game(*text, why) : std::nullopt;
        if (read) game = std::move(*read);
        const Value* table = read ? game.find(GameTable) : nullptr;
        if (read && (!table || !table->as<std::string>())) why = "não foi guardada por um script";
        return table && table->as<std::string>() ? read_data(*table->as<std::string>(), why) : std::nullopt;
    }

    // Roda o teste deste número, num script que nasce só para ele. Falso se o arquivo não tem tantos.
    bool one(const std::string& file, const std::string& text, int number, bool& loaded) {
        std::string name;
        bool there = false, chosen = false;
        struct Played { Piece file; Data table; };
        std::map<std::string, Played> games;                // as que este teste repete: o arquivo, e a tabela sem o fim
        Editor editor({}, nullptr, {}, cards);
        Match match;
        std::error_code none;
        std::string temporary = ((scratch.empty() ? fs::temp_directory_path(none) : fs::path(scratch)) / "atelie-testar-XXXXXX").string();  // as partidas que o teste guarda somem com ele
        if (none || !mkdtemp(temporary.data())) return printf("  CAIU  não consegui criar a pasta temporária em que os testes guardam partidas\n"), fell++, false;
        Saves saves(temporary);
        auto list = script_functions(editor, [](const std::string& line) { inner(line); });
        for (ScriptFunction& f : match_functions(match)) list.push_back(std::move(f));
        for (ScriptFunction& f : save_functions(saves, match)) list.push_back(std::move(f));
        list.push_back(text_function(languages));
        const Rule called{"nome", "minúsculas sem acento, números, - e _", Rule::Text, 0, 80};
        const auto word = [](const Arguments& with, const char* key) { const auto i = with.find(key); const auto* t = i == with.end() ? nullptr : i->second.as<std::string>(); return t ? *t : std::string(); };
        list.push_back({"comecar_teste", "Diz que teste vai rodar.", {called}, "se ele foi pedido", [&](const Arguments& with) {
                            there = true, name = word(with, "nome"), chosen = wants(file, name);
                            return ScriptReply{Value(chosen), ""};
                        }});
        list.push_back({"partida_gravada", "Abre uma partida de testes/partidas.", {called, {"inicio", "como ela começa, para gravar a primeira vez", Rule::Text, 0, double(Data::MostText), false}}, "a tabela", [&](const Arguments& with) -> ScriptReply {
                            const std::string game = word(with, "nome"), start = word(with, "inicio");
                            if (game.empty() || game.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") != game.npos) return {std::nullopt, "repetir: o nome da partida é de " + called.about};
                            std::string why;
                            std::error_code none;
                            const bool absent = fs::symlink_status(folder + "/" + place(game), none).type() == fs::file_type::not_found;
                            Piece piece;
                            piece.name = game;
                            auto data = record && absent && !start.empty() ? read_data(start, why) : fetch(game, piece, why);
                            if (!data) return {std::nullopt, place(game) + ": " + why + (absent ? ". Para gravar, dê o começo a repetir e rode com --gravar" : "")};
                            if (!record && data->find("fim") && !data->find("fim")->table) return {std::nullopt, place(game) + ": o campo fim da partida não é uma tabela"};
                            if (!record && !data->find("fim")) return {std::nullopt, place(game) + ": a partida não tem o campo fim"};
                            const std::string whole = write_data(*data, game, why);
                            for (size_t i = 0; i < data->pairs.size(); i += 2) if (data->find("fim") == &data->pairs[i + 1]) { data->pairs.erase(data->pairs.begin() + long(i), data->pairs.begin() + long(i) + 2); break; }
                            games.insert_or_assign(game, Played{std::move(piece), std::move(*data)});
                            return {Value(whole), ""};
                        }, "inicio", true});
        list.push_back({"gravar_fim", "Com --gravar, guarda como a partida acabou.", {called, {"fim", "como ela acabou", Rule::Text, 0, double(Data::MostText)}}, "se gravou", [&](const Arguments& with) -> ScriptReply {
                            if (!record) return {Value(false), ""};
                            const std::string game = word(with, "nome"), file_name = folder + "/" + place(game);
                            std::string why;
                            auto& [piece, data] = games.at(game);
                            data.put("fim", read_data(word(with, "fim"), why).value_or(Data{}));
                            piece.fields.insert_or_assign(GameTable, write_data(data, "partida", why));
                            const std::string written = write_game(piece);
                            if (!inside(fs::path(file_name).parent_path()) || !inside(file_name) || !inside(file_name + ".parte")) return {std::nullopt, place(game) + ": sai da pasta do projeto, por um atalho: não gravei"};
                            std::error_code none;
                            fs::create_directories(fs::path(file_name).parent_path(), none);
                            if (!why.empty() || !save_file(file_name, written.data(), written.size())) return {std::nullopt, place(game) + ": " + (why.empty() ? "não consegui gravar" : why)};
                            return recorded++, ScriptReply{Value(true), ""};
                        }, "fim"});
        std::string ahead = Ahead;
        std::replace(ahead.begin(), ahead.end(), '\n', ' ');
        const auto script = lua_script(list, {.wait = true, .pieces = true}, project_files(folder));
        loaded = script->load(ahead + text, file);
        const bool ok = loaded && script->send("rodar_teste", {number});
        fs::remove_all(temporary, none);
        if (!loaded) name = "não carregou";
        if (ok && !there && number == 1) printf("  CAIU  nenhum teste\n        %s: não chama teste nem repetir. O que só serve de apoio fica numa pasta, como testes/apoio/\n", file.c_str()), fell++;
        if (ok && !chosen) return there;
        if (loaded && !there) name = "fora dos testes";
        ran += loaded, fell += !ok;
        printf(ok ? "  ok    %s\n" : "  CAIU  %s\n", name.c_str());
        if (!ok) inner(script->error()->say());
        fflush(stdout);
        return loaded && there;
    }
    void events() {                                         // os testes dos eventos sem código, em testes/NOME.eventos.toml: docs/eventos.md
        std::vector<std::string> files;
        std::error_code none;
        for (const auto& entry : fs::directory_iterator(folder + "/" + where, none)) if (const std::string name = entry.path().filename().string(); name.ends_with(EventTests::Ending)) files.push_back(where + "/" + name);
        if (files.empty()) return;
        std::sort(files.begin(), files.end());
        Flaws flaws;
        const Tales tales = Tales::load(folder, flaws);
        for (const Flaw& f : flaws) printf("  CAIU  %s\n", f.say().c_str()), fell++;
        for (const std::string& file : files) {
            if (skips(file)) continue;
            std::string why;
            const auto text = project_files(folder)(file, why);
            printf("%s\n", file.c_str());
            if (!text) { printf("  CAIU  %s\n", why.c_str()), fell++; continue; }
            const EventReport r = run_event_tests(tales, file, *text, [&](const EventTests::Case& c) { return wants(file, c.name); }, [](const std::string& line) { printf("%s\n", line.c_str()); });
            ran += r.ran, fell += r.fell;
        }
    }
    // Com defeito, não abrem pela metade: nenhum teste roda.
    bool deal() {
        Flaws unread;                                       // sem projeto.toml, ou com defeito nele, os testes rodam: quem o confere é o jogador
        if (const auto project = Project::load(folder, unread)) if (const auto base = project->fields.find("idioma.base"); base != project->fields.end()) if (const auto* code = base->second.as<std::string>()) languages.base = *code;
        for (const std::string& wrong : languages.load(folder, [this](const std::string& file) { return inside(folder + "/" + file); })) return fprintf(stderr, "%s\n", wrong.c_str()), false;
        languages.use(languages.base);
        std::error_code none;
        const std::string from = folder + "/fichas";
        if (!fs::is_directory(from, none)) return true;
        Flaws flaws;
        auto read = Cards::load(from, flaws, [this](const std::string& file) { return inside(file) ? "" : "fica fora da pasta do projeto"; });
        for (const Flaw& f : flaws) fprintf(stderr, "fichas/%s\n", f.say().c_str());
        if (read) cards = std::move(*read);
        return read.has_value();
    }
    // A pasta é a de uma extensão: a ficha dela é lida, e o que ela oferece tem de existir. A de C++ se prova no jogador.
    void promises() {
        std::error_code none;
        if (!fs::exists(folder + "/" + Extension::File, none)) return;
        printf("%s\n", Extension::File);
        std::string why;
        Flaws flaws;
        const auto text = project_files(folder)(Extension::File, why);
        const auto card = text ? Extension::read(*text, flaws) : std::nullopt;
        if (!text) printf("  CAIU  %s\n", why.c_str()), fell++;
        for (const Flaw& f : flaws) printf("  CAIU  %s\n", f.say().c_str()), fell++;
        if (!card || card->native()) return;
        std::string test = "teste(\"oferece o que promete\", function() incluir(\"" + card->file + "\") assert(type(" + card->name + ") == \"table\", \"falta " + card->name + " = {}\") ";
        for (const std::string& f : card->offers) test += "assert(type(" + card->name + "." + f + ") == \"function\", \"falta function " + card->name + "." + f + "\") ";
        bool loaded = true;
        one(Extension::File, test + "end)", 1, loaded);
    }
    int all() {
        if (!deal()) return 1;
        if (!skips(Extension::File)) promises();
        std::vector<std::string> files;
        std::error_code none;
        for (const auto& entry : fs::directory_iterator(folder + "/" + where, none)) if (entry.path().extension() == ".lua") files.push_back(where + "/" + entry.path().filename().string());
        std::sort(files.begin(), files.end());
        for (const std::string& file : files) {
            if (skips(file)) continue;
            std::string why;
            const auto text = project_files(folder)(file, why);
            printf("%s\n", file.c_str());
            if (!text) { printf("  CAIU  %s\n", why.c_str()), fell++; continue; }
            bool loaded = true;
            for (int i = 1; loaded && one(file, *text, i, loaded); i++) {}
        }
        events();
        if (list && !fell && listed) return 0;
        if (!ran && !fell) return fprintf(stderr, "%s: não há nenhum teste%s\n", (folder + "/" + where).c_str(), only.empty() && one_file.empty() ? "" : " com este nome"), 1;
        printf("%d teste%s, %d %s", ran, ran == 1 ? "" : "s", fell, fell == 1 ? "caiu" : "caíram");
        if (record) printf(", %d partida%s gravada%s", recorded, recorded == 1 ? "" : "s", recorded == 1 ? "" : "s");
        printf("\n");
        return fell ? 1 : 0;
    }
};
}  // namespace

int main(int argc, char** argv) {
    Runner r;
    bool right = argc > 1;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "--gravar") r.record = true;
        else if (a == "--longos") r.where = "testes/longos";
        else if (a == "--lista") r.list = true;
        else if (a == "--andamento") r.tells = true, setvbuf(stdout, nullptr, _IOLBF, 0);
        else if (a == "--um" && i + 2 < argc) r.one_file = argv[i + 1], r.one_name = argv[i + 2], i += 2;
        else if (a == "--temporaria" && i + 1 < argc) r.scratch = argv[++i];
        else if (a == "--so" && i + 1 < argc) r.only = argv[++i];
        else if (a.starts_with("--") || !r.folder.empty()) right = false;
        else r.folder = a;
    }
    if (!right || r.folder.empty()) return fprintf(stderr, "uso: testar PASTA-DO-PROJETO [--longos] [--so TEXTO | --um ARQUIVO NOME] [--gravar | --lista] [--andamento] [--temporaria PASTA]\n"), 2;
    return r.all();
}
