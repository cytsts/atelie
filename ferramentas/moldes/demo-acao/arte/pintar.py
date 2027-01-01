# SPDX-License-Identifier: MIT
"""Pinta a moeda; o céu, as serras, os azulejos e o personagem são do molde do Ateliê. Mudou aqui? Rode de novo: python3 arte/pintar.py"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "comum"))
sys.dont_write_bytecode = True
from pincel import Picture, circle  # noqa: E402


def coin():
    """Em pixel art: cada ponto da imagem aparece inteiro, e por isso ela é tão pequena."""
    return Picture(10, 10).fill(circle(5, 5, 5), 0xB8860B).fill(circle(5, 5, 3.8), 0xF2C230).fill([[(4, 3), (5, 3), (5, 7), (4, 7)]], 0xFFF0A0)


PICTURES = {"moeda.png": coin}

if __name__ == "__main__":
    for name, paint in PICTURES.items():
        paint().save(HERE / name)
