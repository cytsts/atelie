// SPDX-License-Identifier: MIT
// Joga o RPG pequeno do menu ao fim, só com as teclas, sem placa nem janela: conversa, entra nas casas, compra, atravessa a serra, abre os baús, luta e vence o chefe.
// Quem joga é simples: anda pelo caminho mais curto, cura quem está mal e usa o golpe mais forte que dá. Ele acha o que impede a história de chegar ao fim, e grava o percurso da demo.
//   atelie_rpg_test DEMO LETRA.ttf CAMINHO.txt [--semente N] [--gravar PERCURSO.txt] [--conta]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "atelie/game_events.h"
#include "atelie/game_maps.h"
#include "atelie/image.h"
#include "atelie/sound.h"

using namespace atelie;
namespace fs = std::filesystem;
namespace {
constexpr int Most = 3 * 60 * 3600;                         // quadros: mais do que isto, ele está andando em círculos
constexpr int Tap = 3;                                      // passos de uma batida, como no percurso: ferramentas/demo.py
constexpr std::pair<const char*, InputEnum> Keys[] = {{"esquerda", K_A}, {"direita", K_D}, {"cima", K_W}, {"baixo", K_S}, {"pular", K_SPACE}, {"agir", K_E}, {"pausa", K_ESCAPE}};
using Cell = std::array<int, 2>;

std::string at_line;                                        // do caminho, o pedido de agora
std::string* so_far = nullptr;                              // o percurso até aqui: fica gravado mesmo se para no meio, para se ver com fotos onde foi
const char* record = nullptr;
[[noreturn]] void stop(const std::string& why) { if (record && so_far) save_file(record, so_far->data(), so_far->size()); printf("ERRO: %s%s\n", at_line.c_str(), why.c_str()), exit(1); }

struct Player {
    Brush brush;
    Sound sound{Output::Memory};
    GameScreens* screens = nullptr;
    GameEvents* events = nullptr;
    GameMaps* maps = nullptr;
    std::unique_ptr<Game> g;
    Actions actions;
    std::string route, folder;
    uint64_t seed = 7;
    int waited = 0, frames = 0, fights = 0, lost = 0;
    bool counts = false;
    std::map<std::string, int> answers;                     // que opção se escolhe quando a pergunta é esta; sem isto, a primeira
    std::string fighting;

