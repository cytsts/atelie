# SPDX-License-Identifier: MIT
"""O molde das demos e a conferência delas: as duas recém-criadas passam sem edição, e cada estrago é recusado com o motivo certo. E o jogo da velha por duas pessoas, só com o dedo.
Uso: demos.py <PASTA DO build>"""
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "ferramentas"), str(ROOT / "testes/motor")]
import demo  # noqa: E402
import novo  # noqa: E402
from comum import Problem  # noqa: E402
from virtual_screen import Screen  # noqa: E402

BUILD = Path(sys.argv[1])


def change(file, old, new):
    text = file.read_text(encoding="utf-8")
    assert old in text, f"{file.name} não tem mais: {old}"
    file.write_text(text.replace(old, new), encoding="utf-8")


def add(file, text):
    file.write_text(file.read_text(encoding="utf-8") + text, encoding="utf-8")


def spoil(image):
    data = bytearray(novo.arte_2d.PICTURES["ceu.png"]().png())
    image.write_bytes(data)


TURN = """[tela]
formato = 1
comeca = "pronto"
volta = "pausar"

[quadro]
tipo = "caixa"

[pronto]
tipo = "botao"
em = "quadro"
texto = "@menu.jogar"

[pausar]
tipo = "botao"
em = "quadro"
texto = "@jogo.pausar"
"""


NOTICE = """local fora, visto, tentativas, motivo = setmetatable({}, {__index = _G}), {}, 0, nil
function fora.guardar() tentativas = tentativas + 1 return motivo end
function fora.mudar_na_tela(nome, campo, valor, tela) visto[#visto + 1] = tela .. "." .. nome .. "." .. campo .. "=" .. tostring(valor) end
teste("sem-guardar aparece, some e volta", function()
  local salvar = incluir("comum/partida.lua", fora)
  local function vez(qual, telas, espera)
    motivo, visto = qual, {}
    assert(salvar.guarda({}, telas) == qual, "não devolveu o motivo")
    assert(table.concat(visto, " ") == espera, table.concat(visto, " "))
  end
  vez(nil, nil, "placar.sem-guardar.visivel=false fim.sem-guardar.visivel=false")
  vez("cheio", nil, "placar.sem-guardar.visivel=true fim.sem-guardar.visivel=true")
  vez("cheio", nil, "")
  vez(nil, {"fases"}, "fases.sem-guardar.visivel=false")
  vez("cheio", {"fases"}, "fases.sem-guardar.visivel=true")
  assert(tentativas == 5)
end)
"""


def with_turn(folder, back="pausar"):
    """Uma tela que prende antes de cada partida, como a de passar o aparelho."""
    (folder / "telas/passa.tela.toml").write_text(TURN.replace('volta = "pausar"\n', f'volta = "{back}"\n' if back else ""), encoding="utf-8")


