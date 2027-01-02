# SPDX-License-Identifier: MIT
"""Os pacotes que se instalam, sem instalar nada nesta máquina. Uso: packages.py <atelie_probe>, para o que não abre janela; packages.py --instalado <pasta compilada>, para usar o Ateliê do .deb."""
import contextlib
import io
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from outside import ROOT, boxed
sys.path.insert(0, str(ROOT / "testes/motor"))
import exportar  # noqa: E402
import pacote  # noqa: E402
from comum import Problem  # noqa: E402


def out_of(*command, **more):
    done = subprocess.run(command, capture_output=True, text=True, timeout=300, **more)
    assert done.returncode == 0, f"{command[-6:]}: saiu com {done.returncode}: {(done.stdout + done.stderr)[-2000:]}"
    return done.stdout


def quietly(make, *args, **more):
    with contextlib.redirect_stdout(io.StringIO()):
        return make(*args, **more)


def opened(package, folder):
    """O .deb aberto numa pasta, pelo dpkg-deb: o nosso programa o escreve, e quem o confere é o do Debian."""
    out_of("dpkg-deb", "-x", package, folder)
    return folder


def check_system(package, place, name):
    """Instala e desinstala com o dpkg de verdade, numa raiz de mentira: no fim não sobra nada."""
    root = place / f"raiz-{name}"
    for part in ("updates", "info", "triggers"):
        (root / "var/lib/dpkg" / part).mkdir(parents=True)
    (root / "var/lib/dpkg/status").touch()
    before = sorted(root.rglob("*"))
    dpkg = ["bwrap", "--unshare-user", "--uid", "0", "--gid", "0", "--bind", "/", "/", "--dev", "/dev", "dpkg", f"--root={root}", "--force-depends", "--force-not-root", f"--log={place}/dpkg.log"]
    if subprocess.run(dpkg[:-5] + ["true"], capture_output=True).returncode:
        return print("aviso: sem o bwrap, não provei instalar e desinstalar")
    out_of(*dpkg, "-i", package)
    assert (root / f"usr/share/applications/{name}.desktop").is_file() and (root / f"usr/lib/{name}").is_dir()
    out_of(*dpkg, "-P", name)
    assert not (left := [path for path in root.rglob("*") if path not in before and "var/lib/dpkg" not in str(path)]), f"desinstalar deixou {left}"
    print("certo: instala, e desinstalar tira tudo de", name)


