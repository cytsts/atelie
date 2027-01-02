// SPDX-License-Identifier: MIT
#include "atelie/screen_script.h"

#include <algorithm>

namespace atelie {
static int whole(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* n = i == a.end() ? nullptr : i->second.as<double>(); return n ? int(*n) : 0; }
static std::string text(const Arguments& a, std::string_view name) { const auto i = a.find(name); const auto* t = i == a.end() ? nullptr : i->second.as<std::string>(); return t ? *t : ""; }
// Os argumentos contra as regras: nenhum de fora, nenhum faltando, e cada um no seu limite.
static std::string check(const std::vector<Rule>& rules, const Arguments& with) {
    for (const auto& [given, v] : with) if (std::none_of(rules.begin(), rules.end(), [&](const Rule& r) { return r.name == given; })) return "não usa " + given;
    for (const Rule& r : rules) {
        const auto given = with.find(r.name);
        if (given == with.end()) { if (r.needed) return "falta " + r.name + ", " + r.about; continue; }
        if (const std::string wrong = fits(r, given->second); !wrong.empty()) return r.name + ": " + wrong;
    }
    return "";
}

std::vector<ScriptFunction> screen_functions(Screens& screens) {
    std::vector<ScriptFunction> list;
    const auto offer = [&](const char* name, const char* about, std::vector<Rule> rules, const char* gives, std::function<ScriptReply(const Arguments&)> run) {
        list.push_back({name, about, rules, gives, [name = std::string(name), rules, run = std::move(run)](const Arguments& with) {
                            std::string wrong = check(rules, with);
                            ScriptReply reply = wrong.empty() ? run(with) : ScriptReply{std::nullopt, wrong};
                            if (!reply.wrong.empty()) reply.wrong = name + ": " + reply.wrong;
                            return reply;
                        }});
    };
    const auto does = [](std::string wrong) { return ScriptReply{std::nullopt, std::move(wrong)}; };
    // A tela dita em `tela`, ou a de cima.
    const auto with_screen = [&screens, does](const Arguments& with, const std::function<ScriptReply(GameScreen&)>& run) {
        const std::string name = text(with, "tela").empty() ? screens.top() : text(with, "tela");
        GameScreen* s = screens.find(name);
        return s ? run(*s) : does(name.empty() ? "não há tela aberta: diga qual em tela" : "não há uma tela chamada " + name);
    };
    const Rule screen{"tela", "o nome da tela", Rule::Text, 0, 80}, which{"tela", "em que tela; sem isto, a de cima", Rule::Text, 0, 80, false};
    const Rule control{"nome", "o nome do que está na tela, ou tela para ela mesma", Rule::Text, 0, 80}, field{"campo", "o campo, como texto ou valor", Rule::Text, 0, 80};

    offer("criar_tela", "Faz uma tela vazia. A que já tinha este nome é trocada.", {screen}, "", [&screens, does](const Arguments& with) {
        const std::string name = text(with, "tela");
        if (name.empty()) return does("tela: o nome não pode ser vazio");
        screens.put(name, {});
        return does("");
    });
    offer("abrir_tela", "Abre uma tela por cima das outras.", {screen}, "", [&screens, does](const Arguments& with) { return does(screens.open(text(with, "tela"))); });
    offer("fechar_tela", "Fecha uma tela.", {{"tela", "qual; sem isto, a de cima", Rule::Text, 0, 80, false}}, "se ela estava aberta", [&screens](const Arguments& with) { return ScriptReply{Value(screens.close(text(with, "tela"))), ""}; });
    offer("tela_aberta", "Diz que tela está por cima.", {}, "o nome dela, ou nada", [&screens](const Arguments&) { return ScriptReply{screens.top().empty() ? std::optional<Value>() : Value(screens.top()), ""}; });

    std::vector<Rule> all{control, {"tipo", "caixa, texto, botao, lista, abas, aba, imagem, deslizante, ligar, botao-figura, grade ou fileira", Rule::Text, 0, 80}, {"em", "a caixa em que fica; só uma caixa pode ficar solta", Rule::Text, 0, 80, false}};
    for (const ControlField& f : control_fields()) if (std::none_of(all.begin(), all.end(), [&](const Rule& r) { return r.name == f.name; })) all.push_back({std::string(f.name), std::string(f.about), Rule::Any, -1e300, 1e300, false});
    all.push_back(which), all.push_back({"posicao", "o lugar entre os que estão na mesma caixa, contado do um; sem isto, no fim", Rule::Whole, 1, 1000, false});
    offer("por_na_tela", "Põe mais uma coisa na tela, com os campos dela.", all, "", [with_screen, does](const Arguments& with) {
        ControlFields fields(with.begin(), with.end());
        for (const char* own : {"nome", "tipo", "em", "tela", "posicao"}) fields.erase(own);
        return with_screen(with, [&](GameScreen& s) { return does(s.add(text(with, "nome"), text(with, "tipo"), text(with, "em"), fields, whole(with, "posicao"))); });
    });
    offer("mover_na_tela", "Muda o lugar de uma coisa entre as que estão na mesma caixa, com o que está dentro dela.", {control, {"posicao", "o lugar novo, contado do um", Rule::Whole, 1, 1000}, which}, "", [with_screen, does](const Arguments& with) {
        return with_screen(with, [&](GameScreen& s) { return does(s.move(text(with, "nome"), whole(with, "posicao"))); });
    });
    offer("mudar_na_tela", "Muda um campo do que está na tela.", {control, field, {"valor", "o valor novo", Rule::Any, -1e300, 1e300}, which}, "", [with_screen, does](const Arguments& with) {
        return with_screen(with, [&](GameScreen& s) { return does(s.change(text(with, "nome"), text(with, "campo"), with.find("valor")->second)); });
    });
    offer("ler_da_tela", "Diz o valor de um campo do que está na tela.", {control, field, which}, "o valor, ou nada se não há esse campo", [with_screen](const Arguments& with) {
        return with_screen(with, [&](GameScreen& s) { return ScriptReply{s.read(text(with, "nome"), text(with, "campo")), ""}; });
    });
    offer("medida_da_tela", "Diz quantos pontos da janela vale agora uma medida dos arquivos .tela.toml, para a cena deixar livre o lugar de uma caixa. No celular ela cresce com o dedo.", {}, "o número",
          [&screens](const Arguments&) { return ScriptReply{Value(double(screens.unit() * screens.space.scale)), ""}; });
    offer("tirar_da_tela", "Tira uma coisa da tela, com o que está dentro dela.", {control, which}, "", [with_screen, does](const Arguments& with) {
        return with_screen(with, [&](GameScreen& s) { return does(s.remove(text(with, "nome"))); });
    });
    return list;
}

bool send(Script& script, const std::vector<ScreenEvent>& events) {
    for (const ScreenEvent& e : events) if (!script.send(Activated, {e.control, e.value, e.screen})) return false;
    return true;
}
}  // namespace atelie