# O estrago, e um pedaço do motivo que tem de aparecer.
WRONG = {
    "sem o passo a passo": (lambda d: (d / "COMO-FOI-FEITO.md").unlink(), "falta COMO-FOI-FEITO.md"),
    "sem uma parte do README": (lambda d: change(d / "README.md", "## Créditos", "## Fim"), '"## Créditos"'),
    "regra nova com o texto do molde": (lambda d: change(d / "regras/jogo.lua", "palitos = 13", "palitos = 12"), "README.md: ainda é o do molde"),
    "parte comum mexida": (lambda d: add(d / "comum/mesa.lua", "-- meu\n"), "comum/mesa.lua: é igual em todas"),
    "parte comum que falta": (lambda d: (d / "comum/mesa.lua").unlink(), "comum/mesa.lua: falta. Ponha"),
    "sem comum/ nenhuma": (lambda d: shutil.rmtree(d / "comum"), "comum/mesa.lua: falta. Ponha"),
    "o anterior esquecido": (lambda d: shutil.copyfile(d / "comum/menu.lua", d / "comum/menu.lua.antes"), "comum/menu.lua.antes: é o anterior"),
    "pintar que sai calado": (lambda d: (d / "arte/pintar.py").write_text("raise SystemExit(3)\n"), "arte/pintar.py parou sem dizer por quê, com o código 3"),
    "ficha que não é TOML": (lambda d: add(d / "fichas.toml", "isto não\n"), "fichas.toml não é um TOML certo"),
    "tela que não é TOML": (lambda d: add(d / "telas/fim.tela.toml", "isto não\n"), "telas/fim.tela.toml não é um TOML certo"),
    "imagem sem ficha": (lambda d: shutil.copyfile(d / "arte/palito.png", d / "arte/outra.png"), "arte/outra.png: sem ficha"),
    "licença que não serve": (lambda d: change(d / "fichas.toml", "CC0-1.0", "CC-BY-NC-4.0"), "a licença CC-BY-NC-4.0 não serve"),
    "ficha sem arquivo": (lambda d: (d / "som/voltar.wav").unlink(), "som/voltar.wav não está na pasta"),
    "imagem que o pincel não pinta": (lambda d: spoil(d / "arte/palito.png"), "não é o que arte/pintar.py pinta"),
    "tela que prende sem volta": (lambda d: with_turn(d, None), 'telas/passa.tela.toml: prende, e Esc e Start fazem outra coisa: ponha volta = "pausar"'),
    "Esc que avança o jogo": (lambda d: with_turn(d, "pronto"), 'ponha volta = "pausar"'),
    "Esc que aciona um botão que não há": (lambda d: [with_turn(d), change(d / "telas/passa.tela.toml", "[pausar]", "[parar]")], "não há nela o botão [pausar]"),
    "regra que não passa no teste": (lambda d: change(d / "testes/jogo.lua", "== 1 and jogo.vez", "== 2 and jogo.vez"), "os testes das regras"),
    "texto sem tradução": (lambda d: change(d / "idiomas/en.idioma.toml", 'jogo.desfazer = "Undo"\n', ""), "os dois idiomas"),
    "sem sair no meio": (lambda d: change(d / "testes/percurso.txt", "reabrir\n", ""), "falta `reabrir`"),
    "que não chega ao fim": (lambda d: change(d / "testes/percurso.txt", "aperta esquerda pular\n", "espera 1\n"), "sem a partida acabar"),
    "que não guarda": (lambda d: change(d / "scripts/jogo.lua", "  salvar.guarda(partida)\n", "  salvar.guarda({})\n"), "não há partida guardada no meio"),
    "ordem que não existe": (lambda d: add(d / "testes/percurso.txt", "pula\n"), "não entendi `pula`"),
    "que termina de dois jeitos": (lambda d: change(d / "scripts/jogo.lua", "  partida.jogo = jogo\n", "  partida.jogo = jogo\n  partida.sempre = tostring({})\n"), "terminou de dois jeitos"),
    "fim com o texto no script": (lambda d: [change(d / "scripts/jogo.lua", '"@fim.ganhou_" ..', '"Fim" ..'), change(d / "scripts/jogo.lua", '(quem == 1 and "@fim.ganhou" or "@fim.perdeu")', '"Fim"'),
                                            change(d / "scripts/jogo.lua", 'mudar_na_tela("detalhe"', '_ = 0 -- '), change(d / "telas/fim.tela.toml", "@fim.de_novo", "De novo"),
                                            change(d / "telas/fim.tela.toml", "@pausa.menu", "Menu")], "é igual em português e em inglês"),
    "script que para": (lambda d: change(d / "scripts/jogo.lua", 'tocar("som/peca.wav")', 'tocar("som/peca.wav") nada()'), "o jogo saiu com"),
}


def refused(folder):
    try:
        return "\n".join(demo.check_demo(folder, BUILD))
    except Problem as problem:
        return str(problem)


