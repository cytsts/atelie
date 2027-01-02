# SPDX-License-Identifier: MIT
"""O painel de ajustes, como quem usa: abre com F1, procura escrevendo com acento, mexe num ajuste e fecha. Uso: panel.py <programa>"""
import subprocess, sys, time

from virtual_screen import Program, Screen

done = subprocess.run([sys.argv[1], "--sem-janela"], capture_output=True, text=True, timeout=30)
print(done.stdout.strip())
assert done.returncode == 0, done.stderr[-2000:]

with Screen() as t:
    p = Program(sys.argv[1], t)
    count = lambda what: p.said().count(what)
    p.expect(lambda: "PRONTO" in p.said(), "o programa abriu", 20)
    t.connect(), t.focus(), t.move_to(100, 300)
    p.expect(lambda: p.last("mouse") not in ("", "mouse 0 0"), "o mouse está na janela")
    before = p.last("mouse")
    t.move_to(120, 320)
    p.expect(lambda: p.last("mouse") != before, "e anda")
    x, y = (int(v) for v in p.last("mouse").split()[1:])
    left, top = 120 - x, 320 - y                           # onde a janela ficou na tela
    t.tap("w")
    p.expect(lambda: count("anda") == 1, "fechado, a tecla é do jogo")

    t.tap("F1")
    p.expect(lambda: "aberto" in p.said() and p.last("campo"), "F1 abre")
    field_x, field_y, first_x, first_y = (int(v) for v in p.last("campo").split()[1:])
    t.tap("w")
    p.expect(lambda: count("anda") == 2, "aberto e sem escrever nele, a tecla ainda é do jogo")
    t.move_to(left + field_x, top + field_y), t.button(1)
    p.expect(lambda: "escreve" in p.said(), "o clique põe para escrever")
    t.tap("w")
    p.expect(lambda: p.last("procurar") == "procurar w", "a letra vai para o campo")
    t.tap("BackSpace")
    p.expect(lambda: p.last("procurar") == "procurar", "e se apaga")
    assert count("anda") == 2, "escrevendo no painel, o jogo também andou"
    if t.has_accents:
        for key in ("n", "dead_acute", "e", "v", "o", "a"):
            t.tap(key)
        p.expect(lambda: p.last("procurar") == "procurar névoa", "escreve névoa, com o acento de tecla morta")
    else:
        print("sem setxkbmap: o acento não foi conferido")
        for key in ("v", "o", "a"):
            t.tap(key)
        p.expect(lambda: p.last("procurar") == "procurar voa", "escreve sem acento")

    t.move_to(left + first_x + 150, top + first_y), t.button(1)
    p.expect(lambda: p.last("mudou").startswith("mudou névoa = "), "sobrou só a névoa, e o clique a mudou")
    assert 5 < float(p.last("mudou").split("=")[1]) < 10, p.last("mudou")
    p.expect(lambda: p.last("não escreve"), "fora do campo, as teclas voltam para o jogo")
    t.tap("Escape")
    p.expect(lambda: count("fechado") == 1, "Esc fecha o painel")
    assert "sai" not in p.said(), "o Esc do painel também fechou o jogo"
    t.tap("F1"), t.tap("F1")
    p.expect(lambda: count("aberto") == 2 and count("fechado") == 2, "F1 abre e fecha")
    t.tap("Escape")
    p.expect(lambda: "sai" in p.said(), "com ele fechado, o Esc é do jogo")
    p.ends_well()
