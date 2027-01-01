# SPDX-License-Identifier: MIT
"""Pinta as imagens do pôquer. Mudou aqui ou em baralho.py? Rode de novo: python3 arte/pintar.py"""
import math
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import baralho  # noqa: E402
from pincel import Picture, box, circle, line  # noqa: E402


def chip():
    """A ficha de aposta: listras na beira, e um losango no meio. Não traz número, porque não vale nada."""
    p = Picture(30, 30).fill(circle(15, 16, 14), 0x5A1420).fill(circle(15, 14.5, 14), 0xC7364A)
    for i in range(6):
        a = i * math.tau / 6
        p.fill(line([(15 + 11 * math.cos(a), 14.5 + 11 * math.sin(a)), (15 + 12 * math.cos(a), 14.5 + 12 * math.sin(a))], 5), 0xFFF3DC)
    return p.fill(circle(15, 14.5, 8), 0xFFF3DC).fill(baralho.suit("o", 15, 14.5, 11), 0xC7364A)


def dealer():
    """O botão de quem dá as cartas."""
    return Picture(34, 34).fill(circle(17, 18, 15.5), 0x2A2233).fill(circle(17, 16, 15), 0xFFFBF0).fill(baralho.word("D", 17, 23.5, 15), 0x2A2233)


def seat():
    return Picture(168, 64).fill(box(0, 3, 168, 61, round=18), 0x9A9A9A).fill(box(0, 0, 168, 60, round=18), 0xFFFFFF)


if __name__ == "__main__":
    baralho.paint(HERE, {"fundo.png": baralho.backdrop(0x35, 0x40, 0x66), "pano.png": baralho.cloth(0x24614F, 0x2F7862, (0x33203A, 0x5B3A5E)), "ficha.png": chip(), "dono.png": dealer(), "lugar.png": seat(),
                         "botao-curto.png": baralho.button(80), "botao-largo.png": baralho.button(344)})
