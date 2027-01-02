// SPDX-License-Identifier: MIT
#include "atelie/editor_window.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <utility>

#include "atelie/dock_view.h"
#include "atelie/gpu.h"
#include "atelie/model.h"
#include "atelie/project.h"
#include "atelie/save.h"

namespace atelie {
// Peças e propriedades dos lados, a vista no meio com o mapa e as fichas atrás dela, e embaixo o que se consulta de vez em quando.
static const char* const Usual = "atelie-paineis 1\nlado 0.18\n  abas 0 pecas\n  pilha 0.74\n    lado 0.77\n      abas 0 vista mapa fichas eventos depurar\n      abas 0 propriedades\n    abas 0 arquivos conversa registro testes exportar\n";
static const char* const CardsPanel = "fichas";
static const char* const EventsPanel = "eventos";
static const char* const LogName = "registro";
static const char* const TestsName = "testes";
static const char* const DebugName = "depurar";
static const char* const PackageName = "exportar";
static const char* const Locked = "Jogando: pare com F5 para editar ou gravar.";
static const Color AxisColor[3] = {hex(0xE2574C), hex(0x7CC04B), hex(0x4C93E2)};  // x, y e z, como em todo programa de 3D

// Sem cena dita, o editor abre com três paredes de 4 m e um piso, que se encaixam: dá para experimentar antes de ter um projeto.
static Scene starter() {
    Scene s;
    s.self.name = "Cena de exemplo";
    Piece wall;
    wall.fields = {{"colisao.medida", Vec3{4, .25f, 3}}, {"encaixe.leste", Value::Numbers{2, 0, 0, 1, 0, 0}}, {"encaixe.oeste", Value::Numbers{-2, 0, 0, -1, 0, 0}}};
    const auto put = [&](const char* id, const char* name, Vec3 at, float turn) {
        Piece p = wall;
        p.name = name, p.fields.insert_or_assign("lugar.em", at);
        if (turn != 0) p.fields.insert_or_assign("lugar.giro", Vec3{0, 0, turn});
        s.pieces[id] = std::move(p);
    };
    put("parede-1", "Parede do fundo", {0, 2, 1.5f}, 0), put("parede-2", "Parede solta", {6.5f, 1, 1.5f}, 0), put("parede-3", "Parede de lado", {-5, -1.5f, 1.5f}, 90);
    Piece floor;
    floor.name = "Piso", floor.fields = {{"colisao.medida", Vec3{4, 4, .25f}}, {"lugar.em", Vec3{0, -.5f, .125f}}};
    s.pieces["piso"] = std::move(floor);
    return s;
}

// O que não pôde ser gravado ao fechar. O segundo nome, e os outros, é para quando o arquivo de antes não abre: por cima dele não se grava.
static std::filesystem::path leftover_file(const std::filesystem::path& folder, int n) { return folder / (n < 2 ? "eventos-sem-gravar.txt" : "eventos-sem-gravar-" + std::to_string(n) + ".txt"); }
constexpr int MostLeftovers = 99;
EditorWindow::EditorWindow() : dock({{"pecas", "Peças"}, {"vista", "Vista"}, {"mapa", "Mapa"}, {"propriedades", "Propriedades"}, {"arquivos", "Arquivos"}, {"conversa", "Conversa"}, {CardsPanel, "Fichas"}, {EventsPanel, "Eventos"}, {LogName, "Registro"}, {TestsName, "Testes"}, {DebugName, "Depurar"}, {PackageName, "Exportar"}}, Usual), arrange(std::make_unique<Arrange>(starter())), cards(std::make_unique<CardTable>(arrange->commands())), desks(list_desks()), focus(names(desks)) { wire_files(); }

bool EditorWindow::load(const std::filesystem::path& asked, std::string& why) {
    Flaws flaws;
    std::error_code none;
    std::filesystem::path to = asked, home, hold = cards_folder;
    if (std::filesystem::is_directory(to, none)) {
        const auto game = Project::load(to.string(), flaws);
        if (!game) return why = to.string() + ": " + flaws.at(0).say(), false;
        to = (to / game->scene).lexically_normal();
    }
    if (!to.empty()) home = project_root(to);
    const bool whole = std::filesystem::is_regular_file(home / "projeto.toml", none) && !home.empty();
    if (!project.empty() && home != project) hold.clear();  // as fichas do projeto de antes
    if (whole && hold.empty()) hold = home / "fichas";      // o projeto que ainda não as tem ganha a pasta com a primeira
    std::optional<Cards> held = Cards{};
    if (!hold.empty() && (!whole || std::filesystem::is_directory(hold, none))) {  // fichas com defeito não abrem pela metade: a pessoa conserta o arquivo, com a linha na mão
        held = Cards::load(hold.string(), flaws);
        for (const Flaw& flaw : flaws) fprintf(stderr, "%s/%s\n", hold.string().c_str(), flaw.say().c_str());
        if (!held) return why = "As fichas de " + hold.string() + " têm defeito: " + flaws.at(0).say(), false;
    }
    std::optional<Scene> scene = starter();
    if (!to.empty() && !(scene = Scene::load(to.string(), flaws))) return why = to.string() + ": " + flaws[0].say(), false;

    // Daqui em diante, nada mais falha.
    keep_events(), events.reset(), flat.desk.reset(), cards.reset();
    if (!map.project().empty() && map.project() != home) map.forget();
    change_project(whole ? home : std::filesystem::path());
    scene_path = to, project = home, cards_folder = hold, scene_text = scene->write();
    const std::string root = project.string(), file = to.empty() ? "" : to.lexically_relative(project).generic_string();
    if (to.empty()) arrange = std::make_unique<Arrange>(std::move(*scene), "", "", Arrange::Read(), std::move(*held));
    else {
        arrange = std::make_unique<Arrange>(std::move(*scene), root, file, [root](const std::string& name, std::string& reason) { return load_mesh(root + "/" + name, reason); }, std::move(*held));
        arrange->look_at();                                 // a cena pode estar longe da origem
        if (arrange->scene().flat) flat.start(*arrange, root, file);
    }
    cards = std::make_unique<CardTable>(arrange->commands()), cards_kept = 0;
    if (!to.empty()) {
        events = std::make_unique<EventPanel>(arrange->commands(), root, file);
        events->choose_piece = [this](const std::string& id) { arrange->choose(id); };
        events->run_scene = [this](const std::vector<std::string>& lines) { return arrange->run(lines); };
        events->save_scene = [this] { save(); };
    }
    files.desk.show(!project.empty() ? project : map.path.empty() ? project : project_root(map.path));
    return true;
}
bool EditorWindow::open() {
    if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
    if (std::string why; !load(scene_path, why)) return fail(why);
    if (events) {
        std::string found;
        std::error_code none;
        for (int n = 1; n <= MostLeftovers && !folder.empty(); n++) if (const auto file = leftover_file(folder, n); std::filesystem::exists(std::filesystem::symlink_status(file, none))) found += (found.empty() ? "" : " e ") + file.string();
        if (!found.empty()) events->refused = true, events->message = "Da outra vez, algo não pôde ser gravado ao fechar. Está em " + found + ": apague depois de olhar";
    }
    on_gpu.open(renderer, brush), view.open(renderer, queue), flat.open(renderer, queue);
    tests.desk.program = find_program(program_folder(), "testar");
    link_desks();
    map.saved = [this] { if (flat.desk) flat.desk->stage.forget_maps(); };  // a vista mostra o mapa como ficou
    if (std::string why; !map.open(renderer, queue, why)) return fail(why);
    actions.bind(Choose, {Source::tap()}), actions.bind(Cancel, {K_ESCAPE}), actions.bind(Fullscreen, {K_F11});
    actions.quick_tap = 3600;                               // com o mouse, um clique demorado ainda é um clique
    if (std::string unread; !folder.empty()) writer.command = read_safely((folder / "editor-de-texto.txt").string(), unread).value_or("");
    if (!folder.empty()) dock.load(folder);                 // sem arquivo, ou com um que não se entende, fica a arrumação padrão
    if (!map.path.empty()) dock.select("mapa"), focus.give("mapa");  // o mapa que se pediu vem para a frente; e o que ficou à frente da outra vez não tapa a cena
    else if (!scene_path.empty() && in_front("mapa") && dock.pane("mapa") == dock.pane("vista")) dock.select("vista");
    return true;
}
// Fechar não pergunta: o que se escrevia vale e, se algo não pôde ir para o disco, fica inteiro num arquivo ao lado da arrumação, e a próxima vez avisa.
void EditorWindow::keep_events() {
    if (!events) return;
    events->keep(true);
    const std::string left = events->leftover();
    if (left.empty()) return;
    fprintf(stderr, "Dos eventos, isto não pôde ser gravado:\n%s", left.c_str());
    if (folder.empty()) return;
    for (int n = 1; n <= MostLeftovers; n++) {
        const std::filesystem::path file = leftover_file(folder, n);
        std::error_code none;
        std::string why;
        const bool there = std::filesystem::exists(std::filesystem::symlink_status(file, none));
        const auto before = there ? read_safely(file.string(), why) : std::string();
        if (before && write_safely(file.string(), *before + "######## do projeto em " + project.string() + "\n" + left)) return;
    }
    fprintf(stderr, "Nem guardado em %s.\n", folder.string().c_str());
}
void EditorWindow::close() { maker.reset(), debug.desk.detach(), outside.reset(), tests.desk.stop(), package.desk.stop(), keep_events(), play.reset(), map.close(), flat.close(), view.close(), on_gpu.close(); }
void EditorWindow::add_shaders() { on_gpu.add_shaders(), view.add_shaders(), flat.add_shaders(), map.add_shaders(); }
void EditorWindow::remove_shaders() { map.remove_shaders(), flat.remove_shaders(), view.remove_shaders(), on_gpu.remove_shaders(); }
void EditorWindow::add_targets(int w, int h) { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "janela do editor"), view.add_targets(w, h), brush.begin(w, h); }
void EditorWindow::remove_targets() { view.remove_targets(), release(renderer, image); }
void EditorWindow::add_pipelines() { on_gpu.add_pipelines(), view.add_pipelines(), flat.add_pipelines(), map.add_pipelines(); }
void EditorWindow::remove_pipelines() { map.remove_pipelines(), flat.remove_pipelines(), view.remove_pipelines(), on_gpu.remove_pipelines(); }

