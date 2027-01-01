# SPDX-License-Identifier: MIT
"""O jogo das três moedas, de exemplos/moedas, jogado do menu ao fim: o percurso gravado termina igual duas vezes e, com placa, também no pacote exportado, aberto de outra pasta.
Uso: coins.py <atelie_together_test> <letra.ttf>   ou   coins.py <jogador> <atelie_compare> <PASTA DAS FOTOS> [--refazer]
--refazer joga a história daqui e a grava em exemplos/moedas/percurso.txt: é o que se faz depois de mudar o jogo de propósito."""
import contextlib
import io
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
GAME = ROOT / "exemplos" / "moedas"
ROUTE = GAME / "percurso.txt"


def taps(*actions):
    """Cada ação apertada e solta. Nas telas, baixo e cima andam, pular aciona e agir troca de aba."""
    return [word for one in actions for word in ("--segura", one, "--passos", "1", "--solta", one, "--passos", "2")]


def runs(steps, *jumps):
    """Corre para a direita, e pula depois de tantos passos."""
    words, at = ["--segura", "direita"], 0
    for jump in jumps:
        words += ["--passos", str(jump - at), "--segura", "pular", "--passos", "1", "--solta", "pular"]
        at = jump + 1
    return [*words, "--passos", str(steps - at), "--solta", "direita"]


STORY = {
    "menu": ["--passos", "3"],
    "uma-moeda": [*taps("pular"), "--passos", "40", *runs(74), "--passos", "20"],
    "pausa": taps("voltar"),
    "opcoes": [*taps("baixo", "pular", "agir", "baixo"), *taps(*["esquerda"] * 4)],
    "idioma": taps("agir", "agir", "agir", "baixo", "cima", "pular"),
    "menu-de-novo": taps("baixo", "baixo", "pular", "baixo", "pular"),
    "jogando": [*taps("pular"), "--passos", "30", *runs(70, 30)],
    "ganhou": [*runs(92, 26), "--passos", "30"],
    "fim": taps("pular", "baixo", "baixo", "pular"),
}


def told(out):
    return [line for line in out.splitlines() if line]


with tempfile.TemporaryDirectory() as place:
    place = Path(place)
    game = place / "moedas"
    subprocess.run([sys.executable, "-B", GAME / "criar.py", game], check=True, timeout=60, stdout=subprocess.DEVNULL)
    assert subprocess.run([sys.executable, "-B", GAME / "criar.py", game], timeout=60, capture_output=True).returncode, "criar.py trocou uma pasta que já existia"
    if len(sys.argv) == 3:
        sys.exit(subprocess.run([sys.argv[1], "--percurso", game, sys.argv[2], ROUTE, place / "fora"], timeout=100).returncode)

    sys.path[:0] = [str(HERE.parent / "motor"), str(HERE.parent / "exportar")]
    from outside import boxed, unpack  # noqa: E402
    import exportar  # noqa: E402
    from virtual_screen import Screen  # noqa: E402

    player, compare, photos = sys.argv[1], sys.argv[2], Path(sys.argv[3])
    photos.mkdir(parents=True, exist_ok=True)
    LOOK = ("--sem-janela", "--tela", "1280x720", "--semente", "7")

    def same(one, two, what):
        done = subprocess.run([compare, one, two], capture_output=True, text=True)
        assert done.returncode == 0, f"{what}: a imagem é outra: {done.stdout}{done.stderr}"

    def ends(out, person, what):
        """O que o jogo disse, e o que ficou na pasta da pessoa: a partida e as opções."""
        folder = person / "atelie" / "Três-moedas"
        kept = {path.name: path.read_bytes() for path in folder.iterdir()}
        assert set(kept) >= {"automatico.partida.toml", "opcoes.toml"}, f"{what}: na pasta da pessoa só há {sorted(kept)}"
        return told(out), kept

    with Screen() as screen:
        def play(what, *options):
            person = place / what
            done = subprocess.run([player, game, *LOOK, *options], env=screen.environment | {"XDG_DATA_HOME": str(person), "LC_ALL": "pt_BR.UTF-8"}, capture_output=True, text=True, timeout=200)
            assert done.returncode == 0, f"{what}: saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
            return ends(done.stdout, person, what)

        # A história, que é também de onde o percurso saiu.
        story = play("historia", *(word for name, steps in STORY.items() for word in (*steps, "--foto", photos / f"{name}.png")), "--gravar", place / "percurso.txt")
        if "--refazer" in sys.argv:
            shutil.copyfile(place / "percurso.txt", ROUTE)
        assert (place / "percurso.txt").read_bytes() == ROUTE.read_bytes(), "exemplos/moedas/percurso.txt não é mais o desta história: se a mudança é de propósito, rode coins.py com --refazer"
        says, kept = story
        assert says == ["1 de 3 moedas", "2 of 3 coins", "3 of 3 coins"], f"uma moeda em português, e as outras em inglês, depois de continuar: {says}"
        assert b'idioma.atual = "en"' in kept["opcoes.toml"] and b"som.geral = 80" in kept["opcoes.toml"], kept["opcoes.toml"].decode()
        assert b"moeda-3" in kept["automatico.partida.toml"], kept["automatico.partida.toml"].decode()

        for lap in ("primeira", "segunda"):
            again = play(lap, "--repetir", ROUTE, "--foto", place / f"{lap}.png")
            assert again == story, f"{lap}: o percurso acabou de outro jeito: {again[0]}"
            same(photos / "fim.png", place / f"{lap}.png", lap)

        # O pacote, de outra pasta, e sem a do projeto.
        with contextlib.redirect_stdout(io.StringIO()) as said:
            package = exportar.export(player, game, out=place / "pacotes")
        assert "não tem ficha" not in said.getvalue() and "caminho desta máquina" not in said.getvalue(), said.getvalue()
        folder = unpack(package, place / "aberto")
        shutil.rmtree(game), shutil.copyfile(ROUTE, folder / "percurso.txt")
        line, env = boxed(folder, ["PACOTE/jogar", *LOOK, "--repetir", "PACOTE/percurso.txt", "--foto", "PACOTE/fim.png"], DISPLAY=screen.name, LC_ALL="pt_BR.UTF-8")
        env["XDG_DATA_HOME"] = "/outra pasta/pessoa" if line[0] == "bwrap" else str(folder / "pessoa")
        done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=200)
        assert done.returncode == 0, f"o pacote saiu com {done.returncode}: {done.stdout[-900:]}{done.stderr[-900:]}"
        assert ends(done.stdout, folder / "pessoa", "o pacote") == story, f"no pacote, o percurso acabou de outro jeito: {done.stdout}"
        same(photos / "fim.png", folder / "fim.png", "o pacote")
print("tudo certo")
