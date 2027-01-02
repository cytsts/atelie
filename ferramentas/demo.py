# SPDX-License-Identifier: MIT
"""A conferência de uma demo: documentos, fichas, testes, e o percurso do menu ao fim, com salvar e voltar, igual em toda rodada. Quem a chama é `conferir.py demo PASTA`.

O percurso está em testes/percurso.txt, uma ordem por linha; o que vem depois de # é comentário:

    aperta pular baixo      cada ação, apertada e solta: esquerda, direita, cima, baixo, pular, agir, voltar, pausa
    segura direita          fica apertada até `solta direita`
    arrasta 400 430 580 430 60  o dedo encosta no primeiro lugar, vai ao segundo e fica lá 60 passos: é andar com o dedo
    espera 40               passos de jogo; um segundo tem 60
    toca 640 360            com o dedo, em pontos de uma tela de 1280 por 720
    clica 640 360           com o mouse
    arrasta 640 360 500 360 o dedo encosta no primeiro ponto, vai até o segundo e solta
    puxa 640 360 500 360    o mesmo, com o mouse apertado
    botao GPAD_A            do controle; `botao K_ENTER` é uma tecla
    foto jogando            para olhar; sai na pasta de --fotos
    reabrir                 fecha o programa no meio da partida, e abre de novo
"""
import contextlib
import io
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import tomllib
import zlib
from pathlib import Path

import novo
from comum import ROOT, Problem

KEYS = {"esquerda": "K_A", "direita": "K_D", "cima": "K_W", "baixo": "K_S", "pular": "K_SPACE", "agir": "K_E", "voltar": "K_BACKSPACE", "pausa": "K_ESCAPE"}
NEEDS = ("projeto.toml", "README.md", "fichas.toml", "cenas/menu.cena.toml", "cenas/jogo.cena.toml", "scripts/jogo.lua", "telas/menu.tela.toml", "telas/pausa.tela.toml", "telas/fim.tela.toml",
         "idiomas/pt-BR.idioma.toml", "idiomas/en.idioma.toml", "arte/pintar.py", "testes/percurso.txt")
STORY = ("projeto.toml", "README.md", "fichas.toml", "eventos/estado.toml", "idiomas/pt-BR.idioma.toml", "idiomas/en.idioma.toml", "arte/pintar.py", "testes/percurso.txt")  # a feita de eventos, que não tem o menu nem a tela do molde
PARTS = {"README.md": ("## As regras", "## Como jogar", "## Testar", "## O que a linguagem precisou", "## Créditos")}
BACK = {"menu": None, "nova": "voltar", "pausa": "seguir", "fim": "menu"}  # o que Esc faz nas telas do molde; em toda outra que prende, pausa
STORY_BACK = BACK | {"grupo": "fechar"}                      # na de eventos, o menu do grupo é a pausa de quem anda
OPEN_ART = ("CC0-1.0", "CC-BY-4.0", "CC-BY-SA-4.0")
STEP = "0.016666668"
SIZE, SEED = "1280x720", "7"
DRAG = 8                                                     # passos que um arrasto leva de uma ponta à outra
TAP = 3                                                      # passos que uma batida fica apertada, e depois solta


# ---- o que se confere sem abrir o jogo ----
def pixels(file):
    """O tamanho e os pontos de um PNG: o arquivo muda com a versão do compressor, e eles não."""
    data, at, packed = Path(file).read_bytes(), 8, b""
    while at < len(data):
        size, name = struct.unpack_from(">I4s", data, at)
        if name == b"IDAT":
            packed += data[at + 8:at + 8 + size]
        at += size + 12
    return data[16:29], zlib.decompress(packed)


def toml(file):
    try:
        return tomllib.loads(file.read_text(encoding="utf-8"))
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as problem:
        raise Problem(f"{file.parent.name}/{file.name} não é um TOML certo: {problem}") from None