bool EditorWindow::in_front(const std::string& panel) const {
    const Dock::Pane* pane = dock.pane(panel);
    return pane && !pane->tabs.empty() && pane->tabs[size_t(pane->active)] == panel;
}
Rect EditorWindow::front_body(const std::string& panel) const { return in_front(panel) ? dock.pane(panel)->body : Rect{}; }
bool EditorWindow::save() {
    const std::string left = events ? events->keep() : "";   // o campo aberto dos eventos, e o que eles ainda não gravaram
    if (scene_path.empty()) return notice = "A cena de exemplo não se grava aqui: use Guardar cena como, no painel Arquivos.", false;
    Flaws why;
    const bool ok = arrange->save(scene_path.string(), why);
    if (ok) scene_text = arrange->scene().write();
    notice = ok ? "Gravada em " + scene_path.filename().string() + "." : "Não gravou: " + (why.empty() ? std::string("não sei por quê") : why[0].say());
    if (!left.empty()) notice += " Nos eventos, falta: " + left;
    return ok && left.empty();
}

// ---- o teclado: uma mesa por vez o recebe, e só `turn` diz qual ----
// A cena e as fichas têm uma fila de desfazer só, e Ctrl+S nas fichas grava a cena: elas já vão para o disco a cada mudança. O mapa tem a fila e o
// arquivo dele. Gravar deixa o campo de número aberto como está: o que se escreveu nele ainda não é da cena.
std::vector<EditorWindow::Desk> EditorWindow::list_desks() {
    const std::function<void()> back = [this] { step(true); }, again = [this] { step(false); }, keep = [this] { save(); };
    return {{.who = {"vista", {"pecas", "propriedades"}}, .undo = back, .redo = again, .save = keep,
             .cancel = [this] { let_go(); },
             .leave = [this] { let_go(); },
             .keys = [this](float seconds, const std::vector<char32_t>& letters) { if (editing >= 0) type(letters); else keys(seconds); }},
            {.who = {CardsPanel, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [this] { cards->press(CardTable::Key::Escape); },
             .leave = [this] { cards->commit(); },          // sair manda o que estava escrito, como ir a outra célula; recusado, a célula fica aberta, com o motivo
             .keys = [this](float, const std::vector<char32_t>& letters) { if (dock.carried().empty()) card_keys(letters); }},
            {.who = {EventsPanel, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [this] { if (events) events->press(EventPanel::Key::Escape); },
             .leave = [this] { if (events) events->leave(); },
             .keys = [this](float, const std::vector<char32_t>& letters) { if (dock.carried().empty()) event_keys(letters); }},
            {.who = {"arquivos", {}}, .undo = [this] { files.say("Aqui não há o que desfazer: o que foi para a lixeira volta por ela.", true); }, .redo = [] {}, .save = keep,
             .cancel = [] {}, .leave = [] {},
             .keys = [this](float, const std::vector<char32_t>&) { if (dock.carried().empty()) file_keys(); }},
            {.who = {LogName, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [this] { log.cancel(); },
             .leave = [] {},
             .keys = [this](float, const std::vector<char32_t>& letters) { run_keys(letters, true); }},
            {.who = {TestsName, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [] {},
             .leave = [] {},
             .keys = [this](float, const std::vector<char32_t>& letters) { run_keys(letters, false); }},
            {.who = {DebugName, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [this] { debug.cancel(); },
             .leave = [this] { debug.cancel(); },
             .keys = [this](float, const std::vector<char32_t>& letters) { debug_keys(letters); }},
            {.who = {PackageName, {}}, .undo = back, .redo = again, .save = keep,
             .cancel = [] {},
             .leave = [] {},
             .keys = [this](float, const std::vector<char32_t>&) { package_keys(); }},
            {.who = {"mapa", {}},
             .undo = [this] { map.undo(); },
             .redo = [this] { map.redo(); },
             .save = [this] { map.save(); },
             .cancel = [this] { map.cancel(); },
             .leave = [this] { map.cancel(); },
             .keys = [this](float seconds, const std::vector<char32_t>& letters) { if (map.writing()) map.keys(letters, keyboard); else map.keys(keyboard, seconds, pointer()); }}};
}
std::vector<Focus::Desk> EditorWindow::names(const std::vector<Desk>& all) {
    std::vector<Focus::Desk> found;
    for (const Desk& d : all) found.push_back(d.who);
    return found;
}
EditorWindow::Desk* EditorWindow::turn() {
    const std::string who = focus.owner(dock), before = std::exchange(at_keys, who);
    Desk* now = nullptr;
    for (Desk& d : desks) {
        if (d.who.main == before && before != who) d.leave();
        if (d.who.main == who) now = &d;
    }
    return now;
}
void EditorWindow::touch(float x, float y) { focus.touch(dock, x, y), turn(); }
std::optional<Vec2> EditorWindow::pointer() const { return has_window() ? std::optional(Vec2{Mouse::x(), Mouse::y()}) : std::nullopt; }
std::vector<char32_t> EditorWindow::read_letters() {        // com janela, vêm já prontas; sem ela, repetindo uma gravação, das teclas dos números
    if (has_window()) return typed.read();
    static const std::pair<InputEnum, char32_t> Keys[] = {{K_0, '0'}, {K_1, '1'}, {K_2, '2'}, {K_3, '3'}, {K_4, '4'}, {K_5, '5'}, {K_6, '6'}, {K_7, '7'}, {K_8, '8'}, {K_9, '9'}, {K_PERIOD, '.'}, {K_COMMA, ','}, {K_MINUS, '-'}, {K_BACKSPACE, 8}};
    std::vector<char32_t> now;
    for (const auto& [key, letter] : Keys) if (keyboard.pressed(key)) now.push_back(letter);
    return now;
}
void EditorWindow::let_go() { if (flat.desk) flat.desk->cancel(); arrange->cancel(), editing = -1, placing = -1, typing.clear(); }
// Um passo para trás, ou para a frente, na fila da cena e das fichas: os dois painéis acompanham. O campo de número fecha sem usar o que se escreveu,
// porque a peça dele pode nem existir mais depois.
void EditorWindow::step(bool back) {
    if (events) events->look_outside();                     // desfazer por cima do que outro programa acabou de gravar deixaria os dois brigando
    if (flat.desk) flat.desk->cancel();
    std::string what;
    const bool did = back ? arrange->undo(&what) : arrange->redo(&what);
    editing = -1, typing.clear();
    notice = did ? (back ? "Desfeito." : "Refeito.") : back ? "Não há o que desfazer." : "Não há o que refazer.";
    cards->followed(what, back);
    if (events) events->followed(what, back);
}
// Tudo o que o teclado faz fora do jogo, na mesa da vez. Desfazer e gravar valem também com um campo aberto.
void EditorWindow::shortcuts(float seconds, const std::vector<char32_t>& letters, bool cancel) {
    const Desk* desk = turn();
    if (!desk) return;
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL), shift = keyboard.down(K_LSHIFT) || keyboard.down(K_RSHIFT);
    const bool back = ctrl && !shift && keyboard.pressed(K_Z), again = ctrl && ((shift && keyboard.pressed(K_Z)) || keyboard.pressed(K_Y));
    if (cancel) desk->cancel();
    if (back) desk->undo();
    if (again) desk->redo();
    if (ctrl && keyboard.pressed(K_S)) desk->save();
    desk->keys(seconds, letters);
}
void EditorWindow::keys(float seconds) {
    Arrange& a = *arrange;
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL);
    if (keyboard.pressed(K_DEL)) erase_chosen();
    if (ctrl && keyboard.pressed(K_D)) copy_chosen();
    if (sees_flat()) { if (in_front("vista")) flat.keys(keyboard, seconds, pointer()); return; }
    look_around(a.sight, seconds);
    if (!ctrl && in_front("vista") && keyboard.pressed(K_F)) a.look_at(a.chosen);  // enquadra a peça escolhida; sem nenhuma, a cena toda
}
void EditorWindow::look_around(Viewpoint& sight, float seconds) {
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL), shift = keyboard.down(K_LSHIFT) || keyboard.down(K_RSHIFT);
    if (!in_front("vista")) return;                        // a câmera é da vista: atrás de outra aba, não se mexe
    if (const float turn = float(keyboard.down(MOUSE_WHEEL_UP)) - float(keyboard.down(MOUSE_WHEEL_DOWN)); turn != 0) sight.zoom(turn);
    if (ctrl) return;                                       // Ctrl+S grava e Ctrl+D duplica, e não andam para trás nem para o lado
    const auto held = [&](InputEnum one, InputEnum other) { return float(keyboard.down(one) || keyboard.down(other)); };
    const float pace = std::max(sight.distance, 1.f) * .8f * seconds * (shift ? 3.f : 1.f);  // de longe, anda mais a cada passo
    sight.walk((held(K_W, K_UPARROW) - held(K_S, K_DOWNARROW)) * pace, (held(K_D, K_RIGHTARROW) - held(K_A, K_LEFTARROW)) * pace, (held(K_E, K_PGUP) - held(K_Q, K_PGDN)) * pace);
}
void EditorWindow::copy_chosen() {
    if (flat.desk) flat.desk->cancel();
    const std::string why = arrange->duplicate();
    notice = why.empty() ? arrange->label(arrange->chosen) + " é a cópia, já escolhida." : why;
}
void EditorWindow::erase_chosen() {
    if (flat.desk) flat.desk->cancel();
    const std::string name = arrange->label(arrange->chosen), why = arrange->erase();
    notice = why.empty() ? name + " apagada, com o que estava nela. Ctrl+Z a traz de volta." : why;
}
// Um clique no painel das peças: arma o que o próximo clique na vista cria, duplica, apaga, ou escolhe a peça da linha.
bool EditorWindow::tap_pieces(float x, float y) {
    for (size_t i = 0; i < list.offers.size(); i++) if (list.offers[i].has(x, y)) {
        placing = placing == int(i) ? -1 : int(i);          // outro clique no mesmo desiste
        notice = placing < 0 ? "" : std::string(flat.desk ? "Clique na vista" : "Clique no chão, na vista,") + " para pôr: " + arrange->offers()[i].label + ". Esc desiste.";
        return true;
    }
    if (list.copy.has(x, y)) return copy_chosen(), true;
    if (list.erase.has(x, y)) return erase_chosen(), true;
    for (const PieceList::Line& line : list.lines) if (line.box.has(x, y)) return arrange->choose(line.id), notice.clear(), true;
    return false;
}
// O número que se escreve num campo das propriedades.
void EditorWindow::type(const std::vector<char32_t>& letters) {
    for (const char32_t c : letters) {
        if (c == 8) { if (!typing.empty()) typing.pop_back(); }
        else if (c < 128 && strchr("0123456789.,-+", int(c))) typing += char(c);
    }
    const bool next = keyboard.pressed(K_TAB);
    if (!next && !keyboard.pressed(K_ENTER) && !keyboard.pressed(K_KP_ENTER)) return;
    const Field& f = fields[size_t(editing)];
    notice = arrange->set(f.part, f.axis, typing);          // se não deu, o campo continua aberto, com o motivo embaixo
    if (!notice.empty()) return;
    editing = next ? (editing + 1) % int(fields.size()) : -1, typing.clear();
}
void EditorWindow::card_keys(const std::vector<char32_t>& letters) {
    cards->write(letters);
    static constexpr struct { InputEnum key; CardTable::Key does; } Keys[] = {{K_ENTER, CardTable::Key::Enter}, {K_KP_ENTER, CardTable::Key::Enter}, {K_UPARROW, CardTable::Key::Up}, {K_DOWNARROW, CardTable::Key::Down},
                                                                                {K_LEFTARROW, CardTable::Key::Left}, {K_RIGHTARROW, CardTable::Key::Right}, {K_PGUP, CardTable::Key::PageUp}, {K_PGDN, CardTable::Key::PageDown}};
    for (const auto& k : Keys) if (keyboard.pressed(k.key)) cards->press(k.does);
    if (const int turn = int(keyboard.down(MOUSE_WHEEL_DOWN)) - int(keyboard.down(MOUSE_WHEEL_UP))) cards->scroll(3 * turn);
}
void EditorWindow::event_keys(const std::vector<char32_t>& letters) {
    if (!events) return;
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL), shift = keyboard.down(K_LSHIFT) || keyboard.down(K_RSHIFT), alt = keyboard.down(K_LALT) || keyboard.down(K_RALT);
    using Key = EventPanel::Key;
    if (ctrl && events->typing()) {
        if (keyboard.pressed(K_A)) events->mark_all();
        if (keyboard.pressed(K_V)) events->paste(read_clipboard());
    }
    else if (ctrl) {
        if (keyboard.pressed(K_C)) events->copy();
        if (keyboard.pressed(K_X)) events->cut();
        if (keyboard.pressed(K_V)) events->paste_lines();
        if (keyboard.pressed(K_D)) events->twice();
    }
    events->write(letters);
    static constexpr struct { InputEnum key; Key does; } Keys[] = {{K_ENTER, Key::Enter}, {K_KP_ENTER, Key::Enter}, {K_TAB, Key::Tab}, {K_UPARROW, Key::Up}, {K_DOWNARROW, Key::Down}, {K_LEFTARROW, Key::Left}, {K_RIGHTARROW, Key::Right},
                                                                    {K_HOME, Key::Home}, {K_END, Key::End}, {K_PGUP, Key::PageUp}, {K_PGDN, Key::PageDown}, {K_DEL, Key::Delete}};
    for (const auto& k : Keys) if (keyboard.pressed(k.key)) events->press(k.does, {ctrl, shift, alt});
    if (const int turn = int(keyboard.down(MOUSE_WHEEL_DOWN)) - int(keyboard.down(MOUSE_WHEEL_UP))) if (const auto at = pointer()) events->scroll(at->x / brush.scale, at->y / brush.scale, 3 * turn);
}
void EditorWindow::run_keys(const std::vector<char32_t>& letters, bool log_desk) {
    using Key = RunPanel::Key;
    static constexpr std::pair<InputEnum, Key> Keys[] = {{K_UPARROW, Key::Up}, {K_DOWNARROW, Key::Down}, {K_PGUP, Key::PageUp}, {K_PGDN, Key::PageDown}, {K_HOME, Key::Home}, {K_END, Key::End}};
    for (const auto& [key, does] : Keys) if (keyboard.pressed(key)) { if (log_desk) log.press(does); else tests.press(does); }
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL);
    if (log_desk && !ctrl && !letters.empty()) log.write(letters);
    if (const long turn = long(keyboard.down(MOUSE_WHEEL_DOWN)) - long(keyboard.down(MOUSE_WHEEL_UP))) { if (log_desk) log.desk.scroll(3 * turn); else tests.scroll(3 * turn); }
}
static long wheel(Keyboard& keyboard) { return 3 * (long(keyboard.down(MOUSE_WHEEL_DOWN)) - long(keyboard.down(MOUSE_WHEEL_UP))); }
static constexpr std::pair<InputEnum, RunPanel::Key> Pages[] = {{K_UPARROW, RunPanel::Key::Up}, {K_DOWNARROW, RunPanel::Key::Down}, {K_PGUP, RunPanel::Key::PageUp}, {K_PGDN, RunPanel::Key::PageDown}, {K_HOME, RunPanel::Key::Home}, {K_END, RunPanel::Key::End}};
void EditorWindow::debug_keys(const std::vector<char32_t>& letters) {
    for (const auto& [key, does] : Pages) if (keyboard.pressed(key)) debug.press(does);
    if (!keyboard.down(K_LCTRL) && !keyboard.down(K_RCTRL)) debug.write(letters);
    if (keyboard.pressed(K_ENTER) || keyboard.pressed(K_KP_ENTER)) debug.enter();
    if (const long turn = wheel(keyboard)) if (const auto at = pointer()) debug.scroll(at->x / brush.scale, turn);
}
void EditorWindow::package_keys() {
    for (const auto& [key, does] : Pages) if (keyboard.pressed(key)) package.press(does);
    if (const long turn = wheel(keyboard)) package.scroll(turn);
}
// O que se disse e se listou do projeto de antes sai dos painéis.
void EditorWindow::change_project(const std::filesystem::path& root) {
    if (root == tests.desk.project) return;
    tests.desk.change(root), tests_listed = false, tests.notice.clear(), log.desk.clear(), log.notice.clear();
    const std::filesystem::path full = root.empty() ? root : std::filesystem::absolute(root).lexically_normal();
    package.desk.project = full, debug.change(full, folder.empty() ? std::filesystem::path() : std::filesystem::path(folder) / "paradas.json");
}
void EditorWindow::link_desks() {
    debug.start = [this] {
        if (!flat.desk) { debug.desk.message = "O depurador abre o jogo noutra janela, e isso só há para a cena 2D.", debug.desk.refused = true; return; }
        debug_password = DebugDesk::new_password(), start_play(false), debug_password.clear();
        if (outside) dock.select(DebugName); else debug.desk.message = broken, debug.desk.refused = true;
    };
    debug.stop = [this] { stop_play(); };
    debug.playing = [this] { return bool(outside); };
    package.desk.program = find_program(program_folder(), "jogador"), package.desk.script = find_script(program_folder(), "exportar.py");
    package.desk.open_folder = open_outside;
    package.ask_folder = [this](std::function<void(const std::filesystem::path&)> then) { ask_folder("Pasta do pacote", std::move(then)); };
    package.ready = [this] {
        Unsaved left = unsaved();
        Flaws none;
        if (const auto disk = Scene::load(scene_path.string(), none); disk && disk->write() == arrange->scene().write()) left.erase(scene_path.lexically_relative(project).generic_string());  // só escrita de outro jeito, à mão
        return left.empty() ? "" : "Há mudança que não foi gravada, e o pacote só leva o que está gravado: grave com Ctrl+S e exporte de novo.";
    };
}
// Antes de `follow_outside`: o que o jogo disse por último ainda está na conversa quando ele fecha.
void EditorWindow::follow_debug() {
    if (outside && outside->debug_port() && !std::exchange(attached, true)) debug.desk.attach(outside->debug_port(), std::exchange(entering, {}), outside->folder());
    const int before = debug.desk.stops();
    for (const auto& [key, how] : {std::pair<InputEnum, const char*>{K_F6, debug.desk.state() == DebugDesk::Paused ? "continue" : "pause"}, {K_F7, "stepIn"}, {K_F8, "next"}, {K_F9, "stepOut"}}) if (keyboard.pressed(key)) debug.desk.go(how);
    debug.desk.update([this](LogLine l) { log.desk.add(std::move(l)); });
    if (outside) outside->debugger_inside(debug.desk.state() != DebugDesk::Off);
    if (debug.desk.stops() != before) dock.select(DebugName), notice = "O jogo parou num script: veja no painel Depurar.";
}
// Como a arrumação: gravadas a cada mudança, e só o arquivo que mudou. A recusa aparece no rodapé da tabela e, com ela fora de uso, também nas propriedades.
void EditorWindow::save_cards() {
    const int now = cards->changes + (events ? events->card_changes : 0);  // uma ficha também nasce no painel dos eventos
    if (now == std::exchange(cards_kept, now) || cards_folder.empty() || cards->save(cards_folder.string())) return;
    fprintf(stderr, "Não deu para gravar as fichas em %s: %s\n", cards_folder.string().c_str(), cards->message.c_str());
    if (focus.owner(dock) != CardsPanel) notice = "As fichas não foram gravadas: " + cards->message;
    if (events) events->refused = true, events->message = "As fichas não foram gravadas: " + cards->message;
}

