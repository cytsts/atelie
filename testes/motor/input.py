# SPDX-License-Identifier: MIT
"""Aperta teclas e mexe o mouse numa tela virtual e confere o que o programa entendeu. Uso: input.py <programa>"""
import sys, time

from virtual_screen import Program, Screen

with Screen() as t:
    p = Program(sys.argv[1], t)
    moved = lambda: [int(v) for v in (p.last("andou") or "andou 0 0").split()[1:]]
    p.expect(lambda: "PRONTO" in p.said(), "o programa abriu", 20)
    t.connect(), t.focus(), t.move_to(400, 300), time.sleep(.2)

    t.key("w", True), t.key("Shift_L", True)
    p.expect(lambda: p.last("teclas") in ("teclas W+LSHIFT", "teclas LSHIFT+W"), "duas teclas juntas")
    t.key("w", False), t.key("Shift_L", False)
    p.expect(lambda: p.last("teclas") == "teclas", "as duas soltas")
    p.expect(lambda: f"letra {ord('w')}" in p.said(), "a letra digitada")
    if t.has_accents:                                    # com o motor sem conserto, a tecla do acento derruba o programa
        t.tap("dead_acute"), t.tap("a"), t.tap("dead_tilde"), t.tap("o")
        p.expect(lambda: [l for l in p.said() if l.startswith("letra")][-2:] == [f"letra {ord('á')}", f"letra {ord('õ')}"], "acento de tecla morta junta com a letra")
    else:
        print("sem setxkbmap: o acento não foi conferido")

    t.move_by(30, 0), t.move_by(-30, 0)
    assert moved() == [0, 0], "o mouse solto não conta"
    t.button(1), time.sleep(.2)
    for _ in range(60):
        t.move_by(50, 0)                                  # 3000 pontos para o lado, numa tela de 1280
    p.expect(lambda: abs(moved()[0] - 3000) <= 60 and abs(moved()[1]) <= 5, "olhar para além da borda da tela")
    for _ in range(40):
        t.move_by(-50, 10)
    p.expect(lambda: abs(moved()[0] - 1000) <= 60 and abs(moved()[1] - 400) <= 20, "e voltar, também para baixo")
    t.tap("F5"), t.tap("F5")
    p.expect(lambda: "solto" in p.said(), "o mouse solta")
    t.tap("Escape")
    p.ends_well()
