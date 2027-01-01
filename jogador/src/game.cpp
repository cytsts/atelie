// SPDX-License-Identifier: MIT
#include "atelie/game.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <utility>

#include "atelie/keyboard.h"

namespace atelie {
// O texto de um campo, sem copiar: nulo se não há, ou se está vazio.
static const std::string* words(const Piece& p, std::string_view field) { const Value* v = p.find(field); const auto* t = v ? v->as<std::string>() : nullptr; return t && !t->empty() ? t : nullptr; }

Game::Game(std::vector<std::unique_ptr<Module>> m) : parts(std::move(m)) {
    for (size_t i = 0; i < std::size(Inputs); i++) inputs[Inputs[i]], origins[i] = sources(i);
}
Game::~Game() { close(); }

void Game::trouble(const std::string& what, const ScriptPlace& where, bool fell) {
    if (std::find(troubles.begin(), troubles.end(), what) != troubles.end()) return;
    troubles.push_back(what);
    if (warns) warns(what, where, fell);
}

// ---- abrir ----
bool Game::open(const std::string& where, std::string& why) {
    if (busy("open")) { why = "há um script rodando: abra outro projeto depois que ele volta"; return false; }
    // O caminho inteiro: um relativo se juntaria de novo ao nome de cada ficha, e a conferência olharia para o lugar errado.
    const std::string before = std::exchange(folder, std::filesystem::absolute(where).lexically_normal().string());
    Flaws flaws;
    auto read = Project::load(folder, flaws);
    if (!read) for (const Flaw& f : flaws) why += (why.empty() ? "projeto.toml: " : "\nprojeto.toml: ") + f.say();
    std::optional<Cards> cards = Cards();
    if (std::error_code none; read && std::filesystem::is_directory(path("fichas"), none)) {  // com defeito, não abrem pela metade
        cards = Cards::load(path("fichas"), flaws, [this](const std::string& f) { return within(f) ? "" : "fica fora da pasta do projeto"; });
        if (!cards) for (const Flaw& f : flaws) why += (why.empty() ? "fichas/" : "\nfichas/") + f.say();
    }
    if (!read || !cards) return folder = before, false;     // o jogo que estava aberto continua
    leave();
    if (projects++ && seed == sown) seed = fresh_seed();    // ninguém pôs outra: a do jogo anterior não serve a este
    sown = seed, project = std::move(*read), dealt = std::move(cards);
    forget(), still = false, troubles.clear(), notices.clear(), next.clear(), over = false, left = 0;
    read_own();
    if (enter(first.empty() ? project.scene : first)) return true;
    for (const std::string& t : troubles) why += (why.empty() ? "" : "\n") + t;
    return false;
}
// Uma tecla ou um botão pelo nome; no eixo de uma alavanca, `+` ou `-` no fim diz o lado.
static std::optional<Source> source(std::string name) {
    const float sign = name.ends_with('+') ? 1 : name.ends_with('-') ? -1 : 0;
    if (sign != 0) name.pop_back();
    for (int k = 1; k < Keyboard::Count; k++) {
        const auto key = InputEnum(k);
        if (name != Keyboard::name(key)) continue;
        const bool axis = key >= GPAD_LX && key <= GPAD_RY, known = name.starts_with("K_") || name.starts_with("GPAD_");
        if (!known || axis != (sign != 0) || key == K_ESCAPE || key == K_F11 || key == GPAD_START) return std::nullopt;
        return axis ? Source::stick(key, sign) : Source(key);
    }
    return std::nullopt;
}
void Game::read_own() {
    for (const auto& [name, sources] : own) inputs.erase(name);
    own.clear();
    const std::string part = "acoes.";
    for (auto i = project.fields.lower_bound(part); i != project.fields.end() && i->first.starts_with(part); ++i) {
        const std::string name = i->first.substr(part.size()), at = "projeto.toml: " + i->first + ": ";
        if (inputs.contains(name)) { trouble(at + "esta ação já existe"); continue; }
        if (own.size() == MostOwn) { trouble(at + "cabem " + std::to_string(MostOwn) + " ações do projeto"); break; }
        const auto* list = i->second.as<Value::Texts>();
        std::vector<Source> from;
        for (const std::string& key : list ? *list : Value::Texts()) {
            const auto s = source(key);
            if (s) from.push_back(*s); else trouble(at + "\"" + key + "\" não serve");
        }
        if (from.empty()) trouble(at + "é a lista das teclas e dos botões dela, como [\"K_W\", \"GPAD_UP\", \"GPAD_LY+\"]");
        own.emplace_back(name, std::move(from)), inputs[name];  // sem tecla também existe: o script que pergunta por ela não para
    }
}
void Game::leave() {
    brains.clear(), bodies.clear(), offered.clear();        // os scripts usam o editor e os módulos: saem antes
    if (live) for (auto part = parts.rbegin(); part != parts.rend(); ++part) (*part)->close(*this);
    live.reset(), notices.clear();                          // o que um módulo avisou ao fechar não é da cena seguinte
}
void Game::close() {
    if (busy("close")) return;
    leave();
    while (!parts.empty()) parts.pop_back();
}
bool Game::busy(const char* what) {
    if (running) trouble(std::string(what) + ": um script está rodando, e isto só se faz depois que ele volta");
    return running;
}
bool Game::enter(const std::string& scene) {
    if (!inside(scene)) return false;
    Flaws flaws;
    auto read = Scene::load(path(scene), flaws);
    for (const Flaw& f : flaws) trouble(scene + ": " + f.say());
    if (read && !read->flat) trouble(scene + ": esta cena é 3D, e o jogador só roda as 2D"), read.reset();
    if (!read) return false;
    Cards cards = dealt ? *std::exchange(dealt, {}) : live->cards();  // o que um script mudou nelas vale na cena seguinte
    leave();
    file = scene, library = std::make_unique<Library>(folder), library->allows = [this](const std::string& f) { return within(f); };
    live = std::make_unique<Editor>(std::move(*read), library.get(), file, std::move(cards)), live->counted = 0, live->keep = 0;  // jogando, nada se guarda para desfazer
    for (const SceneField& f : scene_fields()) live->teach(f.rule);
    seen.reset(), settled.reset(), started.reset(), sprites = Sprites(), drawn.clear(), offered = functions(), asked = 0;
    for (auto& [name, i] : inputs) i.pressed = false;       // a batida foi da cena que saiu
    check(look());
    settle();
    for (const auto& part : parts) part->open(*this);
    refresh(), animate(0);
    return true;
}
// ---- o que os scripts ganham ----
std::vector<ScriptFunction> Game::functions() {
    std::vector<ScriptFunction> ours;
    const auto word = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<std::string>(); };
    const auto number = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<double>(); };
    const Rule input{"nome", "esquerda, direita, cima, baixo, pular, agir ou voltar", Rule::Text, 0, 40};
    const auto ask = [this, word](auto gives) {
        return [this, word, gives](const Arguments& with) {
            const auto i = inputs.find(word(with, "nome"));
            return i == inputs.end() ? ScriptReply{std::nullopt, "não há a ação " + word(with, "nome")} : ScriptReply{gives(still ? Input{} : i->second), ""};
        };
    };
    ours.push_back({"acao", "Diz quanto uma ação do jogador está apertada.", {input}, "de 0 a 1", ask([](const Input& i) { return Value(i.value); })});
    ours.push_back({"apertou", "Diz se a ação começou neste passo.", {input}, "sim ou não", ask([](const Input& i) { return Value(i.pressed); })});
    ours.push_back({"dedo", "Diz onde um dedo, ou o mouse apertado, está na cena. O número dele não muda até ele soltar.", {{"numero", "1 é o primeiro que encostou; 2, o segundo", Rule::Whole, 1, double(MostFingers), false}}, "{x, y}, ou nada se ele não encosta",
                    [this, number](const Arguments& with) { const auto at = finger(with.contains("numero") ? size_t(number(with, "numero")) - 1 : 0); return at ? ScriptReply{Value(Value::Numbers{double(at->x), double(at->y)}), ""} : ScriptReply{}; }});
    ours.push_back({"soltou", "Diz se o dedo, ou o botão do mouse, soltou neste passo. O que sumiu porque a janela perdeu a vez, ou porque uma tela ficou com ele, não soltou.", {{"numero", "o mesmo de dedo", Rule::Whole, 1, double(MostFingers), false}}, "sim ou não",
                    [this, number](const Arguments& with) { return ScriptReply{Value(bool(lifted[with.contains("numero") ? size_t(number(with, "numero")) - 1 : 0])), ""}; }});
    ours.push_back({"cursor", "Diz onde o mouse está na cena, também sem apertar; numa tela de dedo, onde está o primeiro dedo.", {}, "{x, y}, ou nada",
                    [this](const Arguments&) { const auto at = mouse ? std::optional(in_scene(*mouse)) : finger(0); return at ? ScriptReply{Value(Value::Numbers{double(at->x), double(at->y)}), ""} : ScriptReply{}; }});
    ours.push_back({"janela", "Diz o tamanho da janela, para quem arruma a cena de um jeito deitada e de outro em pé.", {}, "{largura, altura}, em pontos da tela",
                    [this](const Arguments&) { return ScriptReply{Value(Value::Numbers{double(spread[0]), double(spread[1])}), ""}; }});
    ours.push_back({"pontos", "Converte metros em pontos da cena, pela medida do projeto.", {{"metros", "quantos metros", Rule::Number}}, "os pontos",
                    [this, number](const Arguments& with) { return ScriptReply{Value(number(with, "metros") * double(project.points_per_metre)), ""}; }});
    ours.push_back({"solido", "Diz se há um azulejo sólido num ponto da cena.", {{"x", "em pontos", Rule::Number}, {"y", "em pontos", Rule::Number}}, "sim ou não",
                    [this, number](const Arguments& with) { return ScriptReply{Value(solid({float(number(with, "x")), float(number(with, "y"))})), ""}; }});
    ours.push_back({"abrir", "Troca de cena, no fim deste passo.", {{"cena", "o arquivo, como \"cenas/fim.cena.toml\"", Rule::Text, 1, 1000}}, "",
                    [this, word](const Arguments& with) { go(word(with, "cena")); return ScriptReply{}; }});
    ours.push_back({"fechar_jogo", "Fecha o jogo no fim deste passo, como o botão Sair de um menu.", {}, "", [this](const Arguments&) { over = true; return ScriptReply{}; }});
    for (const auto& part : parts) part->offer(*this, ours);
    auto all = script_functions(*live, [this](const std::string& line) { if (says) says(line); else printf("%s\n", line.c_str()), fflush(stdout); });
    for (ScriptFunction& f : ours) {
        f.run = [this, name = f.name, rules = f.rules, run = std::move(f.run)](const Arguments& with) {
            std::string wrong = live->check(rules, with);
            ScriptReply r = wrong.empty() ? run(with) : ScriptReply{std::nullopt, std::move(wrong)};
            if (!r.wrong.empty() && !r.wrong.starts_with(name + ": ")) r.wrong = name + ": " + r.wrong;
            return r;
        };
        all.push_back(std::move(f));
    }
    std::vector<std::string> taken;                         // a tabela de uma extensão não pode ter o nome de uma função: todo script pararia ao carregar
    for (const ScriptFunction& f : all) if (const size_t dot = f.name.find('.'); dot != f.name.npos && std::any_of(all.begin(), all.end(), [&](const ScriptFunction& o) { return f.name.compare(0, dot, o.name) == 0; })) taken.push_back(f.name.substr(0, dot));
    for (const std::string& name : taken) trouble("extensão " + name + ": o jogo já tem uma função com este nome: dê outro a ela"), std::erase_if(all, [&](const ScriptFunction& f) { return f.name.starts_with(name + "."); });
    return all;
}
void Game::as_script(const std::function<void()>& work) {
    struct Turn { bool& on; bool was; ~Turn() { on = was; } } turn{running, std::exchange(running, true)};
    work();
}
bool Game::solid(Vec2 at) const {
    const auto cell = [](float from, float to, int size) { return int(std::clamp(std::floor((to - from) / float(size)), -1e9f, 1e9f)); };
    for (const Ground& g : grounds()) if (g.map->solid(cell(g.at.x, at.x, g.map->tiles.width), cell(g.at.y, at.y, g.map->tiles.height))) return true;
    return false;
}

