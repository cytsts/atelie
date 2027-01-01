// SPDX-License-Identifier: MIT
#include "atelie/game_options.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>

#include "atelie/image.h"
#include "atelie/keyboard.h"
#include "atelie/save.h"

namespace atelie {
constexpr const char* Levels[] = {"celular", "medio", "alto"};
constexpr float Patience = 1;                               // segundos depois da última mudança até gravar: arrastar o volume não grava cem vezes

// ---- as teclas ----
static bool of_pad(InputEnum k) { return std::string_view(Keyboard::name(k)).starts_with("GPAD_"); }
// As que se pode escolher. Esc desiste, F11 enche a tela e Start sai: ficam de fora.
static bool eligible(InputEnum k) {
    if (of_pad(k)) return k != GPAD_START && !(k >= GPAD_LX && k <= GPAD_RY);
    return std::string_view(Keyboard::name(k)).starts_with("K_") && k != K_ESCAPE && k != K_F11;
}
static std::string every(bool pad) {
    std::string o;
    for (int k = 1; k < Keyboard::Count; k++) if (const auto key = InputEnum(k); eligible(key) && of_pad(key) == pad) o += (o.empty() ? "" : " ") + std::string(Keyboard::name(key));
    return o;
}
static InputEnum named(const std::string& name) { for (int k = 1; k < Keyboard::Count; k++) if (name == Keyboard::name(InputEnum(k))) return InputEnum(k); return INPUT_NONE; }
static InputEnum main_of(size_t input, bool pad) { for (const Source& s : Game::sources(input)) if (s.kind == Source::Key && of_pad(s.input) == pad) return s.input; return INPUT_NONE; }
static std::string key_field(size_t input, bool pad) { return std::string(pad ? "botoes." : "teclas.") + Game::Inputs[input]; }
static std::string control_of(std::string field) { std::replace(field.begin(), field.end(), '.', '-'); return field; }

std::string GameOptions::label(const Game& game, const std::string& key) const {
    const size_t cut = key.find('_') + 1;
    std::string low = key.substr(cut);
    for (char& c : low) c = char(std::tolower(uint8_t(c)));
    if (const std::string name = (key[0] == 'K' ? "tecla." : "botao.") + low; game.languages.has(name)) return game.languages.text(name);
    std::string raw = key.substr(cut);
    std::replace(raw.begin(), raw.end(), '_', ' ');
    return raw;
}
std::string GameOptions::repeated(const Game& game) const {
    for (const bool pad : {false, true}) for (size_t a = 0; a < std::size(Game::Inputs); a++) for (size_t b = a + 1; b < std::size(Game::Inputs); b++)
        if (const std::string k = game.settings.text(key_field(a, pad)); k == game.settings.text(key_field(b, pad)))
            return game.languages.text("opcoes.repetida", {label(game, k), game.languages.text(std::string("acao.") + Game::Inputs[a]), game.languages.text(std::string("acao.") + Game::Inputs[b])});
    return "";
}

// ---- o arquivo da pessoa ----
std::string person_folder(const std::string& name) {
    const char *data = std::getenv("XDG_DATA_HOME"), *home = std::getenv("HOME");
    std::string s = data && *data == '/' ? data : std::string(home ? home : ".") + "/.local/share";
    s += "/atelie/";
    for (const char c : name) {                             // o espaço vira -, e os outros sinais, o código deles: dois nomes não caem na mesma pasta
        if (c == ' ') s += '-'; else if (uint8_t(c) >= 0x80 || c == '_' || std::isalnum(uint8_t(c))) s += c;
        else s += '%', s += "0123456789ABCDEF"[uint8_t(c) >> 4], s += "0123456789ABCDEF"[uint8_t(c) & 15];
    }
    return s;
}
std::array<float, 5> person_volumes(const Settings& s) {
    const auto part = [&](const char* field) { return s.find(field) ? float(s.number(field) / 100) : 1.f; };
    const float effects = part("som.efeitos");
    return {part("som.geral"), part("som.musica"), effects, effects, effects};
}
void GameOptions::read(Game& game) {
    Settings& s = game.settings;
    file = person_folder(game.project.name) + "/opcoes.toml", s.reset("");
    std::error_code none;
    if (!std::filesystem::exists(file, none)) return;
    const auto bytes = load_file(file);
    Flaws flaws;
    if (s.read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, flaws)) return;
    std::filesystem::rename(file, file + ".antes", none);   // nada se perde: o estragado fica ao lado
    const std::string why = "As opções voltaram ao padrão, porque o arquivo delas estragou: " + flaws[0].say();
    if (none) { game.trouble(why + ". Não consegui pô-lo ao lado, e por isso as de agora não serão guardadas: tire-o de " + file), file.clear(); return; }
    game.trouble(why + ". Ele ficou em opcoes.toml.antes.");
    fresh = true;
}
void GameOptions::save(Game& game) {
    if (file.empty()) return;
    if (write_safely(file, game.settings.write())) { saved = game.settings.changes(), quiet = 0; return; }
    saved = size_t(-1), quiet = -60;                        // tenta de novo daqui a um minuto, na próxima mudança e ao fechar
    game.trouble("Não consegui guardar as opções em " + file);
}

