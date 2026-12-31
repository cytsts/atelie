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
    t.connect(), t.focus(), t.move_to(400, 300)

    t.key("w", True), t.key("Shift_L", True)
    p.expect(lambda: p.last("teclas") in ("teclas W+LSHIFT", "teclas LSHIFT+W"), "duas teclas juntas")
    t.key("w", False), t.key("Shift_L", False)
    p.expect(lambda: p.last("teclas") == "teclas", "as duas soltas")
    p.expect(lambda: f"letra {ord('w')}" in p.said(), "a letra digitada")
    if t.has_accents:                                    # com o motor sem conserto, a tecla do acento derruba o programa
        p.pause()                                         # tudo chega num quadro só, como quando ele demora
        with t.without_waiting():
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
    t.button(3)
    assert len(actions()) == 4, "o botão da direita não é dedo"
    t.button(1)
    for _ in range(24):                                    # 3000 pontos para o lado, numa tela de 1280
        t.move_by(125, 0)
    p.expect(lambda: moved() == [3000, 0], "olhar para além da borda da tela")
    for _ in range(20):
        t.move_by(-100, 20)
    p.expect(lambda: moved() == [1000, 400], "e voltar, também para baixo")
    # A mão anda enquanto o cursor está voltando ao meio, e os dois chegam no mesmo quadro: só a mão conta.
    p.pause()
    with t.without_waiting():
        t.move_by(250, 0), t.tap("F7")                    # neste quadro o motor manda o cursor de volta e trava
        p.p.send_signal(signal.SIGCONT)
        p.expect(lambda: p.said().count("travou") == 1, "o programa trava por um segundo")
        t.move_by(250, 0)
    t.settle()
    p.expect(lambda: moved() == [1500, 400], "o olhar continua, mesmo com o quadro parado")
    t.tap("F5"), t.tap("F5")
    p.expect(lambda: "solto" in p.said(), "o mouse solta")
    # com o mouse solto, o botão da esquerda é um dedo; antes ele prendia
    before = len(actions())
    t.tap("F6")
    t.button(1)
    p.expect(lambda: len(actions()) == before + 2 and actions()[before].startswith("ação pula") and "-1" not in actions()[before], "o mesmo pulo, com o clique")
    t.hold(1, True), t.move_by(120, 0), t.hold(1, False)
    p.expect(lambda: actions()[-1] == "ação desliza acabou", "arrastar e soltar logo desliza")

    # Daqui em diante vale o limite de tempo de sempre, e nada pode contar como gesto rápido: máquina lenta só ajuda.
    t.tap("F8")
    before = len(actions())
    t.hold(1, True)
    for _ in range(8):
        t.move_by(10, 0)
    p.expect(lambda: actions()[-1].startswith("ação anda") and "acabou" not in actions()[-1], "o mesmo andar, arrastando")
    time.sleep(.7), t.hold(1, False)
    p.expect(lambda: actions()[-1] == "ação anda acabou", "e para, ao soltar")
    t.settle()
    assert not any(line.startswith("ação desliza") for line in actions()[before:]), "devagar também deslizou"
    before = len(actions())
    t.hold(1, True)
    with t.without_waiting():
        t.key("F7", True)
        p.expect(lambda: p.said().count("travou") == 2, "e trava de novo, com o dedo encostado")
        t.key("F7", False), t.hold(1, False)
    t.settle()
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
