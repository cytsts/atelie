# SPDX-License-Identifier: MIT
"""A vista do editor contra a foto do jogador, na mesma câmera: cada cena 2D de um projeto, ponto por ponto. Os dois leem uma cópia sem os scripts e os
eventos, que mudariam a cena ao começar. A janela do editor é grande para a do jogo caber na vista, um por um.
Uso: flat_photos.py <atelie_editor_window> <jogador> <pasta> <projeto>..."""
import re, shutil, subprocess, sys
from pathlib import Path

from picture import read_png, write_png

editor, player, folder = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve() / "editor-plana-fotos"
WIDE, TALL, WINDOW = 1280, 720, ("--tela", "2200x1300")
shutil.rmtree(folder, ignore_errors=True)
folder.mkdir(parents=True)
(folder / "parado.txt").write_text("atelie-momentos 1\n0.016 tela 2200 1300 4\n0.016 tecla K_M\n0.016\n0.016\n")  # M esconde as marcas, para sobrar só a cena
compared = 0


def run(*command):
    return subprocess.run(command, capture_output=True, text=True, timeout=120)


for source in map(Path, sys.argv[4:]):
    home = folder / source.name
    shutil.copytree(source, home, ignore=shutil.ignore_patterns("testes", "som", "musicas"))
    project = re.sub(r"(?m)^janela = .*$", f"janela = [{WIDE}, {TALL}]", (home / "projeto.toml").read_text())
    for scene in sorted(home.glob("cenas/*.cena.toml")):
        bare = re.sub(r"(?m)^(script|evento|menu|conversa|personagem)\..*\n", "", scene.read_text())
        scene.write_text(bare)
        name = f"cenas/{scene.name}"
        (home / "projeto.toml").write_text(re.sub(r'(?m)^cena = .*$', f'cena = "{name}"', project))
        stem = f"{source.name}-{scene.name.split('.')[0]}"
        done = run(player, home, "--sem-janela", "--tela", f"{WIDE}x{TALL}", "--foto", folder / f"{stem}-jogo.png")
        if "placa de vídeo" in done.stderr:
            print("pulado:", done.stderr.strip()), sys.exit(77)
        assert (folder / f"{stem}-jogo.png").is_file(), f"{stem}: o jogador não fez a foto: {done.stderr}"
        done = run(editor, "--sem-janela", *WINDOW, scene, folder / f"{stem}-vista.png", folder / "parado.txt")
        assert done.returncode == 0, f"{stem}: {done.stderr}"
        frame = next(line for line in reversed(done.stdout.splitlines()) if line.startswith("plana quadro "))
        left, top, right, bottom = map(int, frame.split()[2:])
        assert (right - left, bottom - top) == (WIDE, TALL), f"{stem}: a câmera do jogo não está um por um na vista: {frame}"
        game, seen = read_png(folder / f"{stem}-jogo.png"), read_png(folder / f"{stem}-vista.png")
        seen = [row[left:right] for row in seen[top:bottom]]
        write_png(folder / f"{stem}-recorte.png", seen)
        # A moldura da câmera fica na beira, e em cima e embaixo há os botões, os avisos e a dica: compara-se o miolo.
        spots = [(x, y) for y in range(3, TALL - 3) for x in range(3, WIDE - 3)]
        other = [(x, y) for x, y in spots if max(abs(a - b) for a, b in zip(game[y][x], seen[y][x])) > 2]
        # A vista começa noutro ponto da tela: na imagem ampliada, reduzida ou girada, o ponto que cai bem na beira entre dois pode ir para o do lado. São
        # poucos: um desenho fora do lugar por um ponto só, para qualquer lado, muda muito mais.
        few = spots[::7]
        moved = min(sum(max(abs(a - b) for a, b in zip(game[y + j][x + i], seen[y][x])) > 2 for x, y in few) * 7 for i, j in ((1, 0), (-1, 0), (0, 1), (0, -1)))
        print(f"{stem}: {len(other)} pontos na beira, de {len(spots)}; fora do lugar por um ponto, seriam {moved}", flush=True)
        assert len(other) * 3 <= moved and len(other) < len(spots) / 50, f"{stem}: a vista não mostra o que o jogador mostra; os primeiros: {[(at, game[at[1]][at[0]], seen[at[1]][at[0]]) for at in other[:5]]}"
        compared += 1
assert compared, "nenhuma cena para comparar"
print(f"{compared} cenas iguais à foto do jogador")
