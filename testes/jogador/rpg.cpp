// SPDX-License-Identifier: MIT
// Joga o RPG pequeno do menu ao fim, por teclado, controle, dedo ou mouse, sem placa nem janela: conversa, entra nas casas, compra, atravessa a serra, abre os baús, luta e vence o chefe.
// Quem joga é simples: anda pelo caminho mais curto, cura quem está mal e usa o golpe mais forte que dá. Ele acha o que impede a história de chegar ao fim, e grava o percurso da demo.
//   atelie_rpg_test DEMO LETRA.ttf CAMINHO.txt [--semente N] [--gravar PERCURSO.txt] [--conta]
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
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
constexpr std::pair<const char*, InputEnum> Pad[] = {{"GPAD_LEFT", GPAD_LEFT}, {"GPAD_RIGHT", GPAD_RIGHT}, {"GPAD_UP", GPAD_UP}, {"GPAD_DOWN", GPAD_DOWN}, {"GPAD_A", GPAD_A}, {"GPAD_X", GPAD_X}, {"GPAD_START", GPAD_START}, {"GPAD_B", GPAD_B}};  // na ordem de Keys; B só volta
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
    std::vector<float> spent;                               // com --conta: quanto levou cada quadro na serra, que tem 256 por 256, sem contar a placa
    std::map<std::string, int> answers;                     // que opção se escolhe quando a pergunta é esta; sem isto, a primeira
    std::string fighting, heard;

    explicit Player(const std::string& where, const char* letters, uint64_t with) : folder(where) {
        if (!brush.open({letters})) stop("não li a letra");
        start(with);
    }
    // O caminho a fazer, um pedido por linha. Ele só diz aonde ir e o que fazer lá: andar, conversar e lutar são com o jogador.
    //   vai X Y             age X Y LADO         sai X Y LADO (até trocar de mapa)      descanso X Y LADO (volta aqui quando alguém está mal)
    //   descansa            compra N COISA       fecha (a loja)      veste QUEM|LUGAR|COISA      responde N PARTE DA PERGUNTA
    //   com teclado, controle, dedo ou mouse (daqui em diante)      pausa-na-luta, sai-da-luta (na próxima)      fecha-na-vitoria (do chefe, na primeira fala)
    //   quase-recomeca (no próximo menu: pede o jogo novo, e desiste)      depois-do-fim (abre de novo, e continua)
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
            else if (order == "com") { text(); with = rest == "controle" ? Gamepad : rest == "dedo" ? Touch : rest == "mouse" ? Pointer : Keyboard; note("com " + rest); }
            else if (order == "quase-recomeca") doubts = true;
            else if (order == "depois-do-fim") {            // continuar volta à vila, e não ao fim outra vez
                reopen(seed), wait(40);
                if (!settle() || where() != "cenas/vila.cena.toml mapas/vila.mapa.toml" || !state().on("acabou")) stop("continuar depois do fim não volta à vila: " + where());
            }
            else if (order == "pausa-na-luta") pauses = true;
            else if (order == "sai-da-luta") leaves = !quits;
            else if (order == "fecha-na-vitoria") closes = true;
            else if (order == "espera") words >> x, wait(x);
            else if (order == "continua") settle();
            else if (order == "reabrir") reopen(seed), wait(40);
            else if (order == "ate") { words >> rest >> x >> y; while (!state().on(rest)) { if (lost > 30) stop("derrotas demais"); if (!fetch(x, y)) note("lutou: " + group()); } }
            else if (order == "fim") { words >> x >> y >> rest, fetch(x, y); if (act(x, y, rest.c_str())) stop("a história não acabou"); }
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
    enum { Keyboard, Gamepad, Touch, Pointer } with = Keyboard;  // com que se joga agora
    std::vector<Finger> fingers;
    std::optional<Vec2> pointer;
    int width = 1280, height = 720;
    void frame(int times, std::vector<InputEnum> keys = {}) {
        for (int i = 0; i < times; i++) {
            Moment m;
            m.seconds = .016666668f, m.width = width, m.height = height, m.held = keys, m.fingers = fingers, m.cursor = pointer, m.mm = 3.7795277f;
            actions.read(m), frames++;
            GameFrame f{actions, {m.width, m.height, {}, m.mm, &brush}, m.seconds, actions.cursor};
            const auto before = std::chrono::steady_clock::now();
            g->update(f);
            if (counts && open("luta") && text("luta", "aviso") != heard && fighting == "farol-de-dentro") heard = text("luta", "aviso"), printf("    %s\n", heard.c_str());
            g->show(width, height);                         // a câmera anda ao mostrar, e é por ela que o toque acha a peça
            if (counts && where().ends_with("serra.mapa.toml") && !open("luta") && !open("escolha")) spent.push_back(std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - before).count());
            if (frames > Most) stop(where() + ": já são três horas de jogo; estou em " + std::to_string(at().x / 64) + ", " + std::to_string(at().y / 64) + ", " + group());
            if (!g->troubles.empty()) stop(where() + ": " + g->troubles.front());
        }
    }
    void flush() { if (waited) route += "espera " + std::to_string(waited) + "\n", waited = 0; }
    void wait(int times) { frame(times), waited += times; }
    static InputEnum key(const std::string& name) { for (const auto& [n, k] : Keys) if (name == n) return k; stop("não há a tecla " + name); }
    static size_t place_of(const std::string& name) { for (size_t i = 0; i < std::size(Keys); i++) if (name == Keys[i].first) return i; stop("não há a tecla " + name); }
    void tap(const std::string& name) {
        flush();
        if (with == Gamepad) {
            const auto& [pad, button] = Pad[name == "pausa" && open("escolha") && read("escolha", "voltar", "visivel") == Value(true) ? 7 : place_of(name)];
            route += std::string("botao ") + pad + "\n", frame(Tap, {button}), frame(Tap);
        } else route += "aperta " + name + "\n", frame(Tap, {key(name)}), frame(Tap);
    }
    // Um lugar da tela como o percurso o escreve: do meio, na medida de 1280 por 720.
    std::string spell(Vec2 p) const { const float small = float(std::min(width, height)) / 720; char s[64]; snprintf(s, sizeof s, "%g %g", double(640 + (p.x - float(width) / 2) / small), double(360 + (p.y - float(height) / 2) / small)); return s; }
    void press(Vec2 p) {                                    // o dedo, ou o mouse, ali
        p = {std::round(p.x), std::round(p.y)}, flush();
        if (with == Pointer) {
            route += "clica " + spell(p) + "\n", pointer = p, frame(1), fingers = {{-1, p.x, p.y}}, frame(Tap), fingers = {}, frame(Tap), pointer.reset();
        } else route += "toca " + spell(p) + "\n", fingers = {{1, p.x, p.y}}, frame(Tap), fingers = {}, frame(Tap);
    }
    bool pointing() const { return with == Touch || with == Pointer; }
    // Onde está isto na tela da frente: o meio, a linha de uma lista ou uma aba. Falso: não aparece.
    bool touch(const char* screen, const std::string& id, int row = 0, const std::string& tab = "") {
        screens->screens.arrange();
        for (const auto& s : screens->screens.shown()) if (s.name == screen) if (const auto* p = s.find(id)) {
            const float k = screens->screens.space.scale;
            Vec2 at{(p->seen.x + p->seen.w / 2) * k, (p->seen.y + p->seen.h / 2) * k};
            if (row) { const auto r = s.rolled.find(id); at = {(p->view.x + p->view.w / 2) * k, (p->view.y + p->row * (float(row) - .5f) - (r == s.rolled.end() ? 0 : r->second)) * k}; if (at.y > (p->view.y + p->view.h) * k || at.y < p->view.y * k) return false; }
            for (const auto& [name, area] : p->tabs) if (name == tab) at = {(area.x + area.w / 2) * k, (area.y + area.h / 2) * k};
            if (p->seen.w <= 0 || p->seen.h <= 0) return false;
            return press(at), true;
        }
        return false;
    }
    void hold(const std::string& name, int times) {
        flush();
        const size_t n = place_of(name);
        if (pointing() && n < 4) {                          // arrasta o dedo para aquele lado, e o deixa lá
            const Vec2 from{std::round(float(width) * .3f), std::round(float(height) * .6f)};
            const float far = std::round(float(std::min(width, height)) * .25f);
            const Vec2 to{from.x + (n == 0 ? -far : n == 1 ? far : 0), from.y + (n == 2 ? -far : n == 3 ? far : 0)};
            route += "arrasta " + spell(from) + " " + spell(to) + " " + std::to_string(times) + "\n";
            fingers = {{1, from.x, from.y}}, frame(1), fingers = {{1, to.x, to.y}}, frame(times), fingers = {}, frame(Tap);
            return;
        }
        const std::string said = with == Gamepad ? Pad[n].first : name;
        route += "segura " + said + "\nespera " + std::to_string(times) + "\nsolta " + said + "\n", frame(times, {with == Gamepad ? Pad[n].second : key(name)});
    }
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
            if (!s && i < 3 && screens->screens.grabs()) { tap("baixo"); continue; }  // depois do dedo ou do mouse, a primeira seta só mostra onde o foco está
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
    void pick(int row) {
        if (const bool fight = open("escolha"); pointing() && touch(fight ? "escolha" : "conversa", fight ? "lista" : "opcoes", row)) return;
        if (!seek(open("escolha") ? "lista" : "opcoes", row)) stop(where() + ": não alcanço a linha " + std::to_string(row) + " de " + screens->screens.holder());
        tap("pular");
    }
    void buy(const std::string& what, int many = 1) {
        const auto all = rows("loja", "compra");
        for (size_t i = 0; i < all.size(); i++) if (all[i].find(what) != std::string::npos) {
            const long long before = state().money;
            for (int k = 0; k <= many; k++) if (!pointing() || !touch("loja", "compra", int(i) + 1)) {  // a primeira só mostra o que é
                if (!seek("compra", int(i) + 1)) stop("a loja não deixa chegar a " + what);
                tap("pular");
            }
            if (counts) printf("             comprou %s: %lld moedas\n", what.c_str(), before - state().money);
            return;
        }
        stop("a loja não tem " + what);
    }
    void shut_shop() { if (pointing() && touch("loja", "sair")) return wait(4); if (!seek("sair")) stop("não chego ao botão de sair da loja"); tap("pular"), wait(4); }
    // No menu do grupo, veste o que se comprou ou achou: a linha de quem, e a do que.
    void wear(const std::string& who, const std::string& place, const std::string& what) {
        if (!pointing() || !touch("andar", "grupo")) tap("pausa");
        wait(4);
        if (!open("grupo")) stop("o menu do grupo não abriu");
        if (pointing()) touch("grupo", "partes", 0, "vestir"), wait(2);
        for (int i = 0; i < 6 && read("grupo", "partes", "escolhida") != Value("vestir"); i++) { if (!seek("partes")) stop("não chego às abas"); tap("direita"); }
        for (const std::string& part : {who + ", " + place, what}) {
            const auto all = rows("grupo", "roupas");
            size_t i = 0;
            while (i < all.size() && !all[i].starts_with(part)) i++;
            if (i == all.size()) stop("no menu do grupo não há " + part);
            if (part == what) photo("vestir");
            if (pointing() && touch("grupo", "roupas", int(i) + 1)) { wait(2); continue; }
            if (!seek("roupas", int(i) + 1)) stop("no menu do grupo não chego a " + part);
            tap("pular"), wait(2);
        }
        if (!pointing() || !touch("grupo", "fechar")) tap("pausa");
        wait(4);
        if (open("grupo")) stop("o menu do grupo não fechou");
    }
    void talk() {
        if (read("conversa", "opcoes", "visivel") == Value(true)) {
            const std::string said = text("conversa", "texto");
            int row = 1;
            for (const auto& [part, answer] : answers) if (said.find(part) != said.npos) row = answer;
            if (doubts && said.find("Cinzal dorme") != said.npos) doubts = false, row = 2;
            wait(20), pick(row), wait(4);
        } else if (g->playing() == "cenas/fim.cena.toml") wait(50), photo("fim"), tap("pular"), wait(2);  // fica a da última fala
        else if (pointing()) press({float(width) / 2, float(height) * .4f}), wait(2);
        else tap("pular"), wait(2);
    }
    // Na luta, pausa e volta: nada do jogo pode ter andado. Com `leaves`, sai dela pelo menu e continua de onde guardou.
    bool doubts = false, pauses = false, leaves = false, closes = false;
    int quits = 0;                                          // quem sai no meio da luta também volta ao que guardou, mas não perdeu
    void pause(const char* screen) {
        wait(2);                                            // tecla apertada no quadro em que a tela abre não conta: ela precisa soltar antes
        const std::string before = text(screen, "pergunta") + text(screen, "ganhos") + text(screen, "aviso");
        if (!pointing() || !touch(screen, "pausar")) tap("pausa");
        wait(2);
        if (!open("pausa")) stop(where() + ": a pausa não abriu sobre " + screen + ", e quem prende é " + screens->screens.holder() + ", com a lista em " + text(screen, "pergunta") + ", volta " + (read(screen, "tela", "volta").as<std::string>() ? *read(screen, "tela", "volta").as<std::string>() : "?"));
        const auto button = [&](const char* id) { if (pointing() && touch("pausa", id)) return; if (!seek(id)) stop(std::string("na pausa, não chego a ") + id); tap("pular"); };
        if (leaves) { leaves = false, button("sair"), wait(40), lost++, quits++, struck = seen = false; return; }
        button("opcoes"), wait(3);
        if (!open("opcoes")) stop("da pausa, as Opções não abriram");
        tap("pausa"), wait(3);
        if (open("opcoes") || !open("pausa")) stop("das Opções não se volta à pausa");
        photo("pausa"), button("seguir"), wait(2);
        if (open("pausa") || !open(screen) || text(screen, "pergunta") + text(screen, "ganhos") + text(screen, "aviso") != before) stop(where() + ": a pausa mexeu na luta, em " + screen);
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
        if (open("escolha")) { const int whom = target.empty() ? 1 : row_of(target); pick(std::max(whom, 1)); }
        return true;
    }
    bool struck = false, seen = false;
    std::string wanted;                                     // a foto pedida da próxima luta: a escolha, um golpe e o resultado
    std::function<void()> peek, acted, ended;               // quem quer olhar o palco: na vez de escolher, logo depois do golpe e no resultado
    void choose() {
        if (peek) peek();
        if (pauses || leaves) { const bool left = leaves; pause("escolha"); if (left) return; }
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
        bool roots = false;                                 // o que é de raiz teme a brasa
        for (const auto& [id, p] : g->scene().pieces) roots |= p.name.starts_with("Toco andante");
        if (who == "Dalva" && roots && use(2, "Labareda", "")) return;
        for (const char* skill : who == "Dalva" ? (boss ? std::initializer_list<const char*>{"Sol de bolso", "Clarão", "Fagulha"} : std::initializer_list<const char*>{"Clarão", "Labareda", "Fagulha"})
                                 : who == "Tião" ? std::initializer_list<const char*>{"Derrubada", "Machadada"} : std::initializer_list<const char*>{"Jato da mina", "Espinho"}) if (use(2, skill, "")) return;
        pick(1);
        if (open("escolha")) pick(1);
    }
    bool settle() {                                         // faz o que a tela pede, até poder andar. Falso: a história acabou
        for (int turns = 0; turns < 60000; turns++) {
            if (g->playing() == "cenas/inicio.cena.toml" && state().on("acabou") && open("conversa")) return false;
            if (open("escolha")) { fighting = g->playing() == "cenas/mina-farol.cena.toml" ? "farol-de-dentro" : "outro", choose(), wait(2); if (acted) acted(); }
            else if (pauses && open("luta") && wanted.empty()) { wait(10); if (open("luta")) tap("pausa"), wait(1); if (open("pausa")) { tap("pausa"), wait(1); if (open("pausa")) stop("a pausa não fecha com a mesma tecla"); } wait(4); }
            else if (struck && open("luta") && !wanted.empty() && !seen) { wait(26), photo(wanted + "-golpe"), seen = true; }
            else if (open("resultado")) { if (struck) photo(wanted + "-fim"), struck = seen = false, wanted.clear();
                fights++, lost += text("resultado", "titulo") == "Derrota"; wait(20);
                if (pauses) pause("resultado"), pauses = false;
                if (ended) ended();
                if (!pointing() || !touch("resultado", "seguir")) tap("pular");
                wait(40), fighting.clear(); }
            else if (closes && state().on("farol-aceso") && open("conversa")) {  // a vitória já está guardada: abre de novo, e não se luta outra vez
                const int had = fights;
                closes = false, reopen(seed), wait(40), settle();
                if (!state().on("viu-a-manha") || fights != had) stop("fechou depois do chefe, e a vitória não estava guardada");
                return true;
            }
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
    bool act(int x, int y, const char* side) {
        if (!go(x, y)) return false;
        hold(side, 2);
        if (pointing()) {                                   // toca no que está na frente
            const size_t n = place_of(side);
            const Vec2 here = at();
            Vec2 spot = here;
            float near = 200;
            for (const auto& [id, p] : g->scene().pieces) {
                if (id == "heroi" || p.text("evento.nome").empty() || (p.text("imagem.arquivo").empty() && p.text("quadros.arquivo").empty()) || !p.yes("imagem.visivel", true)) continue;
                const Vec3 foot = g->scene().place(id).at;
                const float dx = foot.x - here.x, dy = foot.y - here.y, far = std::hypot(dx, dy);
                if (far < near && (n == 0 ? dx < 0 : n == 1 ? dx > 0 : n == 2 ? dy < 0 : dy > 0)) near = far, spot = {foot.x, foot.y - 24};
            }
            if (near == 200) stop(where() + ": nada que se veja para tocar em " + std::to_string(x) + ", " + std::to_string(y) + ", " + side);
            const Vec2 corner = g->camera.to_scene({0, 0}, {}, width, height), end = g->camera.to_scene({float(width), float(height)}, {}, width, height);
            press({(spot.x - corner.x) / (end.x - corner.x) * float(width), (spot.y - corner.y) / (end.y - corner.y) * float(height)});
            if (wait(4), !events->story.busy()) stop(where() + ": tocar em " + std::to_string(x) + ", " + std::to_string(y) + ", " + side + " não faz nada");
        } else tap("agir"), wait(4);
        return settle();
    }
    void leave(int x, int y, const char* side) { const std::string here = where(); if (!go(x, y)) { if (where() != here) { settle(); return; } } for (int i = 0; i < 40 && where() == here; i++) { hold(side, 6); if (!settle()) return; } if (where() == here) stop(here + ": a saída não leva a lugar nenhum"); wait(30), settle(); }
    static int count(Data& h, const char* field) { const Data* d = h.find(field); const auto* whole = d ? std::get_if<long long>(&d->one) : nullptr; const auto* real = d ? std::get_if<double>(&d->one) : nullptr; return whole ? int(*whole) : real ? int(*real) : 0; }
    static std::string word(Data& h, const char* field) { const Data* d = h.find(field); const auto* t = d ? std::get_if<std::string>(&d->one) : nullptr; return t ? *t : ""; }
    int level() { int least = 99; for (Data& h : state().heroes) least = std::min(least, count(h, "level")); return least; }
    std::string group() {
        std::string s;
        for (Data& h : state().heroes) s += word(h, "card") + " " + std::to_string(count(h, "level")) + " (" + std::to_string(count(h, "hp")) + ")  ";
        return s + std::to_string(state().money) + " moedas, " + std::to_string(fights) + " lutas, " + std::to_string(lost - quits) + " derrotas";
    }
};
// As receitas do README, como alguém as seguiria: cada trecho vai para o fim do arquivo que o comentário de cima diz. Depois, luta-se com o que elas criam.
void follow_recipes(const fs::path& demo, const char* letters, const fs::path& place) {
    const auto read = [](const fs::path& f) { std::ifstream in(f); return std::string(std::istreambuf_iterator<char>(in), {}); };
    const auto add = [](const fs::path& f, const std::string& s) { std::ofstream(f, std::ios::app) << s; };
    fs::copy(demo, place, fs::copy_options::recursive);
    std::istringstream readme(read(demo / "README.md"));
    std::string target;
    int parts = 0;
    bool inside = false;
    for (std::string line; std::getline(readme, line);) {
        if (line.starts_with("```")) { inside = line == "```toml", target.clear(); continue; }
        if (!inside) continue;
        if (line.starts_with("# ") && line.ends_with(".toml")) {
            target = line.substr(2), parts++, line.clear();
            if (!fs::exists(place / target)) stop("o README manda mexer em " + target + ", que não há");
        }
        if (!target.empty()) add(place / target, line + "\n");
    }
    if (parts < 12) stop("só achei " + std::to_string(parts) + " trechos de receita no README");
    const std::string five = R"("bode-da-mina", "bode-da-mina", "bode-da-mina", "rato-de-sal", "bode-da-mina")";
    add(place / "fichas/ajuste.fichas.toml", "\ninimigos_ate = 8\n");
    add(place / "fichas/grupo.fichas.toml", "\n[muitos]\nnome = \"Muitos\"\ninimigos = [" + five + "]\nnivel = 2\n\n[oito]\nnome = \"Oito\"\ninimigos = [" + five + R"(, "rato-de-sal", "rato-de-sal", "rato-de-sal"])" + "\nnivel = 2\n");
    std::ofstream(place / "eventos/acorda.evento.toml") << R"([evento]
formato = 1

[pagina.luta]
gatilho = "sozinho"
sem_chave = "acordou"
faz = '''
entra "tiao"
entra "nara"
dar "canja"
batalha "bodes"
derrota
  esperar 0
fim
cura
batalha "muitos"
derrota
  esperar 0
fim
cura
batalha "oito"
derrota
  esperar 0
fim
cura
ligar "acordou"
'''
)";
    Player p(place.string(), letters, 7);
    std::string drawn;
    p.peek = [&] {                                          // o que há no palco quando se vai escolher
        int goats = 0, rats = 0;
        for (const auto& [id, piece] : p.g->scene().pieces) {
            const std::string name = piece.name, shape = piece.text("quadros.toca");
            goats += name.starts_with("Bode da mina ") && shape == "limo-de-poco", rats += name.starts_with("Rato de sal") && shape == "rato-de-sal";
        }
        drawn += std::to_string(goats) + "+" + std::to_string(rats) + " ";
    };
    p.wait(40);
    if (!p.settle() || p.fights != 3) stop("as receitas não deram três lutas inteiras: " + std::to_string(p.fights));
    for (const char* right : {"2+0 ", "4+1 ", "4+4 "}) if (drawn.find(right) == drawn.npos) stop("faltou no palco " + std::string(right) + "(bodes e ratos); apareceu " + drawn);
    printf("as receitas do README: %d trechos, e três lutas\n", parts);
}
// A janela muda de forma com cada tela que prende aberta, e no meio de um golpe: todos têm de ficar onde estariam se a luta tivesse nascido nessa forma.
void turn_around(const fs::path& game, const char* letters, const std::string& foes) {
    {
        std::ifstream in(game / "eventos/acorda.evento.toml");
        std::string all(std::istreambuf_iterator<char>(in), {});
        std::ofstream(game / "eventos/acorda.evento.toml") << all.substr(0, all.find("batalha ")) + "batalha \"" + foes + "\"\nderrota\n  esperar 0\nfim\nligar \"acordou\"\n'''\n";
    }
    const auto shape = [](Player& p, bool tall) { p.width = tall ? 480 : 1280, p.height = tall ? 800 : 720; };
    const auto places = [](Player& p) {                     // tudo o que há no palco, e a câmera
        std::string said, stage;
        for (const auto& [id, piece] : p.g->scene().pieces) if (piece.name == "O palco da luta") stage = id;
        for (const auto& [id, piece] : p.g->scene().pieces) if (id == "camera" || (piece.parent == stage && piece.name != "Número")) {
            const Vec3 at = p.g->scene().place(id).at;
            char line[200];
            snprintf(line, sizeof line, "%s %.1f,%.1f ordem %g\n", piece.name.c_str(), double(at.x), double(at.y), piece.number("imagem.ordem"));
            said += line;
            if (id == "camera") said += std::to_string(piece.number("camera.altura")) + " " + std::to_string(piece.number("camera.largura")) + "\n";
        }
        return said;
    };
    std::vector<std::string> right[2];                      // deitada e em pé, sem virar: uma por vez de escolher, e a do resultado
    for (int tall = 0; tall < 2; tall++) {
        Player p(game.string(), letters, 7);
        shape(p, tall), p.peek = p.ended = [&] { right[tall].push_back(places(p)); }, p.wait(40);
        if (!p.settle() || p.fights != 1 || right[tall].size() < 2) stop("a luta contra " + foes + " não foi inteira");
    }
    if (right[0].size() != right[1].size() || right[0][0] == right[1][0]) stop("deitada e em pé, a luta contra " + foes + " não é a mesma, ou o palco não muda");
    int turned = 0;
    for (int first = 0; first < 2; first++) {
        Player p(game.string(), letters, 7);
        bool tall = first;
        size_t at = 0;
        const auto turn = [&](const char* when) {
            shape(p, tall = !tall), p.wait(1), turned++;
            if (const std::string now = places(p); now != right[tall][at]) stop("virou " + std::string(when) + ", contra " + foes + (tall ? ", e ficou em pé" : ", e ficou deitada") + ". Está assim:\n" + now + "e devia estar:\n" + right[tall][at]);
        };
        const auto look = [&](const char* when) {
            if (places(p) != right[tall][at]) stop("virada no golpe de antes, " + std::string(when) + " achou gente fora do lugar:\n" + places(p) + "e devia estar:\n" + right[tall][at]);
            turn(when), turn(when), p.tap("pausa");
            if (!p.open("pausa")) stop("a pausa não abriu");
            turn("na pausa"), turn("na pausa"), turn("na pausa"), p.tap("pausa");
            if (p.open("pausa")) stop("a pausa não fechou");
        };
        shape(p, tall), p.peek = [&] { look("na vez de escolher"), at++; }, p.ended = [&] { look("no resultado"); };
        p.acted = [&] { if (p.wait(5), p.open("luta")) p.tap("pausa"), shape(p, tall = !tall), p.wait(1), p.tap("pausa"), turned++; };
        p.wait(40);
        if (!p.settle() || p.fights != 1 || at + 1 != right[0].size()) stop("virando, a luta contra " + foes + " não chegou ao fim");
    }
    printf("virou %d vezes contra %s, e todos no lugar\n", turned, foes.c_str());
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) stop("uso: atelie_rpg_test DEMO LETRA.ttf CAMINHO.txt [--semente N] [--gravar PERCURSO.txt] [--conta] [--em-pe]");
    setvbuf(stdout, nullptr, _IOLBF, 0);                    // o que já se disse aparece, mesmo se o tempo acaba
    uint64_t seed = 7;
    bool counts = false, p_tall = false;
    for (int i = 4; i < argc; i++) { if (!strcmp(argv[i], "--semente")) seed = strtoull(argv[++i], nullptr, 10); else if (!strcmp(argv[i], "--gravar")) record = argv[++i]; else if (!strcmp(argv[i], "--conta")) counts = true; else if (!strcmp(argv[i], "--em-pe")) p_tall = true; }
    char home[] = "/tmp/atelie-rpg-XXXXXX";                 // as partidas desta pessoa somem com ela
    if (!mkdtemp(home)) stop("sem pasta temporária");
    setenv("XDG_DATA_HOME", home, 1), setenv("LC_ALL", "pt_BR.UTF-8", 1), setenv("LANGUAGE", "pt_BR", 1);
    Player p(fs::absolute(argv[1]).string(), argv[2], seed);
    if (p_tall) p.width = 480, p.height = 800;
    p.counts = counts, so_far = &p.route;
    p.follow(argv[3]);
    printf("%s\n", p.group().c_str());
    if (auto& s = p.spent; !s.empty()) std::sort(s.begin(), s.end()), printf("na serra, %zu quadros: %.2f ms no meio, %.2f ms em 99 de 100, %.1f ms o pior; cabem 16,7\n", s.size(), double(s[s.size() / 2]), double(s[s.size() * 99 / 100]), double(s.back()));
    if (record) { p.flush(); if (!save_file(record, p.route.data(), p.route.size())) stop("não gravei o percurso"); }
    if (!record && !counts) {
        setenv("XDG_DATA_HOME", (fs::path(home) / "outra").c_str(), 1);
        const fs::path game = fs::path(home) / "jogo";
        follow_recipes(fs::absolute(argv[1]), argv[2], game);
        for (const char* foes : {"bodes", "oito"}) fs::remove_all(fs::path(home) / "outra"), turn_around(game, argv[2], foes);
    }
    fs::remove_all(home);
    printf("certo\n");
    return 0;
}
