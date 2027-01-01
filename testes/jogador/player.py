# SPDX-License-Identifier: MIT
"""O jogador mostra o projeto novo: a mesma foto em duas voltas e na janela, outra depois de andar, e o teclado de verdade move o personagem.
Uso: player.py <jogador> <atelie_compare>"""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "motor"))
from virtual_screen import Program, Screen  # noqa: E402

player, compare = sys.argv[1], sys.argv[2]
with Screen() as screen, tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    screen.environment |= {"XDG_DATA_HOME": str(folder / "pessoa"), "LC_ALL": "pt_BR.UTF-8"}  # as opções de quem usa esta máquina não entram no teste
    subprocess.run([sys.executable, "-B", HERE.parents[1] / "ferramentas" / "novo.py", "Jogo de prova", "--2d", "--em", folder], check=True, timeout=60)
    game = folder / "jogo-de-prova"

    def run(*options, code=0):
        done = subprocess.run([player, game, *options], env=screen.environment, capture_output=True, text=True, timeout=100)
        assert done.returncode == code, f"{options}: saiu com {done.returncode}: {done.stdout[-600:]}{done.stderr[-600:]}"
        return done.stderr

    def compared(*names):
        done = subprocess.run([compare, *(folder / f"{name}.png" for name in names)], capture_output=True, text=True)
        assert done.returncode in (0, 1), done.stderr
        return done.stdout

    def changed(*names):
        found = re.search(r"([\d.]+)%", compared(*names))
        return float(found[1]) if found else 0

    walk = ("--segura", "direita", "--passos", "150")
    small = ("--sem-janela", "--tela", "640x360")
    run(*small, "--foto", folder / "parado.png", *walk, "--foto", folder / "andou.png")
    run(*small, *walk, "--foto", folder / "de-novo.png")
    dark, light = map(int, re.search(r"do escuro (\d+) ao claro (\d+)", compared("parado")).groups())
    assert light - dark > 60, f"a foto saiu quase lisa, do escuro {dark} ao claro {light}"
    assert changed("andou", "de-novo") == 0, "duas voltas deram fotos diferentes"
    assert changed("parado", "andou") > 5, "andar não mudou a foto"
    run("--ensaio", folder / "na-janela.png", "--tela", "640x360", *walk)
    assert changed("andou", "na-janela") == 0, "a janela não mostra o mesmo jogo da foto"
    for level in ("celular", "medio", "alto"):              # a pixel art não passa por ampliação em nível nenhum
        run(*small, "--nivel", level, *walk, "--foto", folder / f"{level}.png")
        assert changed("andou", level) == 0, f"no nível {level}, a imagem muda"
    run(*small, "--segura", "voar", code=2)
    run(*small, "--semente", "18446744073709551615", "--passos", "1")
    for wrong in ("-1", "7x", "18446744073709551616"):
        run(*small, "--semente", wrong, code=2)

    # Sem janela, o passo espera a conta ao lado: o resultado chega sempre no passo seguinte, por mais que ela demore.
    thinking = folder / "pensa"
    shutil.copytree(game, thinking)
    scene = thinking / "cenas" / "inicio.cena.toml"
    scene.write_text(scene.read_text().replace('tipo = "2d"\n', 'tipo = "2d"\nscript.arquivo = "scripts/pensa.lua"\n', 1))
    (thinking / "scripts" / "pensa.lua").write_text("""local passos = 0
function somar() local soma = 0 for i = 1, 30000000 do soma = soma + i end return soma end
function comeco() pensar("somar", 0, function(_, erro) dizer("pronta depois de " .. passos .. (erro or "")) end) end
function passo() passos = passos + 1 end
""")
    done = subprocess.run([player, thinking, *small, "--passos", "3"], env=screen.environment, capture_output=True, text=True, timeout=100)
    assert done.returncode == 0 and "pronta depois de 0\n" in done.stdout, f"a conta ao lado não veio no passo seguinte: {done.stdout[-600:]}{done.stderr[-600:]}"

    # Sem --tela, a janela abre do tamanho que o projeto diz. E o que falta aparece com o nome, sem derrubar o jogo.
    settings = game / "projeto.toml"
    settings.write_text(settings.read_text().replace("[1280, 720]", "[320, 240]"))
    run("--sem-janela", "--foto", folder / "pequena.png")
    assert (folder / "pequena.png").read_bytes()[16:24] == bytes([0, 0, 1, 64, 0, 0, 0, 240]), "a foto não saiu do tamanho da janela do projeto"
    (game / "arte" / "serras.png").rename(folder / "serras.png")
    assert "arte/serras.png: não consegui abrir" in run("--sem-janela", "--foto", folder / "faltando.png", code=1)
    (folder / "serras.png").rename(game / "arte" / "serras.png")

    # O teclado de verdade, na janela: o script conta quando o personagem sai do lugar.
    hero = game / "scripts" / "heroi.lua"
    hero.write_text(hero.read_text() + '\nlocal antes = passo\nlocal x\nfunction passo()\n  antes()\n  local agora = ler(eu, "lugar.em")[1]\n  if x and agora ~= x then dizer(agora > x and "para a direita" or "para a esquerda") end\n  x = agora\nend\n')
    open_game = Program(player, screen, game)
    screen.program = None                                  # o jogador não responde a quem bate: espera-se o que o script diz
    screen.connect()
    open_game.wait(lambda: False, 2)
    screen.focus()
    for key, said in (("d", "para a direita"), ("Left", "para a esquerda")):
        screen.key(key, True)
        open_game.expect(lambda: open_game.last("para") == said, f"{key}: {said}")
        screen.key(key, False)
    screen.tap("Escape")
    open_game.ends_well()

    # O script que fecha o jogo já no começo da primeira cena fecha a janela também.
    (thinking / "scripts" / "pensa.lua").write_text("function comeco() fechar_jogo() end\n")
    done = subprocess.run([player, thinking, "--tela", "640x360"], env=screen.environment, capture_output=True, text=True, timeout=30)
    assert done.returncode == 0, f"fechar_jogo() no começo: {done.stdout[-600:]}{done.stderr[-600:]}"
