// SPDX-License-Identifier: MIT
#include "atelie/material.h"

#include <charconv>

#include "atelie/painting.h"
#include "reader.h"

namespace atelie {
using namespace toml;
constexpr size_t MostFlaws = 20, LongestText = size_t(64) << 10, Heaviest = size_t(64) << 20;  // o texto do material em bytes, e cada imagem ainda fechada
constexpr const char* WholeField = "material.arquivo";
constexpr std::string_view PartField = "material.parte_";
constexpr const char* ImageNames[4] = {"imagem.cor", "imagem.superficie", "imagem.relevo", "imagem.brilho"};
constexpr const char* Known = "o material tem formato, nome, cor, aspereza, metal, relevo, brilho, recorte, dois_lados e imagem.cor, imagem.superficie, imagem.relevo e imagem.brilho";

std::optional<MaterialFile> MaterialFile::read(std::string_view text, Flaws& out) {
    out.clear();
    struct Field { Value value; int line; };
    std::map<std::string, Field, std::less<>> fields;
    int n = 0, table = 0;                                   // a linha que se está lendo, e a de [material]
    const auto wrong = [&](std::string_view field, std::string what) { if (out.size() <= MostFlaws) out.push_back({"", std::string(field), std::move(what), n}); };
    if (text.starts_with("\xEF\xBB\xBF")) return n = 1, wrong("", "o arquivo começa com uma marca invisível, a BOM: grave em UTF-8 sem ela"), std::nullopt;
    Reader r{text};
    while (r.next()) {
        const std::string_view whole = r.s;
        n = r.line, r.why.clear(), r.space();
        if (!utf8(whole)) { wrong("", "a linha não é UTF-8"); continue; }
        if (std::any_of(whole.begin(), whole.end(), control)) { wrong("", "há na linha uma letra de controle; no texto, escreva \\uXXXX"); continue; }
        if (r.s.empty() || r.s[0] == '#') continue;         // o material é escrito à mão e o programa não o regrava: o comentário não se perde
        if (r.s.starts_with("<<<<<<<") || r.s.starts_with("=======") || r.s.starts_with(">>>>>>>")) { wrong("", "sobrou aqui uma briga do git: escolha um dos lados"); continue; }
        if (r.s[0] == '[') {
            std::string_view rest = r.s.substr(std::min(r.s.find(']'), r.s.size() - 1) + 1);
            while (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t')) rest.remove_prefix(1);
            if (!r.s.starts_with("[material]") || !(rest.empty() || rest[0] == '#')) wrong("", "o arquivo tem uma tabela só, que começa pela linha [material]");
            else if (table) wrong("", "[material] já está na linha " + std::to_string(table));
            else table = n;
            continue;
        }
        const size_t stop = std::min(r.s.find_first_of(" \t="), r.s.size());
        const std::string field(r.s.substr(0, stop));
        r.s.remove_prefix(stop), r.space();
        if (!r.take('=')) { wrong("", "não entendi a linha: ela é [material] ou campo = valor"); continue; }
        if (!table) { wrong(field, "antes dos campos vem a linha [material]"); continue; }
        r.space();
        const auto value = r.value();
        r.space();
        if (!value) { wrong(field, r.why == Lost ? "dentro da lista não vai comentário: ponha numa linha só dele" : r.why); continue; }
        if (!r.s.empty() && r.s[0] != '#') { wrong(field, "sobrou algo depois do valor"); continue; }
        if (const auto [was, fresh] = fields.emplace(field, Field{*value, n}); !fresh) wrong(field, "o campo já está na linha " + std::to_string(was->second.line));
    }
    n = table;
    const auto format = fields.find("formato");
    const double* version = format == fields.end() ? nullptr : format->second.value.as<double>();
    if (version && *version > Format && *version == std::floor(*version)) {  // o resto pode ser novidade, e não defeito
        out.clear(), n = format->second.line;
        return wrong("formato", "foi escrito para um Ateliê mais novo do que este, que lê até o formato " + std::to_string(Format)), std::nullopt;
    }
    if (!out.empty()) return std::nullopt;
    if (!table) return wrong("", "falta a linha [material], com formato = " + std::to_string(Format) + ", cor, aspereza e metal"), std::nullopt;
    if (!version || *version != Format) return n = format == fields.end() ? table : format->second.line, wrong("formato", "falta formato = " + std::to_string(Format)), std::nullopt;

    // Depois o conteúdo: o que falta, o que sobra e o que não cabe no limite.
    MaterialFile m;
    const auto at = [&](std::string_view field) -> const Value* {  // `n` fica na linha do campo ou, se ele falta, na de [material]
        const auto i = fields.find(field);
        n = i == fields.end() ? table : i->second.line;
        return i == fields.end() ? nullptr : &i->second.value;
    };
    const auto amount = [&](std::string_view field, float& to, double most, bool needed) {
        const Value* v = at(field);
        const double* d = v ? v->as<double>() : nullptr;
        if (!v) { if (needed) wrong(field, "falta: é um número de 0 a " + Value(most).write()); }
        else if (!d || !(*d >= 0 && *d <= most)) wrong(field, "é um número de 0 a " + Value(most).write());
        else to = float(*d);
    };
    const auto list = [&](std::string_view field, size_t least, size_t most, double top, bool needed, const char* how) -> Value::Numbers {
        const Value* v = at(field);
        const auto* all = v ? v->as<Value::Numbers>() : nullptr;
        if (!v && !needed) return {};
        if (!all || all->size() < least || all->size() > most || std::any_of(all->begin(), all->end(), [&](double x) { return !(x >= 0 && x <= top); })) return wrong(field, std::string(v ? "é " : "falta: é ") + how), Value::Numbers();
        return *all;
    };
    if (const Value* v = at("nome")) {
        const auto* name = v->as<std::string>();
        if (!name || name->size() > 800) wrong("nome", "é um \"texto\" curto, como a pessoa chama o material");
        else m.look.name = *name;
    }
    if (const auto color = list("cor", 3, 4, 1, true, "uma lista de três números de 0 a 1, como [0.8, 0.8, 0.8]; um quarto diz o quanto é opaco"); !color.empty()) m.look.color = {float(color[0]), float(color[1]), float(color[2]), color.size() > 3 ? float(color[3]) : 1};
    if (const auto glow = list("brilho", 3, 3, 1000, false, "uma lista de três números de 0 a 1000, a luz que ele mesmo dá"); !glow.empty()) m.look.glow = {float(glow[0]), float(glow[1]), float(glow[2])};
    amount("aspereza", m.look.rough, 1, true), amount("metal", m.look.metal, 1, true), amount("relevo", m.look.bump, 10, false), amount("recorte", m.look.cut, 1, false);
    if (const Value* v = at("dois_lados")) { if (const bool* yes = v->as<bool>()) m.look.two_sided = *yes; else wrong("dois_lados", "é true ou false"); }
    for (size_t k = 0; k < 4; k++) if (const Value* v = at(ImageNames[k])) {
        const auto* path = v->as<std::string>();
        if (!path || path->empty() || path->size() > 1000 || !inside(*path)) wrong(ImageNames[k], "é o caminho de uma imagem a partir da pasta do projeto, como \"materiais/pedra.png\", sem .. nem barra no começo");
        else m.images[k] = *path;
    }
    for (const auto& [field, f] : fields) {
        const bool known = field == "formato" || field == "nome" || field == "cor" || field == "aspereza" || field == "metal" || field == "relevo" || field == "brilho" || field == "recorte" || field == "dois_lados" || std::find(std::begin(ImageNames), std::end(ImageNames), field) != std::end(ImageNames);
        if (!known) n = f.line, wrong(field, Known);
    }
    std::stable_sort(out.begin(), out.end(), [](const Flaw& a, const Flaw& b) { return a.line < b.line; });
    if (!out.empty()) return std::nullopt;
    return m;
}

std::optional<MaterialFile> MaterialFile::load(const std::string& folder, const std::string& file, std::string& why) {
    const auto refuse = [&](std::string what) { return why = std::move(what), std::nullopt; };
    if (!file.ends_with(".material.toml") || file.ends_with("/.material.toml") || file == ".material.toml") return refuse("o material se chama NOME.material.toml");
    if (!inside(file)) return refuse("o material fica na pasta do projeto: o caminho não tem .. nem barra no começo");
    const std::string root = folder.empty() ? "" : folder + "/";
    const std::vector<uint8_t> bytes = load_file(root + file);
    if (bytes.empty()) return refuse("não consegui ler, ou está vazio");
    if (bytes.size() > LongestText) return refuse("passa de 64 KB: um material é um texto pequeno");
    Flaws flaws;
    auto m = read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, flaws);
    if (!m) return refuse(flaws[0].say());
    for (size_t k = 0; k < 4; k++) if (const std::string& image = m->images[k]; !image.empty()) {
        const auto closed = load_file(root + image);
        if (closed.empty()) return refuse(std::string(ImageNames[k]) + ": não há " + image + " na pasta do projeto, ou está vazia");
        const std::string_view start(reinterpret_cast<const char*>(closed.data()), std::min<size_t>(closed.size(), 4));
        const bool plain = start == "\x89PNG" || start.starts_with("\xFF\xD8\xFF");
        if (plain && closed.size() > Heaviest) return refuse(std::string(ImageNames[k]) + ": " + image + " passa de 64 MB");
        std::string reason;                                 // o arquivo de pintura só diz o tamanho depois de aberto, e pesa mais, com as camadas: o teto dele é o de painting.h
        const Pixels size = plain ? image_size(closed.data(), closed.size()) : decode_painting(closed.data(), closed.size(), reason);
        if (size.width <= 0 || size.height <= 0) return refuse(std::string(ImageNames[k]) + ": " + image + " não é PNG nem JPEG" + (plain ? " inteiro" : ", nem pintura que se abra: " + reason));
        if (std::max(size.width, size.height) > Widest) return refuse(std::string(ImageNames[k]) + ": " + image + " tem " + std::to_string(size.width) + " × " + std::to_string(size.height) + " pontos, e o limite é " + std::to_string(Widest) + " de lado");
    }
    return m;
}

std::string barred_material(const std::string& folder, const std::string& file, const Forbids& forbids) {
    if (!inside(file)) return "";
    const std::string root = folder.empty() ? "" : folder + "/";
    if (std::string wrong = forbids(root + file); !wrong.empty()) return wrong;
    const std::vector<uint8_t> bytes = load_file(root + file);
    Flaws flaws;
    const auto m = bytes.size() > LongestText ? std::nullopt : MaterialFile::read({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, flaws);
    for (size_t k = 0; m && k < 4; k++) if (const std::string& image = m->images[k]; !image.empty())
        if (const std::string wrong = forbids(root + image); !wrong.empty()) return std::string(ImageNames[k]) + ": " + image + ": " + wrong;
    return "";
}

std::string chosen_material(const Piece& piece, size_t part) {
    const std::string own = piece.text(std::string(PartField) + std::to_string(part + 1));
    return own.empty() ? piece.text(WholeField) : own;
}
std::string dressing(const Piece& piece) {
    std::string all;
    for (auto i = piece.fields.lower_bound("material."); i != piece.fields.end() && i->first.starts_with("material."); ++i) all += i->first + "=" + i->second.write() + "\n";
    return all;
}
bool dress(Mesh& mesh, const Piece& piece, const std::string& folder, std::string& why) {
    for (auto i = piece.fields.lower_bound(PartField); i != piece.fields.end() && i->first.starts_with(PartField); ++i) {
        const std::string_view digits = std::string_view(i->first).substr(PartField.size());
        size_t part = 0;
        const bool number = !digits.empty() && digits[0] != '0' && std::from_chars(digits.data(), digits.data() + digits.size(), part).ptr == digits.data() + digits.size();
        if (!number || part > mesh.materials.size()) return why = i->first + ": o modelo tem " + std::to_string(mesh.materials.size()) + (mesh.materials.size() == 1 ? " parte" : " partes") + ", contadas de 1", false;
    }
    std::map<std::string, Material> ready;                  // cada arquivo se lê uma vez, e as imagens dele sobem uma vez
    for (size_t part = 0; part < mesh.materials.size(); part++) {
        const std::string file = chosen_material(piece, part);
        if (file.empty()) continue;
        const auto [at, fresh] = ready.try_emplace(file);
        if (fresh) {
            const auto m = MaterialFile::load(folder, file, why);
            if (!m) return why = file + ": " + why, false;
            at->second = m->look;
            int* const slots[4] = {&at->second.color_image, &at->second.surface_image, &at->second.normal_image, &at->second.glow_image};
            for (size_t k = 0; k < 4; k++) if (!m->images[k].empty()) {
                const std::string path = (folder.empty() ? "" : folder + "/") + m->images[k];
                std::string reason;
                Pixels open = load_picture(path, reason);
                if (open.data.empty()) return why = file + ", " + ImageNames[k] + ": não consegui abrir " + m->images[k] + ": " + reason, false;
                mesh.image_files.resize(mesh.images.size()), mesh.image_files.push_back(path);
                *slots[k] = int(mesh.images.size()), mesh.images.push_back(std::move(open));
            }
        }
        Material next = at->second;
        if (next.name.empty()) next.name = mesh.materials[part].name;  // sem nome no arquivo, a parte continua a se chamar como no modelo
        mesh.materials[part] = std::move(next);
    }
    return true;
}
}  // namespace atelie
