// SPDX-License-Identifier: MIT
// As extensões que o projeto.toml liga em `extensoes.usa`: as de Lua rodam num script só delas, e as de C++ são módulos que vêm numa biblioteca.
// A que falta, erra ou não serve fica de fora com o motivo em `troubles`, e o jogo segue.
#include <dlfcn.h>
#include <elf.h>
#include <sys/mman.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>

#include "atelie/data.h"
#include "atelie/extension.h"
#include "atelie/native.h"
#include "atelie/save.h"
#include "atelie/sha256.h"

namespace atelie {
namespace fs = std::filesystem;
namespace {
constexpr uintmax_t MostNative = uintmax_t(256) << 20;      // bytes de uma biblioteca
constexpr const char* Used = "extensoes.usa";

struct Loaded {
    Extension card;
    std::string place;                                      // a pasta dela, a partir da do projeto
    std::unique_ptr<Script> script;                         // a de Lua: nasce de novo a cada cena
    std::string kept = "{}";                                // o que `fechar` devolveu, para o `abrir` da cena seguinte
    native::Modules modules;                                // a de C++: vive de uma cena para outra, como todo módulo
    bool fell = false;                                      // a de C++ deixou escapar um erro, e não é mais chamada
    std::string called(const std::string& function) const { return card.name + "." + function; }
};

// A linha de um campo no projeto.toml, para o aviso. Zero se não achou.
int line_of(const std::string& path, std::string_view field) {
    std::ifstream file(path);
    std::string s;
    for (int n = 1; std::getline(file, s); n++) if (const size_t from = s.find_first_not_of(" \t"); from != s.npos && std::string_view(s).substr(from).starts_with(field)) return n;
    return 0;
}

// O sim da pessoa vale para um arquivo só, pela soma dele. Fica na pasta de configuração dela ou, num jogo exportado, ao lado do programa: nunca no projeto, que não pode dar o sim por ela.
bool accepted(const std::string& sum) {
    std::error_code none;
    const char *config = std::getenv("XDG_CONFIG_HOME"), *home = std::getenv("HOME");
    const fs::path person = config && *config == '/' ? fs::path(config) : fs::path(home ? home : "") / ".config";
    for (const fs::path& list : {person / "atelie/extensoes-aceitas.txt", fs::read_symlink("/proc/self/exe", none).parent_path() / "extensoes-aceitas.txt"}) {
        if (!list.is_absolute()) continue;                  // a partir da pasta atual, a lista podia ser a de um projeto
        std::ifstream file(list);
        for (std::string line; std::getline(file, line);) if (line.substr(0, line.find(' ')) == sum) return true;
    }
    return false;
}

// O sim vale para um arquivo só: o que o faria carregar outro, de um lugar que ele mesmo escolhe. Vazio se não há nada disso.
std::string reaches(std::string_view file) {
    const auto get = [&](auto& to, uint64_t from) { return from <= file.size() && file.size() - from >= sizeof(to) && std::memcpy(&to, file.data() + from, sizeof(to)); };
    const std::string broken = "não é uma biblioteca inteira";
    Elf64_Ehdr head;
    if (!get(head, 0) || std::memcmp(head.e_ident, ELFMAG, SELFMAG) || head.e_ident[EI_CLASS] != ELFCLASS64 || head.e_phentsize != sizeof(Elf64_Phdr)) return broken;
    std::vector<Elf64_Phdr> parts(head.e_phnum);
    for (size_t i = 0; i < parts.size(); i++) if (!get(parts[i], head.e_phoff + i * sizeof(Elf64_Phdr))) return broken;
    const auto place = [&](uint64_t address) {              // de onde fica na memória para onde está no arquivo
        for (const Elf64_Phdr& p : parts) if (p.p_type == PT_LOAD && address >= p.p_vaddr && address - p.p_vaddr < p.p_filesz) return p.p_offset + (address - p.p_vaddr);
        return uint64_t(file.size());
    };
    const auto dynamic = std::find_if(parts.rbegin(), parts.rend(), [](const Elf64_Phdr& p) { return p.p_type == PT_DYNAMIC; });  // se há duas, o sistema usa a última
    if (dynamic == parts.rend()) return broken;
    std::vector<uint64_t> names;
    uint64_t texts = 0;
    Elf64_Dyn one;
    for (uint64_t at = place(dynamic->p_vaddr);; at += sizeof(one)) {
        if (!get(one, at)) return broken;
        if (one.d_tag == DT_NULL) break;
        if (one.d_tag == DT_RPATH || one.d_tag == DT_RUNPATH) return "diz onde procurar outras bibliotecas (RUNPATH), e o seu sim vale só para este arquivo: compile sem isso";
        if (one.d_tag == DT_STRTAB) texts = one.d_un.d_ptr;
        if (one.d_tag == DT_NEEDED || one.d_tag == DT_AUXILIARY || one.d_tag == DT_FILTER) names.push_back(one.d_un.d_val);
    }
    for (const uint64_t n : names) {
        const std::string_view rest = file.substr(std::min<uint64_t>(place(texts + n), file.size())), name = rest.substr(0, rest.find('\0'));
        if (name.find('/') != name.npos) return "carrega também " + std::string(name) + ", e o seu sim vale só para este arquivo: junte o código a ela";
    }
    return "";
}

class Extensions final : public Module {
public:
    void offer(Game& game, std::vector<ScriptFunction>& list) override {
        if (std::exchange(of, game.opened()) != game.opened()) all.clear(), find(game);
        for (const auto& one : all) if (one->card.native()) offer_native(game, *one, list); else offer_lua(game, *one, list);
    }
    void open(Game& game) override {
        for (const auto& one : all) if (!one->card.native()) start(game, *one);
        for (const auto& one : all) if (!one->card.native()) tell(game, *one, "abrir", one->kept);
        each(game, [&](Module& m) { m.open(game); });
    }
    void input(Game& game, GameFrame& frame) override { each(game, [&](Module& m) { m.input(game, frame); }, true); }
    void before(Game& game, float seconds) override { each(game, [&](Module& m) { m.before(game, seconds); }); }
    void step(Game& game, float seconds) override {
        for (const auto& one : all) {
            const std::string name = one->called(Script::Step);
            if (!one->script || !one->script->hears(name)) continue;
            game.as_script([&] { one->script->send(name, {Value(double(seconds))}); });
            if (one->script->error()) wrong(game, one->card.name, "parou: " + one->script->error()->say());
        }
        each(game, [&](Module& m) { m.step(game, seconds); });
    }
    bool holds() const override { return std::any_of(all.begin(), all.end(), [](const auto& one) { return !one->fell && std::any_of(one->modules.begin(), one->modules.end(), [](const auto& m) { return m->holds(); }); }); }
    void aim(Game& game) override { each(game, [&](Module& m) { m.aim(game); }); }
    void draw(Game& game, int width, int height) override { each(game, [&](Module& m) { m.draw(game, width, height); }); }
    void paint(Game& game, Brush& brush, const GameView& view) override { each(game, [&](Module& m) { m.paint(game, brush, view); }); }
    void close(Game& game) override {
        each(game, [&](Module& m) { m.close(game); }, true);
        for (auto one = all.rbegin(); one != all.rend(); ++one) if (!(*one)->card.native()) (*one)->kept = tell(game, **one, "fechar", "{}");
        for (const auto& one : all) one->script.reset();    // as funções que ela guarda são do editor que vai sair
    }

private:
    static void wrong(Game& game, const std::string& name, const std::string& what) { game.trouble("extensão " + name + ": " + what); }