void EditorWindow::update(float seconds) {
    const float s = brush.scale;                            // o ponteiro vem em pontos da janela, e os painéis estão na unidade do pincel
    dock.place({0, 0, float(width()) / s, float(height()) / s});
    map.place(front_body("mapa"), s);
    fields = number_fields(front_body("propriedades")), list = piece_list(front_body("pecas"));
    if (editing >= int(fields.size())) editing = -1;
    if (placing >= int(arrange->offers().size())) placing = -1;
    const std::vector<char32_t> letters = read_letters();   // jogando, também se leem, e se largam
    const Rect table = front_body(CardsPanel);
    if (table.w > 0) cards->place(table);
    const Rect story = front_body(EventsPanel), said = front_body(LogName), proved = front_body(TestsName);
    log.place(brush, said), tests.place(brush, proved);
    if (proved.w > 0 && !std::exchange(tests_listed, true) && !tests.desk.project.empty()) tests.desk.look();
    const Rect inner = front_body(DebugName), packed = front_body(PackageName);
    debug.place(brush, inner), package.place(brush, packed);
    follow_debug(), follow_outside(), tests.desk.update(), package.desk.update();
    if (events && !play) events->chosen = arrange->chosen, events->update(seconds);
    files.update(seconds);
    if (asking(letters, actions.pressed(Cancel))) return show_play();
    const bool escape = actions.pressed(Cancel), carrying = !dock.carried().empty();  // com uma aba sendo levada, o Esc é dela
    if (escape || !keyboard.focused) dock.cancel();
    if (!play && !keyboard.focused) let_go(), map.cancel();
    if (keyboard.pressed(K_F5)) { if (play || outside) stop_play(); else start_play(keyboard.down(K_LSHIFT) || keyboard.down(K_RSHIFT)); }
    if (play) play_frame(seconds);
    else shortcuts(seconds, letters, escape && !carrying);
    if (actions.pressed(Fullscreen)) toggle_fullscreen();

    const Actions::Drag& d = actions.drag;
    const Vec2 from{d.from.x / s, d.from.y / s}, at{d.at.x / s, d.at.y / s};
    const Rect body = front_body("vista");
    bool changed = dock.drag(d.fingers > 0, from.x, from.y, at.x, at.y);
    if (d.fingers > 0 && !dragging) {                       // a vista e o mapa ficam com o arrasto que não é dos painéis: o que começa dentro deles, longe das divisórias
        const float edge = dock.grip + 1;
        const auto starts_in = [&](Rect r) { return dock.carried().empty() && Rect{r.x + edge, r.y + edge, r.w - 2 * edge, r.h - 2 * edge}.has(from.x, from.y); };
        if (!play) touch(from.x, from.y);
        drag_in_sight = starts_in(body), drag_in_map = starts_in(front_body("mapa")) && map.on_canvas(d.from);
        if (play && drag_in_map) notice = Locked, drag_in_map = false;
    }
    dragging = d.fingers > 0;
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL), shift = keyboard.down(K_LSHIFT) || keyboard.down(K_RSHIFT);
    if (sees_flat()) flat.pull(keyboard.down(MOUSE_3) && in_front("vista"), pointer());
    if (play && sees_flat()) flat.drag(dragging && drag_in_sight, d.from, d.at, true, false);
    else if (play) {
        if (dragging && drag_in_sight) { if (shift) watching.pan(at.x - dragged.x, at.y - dragged.y, body); else watching.orbit(at.x - dragged.x, at.y - dragged.y); }
    }
    else if (flat.desk ? flat.drag(dragging && drag_in_sight, d.from, d.at, shift, ctrl) : arrange->drag(dragging && drag_in_sight, from, at, body, shift, ctrl)) notice.clear();
    else if (!arrange->refused.empty()) notice = std::exchange(arrange->refused, {});  // o lugar em que a peça foi solta não serve: diz por quê
    if (!play) map.drag(dragging && drag_in_map, d.from, d.at, shift);
    dragged = at;
    if (const auto where = actions.place(Choose); where && actions.pressed(Choose)) {
        const float x = where->x / s, y = where->y / s;
        changed |= dock.tap(x, y);
        if (!play) touch(x, y);                             // depois da aba, que pode ter trocado quem está à frente
        const PlayButtons buttons = play_buttons(play_corner());
        const bool here = buttons.here.has(x, y), paints = front_body("mapa").has(x, y), edits = paints || table.has(x, y) || story.has(x, y) || front_body("propriedades").has(x, y) || front_body("pecas").has(x, y) || front_body("arquivos").has(x, y);
        int field = -1;
        if (body.w > 0) broken.clear();                     // `body` é a de antes do clique: se a vista estava atrás de outra aba, ninguém leu ainda por que o jogo parou
        for (size_t i = 0; i < fields.size(); i++) if (fields[i].box.has(x, y)) field = int(i);
        if (here || buttons.play.has(x, y)) { if (play || outside) stop_play(); else start_play(here); }
        else if (said.has(x, y)) log.tap(x, y);
        else if (proved.has(x, y)) tests.tap(x, y);
        else if (inner.has(x, y)) debug.tap(x, y);
        else if (packed.has(x, y)) package.tap(x, y);
        else if (play) { if (edits) notice = Locked; }
        else if (field >= 0) { editing = field, typing.clear(), notice.clear(); }
        else if (table.has(x, y)) cards->tap(x, y);
        else if (story.has(x, y)) { if (events) events->tap(x, y); }
        else if (front_body("arquivos").has(x, y)) files.tap(x, y);
        else if (paints) map.tap(*where);
        else if (tap_pieces(x, y)) editing = -1;
        else if (body.has(x, y) && placing >= 0) {          // há o que criar: a peça nasce onde o clique aponta no chão, e fica escolhida
            const std::string why = flat.desk ? flat.create(*arrange, size_t(placing), *where) : arrange->create(size_t(placing), x, y, body);
            notice = why.empty() ? arrange->label(arrange->chosen) + " criada." : why;
            editing = -1, placing = why.empty() ? -1 : placing;  // recusado, continua armado: é só apontar para outro lugar
        }
        else if (body.has(x, y)) editing = -1, flat.desk ? flat.tap(*where) : arrange->tap(x, y, body);
    }
    if (changed && !folder.empty() && !dock.save(folder)) fprintf(stderr, "Não deu para guardar a arrumação dos painéis em %s\n", folder.string().c_str());
    if (!play) save_cards();
    show_play();
}

