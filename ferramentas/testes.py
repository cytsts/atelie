#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Roda os testes das ferramentas, vários ao mesmo tempo: cada um tem a sua pasta. Uso: testes.py [PARTE DO NOME]"""
import io
import os
import sys
import unittest
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from multiprocessing import get_context
from pathlib import Path

import pesado

FOLDER = str(Path(__file__).resolve().parent.parent / "testes")


def names(suite):
    for item in suite:
        yield from names(item) if isinstance(item, unittest.TestSuite) else [item.id()]


def run(name):
    output = io.StringIO()
    done = unittest.TextTestRunner(stream=output).run(unittest.defaultTestLoader.loadTestsFromName(name))
    return name, done.wasSuccessful() and done.testsRun == 1, output.getvalue(), [reason for _, reason in done.skipped]


def main(part=""):
    pesado.give_way()
    os.environ["ATELIE_TEMPOS"] = os.devnull                # as validações de mentira não entram na conta de tempo
    sys.path.insert(0, FOLDER)
    chosen = [name for name in names(unittest.defaultTestLoader.discover(FOLDER)) if part in name]
    if not chosen:
        sys.exit(f"nenhum teste com '{part}' no nome")
    # Com fork não se abre socket: as caixas de isolamento dos agentes o bloqueiam.
    with ProcessPoolExecutor(pesado.processors(), mp_context=get_context("fork")) as pool:
        done = list(pool.map(run, chosen))
    failed = [name for name, good, _text, _reasons in done if not good]
    for name, good, text, _reasons in done:
        if not good:
            print(f"{name}\n{text}")
    for reason, times in Counter(reason for *_, reasons in done for reason in reasons).items():
        print(f"{times} pulado(s): {reason}")
    print(f"{len(chosen)} testes, {len(failed)} com erro")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:2]))
