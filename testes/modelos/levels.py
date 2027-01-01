# SPDX-License-Identifier: MIT
"""Os três níveis e o tamanho da janela, trocados com uma cena 3D aberta: a cada troca, a foto da janela é a mesma de quem abre já naquele nível e naquele
tamanho. Uma tela que ficou do tamanho velho, ou a câmera com a proporção da outra, aparece aqui. Uso: levels.py <atelie_levels> <atelie_compare> <pasta>"""
import shutil, subprocess, sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen

program, compare, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve() / "modelos-niveis"
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)


def fresh(level, size):
    photo = folder / f"{level}-{size}.png"
    done = subprocess.run([program, "--sem-janela", photo, "--nivel", level, "--tela", size], capture_output=True, text=True, timeout=150)
    assert done.returncode == 0 and photo.is_file(), done.stdout[-600:] + done.stderr[-600:]
    return photo


def differs(one, other):
    done = subprocess.run([compare, one, other], capture_output=True, text=True)
    assert done.returncode in (0, 1), done.stderr
    return done.returncode


assert differs(fresh("celular", "640x480"), fresh("alto", "640x480")), "no nível do celular a cena é menor, e a foto devia mudar um pouco"
with Screen() as t:
    p = Program(program, t, folder, "--nivel", "celular", "--tela", "640x480")
    p.expect(lambda: "PRONTO" in p.said(), "a cena abriu", 30)
    t.connect(), t.focus()
    steps = [(None, None, "celular", "640x480", "480x360"), ("3", None, "alto", "640x480", "640x480"), ("2", None, "medio", "640x480", "640x480"), (None, (1000, 600), "medio", "1000x600", "1000x600"),
             ("1", None, "celular", "1000x600", "750x450"), (None, (600, 720), "celular", "600x720", "450x540"), ("3", None, "alto", "600x720", "600x720")]
    for i, (key, window, level, screen, scene) in enumerate(steps, 1):
        if key:
            t.tap(key)
        if window:
            t.resize(*window)
        shown = f"nível {level.replace('medio', 'médio')}, tela {screen}, cena {scene}"
        p.expect(lambda: p.last("nível") == shown, shown)
        t.tap("F10")
        p.expect(lambda: f"foto {i}" in p.said(), "a foto da janela")
        assert p.wait(lambda: (folder / f"niveis-{i}.png").is_file(), 10), "a foto não foi gravada"
        assert not differs(folder / f"niveis-{i}.png", fresh(level, screen)), f"{shown}: a cena trocada com a janela aberta não é a mesma de quem abre já assim"
    t.tap("Escape")
    p.ends_well()
