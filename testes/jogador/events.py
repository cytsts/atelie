# SPDX-License-Identifier: MIT
"""A vila de exemplos/vila, criada do zero: jogada do começo ao fim por contas ou, com o jogador, fotografada na conversa e na loja, nos dois idiomas.
Uso: events.py <atelie_game_events_test> <letra.ttf> [--gravar]   ou   events.py --fotos <jogador> <atelie_compare> <pasta das fotos>"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
TAPES = HERE / "percursos"

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    village = folder / "vila"
    subprocess.run([sys.executable, "-B", HERE.parents[1] / "exemplos/vila/criar.py", village], check=True, timeout=60, stdout=subprocess.DEVNULL)
    if sys.argv[1] != "--fotos":
        sys.exit(subprocess.run([sys.argv[1], folder / "contas", sys.argv[2], village, TAPES, HERE.parents[1] / "demos/rpg-pequeno", *sys.argv[3:]], timeout=200).returncode)

    sys.path.insert(0, str(HERE.parent / "motor"))
    from virtual_screen import Screen  # noqa: E402

    player, compare, photos = sys.argv[2], sys.argv[3], Path(sys.argv[4])
    photos.mkdir(parents=True, exist_ok=True)
    with Screen() as screen:
        def run(language, *options):
            environment = screen.environment | {"XDG_DATA_HOME": str(folder / "pessoa"), "LC_ALL": language}
            done = subprocess.run([player, village, "--sem-janela", "--tela", "1280x720", *options], env=environment, capture_output=True, text=True, timeout=200)
            assert done.returncode == 0, f"saiu com {done.returncode}: {done.stdout[-600:]}{done.stderr[-600:]}"

        def changed(one, two):
            done = subprocess.run([compare, photos / f"{one}.png", photos / f"{two}.png"], capture_output=True, text=True)
            assert done.returncode in (0, 1), done.stderr
            found = re.search(r"([\d.]+)%", done.stdout)
            return float(found[1]) if found else 0

        def tape(language, name, frames):
            lines = (TAPES / f"vila-{language}.momentos").read_text(encoding="utf-8").splitlines(keepends=True)
            (folder / name).write_text("".join(lines[:frames + 1]), encoding="utf-8")
            return folder / name

        marks = dict(line.split() for line in (TAPES / "marcas.txt").read_text(encoding="utf-8").splitlines())
        for short, language in (("pt", "pt_BR.UTF-8"), ("en", "en_US.UTF-8")):
            for what in ("conversa", "loja"):
                run(language, "--repetir", tape(short, f"{what}-{short}", int(marks[f"{what}-{short}"])), "--foto", photos / f"{what}-{short}.png")
        run("pt_BR.UTF-8", "--foto", photos / "comeco.png")
        run("pt_BR.UTF-8", "--repetir", tape("pt", "de-novo", int(marks["conversa-pt"])), "--foto", photos / "de-novo.png")
        assert changed("conversa-pt", "de-novo") == 0, "o mesmo percurso deu duas fotos diferentes"
        guide = (HERE.parents[1] / "docs/eventos.md").read_text(encoding="utf-8")
        (village / "telas").mkdir()
        (village / "telas/conversa.tela.toml").write_text(re.search(r"```toml\n(\[tela\].*?)```", guide, re.S)[1], encoding="utf-8")
        run("pt_BR.UTF-8", "--repetir", folder / "de-novo", "--foto", photos / "do-guia.png")
        assert changed("conversa-pt", "do-guia") == 0, "a tela de conversa escrita no guia não é igual à pronta"
        assert changed("comeco", "conversa-pt") > 5, "a conversa não aparece"
        assert changed("conversa-pt", "conversa-en") > .5, "a conversa não muda de idioma"
        assert changed("loja-pt", "loja-en") > .5, "a loja não muda de idioma"
        assert changed("conversa-pt", "loja-pt") > 5, "a loja não aparece"
print("as fotos da vila conferem")