def check_papers(folder):
    """Os defeitos de arquivo, documento, ficha e parte comum."""
    story = (folder / "eventos").is_dir()
    wrong = [f"falta {name}" for name in (STORY if story else NEEDS) if not (folder / name).is_file()]
    wrong += [f"falta {what}" for what, pattern in (("um evento em eventos/", "eventos/*.evento.toml") if story else ("uma regra em regras/", "regras/*.lua"), ("um teste das regras em testes/", "testes/*.lua")) if not list(folder.glob(pattern))]
    if wrong:
        return wrong
    for name, parts in PARTS.items():
        text = (folder / name).read_text(encoding="utf-8")
        wrong += [f'{name}: falta a parte "{part}"' for part in parts if part not in text]
    project = toml(folder / "projeto.toml").get("projeto", {}).get("nome", "")
    if not (kind := novo.kind_of(folder)):
        return ["não é uma demo do molde: nenhuma cena usa comum/. Crie-a com ferramentas/novo.py --demo"]
    mold = novo.MOLDS / novo.KINDS[kind][-1]
    rules = folder / "regras/jogo.lua"
    if not rules.exists() or novo.body(rules) != novo.body(mold / "regras/jogo.lua"):  # não é mais o jogo do molde: o texto também não pode ser
        for name in PARTS:
            if (folder / name).read_text(encoding="utf-8") == novo.written(mold / name, project, True):
                wrong.append(f"{name}: ainda é o do molde, que fala de outro jogo")
    for target, source in novo.shared(folder).items():
        if story and not target.exists():                    # desta, só o que ela usa
            continue
        if not target.exists() or novo.body(target) != novo.body(source):
            state = "é igual em todas as demos, e este é outro" if target.exists() else "falta"
            wrong.append(f"{target.relative_to(folder)}: {state}. Ponha o do molde com: python3 ferramentas/novo.py --comum {folder}")
    wrong += [f"{file.relative_to(folder)}: é o anterior, que novo.py --comum guardou. Veja se havia nele algo seu, e apague" for file in sorted(folder.glob(f"comum/*{novo.BEFORE}*"))]
    wrong += check_screens(folder, STORY_BACK if story else BACK)
    cards = {card.get("nome"): card for card in toml(folder / "fichas.toml").get("arquivo", [])}
    for file in sorted(path for path in folder.rglob("*") if path.suffix in novo.MEDIA):
        name = file.relative_to(folder).as_posix()
        card = cards.pop(name, None)
        if not card or not all(card.get(field) for field in ("autor", "origem", "licenca", "para")):
            wrong.append(f"{name}: sem ficha completa em fichas.toml, com nome, autor, origem, licenca e para")
        elif card["licenca"] not in OPEN_ART + (("OFL-1.1",) if file.suffix in (".ttf", ".otf") else ()):
            wrong.append(f"{name}: a licença {card['licenca']} não serve; use {', '.join(OPEN_ART)}")
    wrong += [f"fichas.toml: {name} não está na pasta" for name in cards]
    return wrong + check_art(folder)


def check_screens(folder, back=BACK):
    """Esc não joga pela pessoa: numa tela que prende, ele pausa."""
    wrong = []
    for file in sorted((folder / "telas").glob("*.tela.toml")):
        parts = toml(file)
        screen = parts.get("tela", {})
        right = back.get(file.name.removesuffix(".tela.toml"), "pausar")
        if screen.get("prende", True) and screen.get("volta") != right:
            wrong.append(f"telas/{file.name}: prende, e Esc e Start " + (f'fazem outra coisa: ponha volta = "{right}"' if right else "não têm para onde voltar: tire a volta")
                         + (", e um botão `pausar` nela" if right == "pausar" else ""))
        elif screen.get("volta") == "pausar" and parts.get("pausar", {}).get("tipo") != "botao":
            wrong.append(f'telas/{file.name}: volta = "pausar", e não há nela o botão [pausar]: Esc e Start não fariam nada')
    return wrong