// ---- jogar no lugar ----
bool EditorWindow::start_play(bool from_camera) {
    stop_play(), let_go(), map.cancel(), dock.cancel();  // um arrasto no meio é largado: a peça volta para o lugar, e o traço do mapa some
    if (!cards->commit()) return broken = "O jogo não começou. A ficha que se estava escrevendo não serve: " + cards->message, notice = "O jogo não começou: o motivo está na vista.", false;
    if (events) events->leave(), events->desk.save();
    save_cards();                                           // o que se escreveu na célula vale no jogo, e vai para o disco antes dele
    editing = -1, placing = -1, typing.clear(), broken.clear(), drag_in_sight = drag_in_map = false;
    if (flat.desk) return start_outside(from_camera);
    PlayFrom from{.scene = begin.scene, .at = {}, .state = {}};
    std::string why;
    for (const std::string& what : begin.state) if (why.empty()) why = add_state(from.state, what);
    if (from_camera || begin.at == "camera") from.at = flat.desk ? flat.desk->spot({float(flat.desk->width / 2), float(flat.desk->height / 2)}) : arrange->sight.eye();
    else if (!begin.at.empty() && why.empty()) why = read_place(from.at, begin.at);
    if (why.empty()) play = Play::start(arrange->commands(), project.string(), scene_path.empty() ? "" : scene_path.lexically_relative(project).generic_string(), from, why, [this](const std::string& file, std::string& reason) {
        const Shapes::One& s = arrange->shapes().find(file);
        return s.ok ? std::optional(s.mesh) : (reason = s.why, std::nullopt);
    });
    if (!play) return broken = "O jogo não começou. " + why, notice = "O jogo não começou: o motivo está na vista.", false;
    watching = arrange->sight, hero_was.reset(), notice = "Jogando uma cópia: nem a cena, nem as fichas, nem o mapa mudam.";
    if (!play->hero().empty()) watching.target = *(hero_was = play->shown().place(play->hero()).at);
    return true;
}
Unsaved EditorWindow::unsaved() const {
    Unsaved all = events ? events->desk.pending() : Unsaved();
    std::string why;
    const auto put = [&](const std::filesystem::path& file, const std::string& text) {
        const std::filesystem::path name = file.lexically_relative(project);
        if (name.empty() || name.begin()->string() == "..") return;  // um mapa de outro lugar não é deste jogo
        if (read_safely(file.string(), why, uintmax_t(64) << 20) != text) all.insert_or_assign(name.generic_string(), text);
    };
    put(scene_path, arrange->scene().write());
    for (const auto& [file, text] : map.pending()) put(file, text);
    const Cards& held = arrange->commands().cards();
    if (!cards->unsaved().empty()) for (const auto& [type, what] : held.types) put(cards_folder / (type + ".fichas.toml"), held.write(type));
    return all;
}
static std::filesystem::path trial_saves() {                // as partidas de quem testa não se misturam com as de quem joga
    const char *given = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    return (given && given[0] == '/' ? std::filesystem::path(given) : std::filesystem::path(home ? home : "/tmp") / ".local/share") / "atelie-editor";
}
bool EditorWindow::start_outside(bool first) {
    std::error_code none;
    std::string why;
    if (scene_path.empty() || !std::filesystem::is_regular_file(project / "projeto.toml", none)) why = "Falta o projeto.toml na pasta do jogo.";
    else if (!begin.at.empty() || !begin.state.empty()) why = "Numa cena 2D não há --comeco-em nem --comeco-estado: o jogo abre noutra janela.";
    else {
        const std::string here = scene_path.lexically_relative(project).generic_string();
        outside = GameRun::start({find_program(program_folder(), "jogador"), project, trial_saves(), first ? "" : begin.scene.empty() ? here : begin.scene, mute, entering = std::exchange(debug_password, {})}, unsaved(), why);
    }
    if (!outside) return broken = "O jogo não começou. " + why, notice = "O jogo não começou: o motivo está na vista.", false;
    log.desk.clear(), log.notice.clear(), dock.select(LogName), attached = false, notice = "Jogando noutra janela. As partidas guardadas nela são só dos testes.";
    return true;
}
void EditorWindow::follow_outside() {
    if (!outside || outside->update([this](LogLine l) { log.desk.add(std::move(l)); })) return;
    notice = outside->fell() ? "O jogo parou por erro: o motivo está no registro." : "O jogo fechou. A cena está como antes.";
    debug.desk.detach(), outside.reset();
}
void EditorWindow::stop_play() {
    debug.desk.detach();
    if (std::exchange(outside, nullptr)) log.desk.add({LogLine::Said, "O jogo foi encerrado.", "", 0}), notice = "O jogo parou. A cena está como antes.";
    if (!play) return;
    play.reset(), stage.clear(), drag_in_sight = false;     // o arrasto que girava a câmera do jogo não passa a mexer numa peça
    notice = "O jogo parou. A cena está como antes.";
}
void EditorWindow::play_frame(float seconds) {
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL);
    if (keyboard.pressed(K_DEL) || (ctrl && (keyboard.pressed(K_S) || keyboard.pressed(K_Z) || keyboard.pressed(K_Y) || keyboard.pressed(K_D)))) notice = Locked;
    if (sees_flat()) { if (in_front("vista")) flat.keys(keyboard, seconds, pointer()); }
    else look_around(watching, seconds);
    if (!play->update(seconds)) {
        broken = "O jogo parou. " + play->error();
        stop_play(), notice = "O jogo parou por erro: o motivo está na vista. A cena está como antes.";
    } else if (!play->hero().empty()) {                     // a câmera vai junto do herói
        const Vec3 now = play->shown().place(play->hero()).at;
        if (hero_was) watching.target += now - *hero_was;
        hero_was = now;
    }
}
// O que a vista vai mostrar no próximo quadro, já com as malhas na placa.
void EditorWindow::show_play() {
    Flaws unseen;                                           // o modelo que não abre já é dito pela cena que se monta
    if (play) stage = targets_of(play->shown(), arrange->shapes(), unseen);
    if (sees_flat()) dock.place({0, 0, brush.width, brush.height}), flat.show(front_body("vista"), brush, play ? &play->shown() : nullptr);
    view.sync(arrange->shapes(), play ? stage : arrange->targets(), arrange->grid.step);
}
// Jogando, Parar continua ali mesmo com outra aba na frente da vista.
Rect EditorWindow::play_corner() const {
    const Dock::Pane* pane = play ? dock.pane("vista") : nullptr;
    return pane ? pane->body : front_body("vista");
}
EditorWindow::PlayButtons EditorWindow::play_buttons(Rect body) const {
    constexpr float Wide = 92, Here = 122, Tall = 30, Edge = 12;
    PlayButtons found;
    if (body.h < 120 || body.w < Wide + Here + 3 * Edge) return found;
    found.play = {body.x + body.w - Edge - Wide, body.y + Edge, Wide, Tall};
    if (!play && !outside) found.here = {found.play.x - 8 - Here, body.y + Edge, Here, Tall};
    return found;
}
std::vector<std::string> EditorWindow::lines_of(const std::string& text, float height, float width) {
    std::vector<std::string> lines;
    std::string line, word;
    const auto put = [&] {
        if (word.empty()) return;
        if (!line.empty() && brush.measure(line + " " + word, height).x > width) lines.push_back(std::exchange(line, {}));
        line += (line.empty() ? "" : " ") + std::exchange(word, {});
    };
    for (const char c : text) if (c == ' ' || c == '\n' || c == '\t') put(); else word += c;
    put();
    if (!line.empty()) lines.push_back(std::move(line));
    for (std::string& l : lines) l = brush.shorten(l, height, width);  // palavra sozinha maior que a linha
    return lines;
}
void EditorWindow::paint_buttons(Rect body) {
    const Style& style = brush.style;
    const PlayButtons buttons = play_buttons(body);
    for (const auto& [r, name] : {std::pair<Rect, const char*>{buttons.here, flat.desk ? "Do começo" : "Jogar daqui"}, {buttons.play, play || outside ? "Parar" : "Jogar"}}) if (r.w > 0) {
        brush.box(play || outside ? mix(style.background, style.accent, .7f) : with(style.background, .85f), r.x, r.y, r.w, r.h, 5, true), brush.outline(style.accent, r.x, r.y, r.w, r.h);
        brush.text(name, style.text, r.x + r.w / 2, r.y + (r.h - brush.measure(name, 16).y) / 2, 16, Face::Body, Align::Center);
    }
}
// Por cima da vista: os botões, a moldura de que está jogando, os recados do jogo, e por que ele parou.
void EditorWindow::paint_play(Rect body) {
    const Style& style = brush.style;
    const PlayButtons buttons = play_buttons(body);
    paint_buttons(body);
    constexpr float Letter = 17, Step = 24;
    if (play) {
        for (int k = 0; k < 3; k++) brush.outline(style.accent, body.x + float(k), body.y + float(k), body.w - 2 * float(k), body.h - 2 * float(k));
        if (body.h < 120) return;
        const std::vector<std::string> lines = lines_of(notice, Letter, buttons.play.w > 0 ? buttons.play.x - body.x - 40 : body.w - 48);  // sem passar por baixo do botão
        float wide = 0, y = body.y + 20;
        for (const std::string& line : lines) wide = std::max(wide, brush.measure(line, Letter).x);
        brush.box(with(style.background, .85f), body.x + 12, body.y + 12, wide + 20, float(lines.size()) * Step + 10, 5, true);
        for (const std::string& line : lines) brush.text(line, notice == Locked ? hex(0xF0B060) : style.accent, body.x + 22, y, Letter), y += Step;
        y += 10;
        for (const float top = y; const Flaw& f : play->flaws()) { if (y > top + 2 * Step) break; brush.text(brush.shorten(f.say(), 15, body.w - 32), hex(0xF0B060), body.x + 16, y, 15, Face::Body, Align::Left, true), y += Step; }
        y = body.y + body.h - 40 - Step * float(play->said().size());
        for (const std::string& line : play->said()) { if (y > body.y + 120) brush.text(brush.shorten(line, Letter, body.w - 32), style.text, body.x + 16, y, Letter, Face::Body, Align::Left, true); y += Step; }
    } else if (!broken.empty() && body.w > 120) {
        const std::vector<std::string> lines = lines_of(broken, Letter, body.w - 56);
        const float tall = std::min(float(lines.size()) * Step + 20, body.h - 70), top = body.y + 54;
        if (tall < Step) return;
        brush.box(with(hex(0x3A1512), .95f), body.x + 14, top, body.w - 28, tall, 6, true);
        for (size_t i = 0; i < lines.size() && float(i + 1) * Step <= tall; i++) brush.text(lines[i], style.text, body.x + 28, top + 12 + float(i) * Step, Letter);
    }
}