// ---- andar ----
const Scene& Game::look() {
    const Scene& s = live->scene();
    if (seen == live->changes()) return nested ? whole : s;
    seen = live->changes(), nested = std::any_of(s.pieces.begin(), s.pieces.end(), [](const auto& p) { return p.second.original(); });
    if (!nested) return s;
    Flaws flaws;
    whole = library->whole(s, file, flaws);
    for (const Flaw& f : flaws) trouble(file + ": " + f.say());
    return whole;
}
void Game::hold(std::string_view input, float value) {
    const auto i = inputs.find(input);
    if (i == inputs.end()) return;
    if (value > .5f && i->second.value <= .5f) i->second.pressed = true;  // fica até o próximo passo: batida mais curta que ele também vale
    i->second.value = value;
}
// No meio do passo, um script pode ter apagado a peça de outro, ou trocado o script dela: a lista de quem roda só se acerta no passo seguinte.
std::string Game::script_of(const std::string& piece) const {
    if (piece == "cena") return live->scene().self.text("script.arquivo");
    if (piece.find('/') == piece.npos) { const auto p = live->scene().pieces.find(piece); return p == live->scene().pieces.end() ? "" : p->second.text("script.arquivo"); }
    const auto p = live->piece(piece);
    return p ? p->text("script.arquivo") : "";
}
const std::vector<Source>& Game::sources(size_t input) {
    static const std::vector<Source> all[] = {
        {K_A, K_LEFTARROW, GPAD_LEFT, Source::stick(GPAD_LX, -1), Source::pull(Way::Left)},
        {K_D, K_RIGHTARROW, GPAD_RIGHT, Source::stick(GPAD_LX, 1), Source::pull(Way::Right)},
        {K_W, K_UPARROW, GPAD_UP, Source::stick(GPAD_LY, 1), Source::pull(Way::Up)},
        {K_S, K_DOWNARROW, GPAD_DOWN, Source::stick(GPAD_LY, -1), Source::pull(Way::Down)},
        {K_SPACE, GPAD_A, Source::tap()},
        {K_E, K_ENTER, GPAD_X},
        {K_BACKSPACE, GPAD_B},
    };
    static_assert(std::size(all) == std::size(Inputs));
    return all[input];
}
void Game::bind(Actions& actions) const {
    for (size_t i = 0; i < std::size(Inputs); i++) actions.bind(int(i), origins[i]);
    for (size_t i = 0; i < own.size(); i++) actions.bind(FirstOwn + int(i), own[i].second);
    for (size_t i = own.size(); i < MostOwn; i++) actions.bind(FirstOwn + int(i), {});  // as do projeto de antes
    actions.bind(Tap, {Source::tap()}), actions.bind(Pause, {K_ESCAPE, GPAD_START});
}
std::optional<Vec2> Game::finger(size_t number) const { const auto& p = points[number]; return p && !p->stale && !still ? std::optional(in_scene(p->at)) : std::nullopt; }
void Game::feed(const GameFrame& f) {
    const bool kept = f.taken || f.held || f.actions.lost;  // um módulo ficou com a entrada, ou outra janela
    if (kept) lifted = {};
    screen = f.view, mouse = kept ? std::nullopt : f.mouse;
    auto fingers = f.actions.fingers();
    for (size_t i = 0; i < points.size(); i++) {
        auto& p = points[i];
        if (!p) continue;
        const auto now = std::find_if(fingers.begin(), fingers.end(), [&](const Finger& one) { return one.id == p->id; });
        p->here = now != fingers.end();
        if (p->here) p->at = {now->x, now->y}, fingers.erase(now);
        else if (p->seen || p->stale || kept) lifted[i] = !p->stale && !kept, p.reset();    // o que nenhum passo viu ainda espera um: toque mais curto que ele também vale
    }
    for (const Finger& one : fingers) if (const auto free = std::find(points.begin(), points.end(), std::nullopt); free != points.end()) *free = Point{.id = one.id, .at = {one.x, one.y}};
    if (kept) for (auto& p : points) if (p) p->stale = true;
    for (size_t i = 0; i < std::size(Inputs); i++) feed(f, int(i), Inputs[i]);
    for (size_t i = 0; i < own.size(); i++) feed(f, FirstOwn + int(i), own[i].first);
}
void Game::feed(const GameFrame& f, int action, const std::string& name) {
    Input& in = inputs.find(name)->second;
    const float value = f.actions.value(action);
    const bool begins = f.actions.pressed(action);
    if (f.taken || f.held) { in = {.stale = value > .5f}; return; }
    if (in.stale && value > .5f && !begins) return;         // a tecla que escolheu um botão da tela não faz o personagem pular
    in.stale = false;
    if (begins) in.value = 0, hold(name, 1);                // também o toque que começou e acabou no mesmo quadro
    hold(name, value);
}
void Game::update(GameFrame& f) {
    if (busy("update")) return;
    asked = 0, swaps.clear();
    for (auto part = parts.rbegin(); part != parts.rend(); ++part) (*part)->input(*this, f);
    feed(f);
    if (const std::array<int, 2> now{screen.width, screen.height}; now[0] > 0 && now[1] > 0 && now != spread)  // minimizada, vale o tamanho de antes
        if (std::exchange(spread, now)[0]) tell("virou", {double(now[0]), double(now[1])});  // fora do passo: também com uma tela que prende
    if (const auto at = f.actions.place(Tap); at && f.actions.pressed(Tap) && !f.taken && !f.held) touch(*at, f.view);
    if (f.actions.pressed(Pause) && !f.taken) { if (answers("pausa")) tell("pausa"); else over = true; }  // quem não tem pausa fecha
    arrive();
    if (!f.held) advance(f.seconds);
}
size_t Game::hearer(const std::string& piece) {
    const auto i = brains.find(piece);
    if (i == brains.end()) return 0;
    if (i->second.file == script_of(piece)) return i->second.number;
    if (!running) brains.erase(i);
    return 0;
}
size_t Game::send(const std::string& piece, std::string_view event, const std::vector<Value>& with) {
    if (running && ++asked > MostNotices) return trouble(file + ": passou de " + std::to_string(MostNotices) + " avisos entre scripts num passo só, e os outros se perderam: dois deles se avisam sem parar?"), 0;
    size_t heard = 0;
    notices.push_back({piece, std::string(event), with, running ? nullptr : &heard});  // sem script rodando, a fila acaba antes de voltar daqui
    deliver();
    return heard;
}
void Game::deliver() {
    while (!running && !notices.empty()) {
        const Notice n = std::move(notices.front());
        notices.pop_front();
        const std::string script = script_of(n.piece);
        auto i = brains.find(n.piece);
        if (i == brains.end() || i->second.file != script) {  // nasceu, ou trocou de script, neste passo: começa agora, para não perder o aviso. O passo dele é o próximo
            if (script.empty() || n.event == Script::Step || n.event == Script::Start) continue;  // o começo é de quem o pediu: o novo tem o dele
            if (++swaps[n.piece] > MostSwaps) { trouble(file + ": " + n.piece + ": trocou de script mais de " + std::to_string(MostSwaps) + " vezes num passo só, e perdeu avisos: dois deles se trocam um pelo outro?"); continue; }
            notices.push_front(n);
            if (!begin(n.piece, script)) notices.pop_front();
            continue;
        }
        if (i->second.script->error()) continue;
        if (n.heard) *n.heard = i->second.number;
        Script& script_now = *i->second.script;
        const bool fine = act(script_now, n.piece, [&] { return script_now.send(n.event, n.with); });
        if (const auto& e = script_now.error(); !fine && e) trouble(e->say(), {e->file, e->line}, true);
    }
}
void Game::tell(std::string_view event, const std::vector<Value>& with) {
    if (running && asked > MostNotices) return;             // já se avisou que passou: com mil scripts, nem a lista deles se monta
    std::vector<std::string> ids;
    for (const auto& [id, b] : brains) ids.push_back(id);
    for (const std::string& id : ids) send(id, event, with);
}
bool Game::answers(std::string_view event) { return std::any_of(brains.begin(), brains.end(), [&](const auto& b) { return b.second.script->hears(event); }); }
// O que sumiu ou mudou de arquivo. Nada roda aqui, e por isso vale também com o jogo à espera, antes de mostrar.
void Game::settle() {
    if (settled == live->changes()) return;
    settled = live->changes();
    const Scene& view = look();
    dress(view);
    const auto script = [&](const std::string& id) {
        const auto p = view.pieces.find(id);
        return id == "cena" ? words(view.self, "script.arquivo") : p == view.pieces.end() ? nullptr : words(p->second, "script.arquivo");
    };
    std::erase_if(brains, [&](const auto& b) { const std::string* s = script(b.first); return !s || *s != b.second.file; });
}
void Game::refresh() {
    settle();
    if (started == live->changes()) return;
    started = live->changes();
    const Scene& view = look();
    std::vector<std::pair<std::string, std::string>> born;  // primeiro se junta, depois se roda: o script pode mexer na cena
    const auto look_at = [&](const std::string& id, const Piece& p) { if (const std::string* s = words(p, "script.arquivo"); s && !brains.contains(id)) born.emplace_back(id, *s); };
    look_at("cena", view.self);
    for (const auto& [id, p] : view.pieces) look_at(id, p);
    std::sort(born.begin(), born.end());                    // a mesma ordem dos passos
    for (const auto& [id, s] : born) {
        if (script_of(id) != s || brains.contains(id)) continue;  // um aviso pode tê-lo começado antes da vez dele
        if (!begin(id, s)) break;
        deliver();
    }
}
bool Game::begin(const std::string& id, const std::string& s) {
    brains.erase(id);                                       // o que ela tinha antes
    if (brains.size() >= MostScripts) return trouble(file + ": passou de " + std::to_string(MostScripts) + " peças com script, e as outras ficam sem"), false;
    Brain& b = brains[id];
    b.file = s, b.script = lua_script(offered, limits, project_files(folder)), b.number = ++births;
    b.script->debug(debugger);
    if (!act(*b.script, id, [&] { return !inside(s) || b.script->open(path(s), s); })) { const ScriptError e = *b.script->error(); trouble(e.say(), {e.file, e.line}, true); }  // ler já roda o que está fora das funções
    notices.push_front({id, Script::Start, {id}});          // antes de qualquer aviso que ele tenha pedido ao ser lido
    return true;
}
void Game::animate(float seconds) {
    std::vector<std::pair<std::string, std::string>> cues;
    settle();
    for (auto& [id, b] : bodies) {
        b.player.advance(seconds);
        for (const std::string& cue : b.player.cues) cues.emplace_back(id, cue);
    }
    for (const auto& [id, cue] : cues) send(id, "aviso", {cue});
}
void Game::step() {
    if (busy("step")) return;
    asked = 0, swaps.clear();
    for (const auto& part : parts) part->before(*this, Step);
    refresh();
    tell(Script::Step, {Step});
    for (const auto& part : parts) part->step(*this, Step);
    deliver();                                              // o que uma extensão avisou
    animate(Step);
    for (auto& [name, i] : inputs) i.pressed = false;
    for (size_t i = 0; i < points.size(); i++) {
        auto& p = points[i];
        lifted[i] = p && !p->here;                          // o toque mais curto que um passo encosta neste, e solta no outro
        if (p) { if (p->here) p->seen = true; else p.reset(); }
    }
    arrive();
}
void Game::advance(float seconds) {
    if (std::fabs(seconds - Step) < .002f) seconds = Step;  // numa tela de 60 quadros por segundo, um passo por quadro, sem soluço
    left += std::max(0.f, seconds);
    const auto waits = [this] { return over || std::any_of(parts.begin(), parts.end(), [](const auto& part) { return part->holds(); }); };
    for (int i = 0; i < MostSteps && left >= Step && !waits(); i++) left -= Step, step();
    if (left >= Step) left = 0;                             // o que não coube não fica devendo
}

// ---- mostrar ----
void Game::show(int width, int height) {
    if (!running) settle();                                 // um aviso, ou o próprio passo, pode ter mudado a cena depois do último acerto
    const Scene& view = look();
    sprites.list.clear(), arrange_layers(view), aim(view, width, height);
    for (const auto& part : parts) part->aim(*this);        // antes de pôr as imagens: dos mapas, só vai para a lista o que a câmera vê
    put(view, width, height);
    for (const auto& part : parts) part->draw(*this, width, height);
}
void Game::touch(Vec2 pixel, const GameView& screen) {
    Vec2 where;
    const Drawn* d = front(pixel, screen.width, screen.height, [&](const Drawn& one, const Sprite&, float, float) { return !one.tiles && brains.contains(one.piece); }, &where);
    if (d) send(std::string(d->piece), "toque", {double(where.x), double(where.y)});
}
}  // namespace atelie
