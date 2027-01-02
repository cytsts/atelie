# SPDX-License-Identifier: MIT
"""O pacote de um jogo: igual a cada vez, abre noutro lugar, leva só o que precisa e diz de quem é cada peça. Uso: package.py <atelie_probe> <colisao> <um programa que toca som>"""
import contextlib, io, os, re, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

from outside import ROOT, boxed, unpack
import comum, conferir, exportar
from comum import Problem, read_toml

probe, collision, sound = map(Path, sys.argv[1:4])
DRAWING = '[[peca]]\nnome = "Desenho de teste"\nlicenca = "CC-BY-4.0"\nentra = "arte"\norigem = "https://exemplo.org"\npara = "o herói"\n'
CARD = '[[arquivo]]\nnome = "%s"\nautor = "Ana de Teste"\norigem = "https://exemplo.org/vento"\nlicenca = "%s"\npara = "o vento da montanha"\n'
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


def weakened(program):
    """O programa com todo pedido de versão marcado como fraco (VER_FLG_WEAK): se a versão falta, o carregador avisa, e abre assim mesmo."""
    said = subprocess.run(["readelf", "-SW", program], capture_output=True, text=True, check=True, env={**os.environ, "LC_ALL": "C"}).stdout
    at, data = int(re.search(r"\.gnu\.version_r\s+\S+\s+\S+\s+(\S+)", said)[1], 16), bytearray(program.read_bytes())
    while True:
        _version, count, _file, first, after = struct.unpack_from("<HHIII", data, at)
        each = at + first
        for _ in range(count):
            struct.pack_into("<H", data, each + 4, 2)
            each += struct.unpack_from("<I", data, each + 12)[0]
        if not after:
            return bytes(data)
        at += after


def run(folder, *command):
    line, env = boxed(folder, command)
    done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=60)
    return done.stdout + done.stderr


