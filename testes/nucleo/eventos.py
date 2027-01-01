# SPDX-License-Identifier: MIT
"""O guia dos eventos contra o programa: os arquivos mostrados são os do exemplo, a lista dos comandos é a do motor, e o que o terminal diz é o que o guia diz.
Uso: eventos.py <eventos> <testar>"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
events, rules = sys.argv[1:3]
guide = (ROOT / "docs/eventos.md").read_text(encoding="utf-8")


def run(*command, code=0):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, timeout=60)
    assert done.returncode == code, f"{command}: saiu com {done.returncode}: {done.stdout[-1500:]}{done.stderr[-1500:]}"
    return done.stdout + done.stderr


with tempfile.TemporaryDirectory() as folder:
    game = Path(folder, "vila")
    run(sys.executable, "-B", ROOT / "exemplos/vila/criar.py", game)
    shown = re.findall(r"^`((?:eventos|testes)/[\w./-]+\.toml)`\n\n```toml\n(.*?)```", guide, re.S | re.M)
    assert len(shown) >= 5, f"o guia só mostra {len(shown)} arquivos"
    for name, text in shown:
        assert (game / name).read_text(encoding="utf-8") == "# SPDX-License-Identifier: MIT\n" + text, f"{name}: o do guia não é o do exemplo"
    state = re.search(r"```toml\n(\[estado\].*?)```", guide, re.S)[1]
    assert (game / "eventos/estado.toml").read_text(encoding="utf-8").split("\n", 1)[1] == state, "eventos/estado.toml: o do guia não é o do exemplo"
    table, asked = run(events, "--comandos").strip().split("\n\n**Condições**\n\n")
    assert table in guide and asked in guide, "a lista dos comandos do guia não é a do programa: ponha a saída de `eventos --comandos`"

    assert "certo, 10 eventos" in run(events, game), "o exemplo tem defeito"
    told = run(rules, game)
    assert told.count("  ok    ") == 4 and "4 testes, 0 caíram" in told, told
    assert "4 testes, 0 caíram" in run(events, game, "--testar")
    asked = re.search(r"\$ build/nucleo/eventos meu-jogo --onde (\w+) (\S+)\n(.*?)```", guide, re.S)
    assert run(events, game, "--onde", asked[1], asked[2]) == asked[3], run(events, game, "--onde", asked[1], asked[2])
    run(events, game, "--onde", "chave", "nenhuma", code=1)

    # Os quatro enganos do guia, um de cada tipo.

    def swap(name, old, new):
        path = game / name
        text = path.read_text(encoding="utf-8")
        assert old in text, f"{name} não tem mais {old}"
        path.write_text(text.replace(old, new, 1), encoding="utf-8")
    swap("cenas/vila.cena.toml", 'valor.item = "caldo"\nvalor.quantos = 2\n', 'valor.item = "cado"\n')
    swap("eventos/rosa.evento.toml", 'ligar "limoes-entregues"', 'ligar "limoes-entrege"')
    swap("cenas/vila.cena.toml", 'evento.nome = "bau"\nimagem.arquivo = "arte/bau.png"\nimagem.pedaco = [0, 0, 48, 48]\nlugar.em = [1056', 'evento.nome = "bao"\nimagem.arquivo = "arte/bau.png"\nimagem.pedaco = [0, 0, 48, 48]\nlugar.em = [1056')
    wanted = re.search(r"\$ build/nucleo/eventos meu-jogo\n(.*?)```", guide, re.S)[1]
    said = run(events, game, code=1)
    for line in wanted.splitlines():
        assert line in said, f"o guia diz {line}\ne o programa:\n{said}"
    said = run(rules, game, code=1)
    assert "  CAIU  a-missao-inteira" in said and "valor.quantos" in said, said

    # Mudar pelo terminal, como no guia, e arrumar.
    swap("eventos/bau.evento.toml", 'dar "eu.item"', 'dar   "eu.item"')
    chest = game / "eventos/bau.evento.toml"
    orders = re.search(r"build/nucleo/eventos --fazer eventos/bau.evento.toml '(.*?)' '(.*?)'\n", guide)
    run(events, "--fazer", chest, orders[1], orders[2])
    text = chest.read_text(encoding="utf-8")
    assert 'som "sons/bau.wav"\n' in text and "dinheiro 5\n" in text and 'gatilho = "encostar"\n' in text and 'dar "eu.item"' in text, text
    run(events, "--fazer", chest, 'por pagina="fechado" texto="voar"', code=1)
    assert chest.read_text(encoding="utf-8") == text, "o pedido recusado mudou o arquivo"
    run(events, "--arrumar", chest)
    assert chest.read_text(encoding="utf-8") == text, "arrumar mudou o que já estava arrumado"
print("o guia dos eventos confere")