    explicit Player(const std::string& where, const char* letters, uint64_t with) : folder(where) {
        if (!brush.open({letters})) stop("não li a letra");
        start(with);
    }
    // O caminho a fazer, um pedido por linha. Ele só diz aonde ir e o que fazer lá: andar, conversar e lutar são com o jogador.
    //   vai X Y             age X Y LADO         sai X Y LADO (até trocar de mapa)      descanso X Y LADO (volta aqui quando alguém está mal)
    //   descansa            compra N COISA       fecha (a loja)      veste QUEM|LUGAR|COISA      responde N PARTE DA PERGUNTA
    //   nota TEXTO          foto NOME            fotos-da-luta NOME (da próxima)            reabrir             ate CHAVE X Y (vai de novo até a chave ligar)     fim X Y LADO
    void follow(const std::string& file) {
        std::ifstream in(file);
        if (!in) stop("não li " + file);
        struct Fire { int x = 0, y = 0; std::string side; } fire, saved_fire;
        std::vector<std::string> lines;
        for (std::string line; std::getline(in, line);) lines.push_back(line);
        size_t saved = 0;                                   // quem perde volta ao que guardou, e o caminho também
        for (size_t at = 0; at < lines.size(); at++) {
            const std::string& line = lines[at];
            const int defeats = lost;
            const auto rest_here = [&] { act(fire.x, fire.y, fire.side.c_str()); if (lost == defeats) saved = at, saved_fire = fire, tries = 0; };
            std::istringstream words(line);
            std::string order, rest;
            int x = 0, y = 0;
            if (!(words >> order) || order[0] == '#') continue;
            at_line = "linha " + std::to_string(at + 1) + ", " + line + ": ";
            const auto text = [&] { std::getline(words >> std::ws, rest); return rest; };
            if (order == "vai") { words >> x >> y, fetch(x, y); if (lost == defeats && !fire.side.empty() && hurt()) rest_here(); }
            else if (order == "age") words >> x >> y >> rest, fetch(x, y) && act(x, y, rest.c_str());
            else if (order == "sai") words >> x >> y >> rest, leave(x, y, rest.c_str());
            else if (order == "descanso") words >> fire.x >> fire.y >> fire.side;
            else if (order == "descansa") rest_here(), note("descansou: " + group());
            else if (order == "compra") words >> x, buy(text(), x);
            else if (order == "fecha") shut_shop(), settle();
            else if (order == "veste") { text(); const size_t a = rest.find('|'), b = rest.rfind('|'); wear(rest.substr(0, a), rest.substr(a + 1, b - a - 1), rest.substr(b + 1)); }
            else if (order == "responde") words >> x, answers[text()] = x;
            else if (order == "nota") note(text() + ": " + group());
            else if (order == "foto") photo(text());
            else if (order == "fotos-da-luta") wanted = text();
            else if (order == "espera") words >> x, wait(x);
            else if (order == "continua") settle();
            else if (order == "reabrir") reopen(seed), wait(40);
            else if (order == "ate") { words >> rest >> x >> y; while (!state().on(rest)) { if (lost > 30) stop("derrotas demais"); if (!fetch(x, y)) note("lutou: " + group()); } }
            else if (order == "fim") { words >> x >> y >> rest, fetch(x, y), hold(rest, 2), tap("agir"); if (settle()) stop("a história não acabou"); }
            else stop("não conheço este pedido");
            if (lost != defeats && order != "ate") { if (lost > 30) stop("derrotas demais"); note("perdeu, e voltou: " + group()), at = saved, fire = saved_fire, tries++; }
        }
        at_line.clear();
    }
    void start(uint64_t with) {
        seed = with;
        auto list = modules(sound);
        for (auto& m : list) { if (auto* s = dynamic_cast<GameScreens*>(m.get())) screens = s; if (auto* e = dynamic_cast<GameEvents*>(m.get())) events = e; if (auto* e = dynamic_cast<GameMaps*>(m.get())) maps = e; }
        g = std::make_unique<Game>(std::move(list)), g->seed = with;
        g->says = [](const std::string& s) { printf("  disse: %s\n", s.c_str()); };
        std::string why;
        if (!g->open(folder, why)) stop("o jogo não abre: " + why);
        actions = {}, g->bind(actions);
    }
    void reopen(uint64_t with) { flush(), route += "reabrir\n", g.reset(), start(with); }

    // ---- as teclas, e o percurso que elas fazem ----
    void frame(int times, std::vector<InputEnum> keys = {}) {
        for (int i = 0; i < times; i++) {
            Moment m;
            m.seconds = .016666668f, m.width = 1280, m.height = 720, m.held = keys, m.mm = 3.7795277f;
            actions.read(m), frames++;
            GameFrame f{actions, {m.width, m.height, {}, m.mm, &brush}, m.seconds, actions.cursor};
            g->update(f);
            if (frames > Most) stop(where() + ": já são três horas de jogo; estou em " + std::to_string(at().x / 64) + ", " + std::to_string(at().y / 64) + ", " + group());
            if (!g->troubles.empty()) stop(where() + ": " + g->troubles.front());
        }
    }
    void flush() { if (waited) route += "espera " + std::to_string(waited) + "\n", waited = 0; }
    void wait(int times) { frame(times), waited += times; }
    static InputEnum key(const std::string& name) { for (const auto& [n, k] : Keys) if (name == n) return k; stop("não há a tecla " + name); }
    void tap(const std::string& name) { flush(), route += "aperta " + name + "\n", frame(Tap, {key(name)}), frame(Tap); }
    void hold(const std::string& name, int times) { flush(), route += "segura " + name + "\nespera " + std::to_string(times) + "\nsolta " + name + "\n", frame(times, {key(name)}); }
    void photo(const std::string& name) { flush(), route += "foto " + name + "\n"; }
    void note(const std::string& what) { flush(), route += "# " + what + "\n"; if (counts) printf("%7.1f min  %s\n", frames / 3600., what.c_str()); }

