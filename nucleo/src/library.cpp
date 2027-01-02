// SPDX-License-Identifier: MIT
#include "atelie/library.h"

namespace atelie {
constexpr size_t MostPieces = 1000000;                      // cópias dentro de cópias se multiplicam depressa
constexpr int Deepest = 32;

static void merge(Piece& p, const Piece& changes) {
    if (!changes.name.empty()) p.name = changes.name;
    if (!changes.note.empty()) p.note = changes.note;
    for (const auto& [field, value] : changes.fields) p.fields.insert_or_assign(field, value);
}
Piece difference(const Piece& now, const Piece& was) {
    Piece d;
    if (now.name != was.name) d.name = now.name;
    if (now.note != was.note) d.note = now.note;
    for (const auto& [field, value] : now.fields) if (const Value* v = was.find(field); !v || *v != value) d.fields.emplace(field, value);
    return d;
}
static std::string kind(const Scene& s) { return s.flat ? "2D" : "3D"; }

const Scene* Library::find(const std::string& file, std::string& why) {
    if (const std::string wrong = forbids ? forbids(path(file)) : ""; !wrong.empty()) return why = file + ": " + wrong, nullptr;
    if (const auto i = read.find(file); i != read.end()) return &i->second;
    if (allows && !allows(file)) { why = file + ": fica fora da pasta do projeto"; return nullptr; }
    Flaws flaws;
    auto scene = Scene::load(path(file), flaws);
    if (scene) return &read.emplace(file, std::move(*scene)).first->second;
    why = file + ": " + flaws[0].say();
    return nullptr;
}

std::optional<Piece> Library::original(const Scene& scene, std::string_view id) {
    const size_t cut = id.find('/');
    const auto owner = scene.pieces.find(id.substr(0, cut));
    const std::string* file = cut == id.npos || owner == scene.pieces.end() ? nullptr : owner->second.original();
    std::string why;
    const Scene* inside = file ? find(*file, why) : nullptr;
    if (!inside || inside->flat != scene.flat) return std::nullopt;
    auto p = piece(*inside, id.substr(cut + 1));
    if (p) p->parent = owner->first + (p->parent.empty() ? "" : "/" + p->parent);
    return p;
}
std::optional<Piece> Library::piece(const Scene& scene, std::string_view id) {
    const auto own = scene.pieces.find(id);
    if (id.find('/') == id.npos) return own == scene.pieces.end() ? std::nullopt : std::optional(own->second);
    auto p = original(scene, id);
    if (p && own != scene.pieces.end()) merge(*p, own->second);
    return p;
}

// ---- a cena inteira ----
struct Library::Build {
    struct Ready { Scene scene; bool done = false, bad = false; };
    std::map<std::string, Ready> ready;                     // cada original se monta uma vez só, por mais cópias que haja
    size_t left = MostPieces;
};
Scene Library::build(const Scene& scene, Flaws& flaws, Build& b, int depth) {
    Scene out;
    out.flat = scene.flat, out.self = scene.self;
    for (const auto& [id, p] : scene.pieces) {
        if (id.find('/') != id.npos) continue;
        out.pieces.emplace(id, p);
        const std::string* file = p.original();
        if (!file) continue;
        const auto wrong = [&](std::string what) { flaws.push_back({id, "cena.arquivo", std::move(what)}); };
        auto [i, fresh] = b.ready.try_emplace(*file);
        Build::Ready& r = i->second;
        if (fresh) {
            std::string why;
            const Scene* inside = depth < Deepest ? find(*file, why) : nullptr;
            r.bad = !inside;
            if (depth >= Deepest) wrong("há peça pronta dentro de peça pronta mais de " + std::to_string(Deepest) + " vezes");
            else if (!inside) wrong(why);
            else {
                Flaws below;
                r.scene = build(*inside, below, b, depth + 1), r.done = true;
                for (const Flaw& f : below) wrong(*file + ": " + f.say());
            }
        } else if (!r.done && !r.bad) wrong("está dentro dela mesma, por " + *file);
        if (!r.done) continue;
        if (r.scene.flat != scene.flat) { wrong(*file + " é uma cena " + kind(r.scene) + ", e esta é " + kind(scene)); continue; }
        if (r.scene.pieces.size() > b.left) { wrong("com ela, a cena passa de " + std::to_string(MostPieces) + " peças"); continue; }
        b.left -= r.scene.pieces.size();
        for (const auto& [inner, q] : r.scene.pieces) {
            Piece copy = q;
            copy.parent = id + (q.parent.empty() ? "" : "/" + q.parent);
            out.pieces.emplace(id + "/" + inner, std::move(copy));
        }
    }
    for (const auto& [id, changes] : scene.pieces) {
        if (id.find('/') == id.npos) continue;
        const auto i = out.pieces.find(id);
        if (i != out.pieces.end()) { merge(i->second, changes); continue; }
        const std::string owner = id.substr(0, id.find('/'));
        const auto o = scene.pieces.find(owner);
        const std::string* file = o == scene.pieces.end() ? nullptr : o->second.original();
        if (file && b.ready[*file].done) flaws.push_back({id, "", "a original não tem mais esta peça, e o que se mudou nela não vale"});
    }
    return out;
}
Scene Library::whole(const Scene& scene, const std::string& file, Flaws& flaws) {
    Build b;
    if (!file.empty()) b.ready.try_emplace(file);
    flaws.clear();
    return build(scene, flaws, b, 0);
}

bool Library::reaches(const std::string& from, const std::string& to, std::set<std::string>& seen) {
    if (from == to) return true;
    std::string why;
    const Scene* scene = seen.insert(from).second ? find(from, why) : nullptr;
    if (scene) for (const auto& [id, p] : scene->pieces) if (const std::string* file = p.original(); file && reaches(*file, to, seen)) return true;
    return false;
}
std::string Library::refuses(const Scene& scene, const std::string& file, const std::string& source) {
    std::string why;
    const Scene* inside = find(source, why);
    if (!inside) return why;
    if (inside->flat != scene.flat) return source + " é uma cena " + kind(*inside) + ", e esta é " + kind(scene);
    std::set<std::string> seen;
    return !file.empty() && reaches(source, file, seen) ? "esta cena ficaria dentro dela mesma, por " + source : "";
}
}  // namespace atelie
