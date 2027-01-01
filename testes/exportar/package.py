# SPDX-License-Identifier: MIT
"""O pacote de um jogo: igual a cada vez, abre noutro lugar, leva só o que precisa e diz de quem é cada peça. Uso: package.py <atelie_probe> <colisao>"""
import contextlib, io, os, shutil, subprocess, sys, tempfile
from pathlib import Path

from outside import ROOT, boxed, unpack
import exportar
from comum import Problem, read_toml

probe, collision = map(Path, sys.argv[1:3])
DRAWING = '[[peca]]\nnome = "Desenho de teste"\nlicenca = "CC-BY-4.0"\nentra = "arte"\norigem = "https://exemplo.org"\npara = "o herói"\n'
LIBRARY = '[[peca]]\nnome = "Sonda"\nlicenca = "MIT"\nentra = "dentro"\norigem = "https://exemplo.org"\npara = "provar"\narquivo = "libatelie_probe_lib.so"\ntexto = "sonda.txt"\n'


def quietly(*args, **more):
    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        made = exportar.export(*args, **more)
    return made, said.getvalue()


def refuses(part, *args, **more):
    try:
        quietly(*args, **more)
    except Problem as problem:
        assert part in str(problem), f"recusou por outro motivo: {problem}"
        return print("certo: recusa", part)
    sys.exit(f"ERRO: aceitou, e devia recusar: {part}")


def run(folder, *command):
    line, env = boxed(folder, command)
    done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=60)
    return done.stdout + done.stderr


with tempfile.TemporaryDirectory() as place:
    place = Path(place)
    game = place / "um jogo"
    (game / "falas").mkdir(parents=True)
    (game / "fala.txt").write_text("olá do pacote\n")
    (game / "falas/outra.txt").write_text("outra\n")
    (game / ".segredo").write_text("não vai\n")
    (game / "sonda.txt").write_text("licença da sonda\n")
    (game / "licencas.toml").write_text(DRAWING)
    refuses("libatelie_probe_lib.so vai no pacote e ninguém disse a licença", probe, game, out=place)
    (game / "letra.ttf").write_text("x"), (game / "licencas.toml").write_text(DRAWING + LIBRARY)
    refuses("letra.ttf vai no pacote e ninguém disse a licença", probe, game, out=place)
    (game / "letra.ttf").unlink(), (game / "licencas.toml").write_text(DRAWING + LIBRARY.replace('"MIT"', '"GPL-3.0-only"'))
    refuses("a licença GPL-3.0-only não pode entrar como 'dentro'", probe, game, out=place)
    (game / "licencas.toml").write_text(DRAWING + LIBRARY), (game / "atalho").symlink_to("/etc/hostname")
    refuses("atalho", probe, game, out=place)
    (game / "atalho").unlink()
    refuses("o nome do jogo", probe, game, name="...", out=place)

    # A mesma entrada, com outras datas, permissões e ordem de criação, e saindo em outra pasta, dá os mesmos bytes.
    first, said = quietly(probe, game, name="Vila de Açúcar", out=place / "a")
    other = place / "cópia"
    for path in sorted(game.rglob("*"), reverse=True):
        if path.is_file():
            (other / path.relative_to(game)).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, other / path.relative_to(game))
            os.utime(other / path.relative_to(game), (1e9, 1e9)), (other / path.relative_to(game)).chmod(0o600)
    second, _said = quietly(probe, other, name="Vila de Açúcar", out=place / "b")
    assert first.read_bytes() == second.read_bytes(), "a mesma entrada deu dois pacotes diferentes"
    assert first.name == "vila-de-acucar-linux-x86_64.tar.gz" and "leva junto: libatelie_probe_lib.so" in said and "pede glibc 2." in said, said
    assert "caminho desta máquina" not in said, said
    print("certo: a mesma entrada dá o mesmo pacote")

    folder = unpack(first, place / "aberto")
    inside = {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file()}
    assert inside == {"jogar", "por-no-menu.sh", "vila-de-acucar.desktop", "icone.svg", "LEIA-ME.txt", "CREDITOS.txt", "licencas/atelie.txt", "licencas/sonda.txt", "programa/atelie_probe",
                      "programa/lib/libatelie_probe_lib.so", "dados/fala.txt", "dados/falas/outra.txt", "dados/sonda.txt", "dados/licencas.toml"}, inside
    right = "olá do pacote; a biblioteca veio junto\n"
    assert (said := run(folder, "PACOTE/jogar", "--tela", "um dois")) == right + "pedido: --tela\npedido: um dois\n", said
    print("certo: abre noutra pasta, com ambiente limpo")
    if shutil.which("desktop-file-validate"):
        subprocess.run(["desktop-file-validate", folder / "vila-de-acucar.desktop"], check=True)
    if shutil.which("gio"):
        # O gio sai antes do jogo: o `cat` espera todos acabarem de escrever.
        assert right in (said := run(folder, "sh", "-c", 'gio launch "PACOTE/vila-de-acucar.desktop" | cat')), said
        assert right in (said := run(folder, "sh", "-c", '"PACOTE/por-no-menu.sh" && grep "^Icon=/.*/icone.svg$" /tmp/.local/share/applications/vila-de-acucar.desktop && gio launch /tmp/.local/share/applications/vila-de-acucar.desktop | cat')), said
        print("certo: abre pelo .desktop e pelo menu")

    # Os créditos são só do que está no programa.
    credits = (folder / "CREDITOS.txt").read_text()
    assert "Desenho de teste" in credits and "Sonda" in credits and "Ateliê" in credits and "Jolt" not in credits and "The Forge" not in credits and "Noto" not in credits, credits
    made, _said = quietly(collision, out=place / "c")
    folder = unpack(made, place / "colisao")
    credits = (folder / "CREDITOS.txt").read_text()
    assert "Jolt Physics" in credits and "The Forge" not in credits and "Box2D" not in credits and "Blender" not in credits, credits
    assert "Permission is hereby granted" in (folder / "licencas/jolt-physics.txt").read_text()
    bare = place / "sem-nomes"
    subprocess.run(["strip", "-o", bare, collision], check=True)
    made, said = quietly(bare, out=place / "d")
    assert "The Forge" in (unpack(made, place / "sem") / "CREDITOS.txt").read_text() and "aviso: o programa veio sem os nomes" in said, said
    for piece in read_toml(ROOT / "licencas.toml")["peca"]:
        if piece.get("situacao") == "em uso" and piece["entra"] in ("dentro", "letra") and piece["licenca"] not in exportar.NO_TEXT:
            texts = piece.get("texto", [])
            assert texts and all(exportar.notice(ROOT / name) for name in ([texts] if isinstance(texts, str) else texts)), f"{piece['nome']}: sem o texto da licença"
            assert piece.get("simbolo") or piece.get("arquivo"), f"{piece['nome']}: diga o símbolo ou o arquivo"
    print("certo: os créditos são os do que vai no pacote, com o texto de cada licença")
print("tudo certo")