    // ---- o que se vê ----
    std::string where() { return g->playing() + " " + maps->file(); }
    Vec2 at() { const Vec3 p = g->scene().place("heroi").at; return {p.x, p.y}; }
    Cell cell() { const Vec2 p = at(); return {int(std::floor(p.x / 64)), int(std::floor((p.y - 8) / 64))}; }
    bool open(const char* screen) { return screens->screens.is_open(screen); }
    Value read(const char* screen, const char* id, const char* field) { const auto* s = screens->screens.find(screen); const auto v = s ? s->read(id, field) : std::nullopt; return v.value_or(Value("")); }
    std::string text(const char* screen, const char* id) { const Value v = read(screen, id, "texto"); return v.as<std::string>() ? screens->screens.say(*v.as<std::string>()) : ""; }
    std::vector<std::string> rows(const char* screen, const char* id) { const Value v = read(screen, id, "itens"); const auto* t = v.as<Value::Texts>(); return t ? *t : std::vector<std::string>(); }
    GameState& state() { return events->story.state; }
    bool free() { return !events->story.busy() && !maps->going() && !screens->screens.grabs(); }

    // ---- as conversas e as lutas, quando aparecem ----
    // Leva o foco até esta linha desta lista, ou até este botão, com as setas, e aciona.
    bool seek(const std::string& id, int row = 0) {
        for (int i = 0; i < 60; i++) {
            const auto* s = screens->screens.focused();
            if (!s) return false;
            const auto line = s->rows.find(id);
            const int now = line == s->rows.end() ? 1 : line->second + 1;  // contada do um, como no arquivo
            if (s->focus == id && (!row || now == row)) return true;
            bool above = false, met = false;                // quem se procura fica antes de quem tem o foco?
            for (const auto& spot : s->spots) { if (spot.id == s->focus) met = true; if (spot.id == id) { above = !met; break; } }
            tap(s->focus == id ? now < row ? "baixo" : "cima" : above ? "cima" : "baixo");
        }
        return false;
    }
    void pick(int row) { if (!seek(open("escolha") ? "lista" : "opcoes", row)) stop(where() + ": não alcanço a linha " + std::to_string(row) + " de " + screens->screens.holder()); tap("pular"); }
    void buy(const std::string& what, int many = 1) {
        const auto all = rows("loja", "compra");
        for (size_t i = 0; i < all.size(); i++) if (all[i].find(what) != std::string::npos) {
            if (!seek("compra", int(i) + 1)) stop("a loja não deixa chegar a " + what);
            tap("pular");                                   // a primeira só mostra o que é
            const long long before = state().money;
            for (int k = 0; k < many; k++) tap("pular");
            if (counts) printf("             comprou %s: %lld moedas\n", what.c_str(), before - state().money);
            return;
        }
        stop("a loja não tem " + what);
    }
    void shut_shop() { if (!seek("sair")) stop("não chego ao botão de sair da loja"); tap("pular"), wait(4); }
    // No menu do grupo, veste o que se comprou ou achou: a linha de quem, e a do que.
    void wear(const std::string& who, const std::string& place, const std::string& what) {
        tap("pausa"), wait(4);
        if (!open("grupo")) stop("o menu do grupo não abriu");
        for (int i = 0; i < 6 && read("grupo", "partes", "escolhida") != Value("vestir"); i++) { if (!seek("partes")) stop("não chego às abas"); tap("direita"); }
        for (const std::string& part : {who + ", " + place, what}) {
            const auto all = rows("grupo", "roupas");
            size_t i = 0;
            while (i < all.size() && !all[i].starts_with(part)) i++;
            if (i == all.size()) stop("no menu do grupo não há " + part);
            if (!seek("roupas", int(i) + 1)) stop("no menu do grupo não chego a " + part);
            if (part == what) photo("vestir");
            tap("pular"), wait(2);
        }
        tap("pausa"), wait(4);
    }
    void talk() {
        if (read("conversa", "opcoes", "visivel") == Value(true)) {
            const std::string said = text("conversa", "texto");
            int row = 1;
            for (const auto& [part, answer] : answers) if (said.find(part) != said.npos) row = answer;
            wait(20), pick(row), wait(4);
        } else tap("pular"), wait(2);
    }
    static int number_after(const std::string& s, const std::string& word) { const size_t i = s.find(word); return i == s.npos ? 0 : atoi(s.c_str() + i + word.size()); }
    struct Hero { std::string name; int hp, most, energy; };
    std::vector<Hero> heroes() {
        std::vector<Hero> list;
        for (const char* id : {"heroi1", "heroi2", "heroi3"}) if (read("escolha", id, "visivel") == Value(true)) { const std::string s = text("escolha", id); list.push_back({s.substr(0, s.find(':')), number_after(s, "vida "), number_after(s, " de "), number_after(s, "fôlego ")}); }
        return list;
    }
    int row_of(const std::string& part, bool last = false) { const auto all = rows("escolha", "lista"); int found = 0; for (size_t i = 0; i < all.size(); i++) if (all[i].find(part) != std::string::npos && (!found || last)) found = int(i) + 1; return found; }
    // Abre uma das listas, escolhe a linha que tem isto e, se ela pergunta em quem, o alvo. Falso: não há, e a lista volta ao começo.
    bool use(int list, const std::string& part, const std::string& target) {
        pick(list);
        const int row = row_of(part);
        if (!row || rows("escolha", "lista")[size_t(row) - 1].find("falta") != std::string::npos) { tap("pausa"); return false; }
        pick(row);
        if (open("escolha")) { const int who = target.empty() ? 1 : row_of(target); pick(std::max(who, 1)); }
        return true;
    }
    bool struck = false, seen = false;
    std::string wanted;                                     // a foto pedida da próxima luta: a escolha, um golpe e o resultado
    void choose() {
        if (!wanted.empty() && !struck) photo(wanted), struck = true;
        const std::string asks = text("escolha", "pergunta"), who = asks.substr(0, asks.find(','));
        const auto all = heroes();
        const Hero* weak = nullptr; const Hero* fallen = nullptr;
        for (const Hero& h : all) { if (!h.hp) fallen = &h; else if (!weak || h.hp * weak->most < weak->hp * h.most) weak = &h; }
        if (fallen && use(3, "Sal grosso", fallen->name)) return;
        if (weak && weak->hp * 100 < weak->most * 50) {
            if (who == "Nara" && (use(2, "Roda de ervas", "") || use(2, "Emplastro", weak->name))) return;
            if (weak->hp * 100 < weak->most * 40 && use(3, "Caldo", weak->name)) return;
        }
        const bool boss = fighting == "farol-de-dentro" && rows("escolha", "lista").size() == 5;
        for (const Hero& h : all) if (h.name == who && h.energy < 5 && boss && use(3, "Café", who)) return;
        if (boss && who != "Nara" && use(3, "Lampião", "")) return;
        for (const char* skill : who == "Dalva" ? (boss ? std::initializer_list<const char*>{"Sol de bolso", "Clarão", "Fagulha"} : std::initializer_list<const char*>{"Clarão", "Labareda", "Fagulha"})
                                 : who == "Tião" ? std::initializer_list<const char*>{"Derrubada", "Machadada"} : std::initializer_list<const char*>{"Jato da mina", "Espinho"}) if (use(2, skill, "")) return;
        pick(1);
        if (open("escolha")) pick(1);
    }
    bool settle() {                                         // faz o que a tela pede, até poder andar. Falso: a história acabou
        for (int turns = 0; turns < 60000; turns++) {
            if (g->playing() == "cenas/inicio.cena.toml" && state().on("acabou") && open("conversa")) return false;
            if (open("escolha")) { fighting = g->playing() == "cenas/mina-farol.cena.toml" ? "farol-de-dentro" : "outro", choose(), wait(2); }
            else if (struck && open("luta") && !wanted.empty() && !seen) { wait(26), photo(wanted + "-golpe"), seen = true; }
            else if (open("resultado")) { if (struck) photo(wanted + "-fim"), struck = seen = false, wanted.clear();
                fights++, lost += text("resultado", "titulo") == "Derrota"; wait(20), tap("pular"), wait(40), fighting.clear(); }
            else if (open("conversa")) talk();
            else if (open("loja")) return true;
            else if (events->story.busy() || maps->going()) wait(4);
            else if (wait(3), free() || open("loja")) return true;
        }
        stop(where() + ": não acaba");
    }

