// SPDX-License-Identifier: MIT
// O JSON: o que se escreve volta igual, o que a norma não aceita é recusado dizendo onde, e texto estragado não derruba.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iterator>
#include <random>

#include "atelie/json.h"

using namespace atelie;
static int errors = 0, done = 0;
static void check(bool ok, const std::string& what) { done++; if (!ok) errors++, printf("ERRO: %s\n", what.c_str()); }
static std::string again(std::string_view text) { std::string why; const auto j = Json::read(text, why); return j ? j->write() : "recusado: " + why; }
static std::string refused(std::string_view text) { std::string why; return Json::read(text, why) ? "aceito" : why; }
static std::string nested(int levels, const char* open, const char* close) { std::string s; for (int i = 0; i < levels; i++) s += open; for (int i = 0; i < levels; i++) s += close; return s; }

int main() {
    for (const char* same : {"null", "true", "false", "0", "-1", "9007199254740991", "0.5", "-2.25", "1e+300", "1e-07", "\"\"", "\"a\"", "[]", "{}", "[1,2,[3,[]]]", "{\"a\":1,\"b\":{\"c\":[true,null]}}",
                             "\"ação \\\"entre aspas\\\" \\\\ \\n\\t\\r\\u0001 \xF0\x9F\x98\x80\"", "[\"\",{\"\":\"\"}]"})
        check(again(same) == same, std::string(same) + " volta igual, e veio " + again(same));
    const std::pair<const char*, const char*> other[] = {
        {" { \"b\" : [ 1 , 2 ] ,\r\n\t\"a\" : 1.0 } ", "{\"a\":1,\"b\":[1,2]}"}, {"-0", "0"}, {"1E2", "100"}, {"1e+2", "100"}, {"12.50", "12.5"}, {"1e15", "1000000000000000"}, {"1e16", "1e+16"},
        {"\"\\u00e7\\u00C7\\/\\b\\f\"", "\"\xC3\xA7\xC3\x87/\\u0008\\u000c\""}, {"\"\\ud83d\\ude00\"", "\"\xF0\x9F\x98\x80\""}, {"\"\\u0041\\u20ac\"", "\"A\xE2\x82\xAC\""},
    };
    for (const auto& [text, wanted] : other) check(again(text) == wanted, std::string(text) + " se lê como " + wanted + ", e veio " + again(text));

    std::string why;
    const auto j = Json::read("{\"a\":{\"b\":\"c\",\"n\":null},\"l\":[1,\"x\"],\"s\":true}", why);
    check(j && j->find("a") && j->find("a")->find("b") && *j->find("a")->find("b")->as<std::string>() == "c" && j->find("a")->find("n")->null(), "acha o que está dentro");
    check(j && !j->find("z") && !j->find("l")->find("a") && !j->find("s")->as<double>() && *j->find("s")->as<bool>() && j->find("l")->as<Json::List>()->size() == 2, "e não inventa o que não está");
    check(Json("a\"b\\c\n\x01").write() == "\"a\\\"b\\\\c\\n\\u0001\"" && Json(double(INFINITY)).write() == "null" && Json(-0.0).write() == "0" && Json(0.1).write() == "0.1" && Json(3).write() == "3", "escreve o que o JSON aceita");
    check(Json(Json::Object{{"z", Json::List{1, "a", false, Json()}}, {"a", Json::Object{}}}).write() == "{\"a\":{},\"z\":[1,\"a\",false,null]}", "numa linha só, com as chaves em ordem");

    const std::pair<const char*, const char*> bad[] = {
        {"", "na letra 1: esperava um valor"}, {"[1, 2, x]", "na letra 8: esperava um valor"}, {"{", "esperava um \"texto\""}, {"[", "esperava um valor"}, {"[1,]", "na letra 4: esperava um valor"},
        {"[1 2]", "na letra 4: esperava , ou ]"}, {"[,1]", "esperava um valor"}, {"{\"a\":1,}", "esperava um \"texto\""}, {"{\"a\" 1}", "esperava : depois da chave"}, {"{a:1}", "esperava um \"texto\""},
        {"{\"a\":1 \"b\":2}", "esperava , ou }"}, {"{\"a\":1,\"b\":2,\"a\":3}", "na letra 14: a chave a veio duas vezes"}, {"01", "sobrou algo depois do valor"}, {"1.", "depois do ponto vem um algarismo"},
        {".5", "esperava um valor"}, {"+1", "esperava um valor"}, {"-", "esperava um valor"}, {"1e", "depois do e vem o expoente"}, {"1e999", "o número não cabe"}, {"-1e999", "o número não cabe"},
        {"NaN", "esperava um valor"}, {"Infinity", "esperava um valor"}, {"tru", "esperava um valor"}, {"nulo", "esperava um valor"}, {"'a'", "esperava um valor"}, {"\"a", "o texto não fecha as aspas"},
        {"\"a\nb\"", "letra de controle"}, {"\"a\tb\"", "letra de controle"}, {"\"\\q\"", "depois de \\ vem"}, {"\"\\", "depois de \\ vem"}, {"\"\\u12g4\"", "depois de \\u vêm"}, {"\"\\u12\"", "depois de \\u vêm"},
        {"\"\\ud83d\"", "falta a segunda metade da letra"}, {"\"\\ud83d\\u0041\"", "falta a segunda metade da letra"}, {"\"\\ude00\"", "segunda metade de uma letra, sem a primeira"},
        {"\"\xFF\"", "o texto não é UTF-8"}, {"\"\xC3\"", "o texto não é UTF-8"}, {"\"\xC0\x80\"", "o texto não é UTF-8"}, {"\"\xED\xA0\x80\"", "o texto não é UTF-8"}, {"\"\xF4\x90\x80\x80\"", "o texto não é UTF-8"},
        {"1 2", "sobrou algo depois do valor"}, {"{} x", "sobrou algo depois do valor"}, {"[] []", "sobrou algo depois do valor"}, {"truefalse", "sobrou algo depois do valor"}, {"// nota\n1", "esperava um valor"},
    };
    for (const auto& [text, wanted] : bad) check(refused(text).starts_with("na letra ") && refused(text).find(wanted) != std::string::npos, std::string(text) + " é recusado com " + wanted + ", e veio: " + refused(text));
    check(refused(std::string_view("\"a\0b\"", 5)).find("letra de controle") != std::string::npos && refused(std::string_view("1\0", 2)).find("sobrou algo") != std::string::npos, "o zero no meio não engana");

    check(again(nested(Json::Deepest, "[", "]")) == nested(Json::Deepest, "[", "]") && again(nested(Json::Deepest - 1, "{\"a\":", "}").insert(size_t(Json::Deepest - 1) * 5, "1")).starts_with("{\"a\":{"), "cabem 64 níveis");
    check(refused(nested(Json::Deepest + 1, "[", "]")).find("passa de 64 níveis") != std::string::npos && refused(nested(Json::Deepest + 1, "{\"a\":", "}")).find("passa de 64 níveis") != std::string::npos, "o 65º é recusado");
    check(refused(std::string(2000000, '[')).find("passa de 64 níveis") != std::string::npos && refused(nested(500000, "{\"a\":", "}")).find("passa de 64 níveis") != std::string::npos, "e dois milhões de colchetes não derrubam");

    // Textos certos com um estrago ao acaso: ou é recusado dizendo onde, ou o que se leu se escreve e volta igual.
    const std::string samples[] = {"{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":{\"name\":\"mover\",\"arguments\":{\"peca\":\"mesa\",\"em\":[1,-2.5,3e2]}}}",
                                   "[null,true,false,0.25,\"a\\u00e7\\n\",{\"x\":[[],{}]},-12]", "{\"texto\":\"\xC3\xA1rvore \xF0\x9F\x8C\xB3\",\"n\":1e-3}"};
    const std::string_view pieces[] = {"\"", "\\", "{", "}", "[", "]", ",", ":", "-", ".", "e", "0", "9", " ", "\n", "\\u", "\\ud800", "\xC3", "\xF0\x9F", "null", "true", std::string_view("\0", 1), "\x7F", "1e999"};
    std::mt19937 dice(7);
    int accepted = 0, turned = 0;
    for (int i = 0; i < 30000; i++) {
        std::string text = samples[dice() % std::size(samples)];
        for (unsigned k = 0, times = 1 + dice() % 3; k < times; k++) {
            const size_t at = dice() % (text.size() + 1);
            const std::string_view piece = pieces[dice() % std::size(pieces)];
            switch (dice() % 3) {
            case 0: text.insert(at, piece); break;
            case 1: text.erase(at, 1 + dice() % 4); break;
            default: text.replace(at, std::min<size_t>(piece.size(), text.size() - at), piece); break;
            }
        }
        const auto read = Json::read(text, why);
        if (!read) { if (!why.starts_with("na letra ")) check(false, "recusa sem dizer onde: " + text); turned++; continue; }
        std::string other_why;
        const std::string once = read->write();
        const auto back = Json::read(once, other_why);
        if (!back || !(*back == *read) || back->write() != once) check(false, "o que se escreveu não volta igual: " + text + " → " + once);
        accepted++;
    }
    check(accepted > 1000 && turned > 10000, "os estragos caem dos dois lados: " + std::to_string(accepted) + " aceitos e " + std::to_string(turned) + " recusados");
    printf("%d conferências, %d erros\n", done, errors);
    return errors ? 1 : 0;
}