def opens(folder, processor=None, **env):
    """Abre o jogo como quem o recebeu e devolve a saída e o que ele disse. `processor` troca o /proc/cpuinfo, e só a caixa consegue."""
    line, env = boxed(folder, ["PACOTE/jogar"], **env)
    line[0] = shutil.which(line[0]) or line[0]              # o PATH que o teste muda é o do jogo, e não o de quem abre a caixa
    if processor:
        at = line.index("--bind")
        line[at:at] = ["--ro-bind", str(processor), "/proc/cpuinfo"]
    done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=60)
    return done.returncode, done.stdout + done.stderr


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

    # Um projeto baixado de alguém não pode pôr no pacote um arquivo de fora da pasta dele. O "pessoal" daqui é do teste.
    personal = place / "pessoal.txt"
    personal.write_text("isto é só meu\n")
    (game / ".atalho").symlink_to(personal), (game / ".pasta").symlink_to(place), os.mkfifo(game / "cano")
    for path, why in ((str(personal), "sai da pasta"), ("../pessoal.txt", "sai da pasta"), ("falas/../../pessoal.txt", "sai da pasta"), (".segredo", "tem parte que começa com ponto"), (".atalho", "tem parte que começa com ponto"),
                      (".pasta/pessoal.txt", "tem parte que começa com ponto"), ("falas", "não existe"), ("cano", "não existe"), ("nao-ha.txt", "não existe")):
        for text in (f"'{path}'", f"['sonda.txt', '{path}']"):
            (game / "licencas.toml").write_text(DRAWING + LIBRARY.replace('"sonda.txt"', text))
            refuses(f"'{path}' {why}", probe, game, out=place)
    (game / ".atalho").unlink(), (game / ".pasta").unlink(), (game / "cano").unlink()
    for link, to, path in (("atalho.txt", personal, "atalho.txt"), ("pasta", place, "pasta/pessoal.txt")):
        (game / link).symlink_to(to), (game / "licencas.toml").write_text(DRAWING + LIBRARY.replace("sonda.txt", path))
        refuses("passa por um atalho", probe, game, out=place)
        try:
            sys.exit(f"ERRO: leu {exportar.own(game, path, 'o texto')}")    # a porta fecha sozinha, mesmo que ninguém percorra a pasta antes
        except Problem as problem:
            assert "passa por um atalho" in str(problem), problem
        (game / link).unlink()
    (game / "licencas.toml").write_text(DRAWING + LIBRARY)
    (place / "icone.png").symlink_to(personal), (game / ".icone.png").symlink_to(personal)
    refuses("o ícone: 'icone.png' passa por um atalho", probe, game, icon=place / "icone.png", out=place)
    refuses("o ícone: '.icone.png' tem parte que começa com ponto", probe, game, icon=game / ".icone.png", out=place)
    (game / ".icone.png").unlink()
    for beside, to in (("gpu.data", personal), ("Textures", game)):
        moved = place / f"com {beside}"
        shutil.copytree(probe.parent, moved), (moved / beside).symlink_to(to)
        refuses(f"ao lado do programa: '{beside}' passa por um atalho", moved / probe.name, game, out=place)

    # Programa do motor copiado sem o que fica ao lado dele. Este só parece um: traz escrito o nome da lista de pastas.
    alone = place / "sozinho"
    shutil.copytree(probe.parent, alone)
    with open(alone / probe.name, "ab") as binary:
        binary.write(b"PathStatement.txt")
    beside = {"CompiledShaders/VULKAN/a.spv": "as sombras compiladas", "Fonts/a.ttf": "as letras", "PathStatement.txt": "PathStatement.txt", "gpu.data": "gpu.data", "GPUCfg/gpu.cfg": "GPUCfg"}
    refuses("falta: as sombras compiladas, em CompiledShaders; as letras, em Fonts; PathStatement.txt; gpu.data; GPUCfg.", alone / probe.name, game, out=place)
    for part in beside:
        (alone / part).parent.mkdir(parents=True, exist_ok=True), (alone / part).write_text("x")
    (game / "licencas.toml").write_text(DRAWING + LIBRARY + LIBRARY.replace("libatelie_probe_lib.so", "a.ttf"))
    quietly(alone / probe.name, game, out=place)
    for part, what in beside.items():
        (alone / part).unlink()
        refuses(f"ao lado do programa falta: {what}", alone / probe.name, game, out=place)
        (alone / part).write_text("x")

    # Sem --nome, vale o nome do projeto.toml.
    for wrong, why in (("[projeto\n", "projeto.toml: não se lê"), ("formato = 1\n", "projeto.toml: falta o nome"), ("projeto = 3\n", "projeto.toml: falta o nome"), ("[projeto]\nnome = 3\n", "projeto.toml: falta o nome"),
                       ("[projeto]\nnome = ' '\n", "projeto.toml: falta o nome"), ('[projeto]\nnome = "Vila\\nExec=outro"\n', "o nome do jogo precisa"),
                       ('[projeto]\nnome = "Vila\\u001b[2J"\n', "nem caractere de controle"), ('[projeto]\nnome = "Vila\\u2028do Sul"\n', "nem caractere de controle"), (f'[projeto]\nnome = "{"v" * 81}"\n', "tem 81 letras, e cabem 80"),
                       (f'[projeto]\nnome = "{"㎏" * 41}"\n', "letras, e cabem 80")):
        (game / "projeto.toml").write_text(wrong)
        refuses(why, probe, game, out=place)
    (game / "projeto.toml").write_text('[projeto]\nformato = 1\nnome = "Ilha do Sul"\ncena = "cenas/inicio.cena.toml"\n')
    assert quietly(probe, game, out=place)[0].name == "ilha-do-sul-linux-x86_64.tar.gz" and quietly(probe, game, name="Outro", out=place)[0].name == "outro-linux-x86_64.tar.gz"
    (game / "projeto.toml").unlink()
    assert quietly(probe, game, out=place)[0].name == "atelie-probe-linux-x86_64.tar.gz"
    print("certo: o nome vem de --nome, do projeto.toml ou do programa, nesta ordem")

    # A ficha de cada arte e som vira crédito; o que não tem ficha é avisado pelo nome.
    for part in ("arte/sons/vento.wav", "arte/HEROI.PNG", "arte/mapa.toml", "arte/letra.ttf", "marca.png"):
        (game / part).parent.mkdir(parents=True, exist_ok=True), (game / part).write_text("x")
    (game / "arte/fichas.toml").write_text(CARD % ("sons/vento.wav", "CC-BY-4.0") + CARD % ("letra.ttf", "CC0-1.0") + CARD % ("nao-ha.png", "CC0-1.0") + CARD % ("../../pessoal.txt", "CC0-1.0") + CARD % (personal, "CC0-1.0"))
    made, said = quietly(probe, game, out=place / "fichas")
    warned = [line for line in said.splitlines() if line.startswith("aviso: ")]
    assert [line.split(" não tem ficha")[0] for line in warned if "não tem ficha" in line] == ["aviso: dados/arte/HEROI.PNG", "aviso: dados/marca.png"], said
    assert len([line for line in warned if "esse arquivo não está no pacote" in line]) == 3 and len(warned) == 5, said
    credits = (unpack(made, place / "fichas-aberto") / "CREDITOS.txt").read_text()
    assert "\nArte e som\n\n- Desenho de teste: " in credits and "\n- arte/sons/vento.wav: o vento da montanha. De Ana de Teste. Licença CC-BY-4.0. https://exemplo.org/vento\n" in credits, credits
    assert "\nLetras\n\n- arte/letra.ttf: " in credits and "nao-ha" not in credits and "pessoal" not in credits, credits
    (game / "fichas.toml").write_text(CARD % ("marca.png", "CC0-1.0") + CARD % ("arte/HEROI.PNG", "CC0-1.0"))
    (place / "marca-minha.png").write_text("x"), (place / "pelo-atalho").symlink_to(game)
    for icon, warns in ((None, 0), (game / "marca.png", 0), (place / "pelo-atalho/marca.png", 0), (place / "marca-minha.png", 1)):
        _made, said = quietly(probe, place / "pelo-atalho", icon=icon, out=place / "fichas")
        assert said.count("não tem ficha") == said.count("aviso: o ícone marca-minha.png não tem ficha") == warns, said
    for wrong, why in (("[[arquivo]\n", "arte/fichas.toml: não se lê"), ("x = 1\n", "arte/fichas.toml: falta [[arquivo]]"), (CARD.replace("Ana de Teste", " ") % ("sons/vento.wav", "CC0-1.0"), "sons/vento.wav: falta autor"),
                       (CARD % ("sons/vento.wav", "CC-BY-NC-4.0"), "a licença CC-BY-NC-4.0 não pode entrar como 'arte'"), (CARD % ("sons/vento.wav", "CC0-1.0") * 2, "tem duas fichas"), (CARD % ("HEROI.PNG", "CC0-1.0"), "tem duas fichas"),
                       (CARD % ("letra.ttf", "OFL-1.1"), "letra.ttf vai no pacote e ninguém disse a licença")):
        (game / "arte/fichas.toml").write_text(wrong)
        refuses(why, probe, game, out=place)
    shutil.rmtree(game / "arte"), (game / "marca.png").unlink(), (game / "fichas.toml").unlink()
    assert exportar.MEDIA is conferir.MEDIA is comum.MEDIA and exportar.LETTERS is conferir.LETTERS is comum.LETTERS, "há duas listas do que precisa de ficha"

    # Um valor de várias linhas não finge ser outra peça nos créditos.
    (game / "vento.wav").write_text("x")
    (game / "fichas.toml").write_text(CARD.replace('"Ana de Teste"', '"""Ana\n- Falsa: nada"""').replace('"o vento da montanha"', '"""o vento\r\n\n  da montanha"""') % ("vento.wav", "CC0-1.0"))
    (game / "licencas.toml").write_text(DRAWING.replace('"o herói"', '"""o herói\n- Outra falsa: nada"""') + LIBRARY)
    credits = (unpack(quietly(probe, game, out=place / "linhas")[0], place / "linhas-aberto") / "CREDITOS.txt").read_text()
    assert "\n- vento.wav: o vento da montanha. De Ana - Falsa: nada. Licença CC0-1.0." in credits and "\n- Desenho de teste: o herói - Outra falsa: nada. Licença" in credits and "\n- Falsa" not in credits and "\n- Outra" not in credits, credits
    (game / "vento.wav").unlink(), (game / "fichas.toml").unlink()

    # A letra se confere pelo caminho: outra de mesmo nome, noutra pasta, não pega carona na licença da primeira.
    for part in ("fontes/a/letra.ttf", "fontes/b/letra.ttf"):
        (game / part).parent.mkdir(parents=True), (game / part).write_text(part)
    letter = lambda path: LIBRARY.replace("libatelie_probe_lib.so", path).replace('"dentro"', '"letra"').replace('"MIT"', '"OFL-1.1"')
    for said_as, lacks in (("letra.ttf", "fontes/a/letra.ttf"), ("fontes/a/letra.ttf", "fontes/b/letra.ttf"), ("fontes/b/letra.ttf", "fontes/a/letra.ttf")):
        (game / "licencas.toml").write_text(DRAWING + LIBRARY + letter(said_as))
        refuses(f'{lacks} vai no pacote e ninguém disse a licença: ponha em licencas.toml uma peça com arquivo = "{lacks}"', probe, game, out=place)
    (game / "fichas.toml").write_text(CARD % ("fontes/a/letra.ttf", "CC0-1.0")), (game / "licencas.toml").write_text(DRAWING + LIBRARY)
    refuses("fontes/b/letra.ttf vai no pacote", probe, game, out=place)
    (game / "licencas.toml").write_text(DRAWING + LIBRARY + letter("fontes/b/letra.ttf"))
    quietly(probe, game, out=place)
    shutil.rmtree(game / "fontes"), (game / "fichas.toml").unlink(), (game / "licencas.toml").write_text(DRAWING + LIBRARY)
    print("certo: cada letra com a licença dela, pelo caminho inteiro")
    print("certo: as fichas do jogo viram créditos, e arte ou som sem ficha é avisado")

    # Um licencas.toml mal escrito dá uma frase, e não uma pilha de erros do Python.
    for wrong, why in (("[[peca]\n", "licencas.toml: não se lê"), ("nome = 'sem aspas\n", "licencas.toml: não se lê"), ("", "licencas.toml: falta [[peca]]"), ("peca = 3\n", "licencas.toml: falta [[peca]]"), ("peca = [3]\n", "licencas.toml: falta [[peca]]"),
                       (DRAWING.replace('"arte"', '["arte"]'), "'entra' é um texto"), (DRAWING + "texto = 3\n", "'texto' é um arquivo"), (DRAWING + "texto = [3]\n", "'texto' é um arquivo"), (DRAWING + "simbolo = '('\n", "'simbolo' não se lê")):
        (game / "licencas.toml").write_text(wrong)
        refuses(why, probe, game, out=place)
    (game / "licencas.toml").write_bytes(b"nome = '\xff'\n")
    refuses("licencas.toml: não se lê", probe, game, out=place)
    (game / "licencas.toml").write_text(DRAWING + LIBRARY)
    (place / "desvio").symlink_to(game)
    for inside in (game, game / "falas", game / "nova/pasta", place / "desvio"):
        refuses("o pacote ficaria dentro da pasta do jogo", probe, game, out=inside)
    assert not (game / "nova").exists(), "criou a pasta antes de recusar"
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

    # Nomes iguais, ou que só mudam no acento, e um que é o do nosso próprio texto: cada peça fica com o dela.
    (game / "licencas.toml").write_text("".join(LIBRARY.replace("Sonda", name).replace("sonda.txt", f"{number}.txt") for number, name in enumerate(("Sonda", "Sonda", "Sônda", "Ateliê", "★"))))
    for number in range(5):
        (game / f"{number}.txt").write_text(f"licença número {number}\n")
    made, _said = quietly(probe, game, out=place / "iguais")
    texts = {path.name: path.read_text() for path in (unpack(made, place / "iguais-aberto") / "licencas").iterdir()}
    assert texts.pop("atelie.txt") == (ROOT / "LICENSE").read_text(), "uma peça sobrescreveu a licença do Ateliê"
    assert {name: text.split("licença número ")[1].strip() for name, text in texts.items()} == {"sonda.txt": "0", "sonda-2.txt": "1", "sonda-3.txt": "2", "atelie-2.txt": "3", "peca.txt": "4"}, texts
    print("certo: peças de mesmo nome não se sobrescrevem")

    # Num computador que não serve, `jogar` diz o que falta. As versões que não existem são postas à mão no programa, que nem chega a abrir.
    program, library = folder / "programa/atelie_probe", folder / "programa/lib/libatelie_probe_lib.so"
    good, tools = program.read_bytes(), folder / "comandos"
    tools.mkdir()
    for name in ("sh", "dirname", "readlink", "uname", "grep", "sed", "sort", "tail", "cat"):
        (tools / name).symlink_to(shutil.which(name, path="/usr/bin:/bin"))
    here = "/outra pasta" if boxed(folder, [])[0] else str(folder)
    minor = re.search(r"glibc 2\.(\d+) ou mais nova", (folder / "LEIA-ME.txt").read_text())[1]
    for old, new, why in ((rb"GLIBC_2\.", b"GLIBC_9.", f"- glibc 9.{minor} ou mais nova"), (rb"GLIBCXX_3\.", b"GLIBCXX_9.", "(libstdc++) com GLIBCXX_9.4")):
        program.write_bytes(re.sub(old, new, good))
        assert program.read_bytes() != good
        code, said = opens(folder)
        assert code == 1 and said.startswith("O jogo não abre neste computador. Falta:\n- ") and why in said and said.count("\n- ") == 1, said
    # A mesma versão que falta, mas pedida como fraca: o carregador diz "weak version ... not found" e abre, e o jogo também tem de abrir.
    program.write_bytes(good), program.write_bytes(re.sub(rb"GLIBC_2\.", b"GLIBC_9.", weakened(program)))
    code, said = opens(folder)
    assert "O jogo não abre" not in said, said
    program.write_bytes(good), library.rename(folder / "guardada")
    alert = "O jogo não abre neste computador. Falta:\n- a biblioteca libatelie_probe_lib.so\n"
    for window in (None, "kdialog", "zenity"):              # sem nenhuma das duas; só com a do KDE; com as duas, vale a zenity
        if window:
            (tools / window).write_text(f'#!/bin/sh\nprintf "{window}: %s\\n" "$@" > "{here}/janela"\n'), (tools / window).chmod(0o755)
        assert opens(folder, PATH=f"{here}/comandos", DISPLAY=":77") == (1, alert)
        assert (folder / "janela").is_file() == bool(window) and (not window or f"{window}: --error" in (shown := (folder / "janela").read_text()) and alert.strip() in shown), window
    (folder / "janela").unlink()
    assert opens(folder, PATH=f"{here}/comandos") == (1, alert) and not (folder / "janela").exists(), "abriu janela sem haver tela"
    (folder / "guardada").rename(library)
    if boxed(folder, [])[0]:
        (place / "velho").write_text("flags : fpu avx avx2x f16c\n")
        assert opens(folder, place / "velho") == (1, "O jogo não abre neste computador. Falta:\n- um processador com AVX2\n")
    assert opens(folder) == (0, right)
    guide = (folder / "LEIA-ME.txt").read_text()
    assert "./jogar" in guide and "Executar como um programa" in guide, guide
    print("certo: diz o que falta no computador, no terminal e numa janela")

    # Os créditos são só do que está no programa.
    credits = (folder / "CREDITOS.txt").read_text()
    assert "Desenho de teste" in credits and "Sonda" in credits and "Ateliê" in credits and "Jolt" not in credits and "The Forge" not in credits and "Noto" not in credits, credits
    made, _said = quietly(collision, out=place / "c")
    folder = unpack(made, place / "colisao")
    credits = (folder / "CREDITOS.txt").read_text()
    assert "Jolt Physics" in credits and "The Forge" not in credits and "Box2D" not in credits and "Blender" not in credits, credits
    assert "Permission is hereby granted" in (folder / "licencas/jolt-physics.txt").read_text()
    assert "miniaudio" not in credits and "stb_vorbis" not in credits, credits
    folder = unpack(quietly(sound, out=place / "s")[0], place / "som")
    credits = (folder / "CREDITOS.txt").read_text()
    assert "- miniaudio: som. Licença MIT-0." in credits and "- stb_vorbis: ler som em Ogg Vorbis. Licença MIT." in credits and "Jolt" not in credits, credits
    assert all((folder / f"licencas/{name}.txt").is_file() for name in ("miniaudio", "stb-vorbis"))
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
