// SPDX-License-Identifier: MIT
#include "atelie/conversation.h"

#include <algorithm>
#include <cmath>

namespace atelie {
constexpr int Advance = Game::FirstFree + 40;               // a ação de seguir com a fala, longe das dos outros módulos
static size_t letter_size(char c) { const auto b = uint8_t(c); return b < 0x80 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4; }
static size_t letters(const std::string& s) { return size_t(std::count_if(s.begin(), s.end(), [](char c) { return (uint8_t(c) & 0xC0) != 0x80; })); }

// O que já está pronto para ler, e que a tela não deve procurar nos idiomas: um nome ou uma página que começa por @.
static std::string plain(std::string s) { return s.starts_with('@') ? "@" + s : s; }
static Value::Texts plain(std::vector<std::string> all) { for (std::string& s : all) s = plain(std::move(s)); return all; }
// Onde partir estas linhas: no fim da última frase, se com ela se passa da metade das letras; senão, na última pausa do quarto do fim. A linha, e o byte dela; sem um lugar assim, nada.
static std::optional<std::pair<size_t, size_t>> pause(const std::vector<std::string>& lines, size_t total) {
    std::optional<std::pair<size_t, size_t>> best, other;
    size_t before = 0;
    for (size_t l = 0; l < lines.size(); before += letters(lines[l++])) for (size_t i = 0; i < lines[l].size();) {
        const std::string_view rest = std::string_view(lines[l]).substr(i);
        size_t end = i + (rest.starts_with("…") ? 3 : rest[0] == '.' || rest[0] == '!' || rest[0] == '?' ? 1 : 0);
        if (end == i) {
            if ((rest[0] == ',' || rest[0] == ';' || rest[0] == ':') && (rest.size() == 1 || rest[1] == ' ') && (before + letters(lines[l].substr(0, i + 1))) * 4 >= total * 3) other = {l, i + 1};
            i += letter_size(rest[0]);
            continue;
        }
        for (bool more = true; more;) { more = false; for (const std::string_view close : {"\"", "'", ")", "”", "»", ".", "!", "?", "…"}) if (std::string_view(lines[l]).substr(end).starts_with(close)) end += close.size(), more = true; }
        if ((end == lines[l].size() || lines[l][end] == ' ') && (before + letters(lines[l].substr(0, end))) * 2 >= total) best = {l, end};
        i = end;
    }
    return best ? best : other;
}

void Conversation::ready(Game&) {
    if (!screens.screens.find(Talk)) {
        GameScreen s;
        s.built_in = true;
        s.change(GameScreen::Itself, "fundo", 0);
        s.add("quadro", "caixa", "", {{"largura", 1400}, {"ancora", "baixo"}, {"linha", true}});
        s.add("rosto", "imagem", "quadro", {{"largura", 200}, {"altura", 200}, {"visivel", false}});
        s.add("falas", "caixa", "quadro", {{"moldura", false}});
        s.add("quem", "texto", "falas", {{"tamanho", "pequeno"}, {"visivel", false}}), s.add("texto", "texto", "falas");
        s.add("opcoes", "lista", "falas", {{"visivel", false}}), s.add("numero", "deslizante", "falas", {{"visivel", false}}), s.add("certo", "botao", "falas", {{"texto", "@conversa.certo"}, {"visivel", false}});
        screens.screens.put(Talk, std::move(s));
    }
    if (!screens.screens.find(Shop)) {
        GameScreen s;
        s.built_in = true;
        s.add("quadro", "caixa", "", {{"largura", 1100}}), s.add("titulo", "texto", "quadro", {{"texto", "@loja.titulo"}, {"tamanho", "titulo"}}), s.add("dinheiro", "texto", "quadro"), s.add("partes", "abas", "quadro");
        s.add("comprar", "aba", "partes", {{"texto", "@loja.comprar"}}), s.add("compra", "lista", "comprar", {{"linhas", 5}});
        s.add("vender", "aba", "partes", {{"texto", "@loja.vender"}}), s.add("venda", "lista", "vender", {{"linhas", 5}});
        s.add("sobre", "texto", "quadro"), s.add("sair", "botao", "quadro", {{"texto", "@loja.sair"}}), s.change(GameScreen::Itself, "volta", "sair");
        screens.screens.put(Shop, std::move(s));
    }
}
// A tela do projeto pode não ter alguma parte, como o rosto: o que falta nela não aparece, e nada mais muda.
void Conversation::put(const char* screen, const char* id, const char* field, const Value& v) {
    GameScreen* s = screens.screens.find(screen);
    if (s && s->find(id) && s->read(id, field) != v) s->change(id, field, v);
}
void Conversation::close() { screens.screens.close(Talk), screens.screens.close(Shop), asked.reset(), reply.reset(), rest.clear(), reading = false; }

void Conversation::begin(Game& game, const StoryAsk& a, const Story& story) {
    asked = a, reply.reset();
    const bool shop = a.kind == StoryAsk::Shop, choose = a.kind == StoryAsk::Choose, number = a.kind == StoryAsk::Number;
    if (shop) {
        screens.screens.close(Talk), goods = a.options, buying = true, chosen = 0;
        put(Shop, "vender", "visivel", a.sells), put(Shop, "sobre", "texto", ""), put(Shop, "partes", "escolhida", "comprar"), stock(game, story);
    } else {
        reading = a.kind == StoryAsk::Say || (number && !a.text.empty());  // a pergunta do número se lê como uma fala, e o número vem quando ela acaba
        if (reading) rest = a.text, shown = 0;
        if (a.kind == StoryAsk::Say || !screens.screens.is_open(Talk)) {
            put(Talk, "quem", "texto", plain(a.who)), put(Talk, "quem", "visivel", !a.who.empty());
            if (!a.face.empty()) put(Talk, "rosto", "figura", a.face);
            put(Talk, "rosto", "visivel", !a.face.empty()), put(Talk, "texto", "texto", "");
        }
        if (choose) put(Talk, "opcoes", "quebra", true), put(Talk, "opcoes", "itens", plain(a.options)), put(Talk, "opcoes", "escolhido", 0);
        if (number) {                                       // cada limite muda sem que o valor, ou o outro limite, fique de fora no meio
            put(Talk, "numero", "de", std::min(a.least, -1e6)), put(Talk, "numero", "ate", std::max(a.most, 1e6)), put(Talk, "numero", "passo", 1), put(Talk, "numero", "valor", a.least), put(Talk, "numero", "de", a.least), put(Talk, "numero", "ate", a.most);
        }
        put(Talk, "opcoes", "visivel", choose), put(Talk, "numero", "visivel", number && !reading), put(Talk, "certo", "visivel", number && !reading);
    }
    if (const char* which = shop ? Shop : Talk; !screens.screens.is_open(which)) if (const std::string why = screens.screens.open(which); !why.empty()) game.trouble(why), answer(1);
}
void Conversation::stock(Game& game, const Story& story) {
    const Languages& l = game.languages;
    const Tales& tales = story.book();
    const auto line = [&](const std::string& item, long long price) { return l.text("loja.linha", {l.say(tales.card_name(item)), l.number(double(price)), l.number(double(story.count(item)))}); };
    Value::Texts buy, sell;
    mine.clear();
    for (const std::string& item : goods) buy.push_back(line(item, std::max(0LL, tales.price(item))));
    for (const auto* all : {&story.state.bag, &story.state.kept}) for (const auto& [item, n] : *all) if (tales.price(item) > 0) mine.push_back(item), sell.push_back(line(item, story.sale_price(item)));
    put(Shop, "dinheiro", "texto", plain(l.text("loja.dinheiro", {l.number(double(story.state.money))})));
    for (const char* list : {"compra", "venda"}) put(Shop, list, "quebra", true);
    put(Shop, "compra", "itens", plain(buy)), put(Shop, "venda", "itens", plain(sell)), put(Shop, "venda", "visivel", !sell.empty());
}
bool Conversation::event(Game& game, const ScreenEvent& e, Story& story) {
    if (e.screen != Talk && e.screen != Shop) return false;
    const auto* n = e.value.as<double>();
    if (!asked) return true;
    if (e.screen == Talk) {
        if (asked->kind == StoryAsk::Choose && e.control == "opcoes" && n) answer(*n);
        else if (asked->kind == StoryAsk::Number && e.control == "certo") { const auto v = screens.screens.find(Talk)->read("numero", "valor"); const double* at = v ? v->as<double>() : nullptr; answer(at ? *at : asked->least); }
        else return asked->kind != StoryAsk::Say || e.control != "numero";
        return true;
    }
    const Languages& l = game.languages;
    const auto say = [&](const std::string& text) { put(Shop, "sobre", "texto", plain(text)); };
    if (e.control == "sair") return screens.screens.close(Shop), answer(true), true;
    if (e.control == "partes") return chosen = 0, say(mine.empty() && e.value == Value("vender") ? l.text("loja.nada") : ""), true;
    const bool buys = e.control == "compra";
    const auto& all = buys ? goods : mine;
    const size_t at = n ? size_t(*n) : 0;
    if ((!buys && e.control != "venda") || at < 1 || at > all.size()) return true;
    const std::string item = all[at - 1], name = l.say(story.book().card_name(item));
    if (std::exchange(chosen, int(at)) != int(at) || std::exchange(buying, buys) != buys) {  // a primeira vez só mostra o que é: um toque errado não gasta
        buying = buys;
        const Value* about = story.book().cards.value(story.book().item_type(item), item, "sobre");
        const auto* t = about ? about->as<std::string>() : nullptr;
        return say(l.text(buys ? "loja.de_novo" : "loja.de_novo_vende", {t && !t->empty() ? l.say(*t) : name + "."})), true;
    }
    if (buys) say(story.buy(item) ? l.text("loja.comprou", {name}) : l.text(story.state.money < story.book().price(item) ? "loja.caro" : "loja.cheio"));
    else if (story.sell(item)) { say(l.text("loja.vendeu", {name})); if (!story.count(item)) chosen = 0, put(Shop, "venda", "escolhido", 0); }
    return stock(game, story), true;
}

void Conversation::update(Game& game, GameFrame& f) {
    if (of != &f.actions) of = &f.actions;
    std::vector<Source> keys{K_ENTER, K_KP_ENTER, K_SPACE, GPAD_A};
    for (const Source& s : game.origins[5]) if (s.kind == Source::Key) keys.push_back(s);  // e a tecla de agir, que a pessoa pode ter trocado
    const bool go = f.actions.pressed(Advance) || screens.touched;
    f.actions.bind(Advance, std::move(keys));
    if (asked && reading && screens.screens.holder() == Talk) page(game, f, go);
}
// A página é o que cabe em `Lines` linhas, na largura de agora: a janela que muda de tamanho só muda onde ela acaba.
void Conversation::page(Game& game, GameFrame& f, bool go) {
    std::vector<std::string> lines{rest};
    put(Talk, "texto", "texto", plain(rest));
    if (f.view.brush) {
        screens.screens.arrange();
        for (const auto& s : screens.screens.shown()) if (s.name == Talk) if (const auto* spot = s.find("texto"); spot && !spot->lines.empty()) lines = spot->lines;
    }
    size_t used = 0, total = 0;                             // do texto, até onde vai esta página: as linhas não têm o espaço em que foram quebradas
    if (lines.size() > size_t(Lines)) {                     // não é a última: acaba num fim de frase ou numa pausa, se não deixa mais de metade da caixa vazia
        lines.resize(size_t(Lines));
        for (const std::string& line : lines) total += letters(line);
        if (const auto end = pause(lines, std::exchange(total, 0))) lines.resize(end->first + 1), lines.back().resize(end->second);
    }
    for (const std::string& line : lines) {
        for (size_t i = 0; i < line.size(); i++) { while (used < rest.size() && rest[used] != line[i]) used++; used++; }
        total += letters(line);
    }
    while (used < rest.size() && (rest[used] == ' ' || rest[used] == '\n')) used++;
    const bool last = used >= rest.size(), follows = asked->followed || asked->kind == StoryAsk::Number;
    shown = game.settings.yes(Letters) ? shown + PerSecond * f.seconds : float(total);
    if (go && shown < float(total)) shown = float(total), go = false;
    if (go && !last) return rest.erase(0, used), shown = 0, page(game, f, false);
    std::string text;
    size_t left = size_t(shown);
    for (size_t i = 0; i < size_t(Lines); i++) {            // as linhas já quebradas, e as que faltam vazias: a caixa não muda de altura enquanto escreve
        if (i) text += '\n';
        for (size_t k = 0; i < lines.size() && k < lines[i].size() && left; left--) { const size_t n = letter_size(lines[i][k]); text += lines[i].substr(k, n), k += n; }
        if (follows && last && shown >= float(total) && i + 1 >= lines.size()) break;  // vem a escolha: o lugar é dela
    }
    put(Talk, "texto", "texto", plain(text));
    if (!last || shown < float(total) || !(go || follows)) return;
    if (asked->kind == StoryAsk::Say) return answer(true);
    reading = false, put(Talk, "numero", "visivel", true), put(Talk, "certo", "visivel", true);
}
}  // namespace atelie
