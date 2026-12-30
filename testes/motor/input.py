# SPDX-License-Identifier: MIT
"""Aperta teclas e mexe o mouse numa tela virtual e confere o que o programa entendeu. Uso: input.py <programa>"""
import subprocess, sys, threading, time

from virtual_screen import Screen

with Screen() as t:
    p = subprocess.Popen([sys.argv[1]], env=t.environment, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    lines = []
    threading.Thread(target=lambda: lines.extend(iter(p.stdout.readline, "")), daemon=True).start()

    def expect(right, what, limit=5.):
        end = time.time() + limit
        while time.time() < end:
            said = [l.strip() for l in list(lines)]
            if right(said):
                return print("certo:", what)
            if p.poll() is not None:
                break
            time.sleep(.02)
        p.kill()
        sys.exit(f"ERRO: {what}\nsaída {p.poll()}, últimas linhas: {[l for l in said if not l.startswith('20')][-12:]}")

    last = lambda ls, which: next((l for l in reversed(ls) if l.startswith(which)), "")
    moved = lambda ls: [int(v) for v in (last(ls, "andou") or "andou 0 0").split()[1:]]
    expect(lambda ls: "PRONTO" in ls, "o programa abriu", 20)
    t.connect(), t.focus(), t.move_to(400, 300), time.sleep(.2)

    t.key("w", True), t.key("Shift_L", True)
    expect(lambda ls: last(ls, "teclas") in ("teclas W+LSHIFT", "teclas LSHIFT+W"), "duas teclas juntas")
    t.key("w", False), t.key("Shift_L", False)
    expect(lambda ls: last(ls, "teclas") == "teclas", "as duas soltas")
    expect(lambda ls: f"letra {ord('w')}" in ls, "a letra digitada")
    if t.has_accents:                                    # com o motor sem conserto, a tecla do acento derruba o programa
        t.tap("dead_acute"), t.tap("a"), t.tap("dead_tilde"), t.tap("o")
        expect(lambda ls: [l for l in ls if l.startswith("letra")][-2:] == [f"letra {ord('á')}", f"letra {ord('õ')}"], "acento de tecla morta junta com a letra")
    else:
        print("sem setxkbmap: o acento não foi conferido")

    t.move_by(30, 0), t.move_by(-30, 0)
    assert moved([l.strip() for l in lines]) == [0, 0], "o mouse solto não conta"
    t.button(1), time.sleep(.2)
    for _ in range(60):
        t.move_by(50, 0)                                  # 3000 pontos para o lado, numa tela de 1280
    expect(lambda ls: abs(moved(ls)[0] - 3000) <= 60 and abs(moved(ls)[1]) <= 5, "olhar para além da borda da tela")
    for _ in range(40):
        t.move_by(-50, 10)
    expect(lambda ls: abs(moved(ls)[0] - 1000) <= 60 and abs(moved(ls)[1] - 400) <= 20, "e voltar, também para baixo")
    t.tap("F5"), t.tap("F5")
    expect(lambda ls: "solto" in ls, "o mouse solta")
    t.tap("Escape")
    p.wait(10)
    assert p.returncode == 0, f"fechou com {p.returncode}"
    print("tudo certo")