// ---- o desenho ----
RenderTarget* EditorWindow::draw(Cmd* cmd, int frame) {
    brush.begin(width(), height());
    dock.place({0, 0, brush.width, brush.height});
    const Rect body = front_body("vista");
    const float s = brush.scale;                            // a vista em pontos da tela, inteiros, para a cena cair no mesmo lugar do painel
    const float left = std::round(body.x * s), top = std::round(body.y * s), right = std::min(std::round((body.x + body.w) * s), float(width())), bottom = std::min(std::round((body.y + body.h) * s), float(height()));
    const Rect pixels{left, top, right - left, bottom - top};
    const bool shown = pixels.w >= 1 && pixels.h >= 1 && !(play ? play->shown() : arrange->shown()).flat;
    map.place(front_body("mapa"), s);
    std::vector<std::string> bare;                          // os que a placa de vídeo desenha por baixo
    if (shown || sees_flat()) bare.push_back("vista");
    if (map.desk) bare.push_back("mapa");
    draw_dock(brush, dock, [this](const std::string& panel, Rect inside) { paint_panel(panel, inside); }, bare);
    if (play && !in_front("vista")) paint_buttons(play_corner());
    ask.paint(brush, {0, 0, brush.width, brush.height});
    if (shown) view.draw(cmd, frame, play ? stage : arrange->targets(), play ? watching : arrange->sight, pixels);
    transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
    if (shown) view.show(cmd, frame, pixels);
    if (sees_flat() && body.w > 0) flat.draw(cmd, frame, width(), height());
    map.draw(cmd, frame, width(), height());
    on_gpu.draw(cmd, frame, brush, width(), height());
    unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
    return image;
}
void EditorWindow::paint_panel(const std::string& panel, Rect body) {
    if (panel == "vista") return paint_sight(body), paint_play(body);
    if (panel == LogName) return log.paint(brush, body);
    if (panel == TestsName) return tests.paint(brush, body);
    if (panel == DebugName) return debug.paint(brush, body);
    if (panel == PackageName) return package.paint(brush, body);
    if (panel == "propriedades" || panel == "pecas" || panel == "mapa" || panel == "arquivos" || panel == CardsPanel || panel == EventsPanel) {
        if (panel == "pecas") paint_pieces(body);
        else if (panel == "propriedades") paint_properties(body);
        else if (panel == "mapa") map.paint(brush, play ? std::nullopt : pointer());
        else if (panel == "arquivos") files.paint(brush, body);
        else if (panel == CardsPanel) cards->place(body), draw_cards(brush, *cards);
        else if (events) events->paint(brush, body);
        else if (body.h > 60) brush.text(brush.shorten("Abra o editor com a pasta de um projeto para montar os eventos dele.", 18, body.w - 24), with(brush.style.text, .6f), body.x + body.w / 2, body.y + body.h / 2 - 9, 18, Face::Body, Align::Center);
        if (!play) return;
        brush.rect(with(brush.style.background, .7f), body.x, body.y, body.w, body.h);  // apagado: durante o jogo não se edita
        if (body.h > 60) brush.text(brush.shorten("Jogando: F5 para", 18, body.w - 24), brush.style.accent, body.x + body.w / 2, body.y + body.h / 2 - 9, 18, Face::Body, Align::Center);
        return;
    }
    const std::string title = brush.shorten(dock.title(panel), 30, body.w - 24, Face::Title);  // vazio, por enquanto: só o nome, apagado, no meio
    if (body.h > 60) brush.text(title, with(brush.style.text, .22f), body.x + body.w / 2, body.y + body.h / 2 - 18, 30, Face::Title, Align::Center);
}

