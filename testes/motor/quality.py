# SPDX-License-Identifier: MIT
"""Os níveis de qualidade, como quem joga: troca pela tecla e pelo painel, muda o tamanho da janela, e nenhum passa do teto. Uso: quality.py <programa>"""
import os, subprocess, sys

from virtual_screen import Program, Screen

test = sys.argv[1]
done = subprocess.run([test, "--sem-janela"], capture_output=True, text=True, timeout=60)
print(done.stdout.strip())
assert done.returncode == 0, done.stderr[-2000:]
imitated = "lvp" in os.environ.get("VK_DRIVER_FILES", "")  # na placa imitada pelo processador, o jogo tem de começar pelo mais leve
assert any(f"abriu no nível {level}\n" in done.stdout for level in (("celular",) if imitated else ("médio", "alto"))), "sem pedir nada, o nível não é o da placa"
asked = subprocess.run([test, "--sem-janela", "--nivel", "medio"], capture_output=True, text=True, timeout=60)
assert "abriu no nível médio\n" in asked.stdout, "o nível pedido não valeu"
for option, why in (("--sem-teto", "O nível celular precisa de um teto"), ("--cena-errada", "No nível celular, a cena tem de ficar")):
    done = subprocess.run([test, "--sem-janela", option], capture_output=True, text=True, timeout=30)
    assert done.returncode != 0 and why in done.stdout + done.stderr, f"{option}: {done.returncode} {done.stderr[-500:]}"
print("certo: o jogo com um limite impossível não abre, e diz qual é")

with Screen() as t:
    p = Program(test, t, "--nivel", "celular")
    rates = lambda level: [float(line.split()[2]) for line in p.said() if line.startswith(f"ritmo {level} ")]
    p.expect(lambda: "PRONTO" in p.said(), "o programa abriu", 20)
    t.connect(), t.focus()
    assert p.last("nível") == "nível celular, tela 640x480, cena 320x240", p.last("nível")
    p.expect(lambda: len(rates("celular")) >= 3, "abre no nível pedido, com a cena menor")
    assert max(rates("celular")) < 31.5, f"passou do teto de 30: {rates('celular')}"
    t.tap("3")
    p.expect(lambda: p.last("nível") == "nível alto, tela 640x480, cena 640x480", "a tecla troca o nível, sem fechar")
    p.expect(lambda: rates("alto") and max(rates("alto")) > 33, "e o teto é outro: passa dos 30 quadros")
    p.expect(lambda: len(rates("alto")) >= 3, "e segue")
    assert max(rates("alto")) < 250, f"passou do teto de 240: {rates('alto')}"
    t.tap("1")
    p.expect(lambda: p.last("nível").startswith("nível celular"), "volta para o do celular")
    t.resize(1000, 700)
    p.expect(lambda: p.last("nível") == "nível celular, tela 1000x700, cena 500x350", "a janela muda de tamanho, e a cena acompanha")
    t.tap("F1")
    p.expect(lambda: p.last("primeiro"), "o painel mostra os níveis")
    x, y = (int(v) for v in p.last("primeiro").split()[1:])
    for step in range(60, 200, 8):                         # "médio" é o segundo da linha
        t.move_to(x + step, y), t.button(1)
        if "nível médio" in p.last("nível"):
            break
    p.expect(lambda: p.last("nível") == "nível médio, tela 1000x700, cena 1000x700", "o clique no painel troca o nível")
    assert "montagem velha" not in p.said(), "as telas mudaram, e as montagens que as leem não"
    t.tap("Escape"), t.tap("Escape")
    p.ends_well()
