// SPDX-License-Identifier: MIT
// O material como coisa do projeto: um arquivo NOME.material.toml, com cor, aspereza, metal e imagens, que se dá a uma peça. O formato está em docs/materiais.md.
#pragma once
#include <optional>

#include "atelie/mesh.h"
#include "atelie/scene.h"

namespace atelie {

struct MaterialFile {
    static constexpr int Format = 1;                        // a versão do arquivo que este Ateliê lê. Só sobe em mudança que quebra, e o leitor segue lendo as anteriores: docs/formatos.md
    static constexpr int Widest = 8192;                     // o maior lado de uma imagem, em pontos
    Material look;                                          // os números; as imagens ficam em `images`, e os índices dele não valem
    std::string images[4];                                  // cor, superfície, relevo e brilho: o caminho a partir da pasta do projeto, ou vazio

    static std::optional<MaterialFile> read(std::string_view text, Flaws& flaws);  // só o texto, com os limites; não olha as imagens
    // O arquivo `file`, a partir da pasta do projeto, com cada imagem conferida: está na pasta, é PNG, JPEG ou arquivo de pintura, e cabe. Nada, com o motivo, se não serve.
    static std::optional<MaterialFile> load(const std::string& folder, const std::string& file, std::string& why);
};

// Por que `forbids` barra o material `file`, ou uma imagem dele; nada se não barra. Se ele serve, quem diz é `MaterialFile::load`.
std::string barred_material(const std::string& folder, const std::string& file, const Forbids& forbids);

// O que a peça escolheu: `material.arquivo` vale para o modelo inteiro, e `material.parte_2`, só para a segunda parte dele. As partes são os
// materiais que vieram no modelo, na ordem de `Mesh::materials`, e aqui contam de zero. Vazio: fica o que veio no modelo.
std::string chosen_material(const Piece& piece, size_t part);
std::string dressing(const Piece& piece);                   // todas as escolhas num texto: duas peças do mesmo modelo com o mesmo texto são desenhadas iguais
// Troca, na malha, os materiais que a peça escolheu, com as imagens deles. Falso, com o motivo, se um arquivo não serve ou a parte não existe.
bool dress(Mesh& mesh, const Piece& piece, const std::string& folder, std::string& why);

}  // namespace atelie