void EditorWindow::paint_sight(Rect body) {
    const Arrange& a = *arrange;
    const Style& style = brush.style;
    if (sees_flat()) return flat.paint(brush, a, play != nullptr, placing >= 0);
    if (play ? play->shown().flat : a.shown().flat) {
        if (body.h > 60) brush.text(brush.shorten("Esta cena é 2D: abra-a no editor para a ver.", 20, body.w - 24), with(style.text, .6f), body.x + body.w / 2, body.y + body.h / 2 - 12, 20, Face::Body, Align::Center);
        return;
    }
    if (play) return;                                       // as alças e a escolha são da cena que se monta
    const auto line = [&](Vec3 from, Vec3 to, Color c, float thick) {
        auto p = a.sight.project(from, body), q = a.sight.project(to, body);
        if (p && q && clip(body, *p, *q)) brush.stroke(c, p->x, p->y, q->x, q->y, thick);
    };
    const auto dot_at = [&](Vec3 where, Color c, float side) { if (const auto p = a.sight.project(where, body); p && body.has(p->x, p->y)) brush.diamond(c, p->x, p->y, side); };

    for (const Target& t : a.targets()) if (!a.chosen.empty() && a.owner(t.id) == a.chosen) {  // a escolhida: as doze arestas da caixa dela
        const auto corner = [&](int i) { return t.place.apply({i & 1 ? t.high.x : t.low.x, i & 2 ? t.high.y : t.low.y, i & 4 ? t.high.z : t.low.z}); };
        for (int i = 0; i < 8; i++) for (const int bit : {1, 2, 4}) if (!(i & bit)) line(corner(i), corner(i | bit), style.accent, 2);
    }
    if (!a.chosen.empty()) {
        for (const Socket& s : sockets(a.shown(), a.carrying() ? "" : a.chosen)) {  // os pontos de encaixe: os da escolhida e, enquanto ela anda, os de todas
            const bool mine = a.owner(s.piece) == a.chosen;
            line(s.at, s.at + s.way * .3f, with(style.text, mine ? .9f : .5f), 2), dot_at(s.at, mine ? style.text : with(style.text, .6f), mine ? 11 : 8);
        }
        if (const auto& j = a.joined()) dot_at(j->other.at, style.accent, 20), dot_at(j->other.at, style.text, 9);
    }
    if (const auto h = a.handles(body)) {
        const Grip held = a.holding();
        for (int k = 0; k < 3; k++) {
            const bool move = held == Grip(int(Grip::MoveX) + k), turn = held == Grip(int(Grip::TurnX) + k);
            const Color c = AxisColor[k];
            line(h->origin, h->tip(k), move ? mix(c, hex(0xFFFFFF), .5f) : c, move ? 6 : 4);
            if (const auto tip = a.sight.project(h->tip(k), body), base = a.sight.project(h->origin + h->move[k] * (h->reach * .82f), body); tip && base && body.has(tip->x, tip->y)) {  // a ponta da seta
                const Vec2 back{base->x - tip->x, base->y - tip->y};
                for (const float side : {-.45f, .45f}) brush.stroke(c, tip->x, tip->y, tip->x + back.x - back.y * side, tip->y + back.y + back.x * side, 4);
            }
            const auto arc = h->arc(k, a.sight.eye());
            for (size_t i = 0; i + 1 < arc.size(); i++) line(arc[i], arc[i + 1], turn ? mix(c, hex(0xFFFFFF), .5f) : with(c, .85f), turn ? 5 : 3);
        }
    }
    constexpr float Letter = 15;
    float y = body.y + 12;
    const auto warn = [&](const std::string& text) { brush.text(brush.shorten(text, Letter, body.w - 28), hex(0xF0B060), body.x + 14, y, Letter, Face::Body, Align::Left, true), y += Letter + 6; };
    for (size_t i = 0; i < a.flaws.size() && i < 3 && body.h > 120; i++) warn(a.flaws[i].say());
    if (!view.live.broken.empty() && body.h > 120) {        // a imagem salva pela metade: a cena fica com a antiga, e aqui se diz por quê
        const auto& [file, why] = *view.live.broken.begin();
        warn(std::filesystem::path(file).filename().string() + ": " + why);
    }
    const char* const hint = placing >= 0 ? "[Clique] no chão põe a peça  [Esc] desistir"
                             : a.chosen.empty() ? "[Clique] escolher  [Arrastar] girar a câmera  [Shift] andar com ela  [Roda] aproximar  [F5] jogar"
                             : "[Seta] mover  [Arco] girar  [Ctrl] soltar da grade  [Del] apagar  [Ctrl] [D] duplicar  [Ctrl] [Z] desfazer";
    if (body.h > 120 && brush.measure_phrase(hint, Letter) < body.w - 28) brush.phrase(hint, with(style.text, .85f), body.x + 14, body.y + body.h - 22, Letter, Align::Left, true);
}
static std::string shown_number(double v) {                 // como se escreve aqui: com vírgula
    std::string text = Value(float(v)).write();
    std::replace(text.begin(), text.end(), '.', ',');
    return text;
}
// As propriedades, de cima para baixo: o nome, o número fixo e, para o lugar e para o giro, um título e três campos lado a lado.
namespace look {
constexpr float Margin = 14, Letter = 17, Small = 14, Gap = 6, Tall = 32, After = 8;
constexpr float First = Margin + (Letter + 3 + After) + (Small + After);  // onde acaba o cabeçalho
constexpr float Group = 6 + (Small + After) + Tall + After;  // a altura de um título com os três campos dele
constexpr const char* Parts[2] = {"em", "giro"};
constexpr float Line = 28, Button = 32, Indent = 16;       // no painel das peças: a altura de uma linha e de um botão, e o recuo de quem está dentro de outra
}
std::vector<EditorWindow::Field> EditorWindow::number_fields(Rect body) const {
    using namespace look;
    std::vector<Field> found;
    const float each = (body.w - 2 * Margin - 2 * Gap) / 3;
    if (arrange->chosen.empty() || each < 30) return found;
    for (int part = 0; part < 2; part++) for (int k = 0; k < 3; k++) if (!arrange->shown().flat || (part ? k == 2 : k < 2)) {  // na cena 2D, x, y e um giro só
        const Rect box{body.x + Margin + (part && arrange->shown().flat ? 0 : float(k)) * (each + Gap), body.y + First + float(part) * Group + 6 + Small + After, each, Tall};
        if (box.y + box.h <= body.y + body.h) found.push_back({box, Parts[part], k});  // o que não cabe no painel não se mostra nem se clica
    }
    return found;
}
void EditorWindow::paint_properties(Rect body) {
    using namespace look;
    const Arrange& a = *arrange;
    const Style& style = brush.style;
    const float wide = body.w - 2 * Margin;
    float y = body.y + Margin;
    const auto words = [&](const std::string& text, Color ink, float size) { if (y + size < body.y + body.h) brush.text(brush.shorten(text, size, wide), ink, body.x + Margin, y, size); y += size + After; };
    if (a.chosen.empty()) words("Nenhuma peça escolhida.", with(style.text, .75f), Letter), words("Clique numa peça na vista.", with(style.text, .45f), Small);
    else {
        const Piece& piece = a.shown().pieces.at(a.chosen);
        words(piece.name.empty() ? a.chosen : piece.name, style.text, Letter + 3), words(a.chosen, with(style.text, .45f), Small);
        const std::vector<Field> boxes = number_fields(body);
        for (size_t i = 0; i < boxes.size(); i++) {
            const Field& f = boxes[i];
            const bool open = editing == int(i);
            if (!i || boxes[i - 1].part != f.part) brush.text(brush.shorten(std::string_view(f.part) == "em" ? (a.shown().flat ? "Lugar, em pontos" : "Lugar, em metros") : "Giro, em graus", Small, wide), with(style.text, .7f), body.x + Margin, f.box.y - Small - After, Small);
            brush.box(mix(style.background, style.text, open ? .16f : .05f), f.box.x, f.box.y, f.box.w, f.box.h, 5, true), brush.rect(AxisColor[f.axis], f.box.x, f.box.y + 5, 3, f.box.h - 10);
            if (open) brush.outline(style.accent, f.box.x, f.box.y, f.box.w, f.box.h);
            const std::string text = brush.shorten(open ? typing + "|" : shown_number(a.numbers(f.part)[size_t(f.axis)]), Letter, f.box.w - 18);
            brush.text(text, style.text, f.box.x + 11, f.box.y + (Tall - brush.measure(text, Letter).y) / 2, Letter);
        }
        y = body.y + First + 2 * Group;
        if (const auto& j = a.joined()) y += 6, words("Grudada em " + a.owner(j->other.piece) + ", no ponto " + j->other.name + (j->exact ? "." : ": sobra menos que um fio de cabelo."), style.accent, Small);
    }
    y += 10;
    words("Grade: " + (a.grid.step > 0 ? shown_number(a.grid.step) + (a.shown().flat ? " pontos" : " m") : std::string("solta")) + "; giro de " + shown_number(a.grid.turn) + " em " + shown_number(a.grid.turn) + " graus", with(style.text, .45f), Small);
    if (events && !events->desk.behind().empty()) words("Falta gravar a cena: Ctrl+S", hex(0xF0B060), Letter);  // um nome trocado nos eventos, que no disco ela ainda não tem
    if (!notice.empty() && !play) words(notice, hex(0xF0B060), Small);  // jogando, este painel está apagado, e o aviso fica na vista
}