    // ---- andar ----
    bool shut(const TileMap& map, Cell c) {
        for (const auto& [id, p] : g->scene().pieces) {
            if (p.text("evento.nome").empty() || id == "heroi" || p.text("evento.nome") == "inimigo" || p.text("evento.nome") == "apaga-luz" || p.text("evento.nome") == "passagem" || (!p.yes("imagem.visivel", true))) continue;
            const Value* size = p.find("evento.tamanho");
            const Vec3 here = g->scene().place(id).at;
            const auto* n = size ? size->as<Value::Numbers>() : nullptr;
            if (!n && p.text("imagem.arquivo").empty() && p.text("quadros.arquivo").empty()) continue;
            if (p.text("evento.nome") == "portao" && state().on("grupo-completo")) continue;
            const float w = n ? float((*n)[0]) / 2 : 40, top = n ? here.y - float((*n)[1]) / 2 : here.y - 44, low = n ? here.y + float((*n)[1]) / 2 : here.y;
            const float x = float(c[0]) * 64 + 32, y = float(c[1]) * 64 + 40;
            if (x + 27 > here.x - w && x - 27 < here.x + w && y + 18 > top && y - 18 < low) return true;
        }
        (void)map;
        return false;
    }
    std::vector<Cell> path(Cell to) {
        const TileMap* map = g->tilemap(maps->file());
        if (!map) stop(where() + ": sem mapa");
        const Cell from = cell();
        std::map<Cell, Cell> came{{from, from}};
        std::deque<Cell> next{from};
        while (!next.empty() && !came.contains(to)) {
            const Cell c = next.front();
            next.pop_front();
            for (const auto& [dx, dy] : {std::pair{0, -1}, {1, 0}, {0, 1}, {-1, 0}}) {
                const Cell n{c[0] + dx, c[1] + dy};
                if (came.contains(n) || !map->can_go(c[0], c[1], n[0], n[1]) || (n != to && shut(*map, n))) continue;
                came[n] = c, next.push_back(n);
            }
        }
        if (!came.contains(to)) stop(where() + ": não há caminho de " + std::to_string(from[0]) + ", " + std::to_string(from[1]) + " a " + std::to_string(to[0]) + ", " + std::to_string(to[1]));
        std::vector<Cell> list;
        for (Cell c = to; c != from; c = came[c]) list.push_back(c);
        std::reverse(list.begin(), list.end());
        return list;
    }
    bool go(int x, int y) {                                 // falso: a cena mudou no caminho
        const std::string here = where();
        const int defeats = lost;
        for (int tries = 0; tries < 400; tries++) {
            if (!settle() || where() != here || lost != defeats) return false;
            const auto steps = path({x, y});
            // Anda em reta até onde o caminho vira, e acerta o meio do azulejo.
            const Vec2 now = at();
            Cell aim = steps.empty() ? Cell{x, y} : steps.front();
            if (steps.size() > 1) { const Cell c = cell(); const int dx = steps[0][0] - c[0], dy = steps[0][1] - c[1]; for (size_t i = 1; i < steps.size() && i < 12 && steps[i][0] - aim[0] == dx && steps[i][1] - aim[1] == dy; i++) aim = steps[i]; }
            const float left = float(aim[0]) * 64 + 32 - now.x, down = float(aim[1]) * 64 + 52 - now.y;
            constexpr float Step = 5 * 64 / 60.f, Near = Step * .6f;
            const bool across = steps.empty() ? std::fabs(left) > Near : cell()[0] != aim[0] ? std::fabs(down) <= Near : std::fabs(left) > Near;
            const float by = across ? left : down;
            if (steps.empty() && std::fabs(left) <= Near && std::fabs(down) <= Near) return true;
            hold(across ? by < 0 ? "esquerda" : "direita" : by < 0 ? "cima" : "baixo", std::clamp(int(std::fabs(by) / Step + .5f), 1, 60));
            const Vec2 then = at();
            if (where() == here && free() && std::fabs(then.x - now.x) + std::fabs(then.y - now.y) < .5f) wait(2);
        }
        stop(where() + ": não chego a " + std::to_string(x) + ", " + std::to_string(y) + "; estou em " + std::to_string(at().x / 64) + ", " + std::to_string(at().y / 64));
    }
    bool fetch(int x, int y) {                              // como `go`, mas insiste depois de uma luta. Falso: a cena mudou, ou perdeu
        const std::string here = where();
        const int defeats = lost;
        while (!go(x, y)) { settle(); if (where() != here || lost != defeats) return false; }
        return true;
    }
    int tries = 0;                                          // derrotas desde que se guardou: a cada uma, ele descansa mais cedo
    bool hurt() { for (Data& h : state().heroes) if (count(h, "hp") < (12 + 5 * count(h, "level")) * (1 + .4 * tries)) return true; return false; }
    // Encosta num lugar, virado para um lado, e age.
    bool act(int x, int y, const char* side) { if (!go(x, y)) return false; hold(side, 2), tap("agir"), wait(4); return settle(); }
    void leave(int x, int y, const char* side) { const std::string here = where(); if (!go(x, y)) { if (where() != here) { settle(); return; } } for (int i = 0; i < 40 && where() == here; i++) { hold(side, 6); if (!settle()) return; } if (where() == here) stop(here + ": a saída não leva a lugar nenhum"); wait(30), settle(); }
    static int count(Data& h, const char* field) { const Data* d = h.find(field); const auto* whole = d ? std::get_if<long long>(&d->one) : nullptr; const auto* real = d ? std::get_if<double>(&d->one) : nullptr; return whole ? int(*whole) : real ? int(*real) : 0; }
    static std::string word(Data& h, const char* field) { const Data* d = h.find(field); const auto* t = d ? std::get_if<std::string>(&d->one) : nullptr; return t ? *t : ""; }
    int level() { int least = 99; for (Data& h : state().heroes) least = std::min(least, count(h, "level")); return least; }
    std::string group() {
        std::string s;
        for (Data& h : state().heroes) s += word(h, "card") + " " + std::to_string(count(h, "level")) + " (" + std::to_string(count(h, "hp")) + ")  ";
        return s + std::to_string(state().money) + " moedas, " + std::to_string(fights) + " lutas, " + std::to_string(lost) + " derrotas";
    }
};
}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) stop("uso: atelie_rpg_test DEMO LETRA.ttf CAMINHO.txt [--semente N] [--gravar PERCURSO.txt] [--conta]");
    setvbuf(stdout, nullptr, _IOLBF, 0);                    // o que já se disse aparece, mesmo se o tempo acaba
    uint64_t seed = 7;
    bool counts = false;
    for (int i = 4; i < argc; i++) { if (!strcmp(argv[i], "--semente")) seed = strtoull(argv[++i], nullptr, 10); else if (!strcmp(argv[i], "--gravar")) record = argv[++i]; else if (!strcmp(argv[i], "--conta")) counts = true; }
    char home[] = "/tmp/atelie-rpg-XXXXXX";                 // as partidas desta pessoa somem com ela
    if (!mkdtemp(home)) stop("sem pasta temporária");
    setenv("XDG_DATA_HOME", home, 1), setenv("LC_ALL", "pt_BR.UTF-8", 1), setenv("LANGUAGE", "pt_BR", 1);
    Player p(fs::absolute(argv[1]).string(), argv[2], seed);
    p.counts = counts, so_far = &p.route;
    p.follow(argv[3]);
    printf("%s\n", p.group().c_str());
    if (record) { p.flush(); if (!save_file(record, p.route.data(), p.route.size())) stop("não gravei o percurso"); }
    fs::remove_all(home);
    printf("certo\n");
    return 0;
}
