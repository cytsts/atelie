// SPDX-License-Identifier: MIT
#include "atelie/event_forms.h"

#include <algorithm>

#include "event_words.h"
#include "reader.h"

namespace atelie {
using F = EventField;

std::string event_title(const EventCommand& c) {
    switch (c.order) {                                      // sem padrão: o compilador cobra a frase de um comando novo
    case EventCommand::None: return "";
    case EventCommand::Fala: return "Mostrar uma fala";
    case EventCommand::Escolha: return "Dar uma escolha";
    case EventCommand::Part: return c.name == "opcao" ? "Resposta" : c.name == "senao" ? "Senão" : c.name == "vitoria" ? "Se vence" : c.name == "derrota" ? "Se perde" : "Se foge";
    case EventCommand::Numero: return "Pedir um número";
    case EventCommand::Se: return "Se";
    case EventCommand::Repetir: return "Repetir";
    case EventCommand::Sair: return "Sair da repetição";
    case EventCommand::Parar: return "Acabar o evento";
    case EventCommand::Esperar: return "Esperar";
    case EventCommand::Chamar: return "Fazer outro evento";
    case EventCommand::Fim: return "Fim";
    case EventCommand::Ligar: return "Ligar uma chave";
    case EventCommand::Desligar: return "Desligar uma chave";
    case EventCommand::Variavel: return "Mudar uma variável";
    case EventCommand::Recomecar: return "Voltar ao jogo novo";
    case EventCommand::Dar: return "Dar um item";
    case EventCommand::Tirar: return "Tirar um item";
    case EventCommand::Comprar: return "Comprar um item";
    case EventCommand::Vender: return "Vender um item";
    case EventCommand::Dinheiro: return "Dar ou tirar dinheiro";
    case EventCommand::Loja: return "Abrir uma loja";
    case EventCommand::Entra: return "Pôr um herói no grupo";
    case EventCommand::Sai: return "Tirar um herói do grupo";
    case EventCommand::Cura: return "Curar o grupo";
    case EventCommand::Mover: return "Mover uma peça";
    case EventCommand::Ir: return "Ir para outro lugar";
    case EventCommand::Tela: return "Abrir uma tela";
    case EventCommand::Efeito: return "Fazer um efeito";
    case EventCommand::Batalha: return "Começar uma batalha";
    case EventCommand::Guardar: return "Guardar a partida";
    case EventCommand::Continuar: return "Abrir a partida guardada";
    case EventCommand::Fechar: return "Fechar o jogo";
    case EventCommand::Avisar: return "Avisar os scripts";
    case EventCommand::Som: return "Tocar um som";
    case EventCommand::Musica: return "Trocar a música";
    case EventCommand::Test: return c.name;
    }
    return c.name;
}
static std::string from(const std::map<std::string, std::string, std::less<>>& all, std::string_view name) {
    if (const auto i = all.find(name); i != all.end()) return i->second;
    std::string o(name);
    std::replace(o.begin(), o.end(), '_', ' ');
    if (!o.empty() && toml::lower(o[0])) o[0] = char(o[0] - 'a' + 'A');
    return o;
}
std::string event_group(std::string_view group) {
    static const std::map<std::string, std::string, std::less<>> All{{"caminho", "Caminho do evento"}, {"estado", "Chaves e variáveis"}, {"bolsa", "Bolsa e dinheiro"}, {"cena", "Cena, telas e batalha"}, {"som", "Som e música"}};
    return from(All, group);
}
std::string event_label(std::string_view field) {
    static const std::map<std::string, std::string, std::less<>> All{
        {"ao_menos", "No mínimo"}, {"ate", "No máximo"}, {"igual", "Igual a"}, {"chave", "Chave ligada"}, {"sem_chave", "Chave desligada"}, {"variavel", "Variável"}, {"item", "Item"}, {"sem_item", "Não tem o item"}, {"heroi", "Herói"}, {"preco", "Preço"},
        {"quem", "Quem fala"}, {"em", "Em"}, {"mapa", "Mapa"}, {"lugar", "Lugar na grade: x, y"}, {"partida", "Há partida guardada"}, {"outra_sorte", "Mudar os sorteios"}, {"de", "De"}, {"poe", "Passa a valer"}, {"sorteia", "Sorteia, de e até"}, {"soma", "Soma"}, {"vezes", "Vezes"}, {"vende", "Compra do grupo"}, {"nivel", "Nível"}, {"folego", "Fôlego"}, {"peca", "Peça"},
        {"espera", "Espera acabar"}, {"espaco", "Espaço"}, {"forca", "Força"}, {"funcao", "Função"}, {"gatilho", "Começa quando"}, {"passa", "Dá para passar por cima"}, {"atravessa", "Atravessa as outras"}, {"olha", "Fica virado para"}};
    return from(All, field);
}
std::string trigger_title(std::string_view t) {
    static const std::map<std::string, std::string, std::less<>> All{{"agir", "quem joga age perto"}, {"encostar", "quem joga encosta nela"}, {"encostado", "ela encosta em quem joga"}, {"sozinho", "a cena começa"}, {"paralelo", "sempre, sem prender o jogo"}};
    const auto i = All.find(t);
    return i == All.end() ? std::string(t) : i->second;
}

// ---- a frase ----
std::string show_value(const Value& v) {
    const auto number = [](double n) { std::string s = Value(n).write(); std::replace(s.begin(), s.end(), '.', ','); return s; };
    if (const auto* t = v.as<std::string>()) return *t;
    if (const auto* b = v.as<bool>()) return *b ? "sim" : "não";
    if (const auto* n = v.as<double>()) return number(*n);
    std::string o;
    if (const auto* all = v.as<Value::Texts>()) for (const std::string& s : *all) o += (o.empty() ? "" : ", ") + s;
    if (const auto* all = v.as<Value::Numbers>()) {
        const bool broken = std::any_of(all->begin(), all->end(), [](double n) { return n != double((long long)n); });  // com vírgula dentro, o que separa é outro
        for (const double n : *all) o += (o.empty() ? "" : broken ? "; " : ", ") + number(n);
    }
    return o;
}
namespace {
struct Speaker {                                            // os pedaços de uma frase
    const Arguments& with;
    const Tales& tales;
    bool has(std::string_view f) const { return with.contains(f); }
    static std::string own(const std::string& s) { return s.starts_with("eu.") ? "o valor " + s.substr(3) + " da peça" : ""; }
    std::string raw(std::string_view f, const std::string& otherwise = "") const {  // um número, ou o nome de uma variável
        const auto i = with.find(f);
        if (i == with.end()) return otherwise;
        const auto* t = i->second.as<std::string>();
        return t && !own(*t).empty() ? own(*t) : show_value(i->second);
    }
    std::string words(std::string_view f) const {           // o texto, e não a chave dele
        const std::string t = only(with, f);
        if (const std::string mine = own(t); !mine.empty()) return mine;
        std::string said = tales.languages.say(t);
        std::replace(said.begin(), said.end(), '\n', ' ');
        return "“" + said + "”";
    }
    std::string cards(std::string_view f) const {
        std::string o;
        if (const auto i = with.find(f); i != with.end()) for (const std::string& n : names(i->second)) o += (o.empty() ? "" : ", ") + (own(n).empty() ? tales.languages.say(tales.card_name(n)) : own(n));
        return o;
    }
    std::string many(std::string_view f) const { return cards(f) + (has("quantos") ? " (" + raw("quantos") + ")" : ""); }
    std::string keys(std::string_view f, const char* one, const char* more) const {  // numa chave, `eu.` é a própria da peça, e não um valor dela
        const auto i = with.find(f);
        const std::vector<std::string> all = i == with.end() ? std::vector<std::string>() : names(i->second);
        std::string o = all.size() > 1 ? more : one;
        for (size_t k = 0; k < all.size(); k++) o += (k ? ", " : " ") + (all[k].starts_with("eu.") ? all[k].substr(3) + " desta peça" : all[k]);
        return o;
    }
    std::string piece(std::string_view f) const { const std::string p = raw(f); return p == Story::Me ? "esta peça" : p == Story::Player ? "quem joga" : p; }
    std::string event(std::string_view f) const { const std::string n = only(with, f); const auto i = tales.events.find(n); const std::string title = i == tales.events.end() ? "" : only(i->second.fields, "nome"); return !own(n).empty() ? own(n) : title.empty() ? n : title; }
    std::string price() const { return has("preco") ? " por " + raw("preco") : ""; }
};
}  // namespace
std::string say_conditions(const Arguments& with, const Tales& tales) {
    const Speaker s{with, tales};
    std::vector<std::string> all;
    if (s.has("chave")) all.push_back(s.keys("chave", "a chave", "as chaves") + (names(with.find("chave")->second).size() > 1 ? " ligadas" : " ligada"));
    if (s.has("sem_chave")) all.push_back(s.keys("sem_chave", "a chave", "as chaves") + (names(with.find("sem_chave")->second).size() > 1 ? " desligadas" : " desligada"));
    if (s.has("variavel")) {
        std::string o;
        for (const auto& [f, sign] : {std::pair{"ao_menos", "pelo menos "}, {"ate", "no máximo "}, {"igual", "igual a "}}) if (s.has(f)) o += (o.empty() ? " " : " e ") + std::string(sign) + s.raw(f);
        all.push_back(s.raw("variavel") + o);
    }
    if (s.has("item")) all.push_back(s.many("item") + " na bolsa");
    if (s.has("sem_item")) all.push_back("sem " + s.cards("sem_item") + " na bolsa");
    for (const F& f : event_conditions()) {                 // as outras, sem frase própria
        static constexpr std::string_view Said[] = {"chave", "sem_chave", "variavel", "ao_menos", "ate", "igual", "item", "quantos", "sem_item"};
        if (s.has(f.name) && std::find(std::begin(Said), std::end(Said), f.name) == std::end(Said)) all.push_back(f.points == F::Hero ? s.cards(f.name) + (f.name.starts_with("sem") ? " fora do grupo" : " no grupo") : event_label(f.name) + " " + s.raw(f.name));
    }
    std::string o;
    for (size_t i = 0; i < all.size(); i++) o += (i ? ", e " : "") + all[i];
    return o;
}
std::string say_page(const EventPage& p, const Tales& tales) {
    const std::string when = say_conditions(p.fields, tales);
    return "Começa quando: " + trigger_title(p.trigger()) + (when.empty() ? ". Vale sempre" : ". Vale com " + when);
}
std::string say_line(const EventLine& l, const Tales& tales) {
    const EventCommand* c = event_command(l.name);
    if (!c) return l.comment.empty() ? "" : "Nota: " + l.comment.substr(std::min(l.comment.find_first_not_of(' '), l.comment.size()));
    const Speaker s{l.with, tales};
    const std::string wait = s.has("espera") && l.with.find("espera")->second == Value(true) ? ", e espera acabar" : "";
    const auto text = [&]() -> std::string {
        switch (c->order) {
        case EventCommand::Fala: return (s.has("quem") && !only(l.with, "quem").empty() ? tales.languages.say(only(l.with, "quem")) + ": " : "Fala: ") + s.words("texto");
        case EventCommand::Escolha: return "Dá para escolher:";
        case EventCommand::Part: return l.name == "opcao" ? "Se escolhe " + s.words("texto") + ":" : event_title(*c) + ":";
        case EventCommand::Numero: return "Pede um número, e guarda em " + s.raw("em") + (only(l.with, "pergunta").empty() ? "" : ": " + s.words("pergunta"));
        case EventCommand::Se: return "Se há " + say_conditions(l.with, tales) + ":";
        case EventCommand::Repetir: return s.has("vezes") ? "Repete " + s.raw("vezes") + (s.raw("vezes") == "1" ? " vez:" : " vezes:") : "Repete sem parar:";
        case EventCommand::Sair: return "Sai da repetição";
        case EventCommand::Parar: return "Acaba o evento aqui";
        case EventCommand::Esperar: return "Espera " + s.raw("segundos") + " s";
        case EventCommand::Chamar: return "Faz o evento " + s.event("evento");
        case EventCommand::Fim: return "fim";
        case EventCommand::Ligar: return "Liga " + s.keys("chave", "a chave", "as chaves");
        case EventCommand::Desligar: return "Desliga " + s.keys("chave", "a chave", "as chaves");
        case EventCommand::Variavel: {
            std::string o;
            const auto put = [&](const std::string& t) { o += (o.empty() ? " " : ", e ") + t; };
            if (s.has("poe")) put("passa a valer " + s.raw("poe"));
            if (s.has("sorteia")) { const auto* n = l.with.find("sorteia")->second.as<Value::Numbers>(); put(n && n->size() == 2 ? "ganha um número sorteado de " + show_value((*n)[0]) + " a " + show_value((*n)[1]) : "é sorteada"); }
            if (s.has("soma")) { const auto* n = l.with.find("soma")->second.as<double>(); put(n && *n < 0 ? "perde " + show_value(-*n) : "ganha mais " + s.raw("soma")); }
            if (s.has("vezes")) put("é multiplicada por " + s.raw("vezes"));
            return "A variável " + s.raw("nome") + o;
        }
        case EventCommand::Recomecar: return "Volta tudo ao jogo novo";
        case EventCommand::Dar: return "Dá " + s.many("item");
        case EventCommand::Tirar: return "Tira " + s.many("item");
        case EventCommand::Comprar: return "Compra " + s.many("item") + s.price() + ", e então:";
        case EventCommand::Vender: return "Vende " + s.many("item") + s.price() + ", e então:";
        case EventCommand::Dinheiro: { const auto i = l.with.find("quanto"); const auto* n = i == l.with.end() ? nullptr : i->second.as<double>(); return n && *n < 0 ? "Tira " + show_value(-*n) + " de dinheiro" : "Dá " + s.raw("quanto") + " de dinheiro"; }
        case EventCommand::Loja: return "Abre a loja: " + s.cards("itens") + (s.has("vende") && l.with.find("vende")->second == Value(true) ? ". Também compra do grupo" : "");
        case EventCommand::Entra: return s.cards("heroi") + " entra no grupo" + (s.has("nivel") ? ", no nível " + s.raw("nivel") : "");
        case EventCommand::Sai: return s.cards("heroi") + " sai do grupo";
        case EventCommand::Cura: {
            const std::string who = s.has("heroi") ? s.cards("heroi") : "o grupo inteiro";
            if (!s.has("vida") && !s.has("folego")) return "Cura " + who;
            return "Muda " + who + ":" + (s.has("vida") ? " vida " + s.raw("vida") : "") + (s.has("folego") ? std::string(s.has("vida") ? "," : "") + " fôlego " + s.raw("folego") : "");
        }
        case EventCommand::Mover: return "Move " + s.piece("peca") + ": " + s.raw("caminho") + wait;
        case EventCommand::Ir: return "Vai para " + (s.has("mapa") ? s.raw("mapa") : s.has("cena") ? s.raw("cena") : std::string("outro lugar")) + (s.has("lugar") ? ", em " + s.raw("lugar") + " da grade" : "") + (s.has("em") ? ", em " + s.piece("em") : "") + (s.has("olha") ? ", virado para " + s.raw("olha") : "");
        case EventCommand::Tela: return "Abre a tela " + s.raw("nome");
        case EventCommand::Efeito: {
            std::string o = "Efeito " + s.raw("nome");
            for (const F& f : c->rules) if (f.name != "nome" && f.name != "espera" && s.has(f.name)) o += ", " + f.name + " " + s.raw(f.name);
            return o + wait;
        }
        case EventCommand::Batalha: return "Batalha contra " + s.raw("grupo") + ":";
        case EventCommand::Guardar: return "Guarda a partida" + (s.has("espaco") ? " no espaço " + s.raw("espaco") : "");
        case EventCommand::Continuar: return "Abre a partida guardada" + (s.has("espaco") ? " no espaço " + s.raw("espaco") : "");
        case EventCommand::Fechar: return "Fecha o jogo";
        case EventCommand::Avisar: return "Avisa os scripts: " + s.raw("funcao") + (s.has("com") ? " com " + s.raw("com") : "");
        case EventCommand::Som: return "Toca " + s.raw("arquivo");
        case EventCommand::Musica: return only(l.with, "arquivo").empty() ? "Para a música" : "Troca a música para " + s.raw("arquivo");
        case EventCommand::None: case EventCommand::Test: return l.write();
        }
        return l.write();
    }();
    return text + (l.comment.empty() ? "" : "  (" + l.comment.substr(std::min(l.comment.find_first_not_of(' '), l.comment.size())) + ")");
}

// ---- o que se escreve ----
bool takes_many(const F& f) { return f.kind == Rule::Any && (f.points == F::Switch || f.points == F::Item); }
Value read_value(const F& f, std::string_view typed) {
    while (!typed.empty() && typed.front() == ' ') typed.remove_prefix(1);
    while (!typed.empty() && typed.back() == ' ') typed.remove_suffix(1);
    const std::string text(typed);
    const auto number = [](std::string s) -> std::optional<double> {
        std::replace(s.begin(), s.end(), ',', '.');
        toml::Reader r{.rest = {}, .s = s};
        double n = 0;
        return !s.empty() && r.amount(n) && r.s.empty() ? std::optional(n) : std::nullopt;
    };
    const auto split = [&](char by) {
        std::vector<std::string> all;
        for (std::string_view rest = typed;;) {
            const size_t cut = rest.find(by);
            std::string one(rest.substr(0, cut));
            one.erase(0, std::min(one.find_first_not_of(' '), one.size()));
            while (one.ends_with(' ')) one.pop_back();
            if (!one.empty()) all.push_back(one);
            if (cut == rest.npos) return all;
            rest.remove_prefix(cut + 1);
        }
    };
    if (f.kind == Rule::Text) return text;
    if (f.kind == Rule::Yes) return text == "sim" || text == "true" ? Value(true) : text == "não" || text == "nao" || text == "false" ? Value(false) : Value(text);
    if (f.kind == Rule::Number || f.kind == Rule::Whole || f.points == F::Amount) { const auto n = number(text); return n ? Value(*n) : Value(text); }
    if (takes_many(f)) { auto all = split(','); return all.size() == 1 ? Value(all[0]) : Value(all); }
    if (f.name == "caminho") return split(',');
    const auto numbers = [&]() -> std::optional<Value::Numbers> {
        Value::Numbers out;
        for (const std::string& s : split(typed.find(';') == typed.npos ? ',' : ';')) { const auto n = number(s); if (!n) return std::nullopt; out.push_back(*n); }
        return out.empty() ? std::nullopt : std::optional(out);
    };
    if (f.points == F::Spot || f.points == F::Cell || f.name == "sorteia" || f.name == "cor") { const auto n = numbers(); return n ? Value(*n) : Value(text); }
    if (f.points == F::Nothing && f.name == "com") { const auto n = numbers(); return n ? Value(*n) : Value(split(',')); }
    if (const auto n = number(text)) return *n;             // um campo da peça, que cabe de tudo
    return text == "sim" ? Value(true) : text == "não" ? Value(false) : Value(text);
}
EventLines first_lines(const EventCommand& c) {
    EventLines all(1);
    all[0].name = c.name;
    const auto put = [&](const char* name, const char* text) { EventLine l; l.name = name; if (*text) l.with.emplace("texto", std::string(text)); all.push_back(std::move(l)); };
    if (c.order == EventCommand::Escolha) put("opcao", "Sim"), put("opcao", "Não");
    if (c.order == EventCommand::Batalha) for (const std::string& part : c.parts) put(part.c_str(), "");
    if (c.opens) put("fim", "");
    return all;
}
}  // namespace atelie