// As peças, de cima para baixo: um título e uma linha para cada coisa que se cria, os dois botões, outro título e a lista.
EditorWindow::PieceList EditorWindow::piece_list(Rect body) const {
    using namespace look;
    PieceList found;
    const float wide = body.w - 2 * Margin, bottom = body.y + body.h;
    if (wide < 60) return found;
    float y = body.y + Margin + Small + After;
    for (size_t i = 0; i < arrange->offers().size() && y + Line <= bottom; i++, y += Line + 2) found.offers.push_back({body.x + Margin, y, wide, Line});
    y += 6;
    if (y + Button <= bottom) found.copy = {body.x + Margin, y, (wide - Gap) / 2, Button}, found.erase = {body.x + Margin + (wide + Gap) / 2, y, (wide - Gap) / 2, Button};
    found.list_top = y + Button + 12, y = found.list_top + Small + After;
    const std::vector<Arrange::Row> rows = arrange->rows();
    found.total = rows.size();
    const size_t fit = bottom - 6 > y ? size_t((bottom - 6 - y) / Line) : 0;
    size_t chosen = 0;
    for (size_t i = 0; i < rows.size(); i++) if (rows[i].id == arrange->chosen) chosen = i;
    const size_t first = chosen >= fit && fit > 0 ? chosen - fit + 1 : 0;  // a escolhida aparece sempre: sem caber todas, ela é a última linha
    for (size_t i = first; i < rows.size() && i < first + fit; i++, y += Line) found.lines.push_back({{body.x + Margin, y, wide, Line}, rows[i].id, rows[i].depth});
    return found;
}
void EditorWindow::paint_pieces(Rect body) {
    using namespace look;
    const Arrange& a = *arrange;
    const Style& style = brush.style;
    const PieceList all = piece_list(body);
    const float wide = body.w - 2 * Margin;
    const auto words = [&](const std::string& text, Rect box, float indent, Color ink) {
        const std::string cut = brush.shorten(text, Letter, box.w - indent - 8);
        brush.text(cut, ink, box.x + indent, box.y + (box.h - brush.measure(cut, Letter).y) / 2, Letter);
    };
    if (!all.offers.empty()) brush.text(brush.shorten("Criar", Small, wide), with(style.text, .7f), body.x + Margin, body.y + Margin, Small);
    for (size_t i = 0; i < all.offers.size(); i++) {
        const Rect r = all.offers[i];
        const bool armed = placing == int(i);
        brush.box(mix(style.background, style.text, armed ? .16f : .05f), r.x, r.y, r.w, r.h, 5, true);
        if (armed) brush.outline(style.accent, r.x, r.y, r.w, r.h);
        words("+ " + a.offers()[i].label, r, 10, style.text);
    }
    if (all.copy.w > 0) for (const auto& [r, name] : {std::pair<Rect, const char*>{all.copy, "Duplicar"}, {all.erase, "Apagar"}}) {
        brush.box(mix(style.background, style.text, .09f), r.x, r.y, r.w, r.h, 5, true);
        const std::string cut = brush.shorten(name, Small + 1, r.w - 8);
        brush.text(cut, with(style.text, a.chosen.empty() ? .35f : 1), r.x + r.w / 2, r.y + (r.h - brush.measure(cut, Small + 1).y) / 2, Small + 1, Face::Body, Align::Center);
    }
    if (all.list_top <= 0 || all.list_top + Small > body.y + body.h) return;
    const std::string title = all.lines.size() < all.total ? "Peças da cena: " + std::to_string(all.lines.size()) + " de " + std::to_string(all.total) : std::string("Peças da cena");
    brush.text(brush.shorten(title, Small, wide), with(style.text, .7f), body.x + Margin, all.list_top, Small);
    if (!all.total && all.list_top + Small + After + Letter < body.y + body.h) brush.text(brush.shorten("Nenhuma ainda.", Letter, wide), with(style.text, .45f), body.x + Margin, all.list_top + Small + After, Letter);
    for (const PieceList::Line& line : all.lines) {
        const bool chosen = line.id == a.chosen;
        if (chosen) brush.box(mix(style.background, style.accent, .45f), line.box.x, line.box.y, line.box.w, line.box.h, 5, true);
        words(a.label(line.id), line.box, 10 + float(line.depth) * Indent, chosen ? style.text : with(style.text, .85f));
    }
}

