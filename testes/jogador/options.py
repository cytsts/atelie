# SPDX-License-Identifier: MIT
"""As Opções no jogador de verdade: a foto igual nos três níveis e na janela, e outra em inglês; e, pelo teclado, a tecla trocada, a tela cheia, a sincronia e o idioma,
que voltam ao reabrir. Uso: options.py <jogador> <atelie_compare> <exemplos/idiomas> <pasta das fotos>"""
import re
import subprocess
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen  # noqa: E402

player, compare, game, photos = sys.argv[1], sys.argv[2], sys.argv[3], Path(sys.argv[4])
photos.mkdir(parents=True, exist_ok=True)


def taps(*actions):
    """O QUE FAZER: cada ação apertada e solta. Nas telas, baixo anda, pular aciona e agir troca de aba."""
    return [word for one in actions for word in ("--segura", one, "--passos", "1", "--solta", one, "--passos", "2")]


with Screen() as screen, tempfile.TemporaryDirectory() as folder:
    screen.environment |= {"XDG_DATA_HOME": folder, "LC_ALL": "pt_BR.UTF-8"}
    saved = Path(folder) / "atelie" / "Os-limões" / "opcoes.toml"

    def shoot(name, *options, how="--sem-janela", language="pt_BR.UTF-8"):
        photo = photos / f"{name}.png"
        photo.unlink(missing_ok=True)
        command = [player, game, *options, "--foto", photo] if how == "--sem-janela" else [player, game, how, photo, *options]
        done = subprocess.run([*command, *([how] if how == "--sem-janela" else [])], env=screen.environment | {"LC_ALL": language}, capture_output=True, text=True, timeout=100)
        assert done.returncode == 0 and photo.is_file(), f"{name}: {done.stdout[-600:]}{done.stderr[-600:]}"

    def changed(*names):
        done = subprocess.run([compare, *(photos / f"{name}.png" for name in names)], capture_output=True, text=True)
        assert done.returncode in (0, 1), done.stderr
        found = re.search(r"([\d.]+)%", done.stdout)
        return float(found[1]) if found else 0

    size = ("--tela", "1280x720")
    opens = ("--passos", "2", *taps("baixo", "pular"))
    keys = (*opens, *taps("agir", "agir"))
    shoot("menu", *size, "--passos", "3")
    shoot("imagem", *size, *opens, "--nivel", "medio")
    shoot("teclas", *size, *keys)
    shoot("teclas-en", *size, *keys, language="en_US.UTF-8")
    shoot("efeitos", *size, *keys, *taps("agir"))
    shoot("idioma-em-pe", "--tela", "450x900", "--recorte", "0,60,0,30", *keys, *taps("agir", "agir"))
    assert changed("menu", "imagem") > 5 and changed("imagem", "teclas") > 2, "as telas não aparecem na foto"
    assert changed("teclas", "teclas-en") > .5, "em inglês a tela é a mesma"
    for level in ("celular", "medio", "alto"):
        shoot("nivel-" + level, *size, *keys, "--nivel", level)
        assert changed("teclas", "nivel-" + level) == 0, f"no nível {level}, a tela não é a mesma"
    shoot("na-janela", *size, *keys, how="--ensaio")
    assert changed("teclas", "na-janela") == 0, "a janela não mostra o mesmo que a foto"
    assert not saved.exists(), "só de olhar, gravou"

    # Na janela, pelo teclado.
    p = Program(player, screen, game, "--tela", "640x360")
    screen.program = None                                  # o jogador não responde a quem bate: cada tecla fica apertada um pouco
    screen.connect()
    p.wait(lambda: False, 2)
    screen.focus()

    def press(*names):
        for name in names:
            screen.key(name, True), time.sleep(.2), screen.key(name, False), time.sleep(.2)

    def keeps(text):
        p.expect(lambda: saved.exists() and text in saved.read_text(), f"o arquivo guarda {text}: {saved.read_text() if saved.exists() else 'não há'}")

    press("space")
    p.expect(lambda: p.last("Ana") == "Ana, você já tem 1 limões.", "o espaço colhe")
    press("Down", "space")                                 # abre as Opções, na aba da imagem, com o foco nas abas
    press("Down", "space"), keeps("video.cheia = true")
    press("F11"), p.expect(lambda: saved.exists() and "video.cheia" in saved.read_text() and "video.cheia = true" not in saved.read_text(), "F11 sai da tela cheia, e a opção acompanha")
    press("Down", "space"), keeps("video.sincronia = false")
    press("Up", "Down", "space"), p.expect(lambda: "video.sincronia = false" not in saved.read_text(), "e a sincronia volta")  # por cima: embaixo está a lista dos níveis, que parte do que a placa pede
    press("e", "e", "Down", "space", "j"), keeps('teclas.esquerda = "K_J"')
    press("e", "e", "Down", "Up", "space"), keeps('idioma.atual = "en"')  # passando pela dos efeitos
    press("Escape", "Up", "space")
    p.expect(lambda: p.last("You") == "You have 2 lemons, Ana.", "o jogo fala inglês sem reabrir")
    p.p.terminate(), p.p.wait()

    p = Program(player, screen, game, "--tela", "640x360")
    screen.program = None
    p.wait(lambda: False, 2)
    screen.focus()
    press("space")
    p.expect(lambda: p.last("You") == "You have 1 lemons, Ana.", "aberto de novo, continua em inglês")
    p.p.terminate(), p.p.wait()
