#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Diz se a sua mudança mexeu na imagem ou no tempo dos exemplos. Precisa de placa de vídeo.

    comparar.py rodar [--base RAMO OU COMMIT] [--voltas 3]   a pasta como está contra a base, nas provas de cada exemplo
    comparar.py fotos ANTES.png DEPOIS.png [DIFERENÇA.png]   duas fotos quaisquer, ponto a ponto

As fotos ficam em out/comparacao/: antes, depois e a diferença. Sai com 0 se nada mudou, 1 se algo mudou e 2 se não deu para comparar.
"""
import argparse
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

import pesado
from comum import ROOT, Problem, git, tip

PROGRAMS = ("ola", "cenas", "modelos", "imagens", "azulejos", "telas", "efeitos")  # os que entendem --provas
WORK, OUT = ROOT / "build-comparar", ROOT / "out" / "comparacao"
FEW_MS, FEW = 0.05, 0.05                                    # menos que isto, em ms ou em parte do tempo, não é diferença que se note


def tool(build):
    return build / "motor" / "atelie_compare"


def compare_photos(build, *paths):
    done = subprocess.run([str(tool(build)), *map(str, paths)], capture_output=True, text=True)
    if done.returncode not in (0, 1):
        raise Problem(done.stderr.strip() or "o comparador de fotos parou")
    return done.returncode == 1, done.stdout.strip()


def go(command, folder, what):
    good, output, _most = pesado.run([str(part) for part in command], folder, dict(os.environ), 600)
    if not good:
        raise Problem(f"{what}:\n{os.linesep.join(output.splitlines()[-25:])}")


def compile_at(source, build, targets, what):
    go(["cmake", "-S", source, "-B", build, "-G", "Ninja"], ROOT, f"não preparou {what}")
    go(["nice", "cmake", "--build", build, f"-j{pesado.jobs()}", "--target", *targets], ROOT, f"não compilou {what}")


def bring(commit):
    """Os arquivos da base, guardados para a próxima vez. Só fica a última."""
    folder = WORK / f"base-{commit[:12]}"
    if not (folder / "pronto").exists():
        for old in WORK.glob("base-*"):
            shutil.rmtree(old)
        (folder / "fonte").mkdir(parents=True)
        packed = subprocess.run(["git", "archive", commit], cwd=ROOT, capture_output=True, check=True).stdout
        subprocess.run(["tar", "-x", "-C", str(folder / "fonte")], input=packed, check=True)
        (folder / "pronto").touch()
    return folder / "fonte", folder / "build"


def those_in(source):
    """Os exemplos que aquele código já tem: a base pode ser de antes de um deles."""
    return [name for name in PROGRAMS if (source / "exemplos" / name).is_dir()]


def measure(build, folder, what, programs=PROGRAMS):
    """Uma volta: roda as provas de cada exemplo. Devolve o tempo de cada etapa."""
    times = {}
    for program in programs:
        report = folder / program / "tempos.txt"
        report.parent.mkdir(parents=True)
        go([build / program / program, "--sem-janela", "--provas", report.parent], report.parent, f"{what}: '{program}' não fez as provas")
        if not report.exists():
            raise Problem(f"{what}: '{program}' ainda não sabia fazer as provas; escolha uma base mais nova com --base")
        for line in report.read_text(encoding="utf-8").splitlines():
            proof, step, ms = line.split("|")
            times[f"{program}/{proof}", step] = float(ms)
    return times


def judge(before, now):
    """Compara as voltas de uma etapa. Só é mudança se a diferença se nota e é maior que a variação das duas juntas."""
    a, b = statistics.mean(before), statistics.mean(now)
    noise = max(before) - min(before) + max(now) - min(now)
    return a, b, abs(b - a) > max(noise, FEW_MS, a * FEW)


def spread(values):
    if not values:
        return " " * 13
    return f"{statistics.mean(values):7.2f} ±{(max(values) - min(values)) / 2:.2f}"


def same_every_time(rounds, side):
    """A mesma foto em todas as voltas: se ela varia sozinha, comparar não diz nada."""
    names = sorted(path.relative_to(rounds[0]) for path in rounds[0].glob("*/*.png"))
    for name in names:
        if len({(folder / name).read_bytes() for folder in rounds}) > 1:
            raise Problem(f"a foto {name} {side} muda de uma volta para outra, sem ninguém mexer")
    return {str(name.with_suffix("")): rounds[0] / name for name in names}


def run(options):
    commit = git("rev-parse", "--verify", f"{tip(options.base) if options.base in ('develop', 'main') else options.base}^{{commit}}")
    if options.voltas < 1:
        raise Problem("--voltas é 1 ou mais")
    turn = pesado.Turn()
    turn.take()
    try:
        source, old = bring(commit)
        print(f"compila a base ({commit[:12]}) e a pasta como está", flush=True)
        compile_at(source, old, those_in(source), "a base")
        new = WORK / "agora"
        compile_at(ROOT, new, (*PROGRAMS, "atelie_compare"), "a pasta")
        with tempfile.TemporaryDirectory(prefix="atelie-provas-") as place:
            sides = {"antes": (old, []), "agora": (new, [])}
            for lap in range(options.voltas):               # alternadas, para o calor da placa pesar igual nas duas
                print(f"volta {lap + 1} de {options.voltas}", flush=True)
                for side, (build, laps) in sides.items():
                    laps.append(measure(build, Path(place, side, str(lap)), side, those_in(source) if side == "antes" else PROGRAMS))
            photos = {side: same_every_time([Path(place, side, str(lap)) for lap in range(options.voltas)], side) for side in sides}
            return show(photos, {side: laps for side, (_build, laps) in sides.items()}, new)
    finally:
        turn.give()


def show(photos, times, build):
    shutil.rmtree(OUT, ignore_errors=True)
    OUT.mkdir(parents=True)
    changed = False
    print("\nFOTOS")
    for name in sorted({*photos["antes"], *photos["agora"]}):
        both = [photos[side].get(name) for side in ("antes", "agora")]
        if None in both:
            changed = True
            print(f"  {name:22} {'nova' if both[0] is None else 'sumiu'}")
            continue
        (OUT / name).parent.mkdir(exist_ok=True)
        for side, path in zip(("antes", "agora"), both):
            shutil.copy(path, OUT / f"{name}-{side}.png")
        different, said = compare_photos(build, *both, OUT / f"{name}-diferenca.png")
        changed |= different
        print(f"  {name:22} {said}")
        if not different:
            (OUT / f"{name}-diferenca.png").unlink()
    print("\nTEMPOS, em ms na placa de vídeo: média das voltas e metade da variação entre elas")
    for key in sorted({key for laps in times.values() for lap in laps for key in lap}, key=lambda key: (key[0], key[1] == "tudo", key[1])):
        before, now = ([lap[key] for lap in times[side] if key in lap] for side in ("antes", "agora"))
        if before and now:
            a, b, moved = judge(before, now)
            said = (f"mudou {(b - a) / a * 100:+.0f}%" if a else "mudou") if moved else ""
        else:
            moved, said = True, "sumiu" if before else "nova"
        changed |= moved
        print(f"  {key[0]:22} {key[1]:16} {spread(before)}  {spread(now)}  {said}".rstrip())
    print(f"\n{'ALGO MUDOU' if changed else 'NADA MUDOU'}; fotos em {OUT.relative_to(ROOT)}/")
    return 1 if changed else 0


def photos(options):
    build = next((folder for folder in (WORK / "agora", ROOT / "build", ROOT / "build-validador") if tool(folder).exists()), None)
    if not build:
        raise Problem("compile antes: cmake -S . -B build -G Ninja && cmake --build build --target atelie_compare")
    different, said = compare_photos(build, options.antes, options.depois, *([options.diferenca] if options.diferenca else []))
    print(said)
    return 1 if different else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True, metavar="comando")
    first = commands.add_parser("rodar")
    first.add_argument("--base", default="develop")
    first.add_argument("--voltas", type=int, default=3)
    first.set_defaults(action=run)
    second = commands.add_parser("fotos")
    second.add_argument("antes")
    second.add_argument("depois")
    second.add_argument("diferenca", nargs="?")
    second.set_defaults(action=photos)
    options = parser.parse_args()
    return options.action(options)


if __name__ == "__main__":
    pesado.close_when_told()
    pesado.give_way()
    try:
        sys.exit(main())
    except Problem as problem:
        print(f"erro: {problem}", file=sys.stderr)
        sys.exit(2)
