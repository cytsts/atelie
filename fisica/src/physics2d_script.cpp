// SPDX-License-Identifier: MIT
// As funções da física em 2D para o script. Argumento ruim lança, e o script para com a linha e o motivo.
#include "atelie/physics2d_script.h"

namespace atelie {
static const Rule Who{"corpo", "o número do corpo", Rule::Whole, 1, 9e15};
static const Value& given(const Arguments& with, const Rule& rule) {
    const auto i = with.find(rule.name);
    if (i == with.end()) throw std::invalid_argument("falta " + rule.name + ", " + rule.about);
    if (const std::string wrong = fits(rule, i->second); !wrong.empty()) throw std::invalid_argument(rule.name + ": " + wrong);
    return i->second;
}
static Body body(const World2D& world, const Arguments& with) {
    const Body b{uint64_t(*given(with, Who).as<double>())};
    if (!world.has(b)) throw std::invalid_argument("não há corpo " + std::to_string(b.id));
    return b;
}
static Vec2 pair(const Arguments& with, const Rule& rule) {
    const auto* n = given(with, rule).as<Value::Numbers>();
    if (!n || n->size() != 2) throw std::invalid_argument(rule.name + ": são dois números, como {1, -2}");
    return {float((*n)[0]), float((*n)[1])};
}

std::vector<ScriptFunction> script_functions(World2D& w) {
    using Numbers = Value::Numbers;
    const auto says = [](Numbers n) { return ScriptReply{Value(std::move(n)), ""}; };
    const Rule impulse{"impulso", "para onde e quanto, em kg·m/s: {x, y}"}, from{"de", "de onde o raio sai, em metros: {x, y}"}, way{"por", "para onde vai, e até onde: {x, y}"};
    return {
        {"corpo_em", "Diz onde um corpo está.", {Who}, "{x, y, graus}, em metros", [&w, says](const Arguments& with) { const Place2D p = w.place(body(w, with)); return says({p.at.x, p.at.y, p.turn}); }},
        {"corpo_velocidade", "Diz a velocidade de um corpo.", {Who}, "{x, y}, em metros por segundo", [&w, says](const Arguments& with) { const Vec2 v = w.speed(body(w, with)); return says({v.x, v.y}); }},
        {"corpo_empurrar", "Dá uma pancada num corpo solto.", {Who, impulse}, "", [&w, impulse](const Arguments& with) { w.push(body(w, with), pair(with, impulse)); return ScriptReply{}; }},
        {"raio", "Procura o primeiro corpo num segmento de reta.", {from, way}, "{corpo, x, y, distância}, ou nada", [&w, says, from, way](const Arguments& with) {
            const auto hit = w.ray(pair(with, from), pair(with, way));
            return hit ? says({double(hit->body.id), hit->at.x, hit->at.y, hit->far}) : ScriptReply{};
        }},
    };
}
}  // namespace atelie