with Screen() as screen, tempfile.TemporaryDirectory() as place:
    place = Path(place)
    made = {kind: novo.create_demo(name, place, kind) for name, kind in (("Palitos de fogo", "mesa"), ("Três moedas", "acao"))}
    for kind, folder in made.items():
        assert (wrong := refused(folder)) == "", f"a de {kind}, recém-criada: {wrong}"

    # Numa pasta que já tem as regras, nada se troca, e as do molde não entram.
    old = place / "damas"
    (old / "regras").mkdir(parents=True), (old / "regras/rules.lua").write_text("return {}\n"), (old / "README.md").write_text("meu\n")
    novo.create_demo("Damas", place, "mesa")
    assert (old / "README.md").read_text() == "meu\n" and not (old / "regras/jogo.lua").exists() and not (old / "testes/jogo.lua").exists() and (old / "telas/menu.tela.toml").exists(), "trocou ou misturou o que havia"

    # Nem a arte e os sons: entra só o que falta, e só ele ganha ficha. A que já havia é de outra pessoa, e isso se diz.
    art, mine = place / "xadrez", {"arte/fundo.png": b"meu fundo", "arte/rei.png": b"meu rei", "som/clique.wav": b"meu clique"}
    for file, data in mine.items():
        (art / file).parent.mkdir(parents=True, exist_ok=True), (art / file).write_bytes(data)
    said = subprocess.run([sys.executable, "-B", ROOT / "ferramentas/novo.py", "Xadrez", "--demo", "mesa", "--em", place], capture_output=True, text=True, check=True).stdout
    assert all((art / file).read_bytes() == data for file, data in mine.items()), "trocou arte que já havia"
    assert (art / "arte/foco.png").exists() and (art / "som/peca.wav").exists(), "não trouxe a arte que faltava"
    assert novo.without_card(art) == sorted(mine) and all(file in said for file in mine), f"deu ficha do Ateliê à arte da pessoa, ou não avisou: {said}"
    cards = '# minhas\n[[arquivo]]\nnome = "arte/rei.png"\nautor = "Eu"\n'
    (art / "fichas.toml").write_text(cards), (art / "arte/foco.png").unlink(), novo.create_demo("Xadrez", place, "mesa")
    text = (art / "fichas.toml").read_text()
    assert text.startswith(cards) and text.count("[[arquivo]]") == 2 and '"arte/foco.png"' in text, f"mexeu nas fichas que havia: {text}"

    # Com fichas.toml quebrado, nada entra: se entrasse, na vez seguinte o que é do molde passaria por arte da pessoa.
    torn = place / "gamao"
    (torn / "arte").mkdir(parents=True), (torn / "arte/dado.png").write_bytes(b"meu dado"), (torn / "fichas.toml").write_text("isto não\n")
    line = [sys.executable, "-B", ROOT / "ferramentas/novo.py", "Gamão", "--demo", "mesa", "--em", place]
    done = subprocess.run(line, capture_output=True, text=True)
    assert done.returncode and "não é um TOML certo" in done.stderr and sorted(path.name for path in torn.rglob("*")) == ["arte", "dado.png", "fichas.toml"], f"trouxe algo sem poder dar ficha: {done}"
    (torn / "fichas.toml").write_text("")
    said = subprocess.run(line, capture_output=True, text=True, check=True).stdout
    assert novo.without_card(torn) == ["arte/dado.png"] and "de quem é: arte/dado.png. " in said, f"consertado, não deu ficha ao que é do molde: {said}"

    # --comum diz cada arquivo que trocou ou repôs, guarda o que era diferente, e sabe que é de mesa sem comum/mesa.lua.
    menu = old / "comum/menu.lua"
    (old / "comum/mesa.lua").unlink()
    for edition in ("som/outro.wav", "som/mais-um.wav"):
        change(menu, "som/clique.wav", edition)
        done = "\n".join(novo.refresh(old))
        assert novo.body(menu) == novo.body(novo.MOLDS / "demo/comum/menu.lua") and (old / "comum/mesa.lua").exists(), "--comum não pôs o do molde"
        assert "menu.lua: trocado" in done and ("mesa.lua: faltava" in done) == (edition == "som/outro.wav") and "pausa.lua" not in done, f"--comum não disse o que fez: {done}"
    assert "outro.wav" in (old / "comum/menu.lua.antes").read_text() and "mais-um.wav" in (old / "comum/menu.lua.antes-2").read_text(), "perdeu a edição da pessoa"
    assert novo.refresh(old) == [], "sem nada a trocar, --comum trocou"

    for name, (break_it, reason) in WRONG.items():
        folder = place / "estragada" / "palitos"
        shutil.copytree(made["mesa"], folder), break_it(folder)
        said = refused(folder)
        assert reason in said, f"{name}: devia recusar com {reason!r}, e disse {said!r}"
        shutil.rmtree(folder.parent)

    # Numa tela que prende, Esc pausa, seguir volta a ela, e nada se joga: a partida acaba como a do molde.
    def ends(folder, name):
        runner = demo.Runner(folder / "testes/percurso.txt", dict(screen.environment), place)
        runner.play(name, [str(BUILD / "jogador/jogador"), str(folder)])
        return demo.match_of(place / name / "pessoa")
    folder = place / "com-tela" / "palitos"
    shutil.copytree(made["mesa"], folder), with_turn(folder)
    change(folder / "scripts/jogo.lua", '  abrir_tela("placar")\n', '  abrir_tela("placar")\n  abrir_tela("passa")\n')
    change(folder / "scripts/jogo.lua", "function acionou(nome)\n", 'function acionou(nome)\n  if nome == "pronto" then fechar_tela("passa") partida.sempre = (partida.sempre or 0) + 1 end\n')
    for photo in ("jogando", "continuou"):
        change(folder / "testes/percurso.txt", f"foto {photo}\n", "aperta pausa\nespera 5\naperta pular\nespera 5\naperta pular\nespera 5\n")
    plain, asked = ends(made["mesa"], "sem-tela"), ends(folder, "tela-que-prende")
    assert asked.pop("sempre") == 2 and asked == plain, f"Esc jogou pela pessoa: {asked}, e não {plain}"
    assert not demo.check_screens(folder), demo.check_screens(folder)

    # Sem poder guardar, a partida não abre, e uma tela diz por quê. Aqui a pasta da pessoa é um arquivo.
    photos = BUILD / "fotos-demos/sem-gravar"
    photos.mkdir(parents=True, exist_ok=True)
    full, route = place / "cheio", place / "sem-gravar.txt"
    full.write_text("")
    route.write_text("espera 30\naperta pular\nespera 5\naperta pular\nespera 40\nfoto aviso\naperta pausa\nespera 10\nfoto voltou\naperta pausa\nespera 10\n", encoding="utf-8")
    runner = demo.Runner(route, dict(screen.environment), place, photos)
    for language in ("pt_BR", "en_US"):
        out = place / language
        out.mkdir()
        line = [BUILD / "jogador/jogador", made["mesa"], *runner.arguments(0, out, None, photos if language == "pt_BR" else None)]
        done = subprocess.run(line, env=runner.environment | {"XDG_DATA_HOME": str(full), "LC_ALL": f"{language}.UTF-8", "LANGUAGE": language}, capture_output=True, text=True, timeout=300)
        assert done.returncode == 0 and "não guardou: " in done.stdout + done.stderr, f"sem gravar, em {language}: {done.returncode} {done.stdout} {done.stderr}"

    # No meio da partida, sem poder guardar, o jogo segue até o fim e avisa na tela; quando volta a dar, o aviso some. Nos dois moldes e nos dois idiomas, no disco de verdade.
    for kind, folder in made.items():
        shots = photos / f"no-meio-{kind}"
        shots.mkdir(exist_ok=True)
        for language in ("pt_BR", "en_US"):
            out = place / f"no-meio-{kind}-{language}"
            out.mkdir()
            person = out / "pessoa"
            environment = runner.environment | {"XDG_DATA_HOME": str(person), "LC_ALL": f"{language}.UTF-8", "LANGUAGE": language}
            played = demo.Runner(folder / "testes/percurso.txt", dict(screen.environment), place)

            def life(number, shots=None):
                line = [BUILD / "jogador/jogador", folder, *played.arguments(number, out, None, shots)]
                done = subprocess.run(line, env=environment, capture_output=True, text=True, timeout=300)
                assert done.returncode == 0, f"{kind}, em {language}: {done.stdout} {done.stderr}"
                return done.stdout + done.stderr
            assert "não guardou" not in life(0), f"{kind}: disse que não guardou, com o disco bom"
            before, saves = demo.match_of(person), next(person.rglob("*.partida.toml")).parent
            saves.chmod(0o555)
            try:
                said = life(len(played.lives) - 1, shots if language == "pt_BR" else None)
            finally:
                saves.chmod(0o755)
            assert said.count("não guardou: ") == 1, f"{kind}, sem permissão no meio: devia dizer uma vez, e disse {said}"
            assert demo.match_of(person) == before, f"{kind}: sem permissão, a partida guardada mudou"
            last = (out / "fim.png").read_bytes()
            life(len(played.lives) - 1)
            assert demo.match_of(person).get("acabou") is True and (out / "fim.png").read_bytes() != last, f"{kind}: o fim é igual com o aviso e sem ele"
            (shots / f"fim-{language}.png").write_bytes(last)

    # O aviso aparece ao falhar, some quando volta a dar e aparece de novo se falhar outra vez; e cada vez é uma tentativa.
    folder = place / "aviso" / "palitos"
    shutil.copytree(made["mesa"], folder)
    (folder / "testes/aviso.lua").write_text(NOTICE, encoding="utf-8")
    done = subprocess.run([BUILD / "nucleo/testar", folder, "--so", "sem-guardar"], capture_output=True, text=True, timeout=300)
    assert done.returncode == 0 and "1 teste" in done.stdout, done.stdout + done.stderr

    # O mesmo no Jogar de novo do fim: não reabre a partida que acabou.
    folder = place / "disco-cheio" / "palitos"
    shutil.copytree(made["mesa"], folder)
    change(folder / "comum/partida.lua", "local motivo = guardar(guardada)", 'local motivo = guardada.placar and "disco cheio" or guardar(guardada)')
    add(folder / "testes/percurso.txt", "aperta pular\nespera 40\nfoto fim-aviso\naperta pular\nespera 10\nfoto fim-voltou\n")
    runner = demo.Runner(folder / "testes/percurso.txt", dict(screen.environment), place, photos)
    said, _kept, _last = runner.play("primeira", [str(BUILD / "jogador/jogador"), str(folder)])
    assert "não guardou: disco cheio" in said, f"Jogar de novo não disse que não guardou: {said}"
    shutil.rmtree(place / "primeira")

    # No fim, B, Esc e Start vão ao menu, e Backspace não faz nada: com a tela ainda aberta, espaço é Jogar de novo, e a partida guardada já é outra.
    for order, stays in (("aperta voltar", True), ("botao GPAD_B", False), ("botao K_ESCAPE", False), ("botao GPAD_START", False)):
        route = place / "no-fim.txt"
        route.write_text((made["mesa"] / "testes/percurso.txt").read_text(encoding="utf-8") + f"\n{order}\nespera 40\naperta pular\nespera 40\n", encoding="utf-8")
        try:
            demo.Runner(route, dict(screen.environment), place).play(f"no-fim {order}", [str(BUILD / "jogador/jogador"), str(made["mesa"])])
            stayed = False
        except Problem as problem:
            assert "sem a partida acabar" in str(problem), problem
            stayed = True
        assert stayed == stays, f"no fim, `{order}` devia {'deixar a tela aberta' if stays else 'ir ao menu'}"

    # Duas pessoas, só com o dedo, até dar velha: desfazer volta um lance só.
    game, route = ROOT / "demos/jogo-da-velha", place / "percurso.txt"
    cell = {n: f"toca {446 + (n - 1) % 3 * 194} {166 + (n - 1) // 3 * 194}\nespera 40\n" for n in range(1, 10)}
    buttons = {"duas pessoas": "toca 640 159", "jogar": "toca 640 456", "desfazer": "toca 120 600"}
    route.write_text("espera 30\ntoca 640 361\nespera 10\n" + f"{buttons['duas pessoas']}\nespera 5\nfoto duas\n{buttons['jogar']}\nespera 40\n" + cell[1] + cell[9] + f"foto jogadas\n{buttons['desfazer']}\nespera 40\nreabrir\nespera 30\n"
                     "aperta pular\nespera 40\n" + "".join(cell[n] for n in (5, 5, 3, 2, 8, 4, 6, 9, 7)) + "espera 60\n", encoding="utf-8")
    photos = BUILD / "fotos-demos/duas-pessoas"
    photos.mkdir(parents=True, exist_ok=True)
    runner = demo.Runner(route, dict(screen.environment), place, photos)
    _said, kept, _last = runner.play("primeira", [str(BUILD / "jogador/jogador"), str(game)])
    match = demo.match_of(place / "primeira/pessoa")
    assert match["escolhas"]["adversario"] == 2 and match["jogo"]["moves"] == [1, 5, 3, 2, 8, 4, 6, 9, 7] and match["placar"] == {"wins": [0, 0], "draws": 1, "first": 2}, json.dumps(match)
print("tudo certo")
