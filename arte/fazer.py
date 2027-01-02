#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz a arte e o som de começo, sem baixar nada: as imagens, as folhas de quadros, os sons, as músicas e a ficha de cada arquivo.

    fazer.py escrever [PASTA]    grava tudo; sem dizer a pasta, aqui mesmo
    fazer.py conferir [PASTA]    faz de novo e diz o que não é igual ao que está gravado"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "gerador"))
import games  # noqa: E402
import people  # noqa: E402
import screen  # noqa: E402
import sounds  # noqa: E402
import tiles  # noqa: E402
from draw import read_png  # noqa: E402

AUTHOR, LICENSE = "Colaboradores do Ateliê", "CC0-1.0"
PEOPLE = {"heroi": "herói", "heroina": "heroína", "anciao": "ancião", "guarda": "guarda"}


def pictures():
    """Cada imagem: caminho -> (para que serve, quem a desenha, o arquivo que a desenha)."""
    found = {
        "azulejos/terrenos.png": ("grama, terra, pedra e água, com as bordas de 47 e de 16", tiles.terrains, "tiles"),
        "azulejos/empurra-caixas.png": ("chão, parede, alvo, caixa, caixa no alvo, buraco, gelo e porta", tiles.puzzle, "tiles"),
        "personagens/heroi-de-lado.png": ("herói de plataforma: parar, andar, pular, cair, golpe", people.jumpers, "people"),
        "personagens/inimigos.png": ("geleia, morcego e besouro, com quatro quadros cada um", people.enemies, "people"),
        "mesa/pecas.png": ("peças de damas e de xadrez, nas duas cores", games.pieces, "games"),
        "mesa/tabuleiro-madeira.png": ("tabuleiro de oito por oito, de madeira", lambda: games.board("earth3", "earth1", "earth0", "earth2"), "games"),
        "mesa/tabuleiro-verde.png": ("tabuleiro de oito por oito, verde e creme", lambda: games.board("cream", "grass1", "grass0", "grass2"), "games"),
        "mesa/baralho.png": ("as 52 cartas, o verso, dois coringas e a carta em branco", games.deck, "games"),
        "mesa/domino.png": ("as 28 pedras de dominó e o verso", games.dominoes, "games"),
        "tela/botoes.png": ("botões que se esticam, em quatro cores e quatro estados", screen.buttons, "screen"),
        "tela/paineis.png": ("painéis que se esticam: claro, escuro e de madeira", screen.panels, "screen"),
        "tela/icones.png": ("48 ícones de menu e de jogo", screen.icons, "screen"),
    }
    for who, name in PEOPLE.items():
        found[f"personagens/{who}.png"] = (f"{name}, visto de cima: parar e andar nas quatro direções", lambda who=who: people.walkers(who), "people")
    return found


def made():
    """Tudo, um por um: (caminho, conteúdo). As fichas saem por último."""
    cards = []
    for name, (use, draw, source) in pictures().items():
        cards.append((name, use, source))
        yield name, draw().png()
    for folder, peak, group in (("sons", .8, sounds.sounds()), ("musicas", .55, sounds.songs())):
        for name, (use, track) in group.items():
            cards.append((f"{folder}/{name}.wav", use, "sounds"))
            yield f"{folder}/{name}.wav", track.wav(peak)
    texts = {f"personagens/{who}.quadros.toml": people.walker_frames(who) for who in PEOPLE}
    texts |= {"personagens/heroi-de-lado.quadros.toml": people.JUMPER_FRAMES, "personagens/inimigos.quadros.toml": people.ENEMY_FRAMES}
    texts["fichas.toml"] = ("# SPDX-License-Identifier: MIT\n# Gerado por arte/fazer.py: não edite. Arte de outra pessoa vai em outra pasta, com o fichas.toml dela.\n" + "".join(
        f'\n[[arquivo]]\nnome = "{name}"\nautor = "{AUTHOR}"\norigem = "arte/gerador/{source}.py"\nlicenca = "{LICENSE}"\npara = "{use}"\n' for name, use, source in sorted(cards)))
    for name, text in texts.items():
        yield name, text.encode()


def same(name, one, other):
    """PNG se compara pelos pontos: outra versão da zlib aperta os mesmos pontos em outros bytes."""
    if one == other:
        return True
    try:
        return name.endswith(".png") and read_png(one) == read_png(other)
    except Exception:  # noqa: BLE001  o arquivo estragado pode falhar de qualquer jeito, e em todos ele é diferente
        return False


def check(folder):
    problems = []
    for name, content in made():
        path = folder / name
        if not path.exists():
            problems.append(f"{name}: falta")
        elif not same(name, path.read_bytes(), content):
            problems.append(f"{name}: não é o que o gerador faz")
    return problems


def main(args):
    folder = Path(args[1]) if len(args) == 2 else HERE
    if len(args) not in (1, 2) or args[0] not in ("escrever", "conferir"):
        print(__doc__)
        return 2
    if args[0] == "conferir":
        problems = check(folder)
        print("\n".join(problems or ["arte: tudo igual ao que o gerador faz"]))
        return 1 if problems else 0
    total = count = 0
    for name, content in made():
        (folder / name).parent.mkdir(parents=True, exist_ok=True)
        (folder / name).write_bytes(content)
        total, count = total + len(content), count + 1
    print(f"{count} arquivos, {total / 1e6:.1f} MB")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