int EditorWindow::check(const std::vector<std::string>& requests) {
    if (requests.size() > 1 && !replay(requests[1])) return 1;
    show_play();
    for (int i = 0; i < 3; i++) render();
    return !requests.empty() && save_photo(requests[0]) ? 0 : 1;
}

static std::filesystem::path settings_folder() {
    const char *given = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
    if (given && given[0] == '/') return std::filesystem::path(given) / "atelie";
    return home && home[0] == '/' ? std::filesystem::path(home) / ".config" / "atelie" : std::filesystem::path();
}
int run_editor(int argc, char** argv, EditorWindow& window) {
    Options options;
    options.name = "Ateliê", options.width = 1600, options.height = 900;
    std::vector<std::string> requests;
    const std::vector<std::string> rest = read_options(argc, argv, options);
    for (size_t i = 0; i < rest.size(); i++) {
        if (rest[i] == "--arrumacao" && i + 1 < rest.size()) window.folder = std::filesystem::absolute(rest[++i]);
        else if (rest[i] == "--fichas" && i + 1 < rest.size()) window.cards_folder = std::filesystem::absolute(rest[++i]);
        else if (rest[i] == "--comeco-cena" && i + 1 < rest.size()) window.begin.scene = rest[++i];
        else if (rest[i] == "--comeco-em" && i + 1 < rest.size()) window.begin.at = rest[++i];
        else if (rest[i] == "--comeco-estado" && i + 1 < rest.size()) {
            const std::string& what = rest[++i];            // o arquivo se resolve já: o programa entra na pasta dele antes de abrir
            window.begin.state.push_back(what.ends_with(".partida.toml") ? std::filesystem::absolute(what).string() : what);
        }
        else if (rest[i].rfind("--", 0) == 0) { fprintf(stderr, "Não conheço a opção %s. Há --arrumacao PASTA, --fichas PASTA, --comeco-cena CENA, --comeco-em X,Y,Z, --comeco-estado PARTIDA, --tela LARGURAxALTURA, --sem-janela e --gravar ARQUIVO.\n", rest[i].c_str()); return 2; }
        else if (rest[i].ends_with(".cena.toml") || std::filesystem::is_regular_file(std::filesystem::path(rest[i]) / "projeto.toml")) window.scene_path = std::filesystem::absolute(rest[i]).lexically_normal();
        else if (rest[i].ends_with(".mapa.toml")) window.map.path = std::filesystem::absolute(rest[i]).lexically_normal();
        else requests.push_back(std::filesystem::absolute(rest[i]).string());  // o programa entra na pasta dele antes de abrir
    }
    if (window.folder.empty() && !options.headless) window.folder = settings_folder();
    return run(argc, argv, window, options, requests);
}
}  // namespace atelie
