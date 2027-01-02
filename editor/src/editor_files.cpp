// SPDX-License-Identifier: MIT
// Da janela do editor, o que é do painel Arquivos: abrir cada coisa no lugar dela, trocar de cena e de projeto, e não perder o que falta gravar.
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <set>
#include <utility>

#include "atelie/editor_window.h"
#include "atelie/gpu.h"
#include "atelie/map_tree.h"
#include "atelie/project.h"
#include "atelie/save.h"

namespace atelie {
namespace fs = std::filesystem;
using Kind = FilesDesk::Kind;
static bool holds(const std::string& folder, const std::string& file) { return file == folder || file.starts_with(folder + "/"); }

void EditorWindow::wire_files() {
    files.open = [this](const std::string& file) { open_file(file); };
    log.open_file = tests.open_file = debug.open_file = package.open_file = [this](const std::string& file, int line) { open_file(file, line); };
    files.does = [this](const std::string& button) { do_files(button); };
}
bool EditorWindow::files_say(const std::string& why) { return files.say(why, true), notice = why, false; }

// ---- as telas de outra cena ----
// As imagens de cada vista são numeradas pela ordem em que subiram: com outra cena, tudo recomeça. Só entre dois quadros.
void EditorWindow::renew_views(bool map_too) {
    waitQueueIdle(queue);
    if (map_too) map.remove_pipelines(), map.remove_shaders(), map.close();
    flat.remove_pipelines(), view.remove_pipelines(), view.remove_targets(), flat.remove_shaders(), view.remove_shaders(), flat.close(), view.close();
    view.open(renderer, queue), flat.open(renderer, queue), view.add_shaders(), flat.add_shaders(), view.add_targets(scene_width(), scene_height()), view.add_pipelines(), flat.add_pipelines();
    if (!map_too) return;
    std::string why;
    map.open(renderer, queue, why), map.add_shaders(), map.add_pipelines();
    if (!why.empty()) files_say(why);
}
bool EditorWindow::load_now(const fs::path& scene, bool map_too) {
    stop_play(), let_go(), map.cancel(), dock.cancel();
    const fs::path before = map.project();
    std::string why;
    if (!load(scene, why)) return files_say("Não abriu. " + why);
    renew_views(map_too || map.project() != before);
    editing = placing = -1, typing.clear(), stage.clear(), broken.clear(), notice.clear(), files.say("");
    return true;
}

// ---- não perder nada calado ----
std::string EditorWindow::unsaved_work(bool maps) const {
    std::string all;
    const auto add = [&](const std::string& what) { all += (all.empty() ? "" : ", ") + what; };
    if (arrange->scene().write() != scene_text) add(scene_path.empty() ? "a cena de exemplo" : "a cena " + scene_path.filename().string());
    if (!cards->unsaved().empty()) add("as fichas");
    if (events) for (const std::string& file : events->desk.unsaved()) add(file);
    if (maps) for (const std::string& file : map.unsaved()) add("o mapa " + file);
    return all;
}
bool EditorWindow::save_work(bool maps) {
    if (const std::string why = maps ? map.save_all() : ""; !why.empty()) return files_say(why);
    if (!cards->commit()) return files_say("A ficha não serve: " + cards->message);
    if (!cards->unsaved().empty() && !cards_folder.empty() && !cards->save(cards_folder.string())) return files_say("As fichas não foram gravadas: " + cards->message);
    if (arrange->scene().write() == scene_text) {           // a cena está em dia, e a de exemplo não tem onde se gravar: falta o dos eventos
        const std::string left = events ? events->keep() : "";
        return left.empty() || files_say("Nos eventos, falta: " + left);
    }
    return save() || files_say(notice);
}
// Abrir esta cena fecha os mapas: eles são de outro projeto.
bool EditorWindow::drops_maps(const fs::path& scene) const { return !map.project().empty() && map.project() != project_root(scene); }
void EditorWindow::leave_work(bool maps, std::function<void()> then) {
    const std::string left = events ? events->keep() : "";  // o campo aberto vale; recusado e descartado, `load` o guarda num arquivo ao lado da arrumação
    const bool cell = cards->commit();
    save_cards();
    std::string what = unsaved_work(maps);
    if (!cell) what += (what.empty() ? "" : ", ") + ("a célula aberta das fichas, que não serve: " + cards->message);
    if (!left.empty()) what += (what.empty() ? "" : ", ") + ("nos eventos, " + left);
    if (what.empty()) return then();
    const bool sample = scene_path.empty() && arrange->scene().write() != scene_text;
    start_question();
    ask.show({"Falta gravar: " + what + ".",
              {{"gravar", sample ? "Guardar como" : "Gravar", [this, maps, sample, then] { if (sample) { if (const std::string why = maps ? map.save_all() : ""; why.empty()) save_as(then); else files_say(why); } else if (save_work(maps)) then(); }},
               {"descartar", "Descartar", then},
               {"ficar", "Ficar", {}}}});
}
bool EditorWindow::may_close() {
    if (ask.open()) return false;                           // a pergunta que está na tela se responde antes
    const auto now = std::make_shared<std::optional<bool>>(false);  // vazio depois que esta função volta: aí quem fecha é a resposta
    leave_work(true, [this, now] { if (*now) *now = true; else quit(); });
    return std::exchange(*now, std::nullopt).value();
}
void EditorWindow::start_question() { let_go(), map.cancel(), dock.cancel(); }
bool EditorWindow::asking(const std::vector<char32_t>& letters, bool cancel) {
    if (const auto said = writer.failed()) files_say(*said);
    follow_maker();
    if (const auto reply = dialog.poll()) { ask.drop(); if (const auto then = std::exchange(on_dialog, {})) then(*reply); return true; }
    if (!ask.open()) return false;
    dragging = actions.drag.fingers > 0, drag_in_sight = drag_in_map = false;  // o arrasto que passa por cima da pergunta não é de ninguém
    const bool ctrl = keyboard.down(K_LCTRL) || keyboard.down(K_RCTRL);
    if (ctrl && keyboard.pressed(K_V)) ask.paste(read_clipboard());
    else if (ctrl && keyboard.pressed(K_A)) ask.mark_all();
    else if (!ctrl) ask.write(letters);
    if (cancel) ask.escape();
    else if (keyboard.pressed(K_ENTER) || keyboard.pressed(K_KP_ENTER)) ask.enter();
    else if (const auto where = actions.place(Choose); where && actions.pressed(Choose)) ask.tap(where->x / brush.scale, where->y / brush.scale);
    return true;
}

// ---- abrir ----
bool EditorWindow::open_file(const std::string& asked, int line) {
    if (play) return files_say("Jogando: pare com F5 para abrir outro arquivo.");
    std::string why;
    const std::string file = files.desk.find(asked, why);
    if (file.empty()) return files_say("Não abriu: " + why + ".");
    files.say(""), files.desk.chosen = file;
    const fs::path full = files.desk.root() / file;
    const auto front = [this](const char* panel) { dock.select(panel), focus.give(panel); };
    std::error_code none;
    if (fs::is_directory(full, none)) return files.desk.reveal(file + "/"), files.desk.chosen = file, true;
    switch (FilesDesk::kind_of(file)) {
        case Kind::Scene: {
            const auto point = [this, front, full, line] {  // a peça do trecho em que a linha está
                front("vista");
                std::string unread, id;
                const auto text = line > 0 ? read_safely(full.string(), unread) : std::nullopt;
                if (!text) return;
                size_t from = 0;
                for (int n = 1; n <= line && from < text->size(); n++) {
                    const size_t end = std::min(text->find('\n', from), text->size()), close = text->find(']', from);
                    if ((*text)[from] == '[' && close < end) id = text->substr(from + 1, close - from - 1);
                    from = end + 1;
                }
                if (arrange->scene().pieces.contains(id)) arrange->choose(id);
            };
            if (full == scene_path) return point(), true;
            leave_work(drops_maps(full), [this, full, file, point] { if (load_now(full)) files.desk.reveal(file), point(); });
            return true;
        }
        case Kind::Map: {
            if (!map.show(full, why)) return files_say("Não abriu. " + why);
            return front("mapa"), true;
        }
        case Kind::Cards: {
            if (cards_folder != files.desk.root() / "fichas") return files_say("As fichas abertas são as de " + cards_folder.string() + ".");
            const std::string type = full.filename().string();
            return cards->choose(type.substr(0, type.find('.'))), front("fichas"), true;
        }
        case Kind::Event: {
            if (!events) return files_say("Abra uma cena do projeto, e depois o evento.");
            events->look_outside(), events->refused = false, events->go(file, line), front("eventos");
            return !events->refused || files_say("Não abriu: " + events->message + ".");
        }
        case Kind::Text:
            if (why = writer.open(full.string(), line); !why.empty()) return files_say("Não abriu: " + why + ". O botão Editor de texto escolhe outro.");
            return files.say(file + " foi aberto no editor de texto."), true;
        case Kind::Picture: return files_say(file + " é uma imagem: pinte-a no seu programa de desenho, que a vista mostra a mudança.");
        case Kind::Sound: return files_say(file + " é um som: o editor não o toca. Ele se ouve no jogo.");
        default: return files_say("Não abriu: o editor não conhece arquivo como " + full.filename().string() + ".");
    }
}

// ---- a janela do sistema, ou o caminho escrito ----
void EditorWindow::ask_path(SystemDialog::Kind kind, const std::string& title, const std::string& name, std::function<std::string(const fs::path&, bool)> then, fs::path start) {
    start_question();
    if (start.empty()) start = kind == SystemDialog::Save && !scene_path.empty() ? scene_path.parent_path() : files.desk.root();
    if (const char* home = getenv("HOME"); start.empty() && home) start = home;  // sem projeto aberto
    const auto typed = [this, title, name, start, then](const std::string& why) {
        ask.show({title + ": escreva o caminho. A janela de arquivos do sistema não está disponível.", {{"usar", "Usar", {}}, {"desistir", "Desistir", {}}},
                  [then](const std::string& text) { return !text.starts_with('/') ? std::string("o caminho vem inteiro, desde a /") : then(fs::path(text).lexically_normal(), false); },
                  start.string() + (start.empty() || name.empty() ? "" : "/") + name, why});
    };
#if defined(__linux__) && !defined(__ANDROID__)
    const unsigned long parent = window ? window->handle.window : 0;
#else
    const unsigned long parent = 0;
#endif
    if (!dialog.ask(kind, title, start, name, parent)) return void(files_say("A janela do sistema ainda está aberta: escolha nela, ou feche-a."));
    on_dialog = [this, typed, then](const SystemDialog::Reply& r) {
        if (r.what == SystemDialog::Reply::Missing) return typed("");
        if (r.what == SystemDialog::Reply::Cancelled) return;
        if (const std::string why = then(r.path.lexically_normal(), true); !why.empty()) files_say("Não deu: " + why + ".");
    };
    ask.show({title + ": escolha na janela do sistema.", {{"desistir", "Desistir", [this] { dialog.forget(), on_dialog = {}; }}}});
}
void EditorWindow::ask_folder(const std::string& title, std::function<void(const fs::path&)> then) {
    ask_path(SystemDialog::Folder, title, "", [then](const fs::path& picked, bool) {
        std::error_code none;
        if (!fs::is_directory(picked, none)) return "não há a pasta " + picked.string();
        return then(picked), std::string();
    });
}
void EditorWindow::save_as(std::function<void()> then) {
    if (events) events->keep();
    ask_path(SystemDialog::Save, "Guardar cena como", scene_path.empty() ? "nova.cena.toml" : scene_path.filename().string(), [this, then](const fs::path& picked, bool asked_over) -> std::string {
        fs::path to = picked;
        std::error_code none;
        if (!to.string().ends_with(".cena.toml")) to += ".cena.toml", asked_over = false;  // a janela do sistema perguntou por outro nome
        if (const std::string why = FilesDesk::bad_name(to.filename().string()); !why.empty()) return why;
        if (!fs::is_directory(to.parent_path(), none)) return "não há a pasta " + to.parent_path().string();
        if (!project.empty() && !stays_in(to, project)) return "a cena tem de ficar na pasta do projeto, que é onde está a arte dela";
        if (to != scene_path && !asked_over && fs::exists(fs::symlink_status(to, none))) return "já há " + to.filename().string() + ": escolha outro nome";
        Flaws why;
        if (!arrange->save(to.string(), why)) return why.empty() ? "não consegui gravar" : why[0].say();
        scene_text = arrange->scene().write();              // o que falta gravar já está no disco
        if (then) return then(), std::string();
        leave_work(drops_maps(to), [this, to] { if (load_now(to)) files.desk.reveal(to.lexically_relative(files.desk.root()).generic_string()), files.say("Guardada em " + to.filename().string() + "."); });
        return {};
    });
}

// ---- os botões ----
void EditorWindow::do_files(const std::string& button) {
    if (play) return void(files_say("Jogando: pare com F5 para mexer nos arquivos."));
    files.say("");
    const std::string file = files.desk.chosen;
    if ((button == "nome" || button == "lixeira") && file.empty()) return void(files_say("Escolha antes um arquivo na lista."));
    if (button == "criar") {
        if (files.desk.root().empty()) return void(files_say("Abra antes a pasta de um projeto."));
        start_question();
        Ask::Question q{"Criar o quê?", {}};
        for (const auto& [id, text, what] : {std::tuple{"cena-2d", "Cena 2D", FilesDesk::New::Scene2D}, {"cena-3d", "Cena 3D", FilesDesk::New::Scene3D}, {"mapa", "Mapa", FilesDesk::New::Map}, {"evento", "Evento", FilesDesk::New::Event}, {"script", "Script", FilesDesk::New::Script}, {"texto", "Texto", FilesDesk::New::Text}, {"pasta", "Pasta", FilesDesk::New::Folder}})
            q.buttons.push_back({id, text, [this, what] { create_file(what); }});
        q.buttons.push_back({"desistir", "Desistir", {}});
        ask.show(std::move(q));
    } else if (button == "nome") {
        start_question();
        ask.show({"O nome novo de " + file + ":", {{"mudar", "Mudar", {}}, {"desistir", "Desistir", {}}},
                  [this, file](const std::string& name) { std::string to; const std::string why = files.desk.renamed(file, name, to); if (why.empty()) rename_file(file, to); return why; }, file.substr(file.rfind('/') + 1)});
    } else if (button == "lixeira") trash_file(file);
    else if (button == "novo") ask_new_game({});
    else if (button == "projeto") ask_path(SystemDialog::Folder, "Abrir projeto", "", [this](const fs::path& picked, bool) -> std::string {
        std::error_code none;
        if (!fs::is_regular_file(picked / "projeto.toml", none)) return "não há um projeto.toml em " + picked.string();
        return open_project(picked), std::string();
    });
    else if (button == "guardar") save_as();
    else if (button == "texto") {
        start_question();
        ask.show({"O comando do editor de texto, como code -g {arquivo}:{linha}. Vazio, é o programa do sistema.", {{"usar", "Usar", {}}, {"desistir", "Desistir", {}}}, [this](const std::string& text) {
                      std::string why;
                      const bool blank = text.find_first_not_of(' ') == text.npos;
                      if (!blank && TextEditor::words(text, "", 1, why).empty()) return why;
                      writer.command = blank ? "" : text;
                      if (!folder.empty() && !write_safely((folder / "editor-de-texto.txt").string(), writer.command)) files_say("O editor de texto vale agora, mas não consegui guardar a escolha.");
                      return std::string();
                  }, writer.command});
    }
}
void EditorWindow::open_project(const fs::path& root) {
    leave_work(true, [this, root] { if (load_now(root)) dock.select("vista"), files.say("Projeto aberto: " + root.filename().string() + "."); });
}

// ---- novo projeto ----
void EditorWindow::ask_new_game(NewGame game, const std::string& why) {
    start_question();
    ask.show({"O nome do jogo novo:", {{"seguir", "Seguir", {}}, {"desistir", "Desistir", {}}}, [this, game](const std::string& name) mutable {
                  if (name.find_first_not_of(' ') == name.npos) return std::string("escreva um nome");
                  game.name = name;
                  if (!game.where.empty()) return make_game(game), std::string();  // só o nome não servia
                  Ask::Question q{"Começar de quê?", {}};
                  for (const auto& [id, text] : {std::pair{"2d", "2D simples"}, {"mesa", "Demo de mesa"}, {"acao", "Demo de ação"}})
                      q.buttons.push_back({id, text, [this, game, mold = std::string(id)]() mutable {
                          game.mold = mold;
                          ask_path(SystemDialog::Folder, "Onde criar a pasta do jogo", "", [this, game](const fs::path& where, bool) mutable {
                              std::error_code none;
                              if (!fs::is_directory(where, none)) return "não há a pasta " + where.string();
                              if (access(where.c_str(), W_OK | X_OK)) return "não posso gravar em " + where.string();
                              game.where = where;
                              return make_game(game), std::string();
                          }, files.desk.root().parent_path());
                      }});
                  q.buttons.push_back({"desistir", "Desistir", {}});
                  return ask.show(std::move(q)), std::string();
              }, game.name, why});
}
void EditorWindow::make_game(const NewGame& game) {
    std::string why;
    std::vector<std::string> command = python_command(find_script(program_folder(), "novo.py"), why);
    if (command.empty()) return void(files_say(why));
    if (game.mold == "2d") command.push_back("--2d"); else command.insert(command.end(), {"--demo", game.mold});
    command.insert(command.end(), {"--nova", "--em", game.where.string(), "--", game.name});
    if (!(maker = Process::start(command, why, {"PYTHONIOENCODING=utf-8"}))) return void(files_say("Não criou: " + why));
    making = game, maker_said.clear(), maker_trouble.clear();
    ask.show({"Criando " + game.name + "…", {{"desistir", "Desistir", [this] { maker.reset(), files_say("Parado. O que já estava feito ficou em " + making.where.string() + "."); }}}});
}
void EditorWindow::follow_maker() {
    if (!maker) return;
    constexpr std::string_view Ready = " pronto. Para jogar";
    for (const Process::Line& l : maker->read()) {
        if (l.error) { if (!l.text.empty()) maker_trouble = l.text; }
        else if (const size_t end = l.text.rfind(Ready); end != l.text.npos) maker_said = l.text.substr(0, end);
    }
    if (maker->running()) return;
    const bool well = maker->well() && !maker_said.empty();
    const std::string how = maker->ending();
    maker.reset(), ask.drop();
    if (!well) return ask_new_game(making, !maker_trouble.empty() ? maker_trouble : "o novo.py " + (how.empty() ? "não disse onde pôs o jogo" : how));
    files.say("Projeto criado em " + maker_said + "."), open_project(maker_said);
}
void EditorWindow::create_file(FilesDesk::New what) {
    std::error_code none;
    const std::string chosen = files.desk.chosen;
    const std::string folder = what == FilesDesk::New::Event ? "eventos" : fs::is_directory(files.desk.root() / chosen, none) ? chosen : fs::path(chosen).parent_path().generic_string();
    ask.show({"O nome, sem o fim. Fica em " + (folder.empty() ? "" : folder + "/") + ":", {{"criar", "Criar", {}}, {"desistir", "Desistir", {}}}, [this, what, folder](const std::string& name) {
                  std::string made, why = files.desk.create(what, folder, name, made);
                  if (why.empty() && what != FilesDesk::New::Folder) open_file(made);
                  return why;
              }});
}
static std::string told(const std::vector<FilesDesk::Cite>& all) {
    std::string text;
    for (size_t i = 0; i < all.size() && i < 6; i++) text += (i ? ", " : "") + all[i].file + (all[i].line ? " na linha " + std::to_string(all[i].line) : " pelo nome");
    return text + (all.size() > 6 ? " e em mais " + std::to_string(all.size() - 6) + " lugares" : "");
}
// Mudar o nome ou jogar fora o que está aberto pede que tudo esteja no disco, e abre tudo de novo depois. `to` vazio: vai para a lixeira.
void EditorWindow::moving(const std::string& file, const std::string& to, const std::vector<FilesDesk::Cite>& changed, std::function<bool()> move) {
    std::set<std::string> touched{file};
    for (const FilesDesk::Cite& c : changed) touched.insert(c.file);
    std::error_code none;
    const std::string scene = scene_path.empty() ? "" : scene_path.lexically_relative(files.desk.root()).generic_string();
    bool again = fs::is_directory(files.desk.root() / file, none);
    for (const std::string& t : touched) if (const Kind k = FilesDesk::kind_of(t); t == scene || k == Kind::Map || k == Kind::Event || k == Kind::Cards) again = true;
    if (!again) return void(move());
    leave_work(true, [=, this] {
        const fs::path root = files.desk.root();
        std::string painted = map.path.empty() ? "" : map.path.lexically_relative(root).generic_string();
        if (events) events->keep();
        if (!move()) return;
        const std::string said = files.message, chosen = files.desk.chosen;
        const bool bad = files.refused;
        const auto now = [&](const std::string& f) { return holds(file, f) && !to.empty() ? to + f.substr(file.size()) : f; };
        std::error_code missing;
        map.forget();
        if (!painted.empty() && fs::exists(root / now(painted), missing)) map.path = root / now(painted);
        if (scene_path.empty() || !load_now(root / now(scene), true)) renew_views(true);
        files.desk.chosen = chosen;
        if (!files.refused) files.say(said, bad);
    });
}
void EditorWindow::rename_file(const std::string& file, const std::string& to) {
    const std::vector<FilesDesk::Cite> all = files.desk.cites(file);
    std::vector<FilesDesk::Cite> sure;
    std::copy_if(all.begin(), all.end(), std::back_inserter(sure), [](const FilesDesk::Cite& c) { return c.sure; });
    const auto go = [this, file, to, sure](bool also) {
        moving(file, to, also ? sure : std::vector<FilesDesk::Cite>{}, [this, file, to, also] {
            std::string left;
            if (const std::string why = files.desk.rename(file, to, also, left); !why.empty()) return files_say("Não mudou: " + why + ".");
            if (!left.empty()) return files_say("O nome mudou, mas não consegui trocá-lo em " + left + "."), true;
            return files.say(file + " agora é " + to + "."), true;
        });
    };
    if (all.empty()) return go(false);
    Ask::Question q{file + " é citado em " + told(all) + "." + (sure.size() < all.size() ? " Nem todos se trocam com segurança: confira à mão os que sobrarem." : ""), {}};
    if (!sure.empty()) q.buttons.push_back({"trocar", "Mudar e trocar neles", [go] { go(true); }});
    q.buttons.push_back({"so-nome", "Mudar só o nome", [go] { go(false); }}), q.buttons.push_back({"desistir", "Desistir", {}});
    ask.show(std::move(q));
}
void EditorWindow::trash_file(const std::string& file) {
    if (!scene_path.empty() && holds(file, scene_path.lexically_relative(files.desk.root()).generic_string())) return void(files_say("A cena aberta fica aí: abra outra antes."));
    const auto go = [this, file] {
        moving(file, "", {}, [this, file] {
            if (const std::string why = files.desk.trash(file); !why.empty()) return files_say("Não foi para a lixeira: " + why + ".");
            return files.say(file + " foi para a lixeira do sistema."), true;
        });
    };
    const std::vector<FilesDesk::Cite> all = files.desk.cites(file);
    if (all.empty()) return go();
    start_question();
    ask.show({file + " é citado em " + told(all) + ".", {{"lixeira", "Mandar mesmo assim", go}, {"desistir", "Desistir", {}}}});
}
void EditorWindow::file_keys() {
    using Key = FilesPanel::Key;
    static constexpr struct { InputEnum key; Key does; } Keys[] = {{K_ENTER, Key::Enter}, {K_KP_ENTER, Key::Enter}, {K_UPARROW, Key::Up}, {K_DOWNARROW, Key::Down}, {K_PGUP, Key::PageUp}, {K_PGDN, Key::PageDown}, {K_F2, Key::F2}, {K_DEL, Key::Delete}};
    for (const auto& k : Keys) if (keyboard.pressed(k.key)) return files.press(k.does);
    if (const int turn = int(keyboard.down(MOUSE_WHEEL_DOWN)) - int(keyboard.down(MOUSE_WHEEL_UP))) files.scroll(3 * turn);
}
}  // namespace atelie
