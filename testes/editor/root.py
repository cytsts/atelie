# SPDX-License-Identifier: MIT
"""De onde o editor lê a arte: da pasta que tem o projeto.toml, também com o mapa e a cena em subpastas; e, quando não abre, ele diz por quê e sai com erro,
com janela e sem ela. Uso: root.py <atelie_editor_window> <pasta>"""
import shutil, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Screen
from picture import color, write_png

program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / "editor-raiz"
shutil.rmtree(folder, ignore_errors=True)
for name in ("arte", "mapas", "cenas", "pecas"):
    (folder / name).mkdir(parents=True)
town, street = folder / "mapas" / "vila.mapa.toml", folder / "cenas" / "rua.cena.toml"
write_png(folder / "arte" / "folha.png", [[color(y // 16 * 16 + x // 16) for x in range(256)] for y in range(96)])
(folder / "projeto.toml").write_text('[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/rua.cena.toml"\npontos_por_metro = 16\n')
town.write_text('[mapa]\nformato = 1\nfolha.arquivo = "arte/folha.png"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\n\n[camada.chao]\nordem = 0\ny0.x0 = [1, 2, 3]\n')
(folder / "pecas" / "caixa.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[lado]\ncolisao.medida = [1, 1, 1]\n')
street.write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[a]\ncena.arquivo = "pecas/caixa.cena.toml"\n')


(folder / "parado.txt").write_text("atelie-momentos 1\n0.016 tela 960 540 4\n0.016\n")


def opens(*files):
    return subprocess.run([program, "--sem-janela", "--tela", "960x540", *files, folder / "foto.png", folder / "parado.txt"], capture_output=True, text=True, timeout=120)


right = opens(town, street)
if right.returncode and "placa" in right.stderr:
    print("pulado:", right.stderr.strip()), sys.exit(77)
assert right.returncode == 0, f"o mapa e a cena de subpasta não abriram: {right.stderr}"
assert "mapa página azulejos vila.mapa.toml" in right.stdout, right.stdout[-900:]
assert "peça a/lado" in right.stdout, "a peça pronta, que fica a partir da raiz, não apareceu"
(folder / "arte" / "folha.png").rename(folder / "arte" / "outra.png")
wrong = opens(town)
assert wrong.returncode and "a folha arte/folha.png não abriu" in wrong.stderr and str(folder) in wrong.stderr, (wrong.returncode, wrong.stderr)
assert wrong.stderr.count("não abriu") == 1, f"o motivo saiu mais de uma vez: {wrong.stderr}"

# Com janela: diz no terminal e sai sozinho, sem caixa na tela, nem a do sistema nem a do motor, que esperaria um clique.
(folder / "comandos").mkdir()
for box in ("zenity", "kdialog"):
    (folder / "comandos" / box).write_text(f'#!/bin/sh\ntouch "{folder}/caixa"\n'), (folder / "comandos" / box).chmod(0o755)
with Screen() as t:
    here = t.environment | {"PATH": f"{folder}/comandos:{t.environment['PATH']}"}
    here.pop("ATELIE_SEM_CAIXA")                           # sem o freio dos testes: é assim que quem usa o abre
    done = subprocess.run([program, "--tela", "960x540", town], env=here, capture_output=True, text=True, timeout=60)
assert done.returncode == 1 and "a folha arte/folha.png não abriu" in done.stderr, (done.returncode, done.stderr)
assert not (folder / "caixa").exists(), "abriu uma caixa do sistema"
print("o mapa e a cena de subpasta acham a arte do projeto, e o que não abre diz por quê")