// ---- entrar no jogo ----
GameOptions::GameOptions(GameScreens& all) : screens(all) { all.first = [this](Game& g, const ScreenEvent& e) { return act(g, e); }; }

void GameOptions::offer(Game& game, std::vector<ScriptFunction>& list) {
    Settings& s = game.settings;
    if (project != game.path("")) {
        project = game.path("");
        for (const std::string& wrong : game.languages.load(project, [&](const std::string& f) { return game.inside(f); })) game.trouble(wrong);
        const auto base = game.project.fields.find("idioma.base");
        const auto* code = base == game.project.fields.end() ? nullptr : base->second.as<std::string>();
        game.languages.base = code ? *code : "pt-BR";
        std::string codes;
        for (const Language& l : game.languages.all) codes += (codes.empty() ? "" : " ") + l.code;
        s.offer({"video.cheia", "tela cheia", Rule::Yes}, false), s.offer({"video.sincronia", "um quadro por vez que a tela mostra", Rule::Yes}, true);
        s.offer({"video.nivel", "celular, medio ou alto; vazio, o que a placa pede", Rule::Text, 0, 20}, "", "celular medio alto");
        for (const char* f : {"som.geral", "som.musica", "som.efeitos"}) s.offer({f, "o volume, de 0 a 100", Rule::Number, 0, 100}, 100);
        s.offer({"idioma.atual", "o código do idioma; vazio, o do computador", Rule::Text, 0, 35}, "", codes);
        for (size_t i = 0; i < std::size(Game::Inputs); i++) for (const bool pad : {false, true}) s.offer({key_field(i, pad), "como K_SPACE ou GPAD_A", Rule::Text, 1, 40}, Keyboard::name(main_of(i, pad)), every(pad));
        read(game);
        saved = s.changes();
    }
    const auto text = [](const Arguments& with, const char* name) { return *with.find(name)->second.as<std::string>(); };
    const Rule name{"nome", "a opção, como som.geral", Rule::Text, 1, 80};
    list.push_back({"abrir_opcoes", "Abre a tela de Opções.", {}, "", [this](const Arguments&) { return ScriptReply{std::nullopt, screens.screens.open(Screen)}; }});
    list.push_back({"opcao", "Diz o que a pessoa escolheu numa opção.", {name}, "o valor", [&s, text](const Arguments& with) {
                        const std::string field = text(with, "nome");
                        return s.find(field) ? ScriptReply{s.value(field), ""} : ScriptReply{std::nullopt, "não há a opção " + field};
                    }});
    list.push_back({"mudar_opcao", "Muda uma opção, como se a pessoa a tivesse escolhido.", {name, {"valor", "o valor novo", Rule::Any, -1e300, 1e300}}, "", [&s, text](const Arguments& with) { return ScriptReply{std::nullopt, s.set(text(with, "nome"), with.find("valor")->second)}; }});
    std::vector<Rule> rules{{"chave", "a do arquivo do idioma, como jogo.total", Rule::Text, 1, 200}};
    for (const char* place : {"um", "dois", "tres", "quatro"}) rules.push_back({place, "o texto ou o número que entra no lugar", Rule::Any, -1e300, 1e300, false});
    list.push_back({"texto", "Dá um texto do jogo no idioma de agora.", rules, "o texto", [&game, text](const Arguments& with) {
                        const std::string key = text(with, "chave");
                        if (!game.languages.has(key)) return ScriptReply{std::nullopt, "não há o texto " + key};
                        std::vector<std::string> in;
                        for (const char* place : {"um", "dois", "tres", "quatro"}) {
                            const auto v = with.find(place);
                            if (v == with.end()) break;
                            const auto* words = v->second.as<std::string>();
                            const auto* number = v->second.as<double>();
                            in.push_back(words ? *words : number ? game.languages.number(*number) : v->second.write());
                        }
                        return ScriptReply{Value(game.languages.text(key, in)), ""};
                    }});
}
// Só agora todos os módulos já ofereceram as deles.
void GameOptions::open(Game& game) {
    for (const std::string& wrong : std::exchange(game.settings.refused, {})) game.trouble(wrong);
    for (const std::string& wrong : game.settings.mend("idioma.atual")) game.trouble("opcoes.toml: " + wrong + "; ficou o padrão"), fresh = true;
    apply(game);                                            // o idioma cujo arquivo veio com defeito continua escolhido: volta quando o arquivo voltar
    if (std::exchange(fresh, false)) save(game);
    if (!screens.screens.find(Screen)) screens.screens.put(Screen, ready(game));
    show(game);
}
void GameOptions::close(Game& game) {
    waiting.clear();
    if (saved != game.settings.changes()) save(game);
}
// A tecla escolhida toma o lugar da principal. As outras da ação, como as setas, continuam valendo, menos a que a pessoa deu a alguém.
void GameOptions::apply(Game& game) {
    const Settings& s = game.settings;
    applied = s.changes();
    std::vector<InputEnum> given;
    for (size_t i = 0; i < std::size(Game::Inputs); i++) for (const bool pad : {false, true}) given.push_back(named(s.text(key_field(i, pad))));
    for (size_t i = 0; i < std::size(Game::Inputs); i++) {
        std::vector<Source>& now = game.origins[i];
        now = {given[i * 2], given[i * 2 + 1]};
        for (const Source& from : Game::sources(i)) if (from.kind != Source::Key || (from.input != main_of(i, false) && from.input != main_of(i, true) && std::find(given.begin(), given.end(), from.input) == given.end())) now.push_back(from);
    }
    const std::string chosen = s.text("idioma.atual");
    game.languages.use(chosen.empty() ? computer_language() : chosen);
}