def check_art(folder):
    with tempfile.TemporaryDirectory() as place:
        again = Path(place) / "demos/demo"                    # à mesma distância de motor/ que no projeto: há pintor que usa as letras de lá
        shutil.copytree(folder, again)
        (Path(place) / "motor").symlink_to(ROOT / "motor")
        done = subprocess.run([sys.executable, "-B", again / "arte/pintar.py"], capture_output=True, text=True, timeout=300)
        if done.returncode:
            said = done.stderr.strip().splitlines()
            return [f"arte/pintar.py parou: {said[-1]}" if said else f"arte/pintar.py parou sem dizer por quê, com o código {done.returncode}"]
        return [f"{file.relative_to(again)}: não é o que arte/pintar.py pinta hoje. Rode python3 {folder}/arte/pintar.py" for file in sorted((again / "arte").glob("*.png"))
                if not (folder / "arte" / file.name).exists() or pixels(file) != pixels(folder / "arte" / file.name)]


# ---- o percurso ----
def read_route(file, size=SIZE):
    """As vezes que o programa abre; cada uma, uma lista de (momentos, foto depois deles ou None)."""
    wide, high = (int(n) for n in size.split("x"))
    small = min(wide, high) / 720                            # noutra tela, o lugar se conta do meio, que é onde a mesa fica
    first = f" tela {wide} {high} 3.7795277"
    lives, moments, held = [[]], [], []

    def steps(count, more=""):
        for _ in range(count):
            moments.append(STEP + (first if not moments else "") + "".join(f" tecla {key}" for key in held) + more)

    def spot(x, y):
        return wide / 2 + (float(x) - 640) * small, high / 2 + (float(y) - 360) * small

    def tap(more):
        steps(TAP, more), steps(TAP)

    for number, line in enumerate(file.read_text(encoding="utf-8").splitlines(), 1):
        words = line.split("#")[0].split()
        if not words:
            continue
        order, rest = words[0], words[1:]
        try:
            if order == "aperta" and rest:
                for name in rest:
                    tap(f" tecla {KEYS[name]}")
            elif order == "segura" and rest:
                held += [KEYS.get(name, name) for name in rest]  # também um botão do controle, como GPAD_LEFT
            elif order == "solta" and rest:
                for name in rest:
                    held.remove(KEYS.get(name, name))
            elif order == "espera" and len(rest) == 1:
                steps(int(rest[0]))
            elif order in ("toca", "clica") and len(rest) == 2:
                x, y = spot(*rest)
                if order == "toca":
                    tap(f" dedo 1 {x:g} {y:g}")
                else:                                        # o mouse chega, aperta e fica; apertado, ele vale como o dedo -1
                    here = f" cursor {x:g} {y:g}"
                    steps(1, here), steps(TAP, f" dedo -1 {x:g} {y:g}{here}"), steps(TAP, here)
            elif order in ("arrasta", "puxa") and len(rest) == 4:
                (x0, y0), (x1, y1) = spot(*rest[:2]), spot(*rest[2:])
                places = [f"{x0 + (x1 - x0) * i / DRAG:g} {y0 + (y1 - y0) * i / DRAG:g}" for i in range(DRAG + 1)]
                for here in places:
                    steps(1, f" dedo 1 {here}" if order == "arrasta" else f" dedo -1 {here} cursor {here}")
                steps(TAP, "" if order == "arrasta" else f" cursor {places[-1]}")
            elif order == "arrasta" and len(rest) == 5:      # de um lugar a outro, e fica lá tantos passos: é andar com o dedo
                (x, y), (to_x, to_y) = spot(*rest[:2]), spot(*rest[2:4])
                steps(1, f" dedo 1 {x:g} {y:g}"), steps(int(rest[4]), f" dedo 1 {to_x:g} {to_y:g}"), steps(TAP)
            elif order == "botao" and rest:
                for name in rest:
                    tap(f" tecla {name}")
            elif order == "foto" and len(rest) == 1:
                lives[-1].append((moments, rest[0]))
                moments = []
            elif order == "reabrir" and not rest:
                lives[-1].append((moments, None))
                lives.append([])
                moments, held = [], []
            else:
                raise ValueError
        except (KeyError, ValueError):
            raise Problem(f"{file.name}, linha {number}: não entendi `{line.strip()}`. As ordens estão em ferramentas/demo.py") from None
    lives[-1].append((moments, None))
    return lives


