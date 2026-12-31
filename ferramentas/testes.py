#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Roda os testes das ferramentas, vários ao mesmo tempo: cada um tem a sua pasta.

    testes.py [PARTE DO NOME]
    testes.py --lembrar PASTA     pula os que já passaram com estes mesmos arquivos, e guarda ali os que passarem. É como o validador os roda
"""
import io
import os
import sys
import unittest
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context

import pesado
from comum import ROOT, files
from lembranca import Memory, mark

FOLDER = str(ROOT / "testes")


def names(suite):
    for item in suite:
        yield from names(item) if isinstance(item, unittest.TestSuite) else [item.id()]


def run(name):
    output = io.StringIO()
    done = unittest.TextTestRunner(stream=output).run(unittest.defaultTestLoader.loadTestsFromName(name))
    return name, done.wasSuccessful() and done.testsRun == 1, output.getvalue(), [reason for _, reason in done.skipped]


def main(part="", place=None):
    pesado.give_way()
    os.environ["ATELIE_TEMPOS"] = os.devnull                # as validações de mentira não entram na conta de tempo
    sys.path.insert(0, FOLDER)
    chosen = [name for name in names(unittest.defaultTestLoader.discover(FOLDER)) if part in name]
    if not chosen:
        sys.exit(f"nenhum teste com '{part}' no nome")
    memory, all_ = None, len(chosen)
    if place:
        memory, now = Memory(place), mark("testes", files(ROOT), ROOT)
        chosen = [name for name in chosen if not memory.has(name, now)]
    # Com fork não se abre socket: as caixas de isolamento dos agentes o bloqueiam.
    with ProcessPoolExecutor(pesado.processors(), mp_context=get_context("fork")) as pool:
        done = list(pool.map(run, chosen))
    failed = [name for name, good, _text, _reasons in done if not good]
    for name, good, text, _reasons in done:
        if not good:
            print(f"{name}\n{text}")
    for reason, times in Counter(reason for *_, reasons in done for reason in reasons).items():
        print(f"{times} pulado(s): {reason}")
    if memory:                                             # o pulado não passou: quando houver o que falta a ele, roda
        memory.keep({name: now for name, good, _text, reasons in done if good and not reasons})
    print(f"{len(chosen)} testes, {len(failed)} com erro, {sum(bool(reasons) for *_, reasons in done)} pulados" + (f"; os outros {all_ - len(chosen)} já tinham passado assim" if len(chosen) < all_ else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main("", sys.argv[2]) if sys.argv[1:2] == ["--lembrar"] and len(sys.argv) == 3 else main(*sys.argv[1:2]))