    // ---- achar ----
    void find(Game& game) {
        for (auto i = game.project.fields.lower_bound("extensoes."); i != game.project.fields.end() && i->first.starts_with("extensoes."); ++i)
            if (i->first != Used) game.trouble("projeto.toml: " + i->first + ": só há extensoes.usa");
        const auto used = game.project.fields.find(Used);
        if (used == game.project.fields.end()) return;
        const int line = line_of(game.path("projeto.toml"), Used);
        const std::string at = "projeto.toml" + (line ? ", linha " + std::to_string(line) : "") + ": " + Used + ": ";
        const auto* list = used->second.as<Value::Texts>();
        const auto* none = used->second.as<Value::Numbers>();
        if (!list && !(none && none->empty())) return game.trouble(at + "é a lista das extensões do jogo, como [\"contagem\", \"vento 1.2\"]");
        std::vector<std::unique_ptr<Loaded>> found;
        for (const std::string& s : list ? *list : Value::Texts()) {
            const auto need = Need::read(s);
            if (!need) { game.trouble(at + "\"" + s + "\" não é um nome e, se quiser, a versão, como \"vento 1.2\""); continue; }
            if (std::any_of(found.begin(), found.end(), [&](const auto& f) { return f->card.name == need->name; })) { game.trouble(at + need->name + " veio duas vezes"); continue; }
            if (auto one = read(game, *need, at)) found.push_back(std::move(one));
        }
        // Cada uma entra depois das que ela pede. Sobrar quem não entra é pedir uma que falta, ou duas que se pedem.
        for (bool more = true; more;) {
            more = false;
            for (auto& f : found) {
                if (!f || !std::all_of(f->card.needs.begin(), f->card.needs.end(), [&](const Need& n) { return find_loaded(n); })) continue;
                if (!f->card.native() || load(game, *f)) all.push_back(std::move(f));
                f.reset(), more = true;
            }
        }
        for (const auto& f : found) if (f) for (const Need& n : f->card.needs) if (!find_loaded(n)) {
            const auto there = std::find_if(all.begin(), all.end(), [&](const auto& one) { return one->card.name == n.name; });
            const bool waits = std::any_of(found.begin(), found.end(), [&](const auto& o) { return o && o->card.name == n.name; });
            wrong(game, f->card.name, f->place + "/extensao.toml, linha " + std::to_string(n.line) + ": pede " + n.name + (n.any ? "" : " " + n.version.write()) +
                                          (there != all.end() ? ", e a que há é a " + (*there)->card.version.write() : waits ? ", que também não carregou: ou as duas se pedem, ou falta algo a ela" : ", que não está ligada em extensoes.usa, ou não carregou"));
        }
    }
    bool find_loaded(const Need& n) const { return std::any_of(all.begin(), all.end(), [&](const auto& one) { return one->card.name == n.name && (n.any || one->card.version.serves(n.version)); }); }
    std::unique_ptr<Loaded> read(Game& game, const Need& need, const std::string& at) {
        auto one = std::make_unique<Loaded>();
        one->place = "extensoes/" + need.name;
        const std::string file = one->place + "/" + Extension::File;
        std::string why;
        const auto text = project_files(game.path("."))(file, why);
        if (!text) return game.trouble(at + need.name + ": " + file + ": " + why), nullptr;
        Flaws flaws;
        auto card = Extension::read(*text, flaws);
        for (const Flaw& f : flaws) wrong(game, need.name, file + ": " + f.say());
        if (!card) return nullptr;
        one->card = std::move(*card);
        const Version here = Extension::atelie();
        if (one->card.name != need.name) return wrong(game, need.name, file + ": o nome lá é " + one->card.name + ", e a pasta tem de ter o mesmo"), nullptr;
        if (!need.any && !one->card.version.serves(need.version)) return game.trouble(at + need.name + ": o jogo pede a " + need.version.write() + ", e a que há é a " + one->card.version.write()), nullptr;
        if (one->card.engine > here) return wrong(game, need.name, file + ", linha " + std::to_string(one->card.engine_line) + ": pede o Ateliê " + one->card.engine.write() + " ou mais novo, e este é o " + here.write()), nullptr;
        return one;
    }