def without_screen(probe):
    with tempfile.TemporaryDirectory() as place:
        place = Path(place)
        game = place / "jogo"
        game.mkdir()
        (game / "fala.txt").write_text("olá do pacote\n"), (game / "sonda.txt").write_text("licença da sonda\n"), (game / "não é [só] % letra*.txt").write_text("x")
        (game / "licencas.toml").write_text('[[peca]]\nnome = "Sonda"\nlicenca = "MIT"\nentra = "dentro"\norigem = "https://exemplo.org"\npara = "provar"\narquivo = "libatelie_probe_lib.so"\ntexto = "sonda.txt"\n')
        name = "Vila 100% %(touch pego) Ação"
        first, again = (quietly(exportar.export, probe, game, name, out=place / folder, kind="deb", version="1.2") for folder in "ab")
        assert first.read_bytes() == again.read_bytes(), "a mesma entrada deu dois pacotes"
        assert first.name == "jogo-vila-100-touch-pego-acao_1.2_amd64.deb", first
        short = first.name.split("_")[0]
        control = out_of("dpkg-deb", "-f", first)
        assert f"Package: {short}\nVersion: 1.2\nArchitecture: amd64\n" in control and re.search(r"Depends: .*libc6 \(>= 2\.\d+\)", control) and f"Description: {name}\n" in control and "vulkan1" not in control, control
        tree = opened(first, place / "aberto")
        there = {path.relative_to(tree).as_posix() for path in tree.rglob("*") if path.is_file()}
        assert {f"usr/bin/{short}", f"usr/share/applications/{short}.desktop", f"usr/share/icons/hicolor/scalable/apps/{short}.svg", f"usr/share/doc/{short}/copyright", f"usr/lib/{short}/jogar",
                f"usr/lib/{short}/dados/não é [só] % letra*.txt", f"usr/lib/{short}/programa/lib/libatelie_probe_lib.so"} <= there, there
        assert not any("por-no-menu" in part or "LEIA-ME" in part for part in there) and all(part.startswith("usr/") for part in there), there
        sums = dict(reversed(line.split("  ", 1)) for line in out_of("dpkg-deb", "-I", first, "md5sums").splitlines())
        assert set(sums) == there, "a soma de cada arquivo não é a dos que há"
        assert "licença da sonda" in (rights := (tree / f"usr/share/doc/{short}/copyright").read_text()) and "MIT" in rights, rights
        if shutil.which("desktop-file-validate"):
            out_of("desktop-file-validate", tree / f"usr/share/applications/{short}.desktop")
        check_system(first, place, short)

        line, env = boxed(place / "a", [short, "pedido"], over=[tree])
        assert out_of(*line, env=env, cwd="/").startswith("olá do pacote; "), "o jogo instalado não achou a pasta dele"
        if shutil.which("gio"):
            line, env = boxed(place / "a", ["sh", "-c", f"gio launch /usr/share/applications/{short}.desktop | cat"], over=[tree])
            assert out_of(*line, env=env, cwd="/").startswith("olá do pacote; "), "não abriu pelo menu"
        print("certo: o jogo instalado abre pelo nome e pelo menu")

        # O .rpm sai da mesma lista. Sem o rpmbuild, o que se confere é a receita: o nome do jogo não pode virar ordem nela.
        if shutil.which("rpmbuild"):
            made = quietly(exportar.export, probe, game, name, out=place, kind="rpm", version="1.2")
            assert {line.strip("/") for line in out_of("rpm", "-qlp", made).splitlines() if not (tree / line.strip("/")).is_dir()} == there, "o .rpm e o .deb não têm os mesmos arquivos"
            assert not out_of("rpm", "-qp", "--scripts", made).strip()
        else:
            print("aviso: sem o rpmbuild, o .rpm não foi feito, só a receita dele")
            try:
                sys.exit(f"ERRO: fez {quietly(exportar.export, probe, game, name, out=place, kind='rpm')}")
            except Problem as problem:
                assert "dnf install rpm-build" in str(problem), problem
        package = pacote.Package(short, "1.2", name, "x", "x", "MIT", "Game", (".svg", b""), "", {"libc.so.6"}, {"GLIBC": (2, 38)}, {"jogar": (b"", True)}, {short: "true"})
        recipe = pacote.spec(package, place / "50% pronto")
        assert "Summary: Vila 100%% %%(touch pego) Ação\n" in recipe and "50%% pronto" in recipe and "Requires: libc.so.6(GLIBC_2.38)(64bit)\n" in recipe and "AutoReqProv: no" in recipe, recipe
        assert f"%dir /usr/share/doc/{short}\n" in recipe and "Recommends: alsa-lib\n" in recipe and "libasound2" in control, recipe
        package.system, package.versions = {"libstdc++.so.6"}, {"GLIBCXX": (3, 4, 31), "CXXABI": (1, 3, 15)}
        assert pacote.debian_needs(package) == ["libstdc++6 (>= 14)"], pacote.debian_needs(package)
        package.versions = {"GLIBCXX": (3, 4, 99)}
        try:
            sys.exit(f"ERRO: declarou uma libstdc++ que não conhece: {pacote.debian_needs(package)}")
        except Problem as problem:
            assert "GLIBCXX" in str(problem), problem
        for wrong in ("1.0-beta", "", "1\n2", "%{x}", "١.٠"):
            try:
                sys.exit(f"ERRO: aceitou a versão {wrong!r}: {quietly(exportar.export, probe, game, name, out=place, kind='deb', version=wrong)}")
            except Problem as problem:
                assert "números e pontos" in str(problem), problem


