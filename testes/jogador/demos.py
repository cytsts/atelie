# SPDX-License-Identifier: MIT
"""O molde das demos e a conferência delas: as duas recém-criadas passam sem edição, e cada estrago é recusado com o motivo certo. E o jogo da velha por duas pessoas, só com o dedo.
Uso: demos.py <PASTA DO build>"""
import json
import shutil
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


def with_turn(folder, back="pausar"):
    """Uma tela que prende antes de cada partida, como a de passar o aparelho."""
    (folder / "telas/passa.tela.toml").write_text(TURN.replace('volta = "pausar"\n', f'volta = "{back}"\n' if back else ""), encoding="utf-8")


# O estrago, e um pedaço do motivo que tem de aparecer.
WRONG = {
    "sem o passo a passo": (lambda d: (d / "COMO-FOI-FEITO.md").unlink(), "falta COMO-FOI-FEITO.md"),
    "sem uma parte do README": (lambda d: change(d / "README.md", "## Créditos", "## Fim"), '"## Créditos"'),
    "regra nova com o texto do molde": (lambda d: change(d / "regras/jogo.lua", "palitos = 13", "palitos = 12"), "README.md: ainda é o do molde"),
    "parte comum mexida": (lambda d: add(d / "comum/mesa.lua", "-- meu\n"), "novo.py --comum"),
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
    "que não guarda": (lambda d: change(d / "scripts/jogo.lua", "  local motivo = guardar(partida)\n", "  local motivo = guardar({})\n"), "não há partida guardada no meio"),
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
    change(old / "comum/menu.lua", "som/clique.wav", "som/outro.wav"), novo.refresh(old)
    assert demo.body(old / "comum/menu.lua") == demo.body(novo.MOLDS / "demo/comum/menu.lua"), "--comum não pôs o do molde"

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
