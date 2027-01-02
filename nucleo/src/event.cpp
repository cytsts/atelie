// SPDX-License-Identifier: MIT
#include "atelie/event.h"

#include <algorithm>

#include "atelie/save.h"
#include "atelie/tilemap.h"
#include "event_words.h"
#include "reader.h"

namespace atelie {
using F = EventField;
constexpr double Big = 1e9;
constexpr size_t MostLines = 20000, MostBytes = size_t(4) << 20;  // de um arquivo: mais que isto é engano

// ---- a lista ----
static F one(const char* name, const char* about, Rule::Kind kind, double least, double most, F::Points points = F::Nothing, bool needed = false, bool main = false, std::vector<std::string> options = {}) {
    F f;
    f.name = name, f.about = about, f.kind = kind, f.least = least, f.most = most, f.needed = needed, f.points = points, f.main = main, f.options = std::move(options);
    return f;
}
static F name_of(const char* name, const char* about, F::Points points) { return one(name, about, Rule::Text, 1, 200, points, true, true); }
static F amount(const char* name, const char* about, double least, double most, bool main = false) { return one(name, about, Rule::Any, least, most, F::Amount, main, main); }

const std::vector<EventField>& event_conditions() {
    static const std::vector<F> all{
        one("chave", "esta chave está ligada; ou todas as da lista", Rule::Any, 0, 200, F::Switch),
        one("sem_chave", "esta chave está desligada; ou todas as da lista", Rule::Any, 0, 200, F::Switch),
        one("variavel", "a variável que `ao_menos`, `ate` e `igual` olham", Rule::Text, 1, 200, F::Variable),
        amount("ao_menos", "ela é isto ou mais", -Big, Big), amount("ate", "ela é isto ou menos", -Big, Big), amount("igual", "ela é exatamente isto", -Big, Big),
        one("item", "o grupo tem este item; ou todos os da lista", Rule::Any, 0, 200, F::Item), amount("quantos", "quantos dele; sem isto, um", 1, 1e6),
        one("sem_item", "o grupo não tem nenhum deste item", Rule::Text, 1, 200, F::Item),
        one("heroi", "este herói está no grupo", Rule::Text, 1, 200, F::Hero), one("sem_heroi", "este herói não está no grupo", Rule::Text, 1, 200, F::Hero),
        amount("dinheiro", "o grupo tem isto ou mais", 0, Big), amount("ate_dinheiro", "o grupo tem isto ou menos", 0, Big),
        one("partida", "true: há partida guardada no espaço automático; false: não há", Rule::Yes, 0, 0),
    };
    return all;
}
const std::vector<EventCommand>& event_commands() {
    static const std::vector<EventCommand> all = [] {
        const F item = name_of("item", "o nome fixo da ficha dele", F::Item), many = amount("quantos", "sem isto, um", 1, 1e6), price = amount("preco", "de cada um; sem isto, o da ficha", 0, Big);
        const F waits = one("espera", "true: o evento só segue depois que acaba", Rule::Yes, 0, 0), slot = one("espaco", "de 1 a 99; sem isto, o automático", Rule::Whole, 0, 99);
        const F look = one("olha", "para que lado quem joga fica virado", Rule::Text, 0, 20, F::Nothing, false, false, {"cima", "baixo", "esquerda", "direita"});
        using O = EventCommand;
        return std::vector<EventCommand>{
            {O::Fala, false, "fala", "Mostra uma fala, e espera a pessoa seguir. Se a linha de baixo é `escolha` ou `numero`, os dois aparecem juntos.", "conversa",
             {one("texto", "o que se diz", Rule::Text, 1, 4000, F::Words, true, true), one("quem", "o nome de quem fala", Rule::Text, 0, 200, F::Words), one("rosto", "a imagem de quem fala", Rule::Text, 0, 1000, F::Picture)}},
            {O::Escolha, false, "escolha", "Dá uma lista para escolher. Dentro, uma `opcao` para cada resposta, com o que ela faz embaixo.", "conversa", {}, {"opcao"}, true},
            {O::Part, false, "opcao", "Uma resposta da `escolha`.", "conversa", {one("texto", "o que aparece", Rule::Text, 1, 400, F::Words, true, true)}},
            {O::Numero, true, "numero", "Pede um número, e o guarda numa variável.", "conversa",
             {one("pergunta", "o que se pergunta", Rule::Text, 0, 4000, F::Words, true, true), one("em", "a variável que o recebe", Rule::Text, 1, 200, F::Variable, true), amount("de", "o menor; sem isto, 0", -Big, Big), amount("ate", "o maior; sem isto, 99", -Big, Big)}},
            {O::Se, false, "se", "Faz o que vem embaixo só quando as condições servem. Com `senao`, faz o outro pedaço quando não servem.", "caminho", {}, {"senao"}, true, true},
            {O::Part, false, "senao", "O que fazer quando não deu. Vai em `se`, `comprar` e `vender`.", "caminho", {}},
            {O::Repetir, false, "repetir", "Faz de novo o que vem embaixo. Sem número, só para com `sair` ou `parar`.", "caminho", {one("vezes", "quantas", Rule::Any, 0, 1e6, F::Amount, false, true)}, {}, true},
            {O::Sair, false, "sair", "Sai do `repetir`.", "caminho", {}},
            {O::Parar, false, "parar", "Acaba o evento. Num que foi chamado, volta a quem o chamou.", "caminho", {}},
            {O::Esperar, false, "esperar", "Espera um tempo.", "caminho", {amount("segundos", "quanto", 0, 3600, true)}},
            {O::Chamar, true, "chamar", "Faz outro evento inteiro, e volta.", "caminho", {name_of("evento", "o nome do arquivo, sem o fim", F::Event)}},
            {O::Fim, false, "fim", "Fecha `se`, `escolha`, `repetir`, `comprar`, `vender` e `batalha`.", "caminho", {}},
            {O::Ligar, true, "ligar", "Liga uma chave, ou todas as da lista.", "estado", {one("chave", "ela; `eu.NOME` é só desta peça", Rule::Any, 0, 200, F::Switch, true, true)}},
            {O::Desligar, true, "desligar", "Desliga uma chave, ou todas as da lista.", "estado", {one("chave", "ela", Rule::Any, 0, 200, F::Switch, true, true)}},
            {O::Variavel, true, "variavel", "Muda uma variável. Com mais de um campo, na ordem desta lista.", "estado",
             {name_of("nome", "ela", F::Variable), amount("poe", "fica com este valor", -Big, Big), one("sorteia", "[de, até]: um número inteiro, com a mesma chance para todos", Rule::Any, -Big, Big), amount("soma", "mais isto; negativo tira", -Big, Big), amount("vezes", "multiplica por isto", -Big, Big)}},
            {O::Recomecar, true, "recomecar", "Volta ao começo as chaves, as variáveis, o grupo e a bolsa: é o jogo novo.", "estado", {}},
            {O::Dar, true, "dar", "Põe um item na bolsa. O que não cabe se perde.", "bolsa", {item, many}},
            {O::Tirar, true, "tirar", "Tira um item da bolsa. Se há menos, tira o que há.", "bolsa", {item, many}},
            {O::Comprar, true, "comprar", "Troca dinheiro por um item, e faz o que vem embaixo. Com `senao`, faz o outro pedaço se o dinheiro não dá ou se não cabe.", "bolsa", {item, many, price}, {"senao"}, true},
            {O::Vender, true, "vender", "Troca um item por dinheiro, e faz o que vem embaixo. Com `senao`, faz o outro pedaço se o grupo não tem o item.", "bolsa", {item, many, one("preco", "de cada um; sem isto, metade do da ficha", Rule::Any, 0, Big, F::Amount)}, {"senao"}, true},
            {O::Dinheiro, true, "dinheiro", "Dá dinheiro ao grupo; com número negativo, tira o que houver.", "bolsa", {amount("quanto", "quanto", -Big, Big, true)}},
            {O::Loja, true, "loja", "Abre a loja, e espera a pessoa sair.", "bolsa", {one("itens", "o que ela vende: o nome das fichas", Rule::Any, 0, 200, F::Item, true, true), one("vende", "true deixa o grupo vender as coisas dele", Rule::Yes, 0, 0)}},
            {O::Entra, true, "entra", "Põe um herói no fim do grupo.", "grupo", {name_of("heroi", "o nome fixo da ficha dele", F::Hero), amount("nivel", "sem isto, 1", 1, 999)}},
            {O::Sai, true, "sai", "Tira um herói do grupo.", "grupo", {name_of("heroi", "o nome fixo da ficha dele", F::Hero)}},
            {O::Cura, true, "cura", "Enche a vida e o fôlego do grupo inteiro, ou de um herói.", "grupo", {one("heroi", "só este", Rule::Text, 1, 200, F::Hero, false, true), amount("vida", "só soma isto à vida; negativo machuca", -Big, Big), amount("folego", "só soma isto ao fôlego", -Big, Big)}},
            {O::Mover, false, "mover", "Faz uma peça andar por um caminho.", "cena",
             {name_of("peca", "a peça; \"eu\" é a do evento, e \"quem_joga\", a de quem joga", F::OfPiece), one("caminho", "a lista dos passos", Rule::Any, 0, 200, F::Nothing, true, true), waits, one("velocidade", "metros por segundo; sem isto, 2", Rule::Number, .01, 100), one("repete", "true volta ao começo do caminho", Rule::Yes, 0, 0), one("atravessa", "true passa por parede e por gente", Rule::Yes, 0, 0)}},
            {O::Ir, true, "ir", "Muda de cena, de mapa, de lugar, ou tudo junto. O evento segue do outro lado.", "cena",
             {one("cena", "o arquivo; sem isto, a do mapa, ou a mesma", Rule::Text, 1, 1000, F::SceneFile, false, true), one("mapa", "o arquivo; sem isto, o da cena", Rule::Text, 1, 1000, F::MapFile), one("lugar", "onde fica quem joga, na grade do mapa: [x, y]", Rule::Any, -MapReach, MapReach - 1, F::Cell),
              one("em", "ou, no lugar dele, uma peça, ou [x, y] em pontos", Rule::Any, -1e6, 1e6, F::Spot), look}},
            {O::Tela, false, "tela", "Abre uma tela do jogo, e espera ela fechar.", "cena", {name_of("nome", "o nome do arquivo, sem o fim", F::ScreenName)}},
            {O::Efeito, false, "efeito", "Um efeito na tela inteira, ou num lugar dela.", "cena",
             {one("nome", "qual", Rule::Text, 1, 40, F::Nothing, true, true, {"escurecer", "tom", "tremer", "chuva", "poeira", "golpe"}), one("quanto", "de 0 a 1, em escurecer e em chuva; 0 acaba com eles", Rule::Number, 0, 1), one("cor", "[vermelho, verde, azul], de 0 a 1, em escurecer, tom e poeira", Rule::Any, 0, 1),
              one("forca", "em tremer, quantos pontos", Rule::Number, 0, 100), one("onde", "em poeira e em golpe: uma peça, ou [x, y]", Rule::Any, -1e6, 1e6, F::Spot), one("folha", "em golpe, a folha de quadros", Rule::Text, 1, 1000, F::Picture), one("segundos", "quanto dura", Rule::Number, 0, 3600), waits}},
            {O::Batalha, true, "batalha", "Começa uma batalha. Dentro, `vitoria`, `derrota` e `fuga`, cada uma com o que fazer.", "cena", {name_of("grupo", "o nome da ficha dos inimigos", F::Battle)}, {"vitoria", "derrota", "fuga"}, true},
            {O::Part, false, "vitoria", "O que fazer se o grupo vence.", "cena", {}}, {O::Part, false, "derrota", "O que fazer se ele perde.", "cena", {}}, {O::Part, false, "fuga", "O que fazer se ele foge.", "cena", {}},
            {O::Guardar, false, "guardar", "Guarda a partida. Ponha por último: ao abrir, o evento não continua.", "cena", {slot}},
            {O::Continuar, true, "continuar", "Abre a partida guardada, na cena em que ela estava. Se o espaço está vazio, o evento segue.", "cena", {slot, one("outra_sorte", "true: os sorteios mudam, e o que vem não se repete igual; é para depois de uma derrota", Rule::Yes, 0, 0)}},
            {O::Fechar, true, "fechar", "Fecha o jogo, como o botão Sair de um menu.", "cena", {}},
            {O::Avisar, true, "script", "Avisa os scripts da cena, pelo nome de uma função deles.", "cena", {one("funcao", "o nome da função", Rule::Text, 1, 80, F::Nothing, true, true), one("com", "uma lista de números ou de textos", Rule::Any, -1e300, 1e300)}},
            {O::Som, false, "som", "Toca um som.", "som", {name_of("arquivo", "a partir da pasta do projeto", F::Sound), one("volume", "1 é como está no arquivo", Rule::Number, 0, 4)}},
            {O::Musica, false, "musica", "Troca a música; com \"\", ela para.", "som", {one("arquivo", "a partir da pasta do projeto", Rule::Text, 0, 1000, F::Sound, true, true), one("segundos", "em quanto tempo; sem isto, 2", Rule::Number, 0, 60)}},
            {O::Test, false, "responde", "As respostas que as falas de baixo vão pedir, na ordem.", "teste", {one("respostas", "números ou textos", Rule::Any, -Big, Big, F::Nothing, true, true)}, {}, false, false, true},
            {O::Test, false, "agir", "Faz a página que vale agora, até o fim.", "teste", {name_of("evento", "o nome do evento", F::Event), one("peca", "de que peça ele é, com os valores dela na cena; sem isto, uma só para cada evento", Rule::Text, 1, 200)}, {}, false, false, true},
            {O::Test, false, "espera", "Reprova se alguma coisa não está assim.", "teste", {one("fala", "esta fala apareceu desde o `espera` de antes", Rule::Text, 1, 4000, F::Words), one("tocou", "este som tocou", Rule::Text, 1, 1000, F::Sound), one("cena", "foi-se para esta cena", Rule::Text, 1, 1000, F::SceneFile), one("tela", "esta tela abriu", Rule::Text, 1, 200, F::ScreenName)}, {}, false, true, true},
        };
    }();
    return all;
}
const EventCommand* event_command(std::string_view name) {
    static const std::map<std::string, const EventCommand*, std::less<>> all = [] { std::map<std::string, const EventCommand*, std::less<>> m; for (const EventCommand& c : event_commands()) m.emplace(c.name, &c); return m; }();
    const auto i = all.find(name);
    return i == all.end() ? nullptr : i->second;
}

static bool is_part(std::string_view name) {                // uma linha que só existe dentro de um bloco, menos o fim
    return std::any_of(event_commands().begin(), event_commands().end(), [&](const EventCommand& c) { return std::find(c.parts.begin(), c.parts.end(), name) != c.parts.end(); });
}

// ---- uma linha ----
std::string EventLine::write() const {
    std::string o = name;
    const auto put = [&](const std::string& s) { o += (o.empty() ? "" : " ") + s; };
    const EventCommand* c = event_command(name);
    if (c) for (const F& f : c->rules) if (const auto v = with.find(f.name); f.main && v != with.end()) put(v->second.write());
    const auto rest = [&](const std::vector<F>& all) { for (const F& f : all) if (const auto v = with.find(f.name); !f.main && v != with.end()) put(f.name + "=" + v->second.write()); };
    if (c && c->conditions) rest(event_conditions());
    if (c) rest(c->rules);
    for (size_t i = 0; (i = o.find("'''", i)) != o.npos;) o.replace(i + 2, 1, "\\u0027");  // só um texto entre aspas os tem, e na linha eles fechariam o bloco
    if (!comment.empty()) put("#" + comment);
    return o;
}
std::optional<EventLine> EventLine::read(std::string_view text, std::string& why) {
    EventLine l;
    toml::Reader r{.rest = {}, .s = text};
    r.space();
    if (r.take('#')) return l.comment = std::string(r.s), l;
    if (r.s.empty()) return l;
    const auto word = [&] { const size_t end = std::min(r.s.find_first_of(" \t=#\"["), r.s.size()); std::string w(r.s.substr(0, end)); r.s.remove_prefix(end), r.space(); return w; };
    l.name = word();
    const EventCommand* c = event_command(l.name);
    if (!c) {
        std::string near;
        for (const EventCommand& one : event_commands()) if (!one.test && (l.name.starts_with(one.name.substr(0, 3)) || one.name.starts_with(l.name))) near += (near.empty() ? "" : ", ") + one.name;
        return why = "não há o comando " + (l.name.empty() ? std::string(text.substr(0, 20)) : l.name) + (near.empty() ? "" : "; há " + near), std::nullopt;
    }
    auto main = c->rules.begin();
    while (!r.s.empty()) {
        if (r.take('#')) { l.comment = std::string(r.s); break; }
        std::string field;
        if (toml::lower(r.s[0]) && !r.s.starts_with("true") && !r.s.starts_with("false")) {
            field = word();
            if (!r.take('=')) return why = l.name + ": " + field + ": o texto vai entre aspas, e o resto é campo=valor", std::nullopt;
            r.space();
        } else {
            while (main != c->rules.end() && !main->main) ++main;
            if (main == c->rules.end()) return why = l.name + ": sobrou " + std::string(r.s.substr(0, 20)) + ": falta o nome do campo antes", std::nullopt;
            field = main++->name;
        }
        const auto v = r.value();
        if (!v) return why = l.name + ": " + field + ": " + r.why, std::nullopt;
        if (!r.s.empty() && r.s[0] != ' ' && r.s[0] != '\t') return why = l.name + ": " + field + ": sobrou algo depois do valor", std::nullopt;
        if (!l.with.emplace(field, *v).second) return why = l.name + ": " + field + " veio duas vezes", std::nullopt;
        r.space();
    }
    return l;
}

// O valor contra a regra. O Amount é um número ou o nome de uma variável; o que aponta para vários aceita uma lista de textos.
static std::string misfit(const F& f, const Value& v) {
    if (f.points == F::Amount) {
        if (const auto* t = v.as<std::string>()) return t->empty() ? "é um número, ou o nome de uma variável" : "";
        return v.as<double>() ? fits(f, v) : "é um número, ou o nome de uma variável";
    }
    if (const auto* t = v.as<std::string>(); t && !f.options.empty() && std::find(f.options.begin(), f.options.end(), *t) == f.options.end()) {
        std::string all;
        for (const std::string& o : f.options) all += (all.empty() ? "" : ", ") + o;
        return "é um destes: " + all;
    }
    if (f.kind != Rule::Any) return fits(f, v);
    if (f.points == F::Switch || f.points == F::Item) {
        const auto* t = v.as<std::string>();
        const auto* list = v.as<Value::Texts>();
        return (t && !t->empty()) || (list && !list->empty()) ? "" : "é um \"nome\", ou uma lista deles";
    }
    if (f.points == F::Spot && !v.as<std::string>()) { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 2 ? fits(f, v) : "é o \"numero\" de uma peça, ou [x, y]"; }
    if (f.points == F::Cell) { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 2 && (*n)[0] == std::floor((*n)[0]) && (*n)[1] == std::floor((*n)[1]) ? fits(f, v) : "é [x, y], um lugar na grade do mapa, com números inteiros"; }
    if (f.name == "sorteia") { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 2 && (*n)[0] <= (*n)[1] && std::floor((*n)[0]) == (*n)[0] && std::floor((*n)[1]) == (*n)[1] ? "" : "é [de, até], com números inteiros, e o menor primeiro"; }
    if (f.name == "cor") { const auto* n = v.as<Value::Numbers>(); return n && n->size() == 3 ? fits(f, v) : "é [vermelho, verde, azul]"; }
    return fits(f, v);
}
// Os passos de `mover`: "direita 3", "olha cima", "espera 0.5".
static std::string bad_path(const Value& v) {
    const auto* all = v.as<Value::Texts>();
    if (!all || all->empty()) return "é uma lista de passos, como [\"direita 3\", \"olha cima\", \"espera 0.5\"]";
    const auto side = [](std::string_view s) { return s == "cima" || s == "baixo" || s == "esquerda" || s == "direita"; };
    for (const std::string& step : *all) {
        const size_t cut = step.find(' ');
        const std::string_view what = std::string_view(step).substr(0, cut), rest = cut == step.npos ? "" : std::string_view(step).substr(cut + 1);
        toml::Reader r{.rest = {}, .s = rest};
        double n = 0;
        const bool number = !rest.empty() && r.amount(n) && r.s.empty() && n >= 0 && n <= 10000;
        if (!(what == "olha" ? side(rest) : (side(what) || what == "espera") && number)) return "não entendi o passo \"" + step + "\": é um lado e os metros, \"olha\" e o lado, ou \"espera\" e os segundos";
    }
    return "";
}
// Por que um valor de peça não serve aqui, ou nada se não há um. Todo valor do arquivo passa por aqui: nenhum fica escrito na tela como "eu.nome".
static std::string stray_own(const Value& v, bool words, bool key) {
    const auto* one = v.as<std::string>();
    const auto* list = v.as<Value::Texts>();
    for (const std::string& s : one ? std::vector<std::string>{*one} : list ? *list : std::vector<std::string>{}) {
        if (!words) for (const char* place : {"{eu.", "{item.eu.", "{nome.eu."}) if (s.find(place) != s.npos) return std::string(place) + "...} não vale aqui: ele é dos textos que o jogo mostra";
        if (key || !s.starts_with("eu.") || s.size() < 4 || s[3] == '.' || s.find(' ') != s.npos) continue;  // "eu... não sei" é uma fala
        if (!toml::good_id(std::string_view(s).substr(3))) return "depois de eu. vem um nome de minúsculas sem acento, números, - e _";
        return "eu. não vale aqui: " + std::string(list ? "dentro de uma lista não há valor da peça; a lista inteira pode ser um" : "o valor da peça só serve no campo de um comando, e em quem e rosto de [evento]");
    }
    return "";
}
std::string event_misfit(const F& f, const Value& v) {
    if (std::string wrong = stray_own(v, f.points == F::Words, f.points == F::Switch); !wrong.empty()) return wrong;
    return f.name == "caminho" ? bad_path(v) : misfit(f, v);
}
static const F* field_of(const EventCommand& c, const std::string& field) {
    for (const F& f : c.rules) if (f.name == field) return &f;
    if (c.conditions) for (const F& f : event_conditions()) if (f.name == field) return &f;
    return nullptr;
}
std::string own_value(const F& f, const Value& v) {
    const auto* t = v.as<std::string>();
    return t && f.points != F::Switch && f.options.empty() && t->starts_with("eu.") && toml::good_id(std::string_view(*t).substr(3)) ? t->substr(3) : "";
}
bool asks_own(const EventLine& l) {
    const EventCommand* c = event_command(l.name);
    if (!c || c->test) return false;
    return std::any_of(l.with.begin(), l.with.end(), [&](const auto& one) { const F* f = field_of(*c, one.first); return f && !own_value(*f, one.second).empty(); });
}
std::string fill_own(EventLine& l, const Arguments& own) {
    const EventCommand* c = event_command(l.name);
    for (auto& [field, v] : l.with) if (const F* f = c ? field_of(*c, field) : nullptr) if (const std::string name = own_value(*f, v); !name.empty()) {
        const auto i = own.find(name);
        if (i == own.end()) return field + ": a peça não diz " + std::string(OwnPart) + name;
        if (std::string wrong = event_misfit(*f, i->second); !wrong.empty()) return field + ": " + std::string(OwnPart) + name + ": " + wrong;
        v = i->second;
    }
    return "";
}
static std::string misfit(const EventCommand& c, const EventLine& l) {
    for (const auto& [field, v] : l.with) {
        const F* f = field_of(c, field);
        if (!f) return "não usa " + field;
        if (!c.test && !own_value(*f, v).empty()) continue;  // quem confere é a cena, com o valor de cada peça
        if (c.test && !own_value(*f, v).empty()) return field + ": eu. não vale aqui: `agir`, `responde` e `espera` dizem o valor mesmo, e não o da peça";
        if (std::string wrong = event_misfit(*f, v); !wrong.empty()) return field + ": " + wrong;
    }
    for (const F& f : c.rules) if (f.needed && !l.with.contains(f.name)) return "falta " + f.name + ", " + f.about;
    if (c.conditions && c.name == "se" && l.with.empty()) return "falta uma condição, como chave=\"porta-aberta\"";
    if (c.name == "ir" && l.with.empty()) return "falta dizer aonde: cena, mapa, lugar ou em";
    if (c.name == "ir" && l.with.contains("lugar") && l.with.contains("em")) return "é lugar ou em, e não os dois";
    if (c.name == "variavel" && l.with.size() < 2) return "falta poe, soma, vezes ou sorteia";
    if (c.name == "efeito") {
        static const std::map<std::string, std::string, std::less<>> Use{{"escurecer", " quanto cor segundos "}, {"tom", " cor segundos "}, {"tremer", " forca segundos "}, {"chuva", " quanto segundos "}, {"poeira", " onde cor "}, {"golpe", " folha onde "}};
        const std::string which = *l.with.find("nome")->second.as<std::string>(), &uses = Use.find(which)->second;
        for (const auto& [field, v] : l.with) if (field != "nome" && field != "espera" && uses.find(" " + field + " ") == uses.npos) return which + " não usa " + field;
        for (const char* must : {"quanto", "onde", "folha"}) if (uses.find(" " + std::string(must) + " ") != uses.npos && !l.with.contains(must)) return "falta " + std::string(must);
        if (which == "tom" && !l.with.contains("cor")) return "falta cor";
    }
    return "";
}
static std::string bad_conditions(const Arguments& with) {  // as que só valem junto de outra
    const auto has = [&](const char* f) { return with.contains(f); };
    const bool compares = has("ao_menos") || has("ate") || has("igual");
    if (has("variavel") && !compares) return "variavel: falta ao_menos, ate ou igual";
    if (compares && !has("variavel")) return "falta variavel: diga qual se compara";
    if (has("quantos") && !has("item")) return "quantos: falta item";
    return "";
}

// ---- os blocos ----
std::vector<int> event_jumps(const EventLines& lines) {
    std::vector<int> to(lines.size(), -1);
    struct Open { size_t at; std::vector<size_t> parts; };
    std::vector<Open> open;
    for (size_t i = 0; i < lines.size(); i++) {
        const EventCommand* c = event_command(lines[i].name);
        if (!c) continue;
        if (c->opens) open.push_back({i, {i}});
        else if (lines[i].name == "sair") { for (auto o = open.rbegin(); o != open.rend(); ++o) if (lines[o->at].name == "repetir") { to[i] = int(o->at); break; } }  // o começo do laço; quem roda sabe o fim dele
        else if (!open.empty() && lines[i].name == "fim") {
            Open o = open.back();
            open.pop_back(), o.parts.push_back(i);
            for (size_t k = 0; k + 1 < o.parts.size(); k++) to[o.parts[k]] = int(o.parts[k + 1]);  // cada parte aponta para a seguinte, e a última, para o fim
            to[i] = int(o.at);
        } else if (!open.empty() && std::find(event_command(lines[open.back().at].name)->parts.begin(), event_command(lines[open.back().at].name)->parts.end(), lines[i].name) != event_command(lines[open.back().at].name)->parts.end()) open.back().parts.push_back(i);
    }
    return to;
}
Flaws event_flaws(const EventLines& lines, bool test) {
    Flaws out;
    struct Open { const EventCommand* command; int line; std::vector<std::string> seen; bool begun; };
    std::vector<Open> open;
    for (size_t i = 0; i < lines.size(); i++) {
        const EventLine& l = lines[i];
        const auto wrong = [&](const std::string& what) { out.push_back({"", l.name, what, l.line ? l.line : int(i) + 1}); };
        if (l.comment.find("'''") != l.comment.npos || !toml::utf8(l.comment) || std::any_of(l.comment.begin(), l.comment.end(), toml::control)) wrong("o comentário não pode ter ''', que fecha o bloco, nem letra de controle");
        if (l.name.empty()) continue;
        const EventCommand* c = event_command(l.name);
        if (!c) { wrong("não há este comando"); continue; }
        if (c->test && !test) { wrong("só serve nos casos de teste"); continue; }
        if (std::string what = misfit(*c, l); !what.empty()) { wrong(what); }
        else if (c->conditions) if (what = bad_conditions(l.with); !what.empty()) wrong(what);
        std::string part_of;
        for (const EventCommand& one : event_commands()) if (std::find(one.parts.begin(), one.parts.end(), l.name) != one.parts.end()) part_of += (part_of.empty() ? "" : " ou ") + one.name;
        if (!part_of.empty()) {
            if (open.empty() || std::find(open.back().command->parts.begin(), open.back().command->parts.end(), l.name) == open.back().command->parts.end()) { wrong("só vai dentro de " + part_of); continue; }
            auto& seen = open.back().seen;
            if (l.name != "opcao" && std::find(seen.begin(), seen.end(), l.name) != seen.end()) wrong("já veio neste bloco");
            seen.push_back(l.name);
        } else if (l.name == "fim") {
            if (open.empty()) { wrong("não há bloco aberto"); continue; }
            if (open.back().command->name == "escolha" && open.back().seen.empty()) wrong("a escolha não tem nenhuma opcao");
            open.pop_back();
        } else if (!open.empty() && open.back().seen.empty() && (open.back().command->name == "escolha" || open.back().command->name == "batalha")) wrong("aqui falta " + std::string(open.back().command->name == "escolha" ? "opcao" : "vitoria, derrota ou fuga"));
        if (l.name == "sair" && std::none_of(open.begin(), open.end(), [](const Open& o) { return o.command->name == "repetir"; })) wrong("só vai dentro de repetir");
        if (c->opens) open.push_back({c, l.line ? l.line : int(i) + 1, {}, false});
    }
    for (const Open& o : open) out.push_back({"", o.command->name, "falta o fim deste bloco", o.line});
    return out;
}

// ---- os arquivos ----
// O TOML dos eventos: como o dos outros, e mais o bloco '''. `table` recebe cada [nome]; `field`, cada campo, e o texto do bloco, se foi um, com a primeira linha dele.
struct Block { std::string_view text; int line = 0; };
static std::string read_toml(std::string_view text, int format, const char* first, std::string& heading, Flaws& out, const std::function<std::string(const std::string&, int)>& table,
                             const std::function<std::string(const std::string&, const Value&, const Block*, int)>& field) {
    toml::Reader r{text};
    std::string now;
    bool versioned = false;
    out.clear(), heading.clear();
    if (std::count(text.begin(), text.end(), '\n') > long(MostLines)) { out.push_back({"", "", "passa de " + std::to_string(MostLines) + " linhas", 0}); return ""; }
    while (r.next()) {
        const int n = r.line;
        r.why.clear();
        const auto wrong = [&](const std::string& f, const std::string& what) { out.push_back({now, f, what, n}); };
        if (!toml::utf8(r.s)) { wrong("", "a linha não é UTF-8"); continue; }
        r.space();
        if (r.s.empty()) continue;
        if (r.s[0] == '#') { if (now.empty()) heading += std::string(r.s) + "\n"; else wrong("", "comentário aqui se perderia ao gravar: ponha-o no topo do arquivo, ou entre os comandos"); continue; }
        if (r.take('[')) {
            const size_t end = r.s.find(']');
            now = std::string(r.s.substr(0, end));
            if (end == r.s.npos || !r.s.substr(end + 1).empty()) { wrong("", "a tabela é uma linha [nome], sem nada depois"); continue; }
            if (!versioned && now != first) { wrong("", "a primeira tabela é [" + std::string(first) + "]"); versioned = true; }
            if (const std::string what = table(now, n); !what.empty()) wrong("", what);
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string name(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (now.empty() || !r.take('=')) { wrong(name, now.empty() ? "antes dos campos vem a linha [" + std::string(first) + "]" : "não entendi a linha: ela é campo = valor"); continue; }
        r.space();
        if (r.s == "'''") {
            const std::string_view from = r.rest;
            size_t length = 0;
            bool closed = false;
            while (r.next()) { if (r.s == "'''") { closed = true; break; } if (r.s.find("'''") != r.s.npos) break; length = size_t(r.s.data() + r.s.size() - from.data()); }
            if (!closed) { wrong(name, "falta a linha ''' que fecha o bloco, sozinha"); return ""; }
            const Block b{from.substr(0, length), n + 1};
            if (const std::string what = field(name, Value(true), &b, n); !what.empty()) wrong(name, what);
            continue;
        }
        const auto v = r.value();
        r.space();
        if (!v) { wrong(name, r.why); continue; }
        if (!r.s.empty()) { wrong(name, r.s[0] == '#' ? "comentário aqui se perderia ao gravar: ponha-o no topo do arquivo, ou entre os comandos" : "sobrou algo depois do valor"); continue; }
        if (now == first && name == "formato") {
            const double* d = v->as<double>();
            versioned = true;
            if (d && *d > format) { out.clear(), wrong("formato", "foi gravado por um Ateliê mais novo do que este, que lê até o formato " + std::to_string(format)); return ""; }
            if (!d || *d != format) wrong("formato", "falta formato = " + std::to_string(format));
            continue;
        }
        if (const std::string what = field(name, *v, nullptr, n); !what.empty()) wrong(name, what);
    }
    if (out.empty() && !versioned) out.push_back({first, "formato", now.empty() ? "falta a linha [" + std::string(first) + "]" : "falta formato = " + std::to_string(format), 0});
    return "";
}
static EventLines read_lines(const Block& b, const std::string& table, Flaws& out) {
    EventLines lines;
    std::string_view rest = b.text;
    for (int n = b.line; !rest.empty(); n++) {
        const size_t end = std::min(rest.find('\n'), rest.size());
        std::string_view s = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size()));
        if (s.ends_with('\r')) s.remove_suffix(1);
        std::string why;
        if (!toml::utf8(s) || std::any_of(s.begin(), s.end(), toml::control)) { out.push_back({table, "", "a linha não é texto em UTF-8", n}); continue; }
        auto l = EventLine::read(s, why);
        if (!l) out.push_back({table, "", why, n}); else l->line = n, lines.push_back(std::move(*l));
    }
    while (!lines.empty() && lines.back().name.empty() && lines.back().comment.empty()) lines.pop_back();
    return lines;
}
std::vector<int> event_depths(const EventLines& lines) {
    std::vector<int> all;
    int deep = 0;
    for (const EventLine& l : lines) {
        const EventCommand* c = event_command(l.name);
        if (l.name == "fim") deep = std::max(0, deep - 1);
        all.push_back(std::max(0, deep - int(is_part(l.name))));
        if (c && c->opens) deep++;
    }
    return all;
}
static std::string write_lines(const EventLines& lines) {
    std::string o = "faz = '''\n";
    const std::vector<int> deep = event_depths(lines);
    for (size_t i = 0; i < lines.size(); i++) {
        if (const std::string s = lines[i].write(); !s.empty()) o += std::string(size_t(deep[i]) * 2, ' ') + s;
        o += "\n";
    }
    return o + "'''\n";
}
template <class File>
static std::optional<File> load_as(const std::string& path, Flaws& out) {
    std::string why;
    const auto text = read_safely(path, why, MostBytes);
    if (!text) return out = {{"", "", why}}, std::nullopt;
    return File::read(*text, out);
}
std::string EventPage::trigger() const { const auto i = fields.find("gatilho"); const auto* t = i == fields.end() ? nullptr : i->second.as<std::string>(); return t ? *t : Triggers[0]; }
const EventPage* EventFile::find(std::string_view page) const { for (const EventPage& p : pages) if (p.name == page) return &p; return nullptr; }

const std::vector<F>& event_head() {
    static const std::vector<F> all{one("nome", "como a pessoa o vê na lista", Rule::Text, 0, 200), one("quem", "quem fala, quando a fala não diz", Rule::Text, 0, 200, F::Words), one("rosto", "a imagem de quem fala, quando a fala não diz", Rule::Text, 0, 1000, F::Picture)};
    return all;
}
static std::string misfit(const std::vector<F>& rules, const std::string& field, const Value& v, bool own) {  // `own`: o que aponta algo, como quem e rosto, pode vir da peça
    for (const F& f : rules) if (f.name == field) return own && f.points != F::Nothing && !own_value(f, v).empty() ? "" : event_misfit(f, v);
    std::string all;
    for (const F& f : rules) all += (all.empty() ? "" : ", ") + f.name;
    return "não há este campo; há " + all;
}
const std::vector<F>& event_page_head() {
    static const std::vector<F> all{one("gatilho", "o que a começa", Rule::Text, 1, 20, F::Nothing, false, false, {std::begin(Triggers), std::end(Triggers)}), one("passa", "true deixa quem joga passar por cima da peça", Rule::Yes, 0, 0)};
    return all;
}
static std::string misfit_page(const std::string& field, const Value& v) {
    if (field.find('.') != field.npos) return !good_field(field) ? "o campo da peça é parte.campo" : field.starts_with("evento.") || field.starts_with(OwnPart) ? "a página não muda o evento da peça, nem os valores que ela dá a ele" : v.flaw().empty() ? stray_own(v, false, false) : v.flaw();
    for (const auto* rules : {&event_page_head(), &event_conditions()}) for (const F& f : *rules) if (f.name == field) return event_misfit(f, v);
    return "não há este campo: é gatilho, passa, uma condição, ou parte.campo da peça";
}
Flaws EventFile::flaws() const {
    Flaws out;
    for (const auto& [field, v] : fields) if (const std::string wrong = misfit(event_head(), field, v, true); !wrong.empty()) { const auto i = places.find(field); out.push_back({"evento", field, wrong, i == places.end() ? 0 : i->second}); }
    if (pages.empty()) out.push_back({"evento", "", "falta uma página, como [pagina.sempre]"});
    for (const EventPage& p : pages) {
        const auto at = [&](const std::string& f) { const auto i = p.places.find(f); return i == p.places.end() ? p.line : i->second; };
        if (!toml::good_id(p.name)) out.push_back({p.name, "", "o nome da página é de minúsculas sem acento, números, - e _, começado por letra", p.line});
        if (std::count_if(pages.begin(), pages.end(), [&](const EventPage& o) { return o.name == p.name; }) > 1) out.push_back({p.name, "", "há duas páginas com este nome", p.line});
        for (const auto& [field, v] : p.fields) if (const std::string wrong = misfit_page(field, v); !wrong.empty()) out.push_back({p.name, field, wrong, at(field)});
        if (const std::string wrong = bad_conditions(p.fields); !wrong.empty()) out.push_back({p.name, "", wrong, p.line});
        for (Flaw& f : event_flaws(p.lines, false)) f.piece = p.name, out.push_back(std::move(f));
    }
    return out;
}
std::string EventFile::write() const {
    std::string o = heading + "[evento]\nformato = " + std::to_string(Format) + "\n";
    for (const F& f : event_head()) if (const auto v = fields.find(f.name); v != fields.end()) o += f.name + " = " + v->second.write() + "\n";
    for (const EventPage& p : pages) {
        o += "\n[pagina." + p.name + "]\n";
        for (const auto* rules : {&event_page_head(), &event_conditions()}) for (const F& f : *rules) if (const auto v = p.fields.find(f.name); v != p.fields.end()) o += f.name + " = " + v->second.write() + "\n";
        for (const auto& [field, v] : p.fields) if (field.find('.') != field.npos) o += field + " = " + v.write() + "\n";
        if (!p.lines.empty()) o += write_lines(p.lines);
    }
    return o;
}
std::optional<EventFile> EventFile::read(std::string_view text, Flaws& out) {
    EventFile e;
    Flaws inner;
    EventPage* page = nullptr;
    const auto put = [](Arguments& to, const std::string& f, const Value& v) { return to.emplace(f, v).second ? "" : "o campo veio duas vezes"; };
    read_toml(text, Format, "evento", e.heading, out, [&](const std::string& name, int line) -> std::string {
        page = nullptr;
        if (name == "evento") return "";
        if (!name.starts_with("pagina.")) return "aqui só há [evento] e [pagina.NOME]";
        return page = &e.pages.emplace_back(EventPage{name.substr(7), {}, {}, line}), "";
    }, [&](const std::string& f, const Value& v, const Block* b, int line) -> std::string {
        if (b && (!page || f != "faz")) return "só `faz`, numa página, leva um bloco '''";
        if (!page) return e.places[f] = line, put(e.fields, f, v);
        if (b) return page->lines.empty() ? (page->lines = read_lines(*b, page->name, inner), "") : "o campo veio duas vezes";
        if (f == "faz") return "os comandos vão entre ''' e ''', um por linha";
        return page->places[f] = line, put(page->fields, f, v);
    });
    const bool newer = out.size() == 1 && out[0].field == "formato";
    if (!newer) out.insert(out.end(), inner.begin(), inner.end());
    if (out.empty()) out = e.flaws();
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    return out.empty() ? std::optional(std::move(e)) : std::nullopt;
}
std::optional<EventFile> EventFile::load(const std::string& path, Flaws& out) { return load_as<EventFile>(path, out); }
std::optional<StateFile> StateFile::load(const std::string& path, Flaws& out) { return load_as<StateFile>(path, out); }
bool EventFile::save(const std::string& path, Flaws& out) const {
    out = flaws();
    if (out.empty() && !write_safely(path, write())) out = {{"", "", "não consegui gravar em " + path}};
    return out.empty();
}
std::optional<EventTests> EventTests::read(std::string_view text, Flaws& out) {
    EventTests t;
    Flaws inner;
    std::string heading;
    Case* now = nullptr;
    read_toml(text, Format, "teste", heading, out, [&](const std::string& name, int line) -> std::string {
        now = nullptr;
        if (name == "teste") return "";
        if (!name.starts_with("caso.") || !toml::good_id(name.substr(5))) return "aqui só há [teste] e [caso.NOME], com o nome em minúsculas sem acento, números, - e _";
        for (const Case& c : t.cases) if (c.name == name.substr(5)) return "há dois casos com este nome";
        return now = &t.cases.emplace_back(Case{name.substr(5), {}, line}), "";
    }, [&](const std::string& f, const Value&, const Block* b, int) -> std::string {
        if (!now || !b || f != "faz") return "um caso só tem `faz`, com os comandos entre ''' e '''";
        return now->lines = read_lines(*b, now->name, inner), "";
    });
    if (out.empty()) out = inner;
    if (out.empty()) for (const Case& c : t.cases) for (Flaw& f : event_flaws(c.lines, true)) f.piece = c.name, out.push_back(std::move(f));
    if (out.empty() && t.cases.empty()) out.push_back({"teste", "", "não há nenhum [caso.NOME]"});
    return out.empty() ? std::optional(std::move(t)) : std::nullopt;
}

// ---- o estado ----
const std::vector<EventField>& StateFile::rules() {
    static const std::vector<F> all{
        one("grupo", "os heróis com que se começa", Rule::Any, 0, 200, F::Hero), one("dinheiro", "com quanto se começa", Rule::Whole, 0, Big), one("bolsa", "os itens com que se começa; o repetido conta mais um", Rule::Any, 0, 200, F::Item),
        one("itens", "os tipos de ficha que são item. Os do primeiro vão para a bolsa", Rule::Any, 0, 40), one("cabem", "quantos de cada item cabem", Rule::Whole, 1, 1e6),
        one("herois", "o tipo de ficha dos heróis", Rule::Text, 1, 40), one("batalhas", "o tipo de ficha dos grupos de inimigos", Rule::Text, 1, 40),
        one("quem_joga", "a peça de quem joga, em cada cena", Rule::Text, 1, 80), one("passo", "a quantos metros por segundo ela anda; zero: quem a move é um script", Rule::Number, 0, 100),
        one("em_toda_cena", "os eventos que correm em qualquer cena", Rule::Any, 0, 200, F::Event), one("encontro", "o evento que começa quando quem joga anda numa região do mapa que tem encontros", Rule::Text, 1, 200, F::Event), one("encontro_a_cada", "quantos lugares da grade, em média, de um encontro a outro; sem isto, 30", Rule::Whole, 1, 1e6), one("regras", "o script que sabe fazer um herói", Rule::Text, 1, 1000), one("batalha", "o script da batalha", Rule::Text, 1, 1000)};
    return all;
}
std::string StateFile::text(std::string_view f, std::string_view otherwise) const { const auto i = fields.find(f); const auto* t = i == fields.end() ? nullptr : i->second.as<std::string>(); return t ? *t : std::string(otherwise); }
double StateFile::number(std::string_view f, double otherwise) const { const auto i = fields.find(f); const auto* n = i == fields.end() ? nullptr : i->second.as<double>(); return n ? *n : otherwise; }
std::vector<std::string> StateFile::texts(std::string_view f) const { const auto i = fields.find(f); const auto* t = i == fields.end() ? nullptr : i->second.as<Value::Texts>(); return t ? *t : std::vector<std::string>{}; }
Flaws StateFile::flaws() const {
    Flaws out;
    const auto at = [&](const std::string& f) { const auto i = places.find(f); return i == places.end() ? 0 : i->second; };
    for (const auto& [field, v] : fields) {
        std::string wrong = misfit(rules(), field, v, false);
        const auto rule = std::find_if(rules().begin(), rules().end(), [&](const F& f) { return f.name == field; });
        if (rule != rules().end() && rule->kind == Rule::Any && stray_own(v, false, false).empty()) { const auto *n = v.as<Value::Numbers>(); wrong = v.as<Value::Texts>() || (n && n->empty()) ? "" : "é uma lista de nomes, como [\"ana\"]"; }
        if (!wrong.empty()) out.push_back({"estado", field, wrong, at(field)});
    }
    for (const auto& [all, table] : {std::pair{&switches, "chave"}, std::pair{&variables, "variavel"}}) for (const auto& [name, about] : *all)
        if (!toml::good_id(name)) out.push_back({std::string(table) + (all == &switches ? "s" : "is"), name, "o nome é de minúsculas sem acento, números, - e _, começado por letra", at(std::string(table) + " " + name)});
    return out;
}
std::string StateFile::write() const {
    std::string o = heading + "[estado]\nformato = " + std::to_string(Format) + "\n";
    for (const F& f : rules()) if (const auto v = fields.find(f.name); v != fields.end()) o += f.name + " = " + v->second.write() + "\n";
    for (const auto& [all, table] : {std::pair{&switches, "chaves"}, std::pair{&variables, "variaveis"}}) {
        if (!all->empty()) o += "\n[" + std::string(table) + "]\n";
        for (const auto& [name, about] : *all) o += name + " = " + Value(about).write() + "\n";
    }
    return o;
}
std::optional<StateFile> StateFile::read(std::string_view text, Flaws& out) {
    StateFile s;
    std::string now;
    read_toml(text, Format, "estado", s.heading, out, [&](const std::string& name, int) -> std::string { return now = name, name == "estado" || name == "chaves" || name == "variaveis" ? "" : "aqui só há [estado], [chaves] e [variaveis]"; },
              [&](const std::string& f, const Value& v, const Block* b, int line) -> std::string {
        if (b) return "aqui não há bloco '''";
        if (now == "estado") return s.places[f] = line, s.fields.emplace(f, v).second ? "" : "o campo veio duas vezes";
        const auto* t = v.as<std::string>();
        if (!t) return "é um \"texto\" que diz o que ela é";
        s.places[(now == "chaves" ? "chave " : "variavel ") + f] = line;
        return (now == "chaves" ? s.switches : s.variables).emplace(f, *t).second ? "" : "este nome veio duas vezes";
    });
    if (out.empty()) out = s.flaws();
    return out.empty() ? std::optional(std::move(s)) : std::nullopt;
}

// ---- o editor ----
static const Rule page_rule{"pagina", "o nome da página", Rule::Text, 1, 80}, line_rule{"linha", "qual, contada do um", Rule::Whole, 1, 1e6}, words_rule{"texto", "os comandos, como no arquivo; \\n separa dois", Rule::Text, 1, 100000};
template <>
const std::vector<Command>& EventEditor::commands() {
    static const std::vector<Command> all = [] {
        const Rule name{"nome", "o nome da página", Rule::Text, 1, 80}, place{"posicao", "a ordem dela, contada do um; sem isto, no fim", Rule::Whole, 1, 1e6, false};
        Rule page = page_rule, line = line_rule;
        page.needed = line.needed = false, page.about = "sem isto, o campo é do evento", line.about = "antes de qual; sem isto, no fim";
        return std::vector<Command>{
            {"pagina", "Cria uma página, ou muda uma de lugar ou de nome.", {name, place, {"novo", "o nome que ela passa a ter", Rule::Text, 1, 80, false}}, {}},
            {"tirar_pagina", "Tira uma página.", {name}, {}},
            {"mudar", "Dá um valor a um campo. Sem valor, tira o campo.", {{"campo", "o campo", Rule::Text, 1, 80}, {"valor", "conforme o campo", Rule::Any, -1e300, 1e300, false}, page}, {}},
            {"por", "Põe comandos. O que abre um bloco ganha o fim.", {page_rule, line, words_rule}, {}},
            {"trocar", "Troca um comando por outro.", {page_rule, line_rule, words_rule}, {}},
            {"tirar", "Tira um comando. O que abre um bloco leva o bloco inteiro, e uma parte dele, como opcao, o que está nela.", {page_rule, line_rule}, {}},
            {"mover", "Muda um comando de lugar, com o bloco dele, ou com o que está na parte.", {page_rule, line_rule, {"para", "antes de qual; uma a mais que a última é no fim", Rule::Whole, 1, 1e6}}, {}},
        };
    }();
    return all;
}
template <>
const std::vector<Command>& StateEditor::commands() {
    static const std::vector<Command> all{
        {"chave", "Cria uma chave, ou muda o que ela diz ser.", {{"nome", "o nome dela", Rule::Text, 1, 80}, {"sobre", "o que ela é", Rule::Text, 0, 400}}, {}},
        {"variavel", "Cria uma variável, ou muda o que ela diz ser.", {{"nome", "o nome dela", Rule::Text, 1, 80}, {"sobre", "o que ela é", Rule::Text, 0, 400}}, {}},
        {"tirar_chave", "Tira uma chave da lista.", {{"nome", "o nome dela", Rule::Text, 1, 80}}, {}},
        {"tirar_variavel", "Tira uma variável da lista.", {{"nome", "o nome dela", Rule::Text, 1, 80}}, {}},
        {"mudar", "Dá um valor a um campo de [estado]. Sem valor, tira o campo.", {{"campo", "o campo", Rule::Text, 1, 80}, {"valor", "conforme o campo", Rule::Any, -1e300, 1e300, false}}, {}},
    };
    return all;
}
static size_t whole(const Arguments& with, const char* f, size_t otherwise) { const auto i = with.find(f); const auto* n = i == with.end() ? nullptr : i->second.as<double>(); return n ? size_t(*n) : otherwise; }
template <class File>
static std::string understand(std::string_view line, std::string& name, Arguments& with) {
    if (std::string wrong = read_command(line, name, with); !wrong.empty()) return wrong;
    for (const Command& c : FileEditor<File>::commands()) if (c.name == name) { static const Editor checker; const std::string wrong = checker.check(c.rules, with); return wrong.empty() ? "" : name + ": " + wrong; }
    return "não há o comando " + name;
}
size_t event_end(const EventLines& lines, size_t at) {
    const EventCommand* c = event_command(lines[at].name);
    size_t i = at, deep = 0;
    if (c && is_part(c->name)) {                            // até a parte seguinte do mesmo bloco, ou o fim dele
        for (i++; i < lines.size(); i++) {
            const EventCommand* other = event_command(lines[i].name);
            if (!deep && other && (other->order == EventCommand::Fim || is_part(other->name))) return i;
            if (other && other->opens) deep++; else if (other && other->order == EventCommand::Fim) deep--;
        }
        return i;
    }
    if (!c || !c->opens) return at + 1;
    for (; i < lines.size(); i++) { if (const EventCommand* c = event_command(lines[i].name); c && c->opens) deep++; else if (lines[i].name == "fim" && !--deep) return i + 1; }
    return i;
}
template <>
std::string EventEditor::apply(EventFile& f, std::string_view line) const {
    std::string name;
    Arguments with;
    if (std::string wrong = understand<EventFile>(line, name, with); !wrong.empty()) return wrong;
    const std::string id = only(with, name == "pagina" || name == "tirar_pagina" ? "nome" : "pagina");
    const auto page = std::find_if(f.pages.begin(), f.pages.end(), [&](const EventPage& p) { return p.name == id; });
    const auto no = [&](const std::string& why) { return name + ": " + why; };
    if (name == "pagina") {
        EventPage p{id, {}, {}};
        size_t at = f.pages.size() + 1;
        const std::string fresh = only(with, "novo");
        if (page != f.pages.end()) {
            if (!fresh.empty()) at = size_t(page - f.pages.begin()) + 1;  // só o nome muda: fica onde está
            p = std::move(*page), f.pages.erase(page);
            if (fresh.empty()) at = f.pages.size() + 1;
        } else if (!fresh.empty()) return no("não há a página " + id);
        if (!fresh.empty()) p.name = fresh;
        at = whole(with, "posicao", at);
        if (at > f.pages.size() + 1) return no("posicao: há " + std::to_string(f.pages.size()) + " páginas");
        return f.pages.insert(f.pages.begin() + long(at) - 1, std::move(p)), "";
    }
    if (page == f.pages.end() && !(name == "mudar" && id.empty())) return no("não há a página " + id);
    if (name == "tirar_pagina") return f.pages.erase(page), "";
    if (name == "mudar") {
        Arguments& to = id.empty() ? f.fields : page->fields;
        const std::string field = only(with, "campo");
        if (const auto v = with.find("valor"); v != with.end()) return to.insert_or_assign(field, v->second), "";
        return to.erase(field) ? "" : no("não há o campo " + field);
    }
    EventLines& lines = page->lines;
    const size_t at = whole(with, "linha", lines.size() + 1);
    if (at > lines.size() + (name == "por")) return no("linha: há " + std::to_string(lines.size()) + " linhas");
    EventLines fresh;
    if (with.contains("texto")) {
        Flaws wrong;
        const std::string text = only(with, "texto");
        fresh = read_lines({text, 1}, "", wrong);
        if (!wrong.empty()) return no(wrong[0].what);
        for (EventLine& l : fresh) l.line = 0;
    }
    if (name == "por") {
        int open = 0;
        for (const EventLine& l : fresh) { if (const EventCommand* c = event_command(l.name); c && c->opens) open++; else if (l.name == "fim") open--; }
        for (; open > 0; open--) { EventLine end; end.name = "fim"; fresh.push_back(end); }
        lines.insert(lines.begin() + long(at) - 1, fresh.begin(), fresh.end());
    } else if (name == "trocar") {
        if (fresh.size() != 1) return no("texto: é um comando só");
        lines[at - 1] = fresh[0];
    } else {
        const size_t end = event_end(lines, at - 1), to = whole(with, "para", 1);
        EventLines moved(lines.begin() + long(at) - 1, lines.begin() + long(end));
        if (name == "mover" && (to > lines.size() + 1 || (to > at && to <= end))) return no("para: não cabe ali");
        lines.erase(lines.begin() + long(at) - 1, lines.begin() + long(end));
        if (name == "mover") lines.insert(lines.begin() + long(to > at ? to - moved.size() : to) - 1, moved.begin(), moved.end());
    }
    while (!lines.empty() && lines.back().name.empty() && lines.back().comment.empty()) lines.pop_back();  // as vazias do fim, o leitor não guarda
    return "";
}
template <>
std::string StateEditor::apply(StateFile& f, std::string_view line) const {
    std::string name;
    Arguments with;
    if (std::string wrong = understand<StateFile>(line, name, with); !wrong.empty()) return wrong;
    const std::string id = only(with, "nome"), field = only(with, "campo");
    if (name == "chave") f.switches[id] = only(with, "sobre");
    else if (name == "variavel") f.variables[id] = only(with, "sobre");
    else if (name == "mudar") { if (const auto v = with.find("valor"); v != with.end()) f.fields.insert_or_assign(field, v->second); else if (!f.fields.erase(field)) return "mudar: não há o campo " + field; }
    else if (!(name == "tirar_chave" ? f.switches : f.variables).erase(id)) return name + ": não há " + id;
    return "";
}
template <class File>
Answer FileEditor<File>::run(const std::vector<std::string>& lines) {
    File next = live;
    for (const std::string& l : lines) if (std::string wrong = apply(next, l); !wrong.empty()) return {false, wrong};
    for (Flaw f : next.flaws()) { f.line = 0; return {false, f.say()}; }
    if (const std::string text = next.write(); text.size() > MostBytes || size_t(std::count(text.begin(), text.end(), '\n')) > MostLines) return {false, "o arquivo ficaria grande demais para abrir de novo: cabem " + std::to_string(MostLines) + " linhas e " + std::to_string(MostBytes >> 20) + " MB"};
    if (next == live) return {true, "nada mudou"};
    steps.resize(now), steps.push_back({lines.empty() ? "" : lines[0], live, next}), now++, live = std::move(next);
    return {true, ""};
}
template <class File>
std::string FileEditor<File>::undo() { return now ? (live = steps[--now].before, steps[now].what) : ""; }
template <class File>
std::string FileEditor<File>::redo() { return now < steps.size() ? (live = steps[now].after, steps[now++].what) : ""; }
template class FileEditor<EventFile>;
template class FileEditor<StateFile>;

}  // namespace atelie