def with_screen(build):
    import empacotar
    from virtual_screen import Screen
    with Screen() as screen, tempfile.TemporaryDirectory() as place:
        place = Path(place)
        package = pacote.write(empacotar.package(build), "deb", place)
        system, home = opened(package, place / "atelie"), place / "casa"
        home.mkdir()
        check_system(package, place, "atelie")

        def run(*command, over=(system,), **more):
            line, env = boxed(home, command, over=over, DISPLAY=screen.name, HOME="/outra pasta", **more)
            line[line.index("--chdir") + 1] = "/outra pasta"
            return out_of(*line, env=env, cwd="/")

        assert "nada" == run("sh", "-c", "touch /usr/lib/atelie/x 2>/dev/null || echo nada").strip(), "a pasta do sistema aceita escrita, e o teste não provaria nada"
        names = ("Ilha do Fim", "Vila do Norte")
        for name in names:
            assert "atelie-jogar" in run("atelie-novo", name, "--2d")
        run("atelie-novo", "Damas de Teste", "--demo", "mesa")
        run("atelie-testar", "ilha-do-fim"), run("atelie-testar", "damas-de-teste")
        run("atelie-jogar", "ilha-do-fim", "--sem-janela", "--tela", "640x360", "--passos", "30", "--foto", "jogo.png")
        run("atelie", "--sem-janela", "editor.png")
        assert all((home / photo).stat().st_size > 1000 for photo in ("jogo.png", "editor.png"))
        state = home / ".local/state/atelie"
        for program, log in (("jogador", "Ilha do Fim.log"), ("atelie", "Ateliê.log")):
            assert (state / f"usr+lib+atelie+build+{program}/registros" / log).stat().st_size, f"o {program} não gravou na pasta da pessoa"
        print("certo: cria, testa, joga e abre o editor, com a pasta do sistema só de leitura")
        # A janela do Ateliê instalado, do projeto novo ao pacote. Quem a conduz precisa do programa de teste, que diz o que entendeu: ele entra no lugar do
        # `atelie`, e as ferramentas, o jogador, a arte e as letras são os do pacote.
        window = system / "usr/lib/atelie/build/atelie/atelie_editor_window"
        shutil.copy(build / "editor-window/atelie_editor_window", window)
        line, env = boxed(home, [], over=(system,), DISPLAY=screen.name, GDK_BACKEND="x11", ATELIE_SEM_CAIXA="1", HOME=f"{place}/editor-arquivos-jogo", PATH=f"{place}/editor-arquivos-jogo/programas:/usr/bin:/bin")
        at = line.index("--chdir")
        line[at:at] = ["--bind", str(place), str(place)]
        (drive := place / "janela").write_text(f'#!/bin/sh\nexec env -i {shlex.join(f"{k}={v}" for k, v in env.items() if k != "DISPLAY")} DISPLAY="$DISPLAY" {shlex.join(line)} /usr/lib/atelie/build/atelie/atelie_editor_window "$@"\n')
        drive.chmod(0o755)
        assert "numa janela só" in out_of(sys.executable, "-B", ROOT / "testes/editor/files.py", drive, place, "jogo")
        window.unlink()
        print("certo: na janela do instalado, do projeto novo ao pacote que roda")
        run("atelie-extensao", "nova", "cpp", "ilha-do-fim", "vento")
        run("atelie-extensao", "compilar", "ilha-do-fim/extensoes/vento", "--aceitar")
        (home / "ilha-do-fim/projeto.toml").open("a").write('extensoes.usa = ["vento"]\n')
        said = run("sh", "-c", "atelie-jogar ilha-do-fim --sem-janela --passos 3 2>&1")
        assert "vento" not in said, f"a extensão feita com o que veio no pacote não serve: {said}"
        print("certo: uma extensão em C++ se compila com o que veio no pacote, e o jogador de lá a aceita")

        for name in names:
            run("atelie-exportar", exportar.slug(name), "--tipo", "deb")
        games = [opened(home / f"jogo-{exportar.slug(name)}_1.0_amd64.deb", place / exportar.slug(name)) for name in names]
        run("atelie-exportar", "ilha-do-fim")
        assert (home / "ilha-do-fim-linux-x86_64.tar.gz").is_file()
        shutil.rmtree(home / "ilha-do-fim")
        for name in names:                                  # os dois instalados juntos, e sem o Ateliê
            run(f"jogo-{exportar.slug(name)}", "--sem-janela", "--tela", "640x360", "--passos", "30", "--foto", "instalado.png", over=games)
        assert (home / "instalado.png").stat().st_size > 1000
        for name in names:
            logs = [path.name for path in (state / f"usr+lib+jogo-{exportar.slug(name)}+programa/registros").iterdir()]
            assert logs == [f"{name}.log"], f"os jogos se misturam: {logs}"
        run("jogo-ilha-do-fim", "--ensaio", "janela.png", "--tela", "640x360", "--passos", "30", over=games)
        assert (home / "janela.png").stat().st_size > 1000
        print("certo: os jogos exportados dali se instalam lado a lado, e cada um grava no seu lugar")

        # Sem lugar nenhum para gravar, abre assim mesmo.
        line, env = boxed(home, ["jogo-ilha-do-fim", "--sem-janela", "--tela", "640x360", "--passos", "5"], over=games, DISPLAY=screen.name, HOME="/")
        out_of(*line, env=env, cwd="/")


if sys.argv[1] == "--instalado":
    with_screen(Path(sys.argv[2]))
else:
    without_screen(Path(sys.argv[1]).resolve())
print("tudo certo")
