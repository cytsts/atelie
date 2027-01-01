// SPDX-License-Identifier: MIT
#include "atelie/editor_window.h"

#include <cstdio>
#include <cstdlib>

#include "atelie/dock_view.h"
#include "atelie/gpu.h"

namespace atelie {
// Peças e propriedades dos lados, a vista no meio com as fichas atrás dela, e embaixo o que se consulta de vez em quando.
static const char* const Usual = "atelie-paineis 1\nlado 0.18\n  abas 0 pecas\n  pilha 0.74\n    lado 0.77\n      abas 0 vista fichas\n      abas 0 propriedades\n    abas 0 arquivos conversa\n";
static const char* const CardsPanel = "fichas";

EditorWindow::EditorWindow() : dock({{"pecas", "Peças"}, {"vista", "Vista"}, {"propriedades", "Propriedades"}, {"arquivos", "Arquivos"}, {"conversa", "Conversa"}, {CardsPanel, "Fichas"}}, Usual) {}

bool EditorWindow::open() {
    if (!brush.open({"Fonts/NotoSans-Regular.ttf"})) return fail("Falta a letra NotoSans-Regular.ttf ao lado do programa.");
    on_gpu.open(renderer, brush);
    actions.bind(Choose, {Source::tap()}), actions.bind(Cancel, {K_ESCAPE}), actions.bind(Fullscreen, {K_F11});
    actions.quick_tap = 3600;                               // com o mouse, um clique demorado ainda é um clique
    if (!folder.empty()) dock.load(folder);                 // sem arquivo, ou com um que não se entende, fica a arrumação padrão
    if (cards_folder.empty()) return true;
    Flaws flaws;
    auto read = Cards::load(cards_folder.string(), flaws);  // fichas com defeito não abrem pela metade: a pessoa conserta o arquivo, com a linha na mão
    for (const Flaw& flaw : flaws) fprintf(stderr, "%s/%s\n", cards_folder.string().c_str(), flaw.say().c_str());
    if (!read) return fail("As fichas de " + cards_folder.string() + " têm defeito: " + flaws.at(0).say());
    editor = Editor({}, nullptr, {}, std::move(*read));
    return true;
}
void EditorWindow::close() { on_gpu.close(); }
void EditorWindow::add_shaders() { on_gpu.add_shaders(); }
void EditorWindow::remove_shaders() { on_gpu.remove_shaders(); }
void EditorWindow::add_targets(int w, int h) { image = make_target(renderer, TinyImageFormat_R8G8B8A8_UNORM, w, h, "janela do editor"), brush.begin(w, h); }
void EditorWindow::remove_targets() { release(renderer, image); }
void EditorWindow::add_pipelines() { on_gpu.add_pipelines(); }
void EditorWindow::remove_pipelines() { on_gpu.remove_pipelines(); }

void EditorWindow::update(float) {
    const float s = brush.scale;                            // o ponteiro vem em pontos da janela, e os painéis estão na unidade do pincel
    dock.place({0, 0, float(width()) / s, float(height()) / s});
    if (actions.pressed(Cancel) || !keyboard.focused) dock.cancel();
    if (actions.pressed(Fullscreen)) toggle_fullscreen();
    const Actions::Drag& d = actions.drag;
    bool changed = dock.drag(d.fingers > 0, d.from.x / s, d.from.y / s, d.at.x / s, d.at.y / s);
    if (const auto where = actions.place(Choose); where && actions.pressed(Choose)) changed |= dock.tap(where->x / s, where->y / s);
    if (changed && !folder.empty() && !dock.save(folder)) fprintf(stderr, "Não deu para guardar a arrumação dos painéis em %s\n", folder.string().c_str());
    use_cards(s);
}
void EditorWindow::use_cards(float s) {
    const std::vector<char32_t> letters = has_window() ? typed.read() : std::vector<char32_t>();  // lidas sempre: as de antes não caem na célula que abrir depois
    const Dock::Pane* pane = dock.pane(CardsPanel);
    if (!pane || pane->tabs[size_t(pane->active)] != CardsPanel || !dock.carried().empty()) return;
    const int before = cards.changes;
    const bool control = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL);
    cards.place(pane->body);
    if (const auto where = actions.place(Choose); where && actions.pressed(Choose)) cards.tap(where->x / s, where->y / s);
    cards.write(letters);
    static constexpr struct { InputEnum key; CardTable::Key does; } Keys[] = {{K_ENTER, CardTable::Key::Enter}, {K_KP_ENTER, CardTable::Key::Enter}, {K_ESCAPE, CardTable::Key::Escape}, {K_UPARROW, CardTable::Key::Up}, {K_DOWNARROW, CardTable::Key::Down},
                                                                                {K_LEFTARROW, CardTable::Key::Left}, {K_RIGHTARROW, CardTable::Key::Right}, {K_PGUP, CardTable::Key::PageUp}, {K_PGDN, CardTable::Key::PageDown}};
    for (const auto& k : Keys) if (keyboard.pressed(k.key)) cards.press(k.does);
    if (const int turn = int(keyboard.down(MOUSE_WHEEL_DOWN)) - int(keyboard.down(MOUSE_WHEEL_UP))) cards.scroll(3 * turn);
    if (control && keyboard.pressed(K_Z)) cards.undo();
    if (control && keyboard.pressed(K_Y)) cards.redo();
    if (cards.changes == before || cards_folder.empty()) return;
    Flaws flaws;                                            // como a arrumação: gravado a cada mudança, e só o arquivo que mudou
    if (!editor.cards().save(cards_folder.string(), flaws)) fprintf(stderr, "Não deu para gravar as fichas em %s: %s\n", cards_folder.string().c_str(), flaws.at(0).say().c_str());
}
RenderTarget* EditorWindow::draw(Cmd* cmd, int frame) {
    brush.begin(width(), height());
    dock.place({0, 0, brush.width, brush.height});
    draw_dock(brush, dock, [this](const std::string& panel, Rect body) { paint_panel(panel, body); });
    transition(cmd, {{image, RESOURCE_STATE_SHADER_RESOURCE, RESOURCE_STATE_RENDER_TARGET}}), bind_targets(cmd, {image}, LOAD_ACTION_CLEAR);
    on_gpu.draw(cmd, frame, brush, width(), height());
    unbind_targets(cmd), transition(cmd, {{image, RESOURCE_STATE_RENDER_TARGET, RESOURCE_STATE_SHADER_RESOURCE}});
    return image;
}
void EditorWindow::paint_panel(const std::string& panel, Rect body) {  // os outros estão vazios, por enquanto: só o nome, apagado, no meio
    if (panel == CardsPanel) return cards.place(body), draw_cards(brush, cards);
    const std::string title = brush.shorten(dock.title(panel), 30, body.w - 24, Face::Title);
    if (body.h > 60) brush.text(title, with(brush.style.text, .22f), body.x + body.w / 2, body.y + body.h / 2 - 18, 30, Face::Title, Align::Center);
}
int EditorWindow::check(const std::vector<std::string>& requests) {
    if (requests.size() > 1 && !replay(requests[1])) return 1;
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
        else if (rest[i].rfind("--", 0) == 0) { fprintf(stderr, "Não conheço a opção %s. Há --arrumacao PASTA, --fichas PASTA, --tela LARGURAxALTURA, --sem-janela e --gravar ARQUIVO.\n", rest[i].c_str()); return 2; }
        else requests.push_back(std::filesystem::absolute(rest[i]).string());  // o programa entra na pasta dele antes de abrir
    }
    if (window.folder.empty() && !options.headless) window.folder = settings_folder();
    return run(argc, argv, window, options, requests);
}
}  // namespace atelie