def saved(person):
    """O que ficou na pasta da pessoa, menos a cópia de antes de cada arquivo."""
    return {path.relative_to(person).as_posix(): path.read_bytes() for path in sorted(person.rglob("*")) if path.is_file()}


def match_of(person):
    """A tabela que o jogo guardou, como em comum/menu.lua: jogo, acabou, escolhas, placar. Na demo de eventos, `acabou` é a chave de eventos/estado.toml."""
    for path in person.rglob("automatico.partida.toml"):
        kept = tomllib.loads(path.read_text(encoding="utf-8"))["dados"]["jogo"]
        if "eventos" in kept:
            return {"jogo": True, "historia": True, "acabou": '"acabou"' in kept["eventos"]}
        return json.loads(kept["tabela"]) or {}  # a tabela vazia vem como lista
    return {}


class Runner:
    """Joga o percurso sem janela."""

    def __init__(self, route, environment, place, photos=None, size=SIZE):
        self.lives, self.environment, self.place, self.photos, self.size = read_route(route, size), environment, place, photos, size

    def play(self, what, command, language="pt_BR", package=None, in_box=None):
        """Devolve o que o jogo disse, o que guardou e a última foto.

        Com `package`, a pasta do pacote aberto, tudo fica dentro dela, que é só o que a caixa vê; e `in_box(linha, idioma)` dá a linha e o ambiente de quem o abre lá."""
        folder = package / "percurso" if package else self.place / what
        person = package / "pessoa" if package else folder / "pessoa"
        last, said = folder / "fim.png", ""
        folder.mkdir()
        for life in range(len(self.lives)):
            line = [*command, *self.arguments(life, folder, package, self.photos if what == "primeira" else None)]
            if in_box:
                line, environment = in_box(line, language)
            else:
                environment = self.environment | {"XDG_DATA_HOME": str(person), "LC_ALL": f"{language}.UTF-8", "LANGUAGE": language}
            done = subprocess.run(line, env=environment, capture_output=True, text=True, timeout=300)
            if done.returncode:
                raise Problem(f"{what}: o jogo saiu com {done.returncode}: {(done.stdout + done.stderr)[-900:].strip()}")
            said += done.stdout
            match = match_of(person)
            if life < len(self.lives) - 1:
                # Depois de acabar, só se reabre uma história, e só se já se reabriu no meio: a mesa acabada não tem o que continuar.
                if not match.get("jogo") or match.get("acabou") and not (life and match.get("historia")):
                    raise Problem(f"{what}: no `reabrir` do percurso não há partida guardada no meio: {match}")
            elif match.get("acabou") is not True:
                raise Problem(f"{what}: o percurso terminou sem a partida acabar: {match}")
        return said, saved(person), last

    def arguments(self, life, folder, package, photos):
        """Os argumentos de uma vez que o programa abre: os momentos, as fotos do percurso e, na última, a do fim."""
        def seen(path):                                      # o caminho como o programa o vê: na caixa, a pasta do pacote se chama PACOTE
            return f"PACOTE/{path.relative_to(package)}" if package else str(path)
        line = ["--sem-janela", "--tela", self.size, "--semente", SEED]
        for i, (moments, photo) in enumerate(self.lives[life]):
            if moments:
                part = folder / f"{life}-{i}.txt"
                part.write_text("atelie-momentos 1\n" + "\n".join(moments) + "\n", encoding="utf-8")
                line += ["--repetir", seen(part)]
            if photo and photos:
                line += ["--foto", str(photos / f"{photo}.png")]
        return line + (["--foto", seen(folder / "fim.png")] if life == len(self.lives) - 1 else [])