    // ---- em Lua ----
    void offer_lua(Game& game, Loaded& one, std::vector<ScriptFunction>& list) {
        for (const std::string& function : one.card.offers) {
            const auto run = [&game, &one, name = one.called(function)](const Arguments& with) -> ScriptReply {
                if (!one.script) return {std::nullopt, "a extensão " + one.card.name + " ainda não abriu"};
                return ask(game, one, name, *with.find("valores")->second.as<std::string>());
            };
            list.push_back({.name = one.called(function), .about = "Da extensão " + one.card.name + ".", .rules = {{"valores", "o que a extensão recebe", Rule::Text, 0, double(Data::MostText)}}, .gives = "o que ela responder", .run = run, .table = {}, .loose = true});
        }
    }
    void start(Game& game, Loaded& one) {
        auto list = game.given();
        std::erase_if(list, [&](const ScriptFunction& f) { return f.name.starts_with(one.card.name + "."); });
        const ScriptFiles files = project_files(game.path(one.place));
        const std::string file = one.place + "/" + one.card.file;
        std::string why;
        if (!game.inside(one.place)) return;
        const auto text = files(one.card.file, why);
        if (!text) return wrong(game, one.card.name, file + ": " + why);
        one.script = lua_script(std::move(list), game.limits, files);
        game.as_script([&] { one.script->load(*text, file); });
        if (one.script->error()) return wrong(game, one.card.name, one.script->error()->say());
        for (const std::string& f : one.card.offers) if (!one.script->hears(one.called(f))) wrong(game, one.card.name, file + ": oferece " + f + ", e não há function " + one.called(f));
    }
    static ScriptReply ask(Game& game, Loaded& one, const std::string& function, const std::string& with) {
        const bool stood = !one.script->error();
        ScriptReply reply = one.script->call(function, with);
        if (stood && one.script->error()) wrong(game, one.card.name, "parou: " + one.script->error()->say());
        return reply;
    }
    // Um aviso do jogo, que ela atende se tem a função. Devolve a resposta.
    static std::string tell(Game& game, Loaded& one, const std::string& event, const std::string& with) {
        ScriptReply reply;
        if (!one.script || !one.script->hears(one.called(event))) return "{}";
        game.as_script([&] {
            if (reply = ask(game, one, one.called(event), with); !reply.wrong.empty() && !one.script->error()) wrong(game, one.card.name, reply.wrong);
        });
        return reply.gives ? *reply.gives->as<std::string>() : "{}";
    }

