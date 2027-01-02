# SPDX-License-Identifier: MIT
"""A tela de provas na janela, pelo teclado: na pasta do projeto, F9 a abre, para o jogo, liga uma chave e escreve um número com o teclado numérico; no pacote exportado, F9 não faz nada.
E o percurso gravado na janela, com a tela aberta no meio, acaba igual quando se repete.
O título da janela sai com os acentos certos.
Uso: trial.py <jogador>"""
import contextlib
import io
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent / "motor"), str(HERE.parent / "exportar"), str(HERE.parents[1] / "ferramentas")]
from outside import boxed, unpack  # noqa: E402
from virtual_screen import Program, Screen  # noqa: E402
import exportar  # noqa: E402

FILES = {
    "projeto.toml": '[projeto]\nformato = 1\nnome = "Prova de ação"\ncena = "a.cena.toml"\npontos_por_metro = 20\n',
    "a.cena.toml": '[cena]\nformato = 1\ntipo = "2d"\nscript.arquivo = "a.lua"\n\n[camera]\ncamera.altura = 360\n',
    "a.lua": "local n = 0\nfunction passo() n = n + 1 if n % 10 == 0 then dizer('passo ' .. n .. ' ' .. variavel('conta') .. ' ' .. tostring(chave('ponte'))) end end\n",
    "eventos/estado.toml": '[estado]\nformato = 1\n\n[chaves]\nponte = "A ponte caiu"\nporta = "A porta abriu"\n\n[variaveis]\nconta = "A conta"\n',
}
PAD = (("End Begin Down", 152), ("Subtract End Down Next Left Begin Right Home Up Prior Insert Delete Begin", -1234567890.5))  # o nome de cada tecla sem o NumLock: 1 5 2, e as onze com o menos


def play(screen, program, *options, finds, changes=True):
    p = Program(program, screen, *options)
    screen.program = None                                  # o jogador não responde a quem bate: cada tecla fica apertada um pouco
    screen.connect()
    p.expect(lambda: p.last("passo"), "o jogo anda")
    screen.focus()

    def press(*names):
        for name in names:
            screen.key(name, True), time.sleep(.2), screen.key(name, False), time.sleep(.2)

    def moves(seconds=1):
        before = p.last("passo")
        return p.wait(lambda: p.last("passo") != before, seconds)

    assert screen.title() == "Prova de ação", f"o título da janela saiu como {screen.title()!r}"
    press("F9")
    if finds:
        assert not moves(), "com a tela de provas, o jogo não parou"
        press("p", "o", "n"), time.sleep(1), press("Escape")
        assert moves(20), "ao fechar, o jogo não voltou"
        if changes:
            press("F9", "p", "o", "n", "Return", "Escape")
            p.expect(lambda: p.last("passo").endswith("true"), "a chave ligada vale ao voltar")
            press("F9", "Tab", "Escape")                     # a tela volta na aba em que ficou: a das variáveis
            for keys, number in PAD:
                press("F9", "Return", *(f"KP_{k}" for k in keys.split()), "KP_Enter", "Escape")
                p.expect(lambda: float(p.last("passo").split()[-2]) == number, f"as teclas {keys} do teclado numérico dão {number}")  # noqa: B023
    else:
        assert moves(20), "no pacote, F9 parou o jogo"
        press("p", "o", "n", "Return"), time.sleep(.5)
        assert p.last("passo").endswith("false"), "no pacote, deu para ligar a chave"
        print("certo: no pacote a tela de provas não existe")
    p.p.terminate(), p.p.wait()
    return p.last("passo")


player = Path(sys.argv[1])
with Screen() as screen, tempfile.TemporaryDirectory() as place:
    place = Path(place)
    game = place / "jogo"
    for name, text in FILES.items():
        (game / name).parent.mkdir(parents=True, exist_ok=True), (game / name).write_text(text, encoding="utf-8")
    screen.environment |= {"XDG_DATA_HOME": str(place / "pessoa"), "LC_ALL": "pt_BR.UTF-8"}
    play(screen, player, game, "--tela", "640x360", finds=True)
    tape = place / "percurso.txt"
    seen = play(screen, player, game, "--tela", "640x360", "--gravar", tape, finds=True, changes=False)
    again = subprocess.run([player, game, "--sem-janela", "--tela", "640x360", "--repetir", tape], env=screen.environment, capture_output=True, text=True, timeout=120)
    steps = [line for line in again.stdout.splitlines() if "passo" in line]
    assert again.returncode == 0 and steps, again.stdout + again.stderr
    many = [int(line.split("passo")[1].split()[0]) for line in (seen, steps[-1])]
    assert seen in steps and 0 <= many[1] - many[0] <= 10, f"o percurso com a tela aberta no meio não acaba igual: {seen}, e repetido, {steps[-1]}"  # a janela se fecha de fora: um passo a mais pode ter sido gravado
    with contextlib.redirect_stdout(io.StringIO()):
        folder = unpack(exportar.export(player, game, out=place / "pacotes"), place / "aberto")
    assert not list(folder.rglob("provas.txt")), "o pacote levou o arquivo que abre a tela de provas"
    line, environment = boxed(folder, ["PACOTE/jogar", "--tela", "640x360"], DISPLAY=screen.name, LC_ALL="pt_BR.UTF-8")
    screen.environment = environment | {"XDG_DATA_HOME": "/outra pasta/pessoa" if line[0] == "bwrap" else str(folder / "pessoa")}
    play(screen, line[0], *line[1:], finds=False)
print("tudo certo")
