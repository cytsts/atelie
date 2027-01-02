# SPDX-License-Identifier: MIT
"""Os cartões da estante, feitos com a arte de cada demo. Precisa do Pillow: python3 demos/colecao-de-mesa/arte/pintar.py"""
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
DEMOS = HERE.parent.parent
SIZE = 512


def art(path, size=None):
    image = Image.open(DEMOS / path).convert("RGBA")
    return image.resize(size, Image.LANCZOS) if size else image


def board(path, pieces, squares, crop):
    """Um canto do tabuleiro: `squares` casas de lado a partir de `crop`, com as peças pelas casas do canto."""
    whole = art(path)
    side = whole.width / 8.6                                 # a moldura tem 0,3 casa de cada lado
    x, y = (side * (0.3 + one) for one in crop)
    card = whole.crop((round(x), round(y), round(x + side * squares), round(y + side * squares))).resize((SIZE, SIZE), Image.LANCZOS)
    step = SIZE // squares
    for name, column, row in pieces:
        card.alpha_composite(art(name, (step, step)), (column * step, row * step))
    return card


def tictactoe():
    card = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    card.alpha_composite(art("jogo-da-velha/arte/tabuleiro.png", (SIZE, SIZE)))
    for name, column, row in (("xis", 0, 0), ("bola", 1, 1), ("xis", 2, 0), ("bola", 0, 2), ("xis", 1, 0)):
        place = [round(SIZE / 2 + (one - 1) * SIZE * 0.32 - 62) for one in (column, row)]
        card.alpha_composite(art(f"jogo-da-velha/arte/{name}.png", (124, 124)), tuple(place))
    return card


def dominoes():
    sheet = art("domino/arte/pedras.png")
    wide, high = sheet.width // 7, sheet.height // 7
    card = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    for column, row, x, y, turn in ((6, 6, 177, 106, 0), (3, 5, 406, 177, 90), (1, 2, 334, 406, 0), (4, 4, 106, 334, 90)):
        tile = sheet.crop((column * wide, row * high, (column + 1) * wide, (row + 1) * high))
        tile = tile.resize((300, high * 300 // wide), Image.LANCZOS).rotate(turn, expand=True)
        card.alpha_composite(tile, (x - tile.width // 2, y - tile.height // 2))
    return card


CARDS = {
    "velha": tictactoe,
    "damas": lambda: board("damas/arte/tabuleiro.png", (("damas/arte/pedra-preta.png", 1, 0), ("damas/arte/dama-preta.png", 2, 1), ("damas/arte/pedra-branca.png", 0, 1),
                                                       ("damas/arte/pedra-branca.png", 1, 2)), 3, (0, 0)),
    "xadrez": lambda: board("xadrez/arte/tabuleiro.png", (("xadrez/arte/rei-branco.png", 0, 2), ("xadrez/arte/cavalo-branco.png", 1, 1), ("xadrez/arte/dama-preto.png", 2, 0),
                                                         ("xadrez/arte/peao-preto.png", 0, 0)), 3, (0, 0)),
    "domino": dominoes,
}

if __name__ == "__main__":
    for name, paint in CARDS.items():
        paint().save(HERE / f"cartao-{name}.png", optimize=True)
