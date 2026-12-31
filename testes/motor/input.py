# SPDX-License-Identifier: MIT
"""Aperta teclas e mexe o mouse numa tela virtual e confere o que o programa entendeu; depois repete a gravação disso, sem tela. Uso: input.py <programa>"""
import signal, subprocess, sys, tempfile, time
from pathlib import Path

from virtual_screen import Program, Screen

with Screen() as t, tempfile.TemporaryDirectory() as folder:
    record = Path(folder, "momentos.txt")
    p = Program(sys.argv[1], t, "--gravar", record)
    actions = lambda: [line for line in p.said() if line.startswith("ação")]
    moved = lambda: [int(v) for v in (p.last("andou") or "andou 0 0").split()[1:]]
    p.expect(lambda: "PRONTO" in p.said(), "o programa abriu", 20)
    t.connect(), t.focus(), t.move_to(400, 300), time.sleep(.2)

    t.key("w", True), t.key("Shift_L", True)
    p.expect(lambda: p.last("teclas") in ("teclas W+LSHIFT", "teclas LSHIFT+W"), "duas teclas juntas")
    t.key("w", False), t.key("Shift_L", False)
    p.expect(lambda: p.last("teclas") == "teclas", "as duas soltas")
    p.expect(lambda: f"letra {ord('w')}" in p.said(), "a letra digitada")
    if t.has_accents:                                    # com o motor sem conserto, a tecla do acento derruba o programa
        p.p.send_signal(signal.SIGSTOP)                   # tudo chega num quadro só, como quando ele demora
        t.tap("dead_acute"), t.tap("a"), t.tap("dead_tilde"), t.tap("o"), t.button(3)
        p.p.send_signal(signal.SIGCONT)
        p.expect(lambda: [l for l in p.said() if l.startswith("letra")][-2:] == [f"letra {ord('á')}", f"letra {ord('õ')}"], "acento de tecla morta junta com a letra")
        p.expect(lambda: any(set("AO") | {"MOUSE_2"} == set(line.removeprefix("teclas ").split("+")) for line in p.said()) and p.last("teclas") == "teclas", "batida mais curta que o quadro vale, e solta no quadro seguinte")
    else:
        print("sem setxkbmap: o acento não foi conferido")

    t.move_by(30, 0), t.move_by(-30, 0)
    assert moved() == [0, 0], "o mouse solto não conta"

    t.tap("space"), t.tap("d")
    p.expect(lambda: actions() == ["ação pula -1 -1", "ação pula acabou", "ação anda -1 -1", "ação anda acabou"], "a ação responde ao teclado")
    t.button(3), time.sleep(.1)
    assert len(actions()) == 4, "o botão da direita não é dedo"
    t.button(1), time.sleep(.2)
    def walk(times, dx, dy):
        """Espera o programa de 200 em 200 pontos: num quadro que demora, o cursor bate na borda da tela antes de voltar ao meio."""
        for i in range(1, times + 1):
            start = moved()[0] if i % 4 == 1 else start
            t.move_by(dx, dy)
            if i % 4 == 0:
                p.wait(lambda: abs(moved()[0] - start) >= abs(dx) * 4 - 20, 1)
    walk(60, 50, 0)                                       # 3000 pontos para o lado, numa tela de 1280
    p.expect(lambda: abs(moved()[0] - 3000) <= 60 and abs(moved()[1]) <= 5, "olhar para além da borda da tela")
    walk(40, -50, 10)
    p.expect(lambda: abs(moved()[0] - 1000) <= 60 and abs(moved()[1] - 400) <= 20, "e voltar, também para baixo")
    t.tap("F5"), t.tap("F5")
    p.expect(lambda: "solto" in p.said(), "o mouse solta")
    # com o mouse solto, o botão da esquerda é um dedo; antes ele prendia
    before = len(actions())
    t.key("F6", True), t.key("F6", False)
    t.button(1)
    p.expect(lambda: len(actions()) == before + 2 and actions()[before].startswith("ação pula") and "-1" not in actions()[before], "o mesmo pulo, com o clique")
    t.hold(1, True)
    for _ in range(8):
        t.move_by(10, 0)
    p.expect(lambda: actions()[-1].startswith("ação anda") and "acabou" not in actions()[-1], "o mesmo andar, arrastando")
    time.sleep(.5), t.hold(1, False)
    p.expect(lambda: actions()[-1] == "ação anda acabou", "e para, ao soltar")
    t.hold(1, True), t.move_by(60, 0), t.move_by(60, 0), t.hold(1, False)
    p.expect(lambda: "ação desliza acabou" in actions(), "arrastar depressa e soltar desliza")
    assert sum(line.startswith("ação desliza") for line in actions()) == 2, "devagar também deslizou"
    before = len(actions())
    t.hold(1, True), time.sleep(.1), t.key("F7", True)
    p.expect(lambda: "travou" in p.said(), "o programa trava por um segundo")
    t.key("F7", False), t.hold(1, False), time.sleep(1.2)
    assert len(actions()) == before, "segurar enquanto o programa trava contou como toque"
    t.tap("Escape")
    p.ends_well()

    again = subprocess.run([sys.argv[1], "--sem-janela", "--tela", "800x600", record], capture_output=True, text=True, timeout=30)
    assert again.returncode == 0, again.stderr
    assert [line for line in again.stdout.splitlines() if line.startswith("ação")] == actions(), f"a gravação repetida deu outra coisa: {again.stdout}"
    print(f"certo: as {len(actions())} linhas de ação se repetem da gravação, sem tela")
    wrong = subprocess.run([sys.argv[1], "--sem-janela", "--tela", "640x480", record], capture_output=True, text=True, timeout=30)
    assert wrong.returncode == 1 and "foi gravado em 800x600" in wrong.stderr, wrong.stderr
    record.write_text(record.read_text() + "0.016 tela 1280 720 4\n")
    wrong = subprocess.run([sys.argv[1], "--sem-janela", "--tela", "800x600", record], capture_output=True, text=True, timeout=30)
    assert wrong.returncode == 1 and "mudou de tamanho no meio" in wrong.stderr, wrong.stderr