    // ---- em C++ ----
    bool load(Game& game, Loaded& one) {
        const std::string file = one.place + "/" + one.card.file, &name = one.card.name;
        std::string why;
        if (!game.inside(one.place) || !game.inside(file)) return false;
        const auto text = read_safely(game.path(file), why, MostNative);
        if (!text) return wrong(game, name, file + ": não consegui ler: compile com ferramentas/extensao.py compilar"), false;
        // O selo se lê no arquivo: uma biblioteca já roda código ao ser carregada, e a de outra versão não pode chegar lá.
        const std::string_view ours(native::Stamp.data());
        const size_t at = text->find(native::Mark);
        const auto said = [](std::string_view s) { return std::string(s.substr(native::Mark.size())); };
        if (at == text->npos) return wrong(game, name, file + ": não é uma extensão do Ateliê: falta ATELIE_EXTENSION"), false;
        if (const std::string theirs(text->c_str() + at); theirs != ours) return wrong(game, name, file + ": foi compilada para outro: " + said(theirs) + "; este é: " + said(ours) + ". Compile de novo"), false;
        const std::string sum = sha256({text->begin(), text->end()});
        if (!accepted(sum))
            return wrong(game, name, file + ": é código nativo, que pode tudo o que você pode nesta máquina, e este arquivo ainda não tem o seu sim. Se confia em quem o fez, rode: python3 ferramentas/extensao.py aceitar PASTA-DO-JOGO " + name), false;
        if (const std::string other = reaches(*text); !other.empty()) return wrong(game, name, file + ": " + other), false;
        // Carrega-se a cópia que foi conferida, e não o arquivo, que alguém podia trocar entre uma coisa e outra. Ela fica aberta até o programa fechar: o número dela é o nome da biblioteca, e com outra no mesmo número viria a primeira.
        // Por isso há uma só de cada soma: abrir o projeto de novo usa a que já está lá.
        static std::map<std::string, void*> libraries;
        void*& library = libraries[sum];
        if (!library) {
            const int copy = memfd_create(name.c_str(), MFD_CLOEXEC);
            size_t done = 0;
            for (ssize_t n = 1; copy >= 0 && n > 0 && done < text->size(); done += size_t(std::max<ssize_t>(n, 0))) n = write(copy, text->data() + done, text->size() - done);
            library = copy >= 0 && done == text->size() ? dlopen(("/proc/self/fd/" + std::to_string(copy)).c_str(), RTLD_NOW | RTLD_LOCAL) : nullptr;
            const char* failed = library ? nullptr : dlerror();
            if (!library && copy >= 0) ::close(copy);
            if (!library) return wrong(game, name, file + ": não carregou: " + (failed ? failed : "não há memória")), false;
        }
        const auto entry = reinterpret_cast<const native::Card* (*)()>(dlsym(library, native::Entry));
        const native::Card* card = entry ? entry() : nullptr;
        if (!card || card->stamp != ours) return wrong(game, name, file + ": a entrada dela não é a deste Ateliê: falta ATELIE_EXTENSION"), false;
        try { card->make(one.modules); } catch (const std::exception& e) { return wrong(game, name, file + ": " + e.what()), false; }
        return true;
    }
    void offer_native(Game& game, Loaded& one, std::vector<ScriptFunction>& list) {
        std::vector<ScriptFunction> own;
        each(game, one, [&](Module& m) { m.offer(game, own); }, false);
        for (const std::string& f : one.card.offers) if (std::none_of(own.begin(), own.end(), [&](const ScriptFunction& has) { return has.name == f; })) wrong(game, one.card.name, one.place + "/extensao.toml: oferece " + f + ", e a biblioteca não a dá");
        for (ScriptFunction& f : own) {
            if (std::find(one.card.offers.begin(), one.card.offers.end(), f.name) == one.card.offers.end()) { wrong(game, one.card.name, "dá " + f.name + ", que não está em oferece"); continue; }
            f.name = one.called(f.name), list.push_back(std::move(f));
        }
    }
    template <class Work> void each(Game& game, Loaded& one, const Work& work, bool back) {
        for (size_t i = 0; i < one.modules.size() && !one.fell; i++) {
            try { work(*one.modules[back ? one.modules.size() - 1 - i : i]); } catch (const std::exception& e) { one.fell = true, wrong(game, one.card.name, std::string("parou: ") + e.what()); }
        }
    }
    template <class Work> void each(Game& game, const Work& work, bool back = false) { for (size_t i = 0; i < all.size(); i++) each(game, *all[back ? all.size() - 1 - i : i], work, back); }

    std::vector<std::unique_ptr<Loaded>> all;               // na ordem em que andam
    size_t of = 0;                                          // de qual dos projetos que o jogo já abriu
};
}  // namespace

std::unique_ptr<Module> extensions() { return std::make_unique<Extensions>(); }
}  // namespace atelie