def check_demo(folder, build, photos=None, size=None):
    """Os defeitos da demo, em português. Vazio: ela serve. Com `size`, só joga o percurso numa tela desse tamanho, para se olharem as fotos."""
    folder = Path(folder).resolve()
    if not folder.is_dir():
        raise Problem(f"não há a pasta {folder}")
    programs = {name: Path(build) / path for name, path in (("jogador", "jogador/jogador"), ("testar", "nucleo/testar"), ("idiomas", "nucleo/idiomas"), ("compare", "motor/atelie_compare"))}
    for path in programs.values():
        if not path.exists():
            raise Problem(f"falta compilar {path}")
    wrong = [] if size else check_papers(folder)
    if wrong:
        return wrong
    for name, what in () if size else (("testar", "os testes das regras"), ("idiomas", "os dois idiomas")):
        done = subprocess.run([programs[name], folder], capture_output=True, text=True, timeout=600)
        if done.returncode:
            wrong.append(f"{what}: {(done.stdout + done.stderr)[-900:].strip()}")
    if wrong:
        return wrong
    sys.path[:0] = [str(ROOT / "testes/motor"), str(ROOT / "testes/exportar")]
    from outside import boxed, unpack
    from virtual_screen import Screen
    import exportar
    route = folder / "testes/percurso.txt"
    if "reabrir" not in route.read_text(encoding="utf-8").split():
        return ["testes/percurso.txt: falta `reabrir`, que prova salvar e voltar no meio da partida"]
    if photos:
        photos = Path(photos).resolve()
        photos.mkdir(parents=True, exist_ok=True)

    def same(one, two):
        return subprocess.run([programs["compare"], one, two], capture_output=True).returncode == 0

    with Screen() as screen, tempfile.TemporaryDirectory() as place:
        place = Path(place)
        runner = Runner(route, dict(screen.environment), place, photos, size or SIZE)
        command = [str(programs["jogador"]), str(folder)]
        first = runner.play("primeira", command)
        if size:
            return []
        second = runner.play("segunda", command)
        if first[:2] != second[:2] or not same(first[2], second[2]):
            wrong.append("o mesmo percurso terminou de dois jeitos: " + different(first, second))
        english = runner.play("ingles", command, "en_US")
        if find_all(english[1], "partida") != find_all(first[1], "partida"):
            wrong.append("em inglês, o mesmo percurso terminou noutra partida")
        if same(first[2], english[2]):
            wrong.append("a tela do fim é igual em português e em inglês: o texto dela não vem de idiomas/")
        with contextlib.redirect_stdout(io.StringIO()) as said:
            package = exportar.export(programs["jogador"], folder, out=place / "pacotes")
        wrong += [f"ao exportar: {line.strip()}" for line in said.getvalue().splitlines() if "não tem ficha" in line or "caminho desta máquina" in line]
        opened = unpack(package, place / "aberto")

        def line_in_box(line, language):
            line, environment = boxed(opened, line, DISPLAY=screen.name, LC_ALL=f"{language}.UTF-8", LANGUAGE=language)
            environment["XDG_DATA_HOME"] = "/outra pasta/pessoa" if line[0] == "bwrap" else str(opened / "pessoa")
            return line, environment
        third = runner.play("pacote", ["PACOTE/jogar"], package=opened, in_box=line_in_box)
        if first[:2] != third[:2] or not same(first[2], third[2]):
            wrong.append("exportado e aberto de outra pasta, o percurso terminou de outro jeito: " + different(first, third))
    return wrong


def find_all(kept, kind):
    return {name: data for name, data in kept.items() if f".{kind}." in name}


def different(one, two):
    if one[0] != two[0]:
        return f"o jogo disse {one[0][-200:]!r} e depois {two[0][-200:]!r}"
    names = [name for name in sorted({*one[1], *two[1]}) if one[1].get(name) != two[1].get(name)]
    return f"mudou {', '.join(names)}" if names else "a foto do fim é outra"


def build_folder():
    return Path(os.environ.get("ATELIE_BUILD", ROOT / "build"))