// ---- a tela ----
GameScreen GameOptions::ready(const Game& game) const {
    GameScreen s;
    s.built_in = true;
    s.change(GameScreen::Itself, "fundo", .75);
    s.add("quadro", "caixa", "", {{"largura", 1180}}), s.add("titulo", "texto", "quadro", {{"texto", "@opcoes.titulo"}, {"tamanho", "titulo"}}), s.add("partes", "abas", "quadro");
    const auto tab = [&](const char* id, const char* words) { s.add(id, "aba", "partes", {{"texto", words}}); };
    const auto one = [&](const std::string& field, const char* kind, const std::string& in, const std::string& words) { s.add(control_of(field), kind, in, {{"texto", words}}); };
    tab("imagem", "@opcoes.video"), one("video.cheia", "ligar", "imagem", "@opcoes.cheia"), one("video.sincronia", "ligar", "imagem", "@opcoes.sincronia");
    s.add("nome-nivel", "texto", "imagem", {{"texto", "@opcoes.nivel"}}), s.add("video-nivel", "lista", "imagem", {{"linhas", 3}});
    tab("som", "@opcoes.som");
    for (const auto& [field, words] : {std::pair{"som.geral", "@opcoes.geral"}, std::pair{"som.musica", "@opcoes.musica"}, std::pair{"som.efeitos", "@opcoes.sons"}}) s.add(control_of(field), "deslizante", "som", {{"texto", words}, {"passo", 5}});
    tab("teclas", "@opcoes.teclas"), s.add("teclas-aviso", "texto", "teclas", {{"visivel", false}});
    for (size_t i = 0; i < std::size(Game::Inputs); i++) {
        const std::string action = Game::Inputs[i], row = "linha-" + action;
        s.add(row, "caixa", "teclas", {{"linha", true}, {"moldura", false}}), s.add("nome-" + action, "texto", row, {{"texto", "@acao." + action}});
        s.add(control_of(key_field(i, false)), "botao", row), s.add(control_of(key_field(i, true)), "botao", row);
    }
    s.add("teclas-padrao", "botao", "teclas", {{"texto", "@opcoes.padrao"}});
    if (!game.settings.switches().empty()) tab("efeitos", "@opcoes.efeitos");
    for (const Settings::Switch& w : game.settings.switches()) {
        one(w.field, "ligar", "efeitos", w.name);
        if (!w.about.empty()) s.add("sobre-" + control_of(w.field), "texto", "efeitos", {{"texto", w.about}, {"tamanho", "pequeno"}});
    }
    if (game.languages.all.size() > 1) tab("idioma", "@opcoes.idioma"), s.add("idioma-atual", "lista", "idioma", {{"linhas", double(std::min(game.languages.all.size(), size_t(6)))}});
    s.add("voltar", "botao", "quadro", {{"texto", "@opcoes.voltar"}}), s.change(GameScreen::Itself, "volta", "voltar");
    return s;
}
void GameOptions::show(Game& game) {
    GameScreen& s = *screens.screens.find(Screen);
    const auto put = [&](const std::string& id, const char* field, const Value& v) { if (s.read(id, field) != v) s.change(id, field, v); };
    for (const Control& c : std::vector<Control>(s.controls())) {
        std::string field = c.id;
        if (const size_t cut = field.find('-'); cut != field.npos) field[cut] = '.';
        if (c.id == "teclas-aviso") {
            const std::string words = repeated(game);
            put(c.id, "texto", words), put(c.id, "visivel", !words.empty());
        } else if (c.id == "video-nivel" && c.kind == Control::List) {
            const std::string now = game.settings.text(field);
            put(c.id, "itens", Value::Texts{"@nivel.celular", "@nivel.medio", "@nivel.alto"});
            put(c.id, "escolhido", 1 + int(now.empty() ? size_t(level) : size_t(std::find(Levels, Levels + 3, now) - Levels)));
        } else if (c.id == "idioma-atual" && c.kind == Control::List) {
            Value::Texts names;
            int at = 0;
            for (const Language& l : game.languages.all) { names.push_back(l.name); if (l.code == game.languages.code()) at = int(names.size()); }
            put(c.id, "itens", names), put(c.id, "escolhido", at);
        } else if (!game.settings.find(field)) continue;
        else if (c.kind == Control::Switch) put(c.id, "ligado", game.settings.yes(field));
        else if (c.kind == Control::Slider) put(c.id, "valor", game.settings.number(field));
        else if (c.kind == Control::Button) put(c.id, "texto", field == waiting ? "@opcoes.aperte" : label(game, game.settings.text(field)));
    }
}
bool GameOptions::act(Game& game, const ScreenEvent& e) {
    if (e.screen != Screen) return false;
    Settings& s = game.settings;
    std::string field = e.control;
    if (const size_t cut = field.find('-'); cut != field.npos) field[cut] = '.';
    const auto* row = e.value.as<double>();
    if (field == "voltar") screens.screens.close(Screen);
    else if (field == "teclas.padrao") s.reset("teclas."), s.reset("botoes.");
    else if (field == "video.nivel" && row) s.set(field, Levels[std::clamp(int(*row), 1, 3) - 1]);
    else if (field == "idioma.atual" && row && *row >= 1 && size_t(*row) <= game.languages.all.size()) s.set(field, game.languages.all[size_t(*row) - 1].code);
    else if (!s.find(field)) return e.control == "partes" && screens.screens.find(Screen)->built_in;  // na pronta, trocar de aba não é assunto do script; o que ele pôs nela é
    else if (field.starts_with("teclas.") || field.starts_with("botoes.")) waiting = field, listening = false;
    else s.set(field, e.value);
    return true;
}
void GameOptions::capture(Game& game, GameFrame& f) {
    f.taken = f.held = true;
    if (!std::exchange(listening, true)) { held = f.actions.held; return; }  // a que acionou o botão ainda está apertada
    const bool pad = waiting.starts_with("botoes.");
    bool stop = f.actions.lost || screens.touched || !screens.screens.is_open(Screen);
    for (const InputEnum k : f.actions.held) {
        if (std::find(held.begin(), held.end(), k) != held.end() || k == K_F11 || (!of_pad(k) && !std::string_view(Keyboard::name(k)).starts_with("K_"))) continue;
        if (!stop && eligible(k) && of_pad(k) == pad) game.settings.set(waiting, Keyboard::name(k));
        stop = true;                                        // Esc, ou a do outro aparelho: desiste
        break;
    }
    held = f.actions.held;
    if (stop) waiting.clear();
}
void GameOptions::input(Game& game, GameFrame& f) {
    if (!waiting.empty()) capture(game, f);
    level = f.view.level;
    if (applied != game.settings.changes()) apply(game), quiet = 0;
    if (std::exchange(bound, applied) != applied) game.bind(f.actions), show(game);
    if (screens.screens.is_open(Screen)) show(game);
    if (saved != game.settings.changes() && (quiet += f.seconds) > Patience) save(game);
}
}  // namespace atelie
