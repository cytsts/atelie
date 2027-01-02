// SPDX-License-Identifier: MIT
// Confere a peça de um .glb ou .gltf diante do que o contrato da ferramenta promete, e diz cada defeito com o índice e o lugar. Com --igual, compara duas rodadas.
#include <cstdio>

#include "atelie/model.h"

using namespace atelie;

int main(int argc, char** argv) {
    std::vector<std::string> models;
    std::string contract;
    bool same = false, wrong = argc < 2;
    for (int i = 1; i < argc; i++) {
        const std::string_view arg = argv[i];
        if (arg == "--igual") same = true;
        else if (arg.starts_with("--")) wrong = true;
        else if (arg.ends_with(".ferramenta.toml") && contract.empty()) contract = arg;
        else models.emplace_back(arg);
    }
    if (wrong || models.size() != (same ? 2u : 1u))
        return fprintf(stderr, "uso: peca MODELO.glb [NOME.ferramenta.toml]\n     peca --igual UMA.glb OUTRA.glb [NOME.ferramenta.toml]   duas rodadas com as mesmas medidas e a mesma seed\n"), 2;
    Promise promise;                                        // sem contrato, o padrão: aberta, sem grade e com UV livre
    if (!contract.empty()) {
        Flaws flaws;
        const auto tool = Tool::load(contract, flaws);
        for (const Flaw& f : flaws) printf("%s: %s\n", contract.c_str(), f.say().c_str());
        if (!tool) return 1;
        promise = tool->promise;
    }
    std::vector<Workpiece> pieces;
    for (const std::string& model : models) {
        std::string why;
        const auto piece = load_workpiece(model, why);
        if (!piece) return printf("%s: %s\n", model.c_str(), why.c_str()), 1;
        pieces.push_back(*piece);
    }
    if (same) {
        const std::string why = first_difference(pieces[0], pieces[1], promise.repeat_slack);
        if (!why.empty()) return printf("%s: mesma seed: não é igual a %s: %s\n", models[0].c_str(), models[1].c_str(), why.c_str()), 1;
        return printf("%s: igual a %s, %s\n", models[0].c_str(), models[1].c_str(), promise.repeat_slack > 0 ? "dentro da folga" : "bit a bit"), 0;
    }
    const Workpiece& piece = pieces[0];
    const auto defects = inspect(piece, promise);
    for (const Defect& d : defects) printf("%s: %s\n", models[0].c_str(), d.what.c_str());
    const std::string size = std::to_string(piece.triangles()) + (piece.triangles() == 1 ? " triângulo e " : " triângulos e ") + std::to_string(piece.positions.size()) + (piece.positions.size() == 1 ? " ponto" : " pontos");
    if (!defects.empty()) return printf("%s: recusada, com %zu %s, em %s\n", models[0].c_str(), defects.size(), defects.size() == 1 ? "defeito" : "defeitos", size.c_str()), 1;
    printf("%s: certa, com %s; conferida como %s\n", models[0].c_str(), size.c_str(), promise.say().c_str());
    return 0;
}
