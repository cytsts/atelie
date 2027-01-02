# SPDX-License-Identifier: MIT
"""Pinta as imagens do truco. Mudou aqui ou em baralho.py? Rode de novo: python3 arte/pintar.py"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import baralho  # noqa: E402
from pincel import Picture, circle  # noqa: E402


def mark():
    """O disco de uma vaza, branco: o script lhe dá a cor da dupla."""
    return Picture(40, 40).fill(circle(20, 21, 19), 0x8C8C8C).fill(circle(20, 19, 18), 0xFFFFFF)


if __name__ == "__main__":
    baralho.paint(HERE, {"fundo.png": baralho.backdrop(0x7A, 0x4A, 0x34), "pano.png": baralho.cloth(0x2C6E4F, 0x3C8561, (0x5A3320, 0x8A5433)), "vaza.png": mark()})
