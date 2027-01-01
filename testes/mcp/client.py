# SPDX-License-Identifier: MIT
"""Um agente de fora, de ponta a ponta: abre o servidor MCP, lista as ferramentas, cria uma peça, move, desfaz e confere a cena, só pela entrada e saída padrão.
Depois faz o mesmo com as fichas do jogo: cria, muda, tem um campo errado recusado com o motivo, desfaz e grava."""
import json
import re
import select
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

SERVER, SCENE_TOOL, CARDS = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), Path(sys.argv[3]).resolve()
GUIDE = Path(__file__).resolve().parents[2] / "docs" / "mcp.md"
START = '# SPDX-License-Identifier: MIT\n[cena]\nformato = 1\ntipo = "3d"\nnome = "Pátio"\n\n[mesa]\nnome = "Mesa de pedra"\nlugar.em = [2, -1.25, 0]\n'
wrong = checks = 0


def check(good, what):
    global wrong, checks
    checks += 1
    if not good:
        wrong += 1
        print("ERRO:", what)


class Agent:
    """O lado de quem pede: uma mensagem por linha na entrada do servidor, uma resposta por linha na saída dele."""
    def __init__(self, *arguments):
        self.server = subprocess.Popen([SERVER, *arguments], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        self.asked = 0

    def line(self, raw):
        """Manda os bytes como estão e lê uma linha de resposta. Se o servidor caiu ou se calou, diz isso no lugar dela."""
        try:
            self.server.stdin.write(raw + b"\n")
            self.server.stdin.flush()
        except OSError:
            return {"caiu": "o servidor não lê mais"}
        if not select.select([self.server.stdout], [], [], 20)[0]:
            return {"caiu": "o servidor não respondeu em 20 segundos"}
        answer = self.server.stdout.readline()
        if not answer.endswith(b"\n"):
            return {"caiu": f"o servidor fechou, com {self.server.wait(10)}"}
        try:
            return json.loads(answer)
        except ValueError:
            return {"caiu": f"a resposta não é JSON: {answer[:200]!r}"}

    def tell(self, method):
        """Um aviso: não tem resposta, e o servidor não deve mandar nenhuma."""
        self.server.stdin.write(json.dumps({"jsonrpc": "2.0", "method": method}).encode() + b"\n")
        self.server.stdin.flush()

    def ask(self, method, **params):
        self.asked += 1
        answer = self.line(json.dumps({"jsonrpc": "2.0", "id": self.asked, "method": method, "params": params}, ensure_ascii=False).encode())
        check(answer.get("jsonrpc") == "2.0" and answer.get("id") == self.asked, f"{method}: a resposta é do pedido {self.asked}, e veio {answer}")
        return answer

    def call(self, tool, **arguments):
        """O que a ferramenta disse, e se deu certo."""
        result = self.ask("tools/call", name=tool, arguments=arguments).get("result") or {}
        content = result.get("content") or [{}]
        check(len(content) == 1 and content[0].get("type") == "text" and isinstance(result.get("isError"), bool), f"{tool}: o resultado tem um texto e diz se deu certo: {result}")
        return content[0].get("text", ""), result.get("isError") is False

    def scene(self):
        text, good = self.call("ver")
        check(good, "ver mostra a cena")
        return tomllib.loads(text)

    def close(self):
        self.server.stdin.close()
        try:
            return self.server.wait(10)
        except subprocess.TimeoutExpired:
            self.server.kill()
            return "não saiu"


def commands():
    """Os comandos como o núcleo os lista, fora do servidor: nome -> (os parâmetros exigidos, os que podem faltar)."""
    found = {}
    for line in subprocess.run([SCENE_TOOL, "--comandos"], capture_output=True, text=True, check=True).stdout.splitlines():
        if line and not line.startswith(" "):
            name, *parameters = line.split()
            found[name] = ([one.rstrip("=") for one in parameters if not one.startswith("[")], [one.strip("[]=") for one in parameters if one.startswith("[")])
    return found


def session(folder):
    file = folder / "fase.cena.toml"
    file.write_text(START, encoding="utf-8")
    agent = Agent("--pasta", str(folder), "fase.cena.toml")

    hello = agent.ask("initialize", protocolVersion="2025-06-18", capabilities={}, clientInfo={"name": "teste", "version": "1"}).get("result", {})
    check(hello.get("protocolVersion") == "2025-06-18" and hello.get("serverInfo", {}).get("name") == "atelie" and "tools" in hello.get("capabilities", {}), f"o servidor se apresenta: {hello}")
    agent.tell("notifications/initialized")
    check(agent.ask("ping").get("result") == {}, "depois do aviso, a próxima resposta é a do próximo pedido")

    tools = {tool["name"]: tool for tool in agent.ask("tools/list").get("result", {}).get("tools", [])}
    known = commands()
    check(len(known) >= 12 and set(known) <= set(tools), f"todo comando do núcleo é uma ferramenta; faltam {sorted(set(known) - set(tools))}")
    for name, (needed, optional) in known.items():
        schema = tools.get(name, {}).get("inputSchema", {})
        check(schema.get("required", []) == needed and sorted(schema.get("properties", {})) == sorted(needed + optional), f"{name} pede o mesmo que o núcleo: {schema}")
    check(set(tools) - set(known) == {"desfazer", "refazer", "fazer", "ver", "gravar"}, f"e o que não é comando são só as cinco: {sorted(set(tools) - set(known))}")
    check(all(re.fullmatch(r"[a-zA-Z0-9_-]{1,64}", name) and tool.get("description") for name, tool in tools.items()), "todo nome serve a qualquer agente, e toda ferramenta diz para que serve")
    guide = GUIDE.read_text(encoding="utf-8")
    check(all(f"`{name}`" in guide for name in set(tools) - set(known)), "o guia conta as ferramentas que não são comando")

    start = agent.scene()
    bench, good = agent.call("criar", nome="Banco de praça", em=[2, 1, 0])
    made = agent.scene()
    check(good and bench.startswith("banco-de-praca-") and made.get(bench) == {"nome": "Banco de praça", "lugar": {"em": [2, 1, 0]}} and made | {bench: None} == start | {bench: None}, f"criar faz a peça e diz o número dela: {bench}")
    said, good = agent.call("mover", peca=bench, em=[3, 1.5, 0])
    moved = agent.scene()
    check(good and moved[bench]["lugar"]["em"] == [3, 1.5, 0] and moved["mesa"] == start["mesa"], f"mover põe a peça no lugar: {said}")
    said, good = agent.call("desfazer")
    check(good and said == "desfeito: mover" and agent.scene() == made, f"desfazer tira o mover: {said}")
    said, good = agent.call("desfazer")
    check(good and said == "desfeito: criar" and agent.scene() == start, f"e depois o criar: {said}")
    said, good = agent.call("desfazer")
    check(not good and said == "não há o que desfazer" and agent.scene() == start, f"sem mais o que desfazer, diz isso: {said}")
    check(agent.call("refazer")[1] and agent.call("refazer")[1] and agent.scene() == moved and not agent.call("refazer")[1], "refazer põe de volta o que saiu")
    said, good = agent.call("fazer", comandos=['criar nome="Sala" numero="sala"', f'prender peca="{bench}" pai="sala"', 'prender peca="mesa" pai="sala"'])
    check(good and agent.scene()[bench].get("pai") == "sala" and agent.scene()["mesa"].get("pai") == "sala", f"vários comandos de uma vez: {said}")
    check(agent.call("desfazer")[1] and agent.scene() == moved, "e um desfazer tira todos")

    # Entrada estragada: cada uma tem a sua resposta de erro, e o servidor continua de pé com a cena como estava.
    for raw, code in ((b"{", -32700), (b"\xff\xfe\x00", -32700), (b"isto n\xc3\xa3o \xc3\xa9 JSON", -32700), (b"[]", -32600), (b'{"jsonrpc":"2.0","id":1}', -32600), (b'{"jsonrpc":"2.0","id":1,"method":"voar"}', -32601),
                      (b'{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"voar"}}', -32602), (b'{"jsonrpc":"2.0","id":1,"method":"tools/call","params":[]}', -32602), (b" " * (2 << 20) + b'{"jsonrpc":"2.0","id":1,"method":"ping"}', -32600)):
        answer = agent.line(raw)
        check(answer.get("error", {}).get("code") == code and answer.get("error", {}).get("message") and "result" not in answer, f"{raw[:60]!r} responde o erro {code}: {str(answer)[:200]}")
    for tool, arguments, why in (("mover", {"peca": bench, "em": [0, 2000000, 0]}, "mover: em: 2000000 passa do limite, que vai de -1000000 a 1000000"), ("mover", {"peca": "sofa", "em": [1, 2, 3]}, "mover: peca: não há peça sofa"),
                                 ("mover", {"peca": bench}, "mover: falta em"), ("mover", {"peca": bench, "em": [1, 2, 3], "rapido": True}, "mover: não usa rapido"), ("criar", {"nome": "x" * 201}, "criar: nome: tem 201 letras, e cabem 200"),
                                 ("girar", {"peca": bench, "giro": [0, 0, 1e9]}, "girar: giro: 1000000000 passa do limite"), ("mover", {"peca": bench, "em": None}, "mover: em: aqui cabe")):
        said, good = agent.call(tool, **arguments)
        check(not good and said.startswith(why), f"{tool} {arguments} é recusado com o motivo: {said}")
    check(agent.ask("ping").get("result") == {} and agent.scene() == moved, "depois de tudo isso, a cena é a mesma")

    said, good = agent.call("gravar")
    saved = tomllib.loads(file.read_text(encoding="utf-8"))
    checked = subprocess.run([SCENE_TOOL, "fase.cena.toml"], capture_output=True, text=True, cwd=folder)
    check(good and said == "gravado em fase.cena.toml" and saved == moved and ": certa, 3D, 2 peças" in checked.stdout, f"gravar escreve no arquivo uma cena certa: {said} | {checked.stdout}")
    check(agent.close() == 0, "fechada a entrada, o servidor sai sem erro")

    again = Agent("--pasta", str(folder), "./fase.cena.toml")
    check(again.scene() == moved and again.call("desfazer") == ("não há o que desfazer", False), "aberto de novo, a cena é a que foi gravada, e os passos não voltam")
    check(again.close() == 0, "e sai de novo sem erro")


def without_file(folder):
    agent = Agent("--pasta", str(folder))
    lamp, good = agent.call("criar", nome="Lampião")
    check(good and agent.scene()[lamp] == {"nome": "Lampião"}, "sem arquivo, a cena começa vazia e os comandos funcionam")
    said, good = agent.call("gravar")
    check(not good and said.startswith("gravar: o servidor foi aberto sem arquivo") and agent.close() == 0, f"mas não há onde gravar: {said}")


def refused_to_open(folder):
    (folder / "torta.cena.toml").write_text(START + "[mesa]\n", encoding="utf-8")
    (folder / "dentro").mkdir()
    for arguments, code, why in ((["nao-ha.cena.toml"], 1, "não consegui ler"), (["torta.cena.toml"], 1, "linha 10"), (["../fora.cena.toml"], 2, "fora da pasta do projeto"), (["fase.cena.toml", "outra.cena.toml"], 2, "uso: mcp"),
                                 (["--ajuda"], 2, "uso: mcp")):
        done = subprocess.run([SERVER, "--pasta", str(folder), *arguments], input="", capture_output=True, text=True, timeout=20)
        check(done.returncode == code and why in done.stderr and not done.stdout, f"{arguments} não abre, e diz por quê: {done.returncode} {done.stderr}")
    done = subprocess.run([SERVER, "--pasta", str(folder / "nao-ha")], input="", capture_output=True, text=True, timeout=20)
    check(done.returncode == 2 and "não consegui entrar na pasta" in done.stderr and not done.stdout, f"pasta que não há: {done.stderr}")
    done = subprocess.run([SERVER, "--pasta", str(folder / "dentro"), "../fase.cena.toml"], input="", capture_output=True, text=True, timeout=20)
    check(done.returncode == 2 and "fora da pasta do projeto" in done.stderr, f"a cena de fora da pasta do projeto não abre: {done.stderr}")


def cards(folder):
    """As fichas do jogo, pelos mesmos comandos: o agente as lê, cria, muda, erra, desfaz e grava, sem o servidor saber nada de ficha."""
    kept = folder / "fichas"
    shutil.copytree(CARDS, kept)
    agent = Agent("--pasta", str(folder))
    heroes = lambda: tomllib.loads(agent.call("ver_fichas", tipo="heroi")[0].split("\n\n", 1)[1])
    tools = {tool["name"]: tool for tool in agent.ask("tools/list").get("result", {}).get("tools", [])}
    check({"criar_ficha", "apagar_ficha", "mudar_ficha", "nomear_ficha", "ver_fichas", "gravar_fichas"} <= set(tools), f"as fichas são ferramentas, como os outros comandos: {sorted(tools)}")
    check(tools.get("mudar_ficha", {}).get("inputSchema", {}).get("required") == ["tipo", "nome", "campo"], "e cada uma diz o que exige")
    said, good = agent.call("ver_fichas")
    check(good and 'heroi: "Heróis", 2 fichas' in said and "  vida: inteiro, de 1 a 9999; padrão 100" in said and "  arma: ficha de item" in said, f"o agente lê os tipos, com o limite de cada campo: {said[:300]}")
    start = heroes()
    check(set(start) == {"fichas", "lia", "tomas"} and start["lia"]["vida"] == 120, f"e as fichas de um tipo, no texto em que são gravadas: {start}")

    said, good = agent.call("criar_ficha", tipo="heroi", nome="rui")
    check(good and said == "feito" and heroes()["rui"] == {}, f"criar faz a ficha: {said}")
    said, good = agent.call("mudar_ficha", tipo="heroi", nome="rui", campo="vida", valor=64)
    made = heroes()
    check(good and made["rui"] == {"vida": 64} and made["lia"] == start["lia"], f"mudar dá o valor ao campo: {said}")
    said, good = agent.call("mudar_ficha", tipo="heroi", nome="rui", campo="habilidades", valor=["corte", "cura"])
    check(good and heroes()["rui"]["habilidades"] == ["corte", "cura"], f"também ao campo que aponta para outras fichas: {said}")
    changed = heroes()
    for arguments, why in (({"campo": "vida", "valor": 10000}, "mudar_ficha: rui, vida: 10000 passa do limite, que vai de 1 a 9999"), ({"campo": "vida", "valor": "muita"}, "mudar_ficha: rui, vida: é um número"),
                           ({"campo": "sorte", "valor": 7}, "mudar_ficha: rui, sorte: o tipo heroi não tem este campo; tem nome, oficio, vida, ataque, arma, habilidades"),
                           ({"campo": "arma", "valor": "machado"}, "mudar_ficha: rui, arma: não há a ficha machado em item"), ({"campo": "vida", "valor": None}, "mudar_ficha: valor: aqui cabe")):
        said, good = agent.call("mudar_ficha", tipo="heroi", nome="rui", **arguments)
        check(not good and said.startswith(why) and heroes() == changed, f"{arguments} é recusado com o motivo, e nada muda: {said}")
    for tool, arguments, why in (("criar_ficha", {"tipo": "heroi", "nome": "lia"}, "criar_ficha: nome: já há a ficha lia em heroi"), ("apagar_ficha", {"tipo": "item", "nome": "espada-curta"}, "apagar_ficha: espada-curta, lia, de heroi, aponta para ela em arma"),
                                 ("mudar_ficha", {"tipo": "vilao", "nome": "rui", "campo": "vida", "valor": 1}, "mudar_ficha: tipo: não há o tipo vilao; há habilidade, heroi, inimigo, item")):
        said, good = agent.call(tool, **arguments)
        check(not good and said == why, f"{tool} {arguments} é recusado com o motivo: {said}")
    said, good = agent.call("desfazer")
    check(good and said == "desfeito: mudar_ficha" and heroes() == made, f"desfazer tira a última mudança: {said}")
    check(agent.call("desfazer")[1] and agent.call("desfazer") == ("desfeito: criar_ficha", True) and heroes() == start, "e depois as outras, até a ficha sumir")
    check(agent.call("desfazer") == ("não há o que desfazer", False) and all(agent.call("refazer")[1] for _ in range(3)) and heroes() == changed, "refazer põe tudo de volta")
    said, good = agent.call("fazer", comandos=['nomear_ficha tipo="habilidade" nome="corte" novo="talho"', 'mudar_ficha tipo="heroi" nome="rui" campo="vida" valor=0'])
    check(not good and said.startswith("comando 2, mudar_ficha: rui, vida: 0 passa do limite") and heroes() == changed, f"de vários juntos, um recusado desfaz todos: {said}")

    before = (kept / "heroi.fichas.toml").read_text(encoding="utf-8")
    said, good = agent.call("fazer", comandos=['mudar_ficha tipo="heroi" nome="rui" campo="vida" valor=65', "gravar_fichas", 'mudar_ficha tipo="heroi" nome="rui" campo="vida" valor=0'])
    check(not good and said.startswith("comando 2, gravar_fichas: não vai junto de outros comandos") and heroes() == changed and (kept / "heroi.fichas.toml").read_text(encoding="utf-8") == before, f"gravar junto de outros é recusado, e o disco não fica com o que foi desfeito: {said}")
    said, good = agent.call("gravar_fichas")
    saved = tomllib.loads((kept / "heroi.fichas.toml").read_text(encoding="utf-8"))
    check(good and said == "gravado em fichas" and saved == changed and "[rui]" not in before and (kept / "item.fichas.toml").read_bytes() == (CARDS / "item.fichas.toml").read_bytes(), f"nada vai para o disco antes de gravar_fichas, e ele grava só o que mudou: {said}")

    # O que outro caminho escreve na pasta com o servidor aberto: o de outro tipo fica, e o do mesmo tipo é recusado.
    heroes_file, items_file = kept / "heroi.fichas.toml", kept / "item.fichas.toml"
    saved_text, items = heroes_file.read_text(encoding="utf-8"), items_file.read_text(encoding="utf-8") + "\n[de-fora]\n"
    items_file.write_text(items, encoding="utf-8")
    life = lambda value: agent.call("mudar_ficha", tipo="heroi", nome="lia", campo="vida", valor=value)[1]
    check(life(90) and agent.call("gravar_fichas")[1] and items_file.read_text(encoding="utf-8") == items and "vida = 90\n" in heroes_file.read_text(encoding="utf-8"), "gravar_fichas não mexe no arquivo de outro tipo, mudado por fora")
    heroes_file.write_text(saved_text, encoding="utf-8")
    check(life(91), "a ficha muda na memória")
    said, good = agent.call("gravar_fichas")
    check(not good and said.startswith("gravar_fichas: heroi.fichas.toml: mudou por fora, e nada foi gravado") and heroes_file.read_text(encoding="utf-8") == saved_text, f"o do mesmo tipo é recusado com o motivo, e fica intacto: {said}")
    check(agent.close() == 0, "fechada a entrada, o servidor sai sem erro")
    again = Agent("--pasta", str(folder))
    check(tomllib.loads(again.call("ver_fichas", tipo="heroi")[0].split("\n\n", 1)[1]) == changed and again.call("ver_fichas", tipo="heroi", nome="rui")[0].startswith('[rui]\nnome = ""  # o padrão\noficio = "ferreira"  # o padrão\nvida = 64\n'), "aberto de novo, as fichas são as gravadas")
    check(again.close() == 0, "e sai de novo sem erro")

    (kept / "heroi.fichas.toml").write_text(before.replace("vida = 120", "vida = 120000"), encoding="utf-8")
    done = subprocess.run([SERVER, "--pasta", str(folder)], input="", capture_output=True, text=True, timeout=20)
    line = before[:before.index("vida = 120")].count("\n") + 1
    check(done.returncode == 1 and f"fichas/heroi.fichas.toml: linha {line}, lia, vida: 120000 passa do limite, que vai de 1 a 9999" in done.stderr and not done.stdout, f"com ficha errada o servidor não abre, e diz o arquivo, a linha, a ficha, o campo e o motivo: {done.stderr}")
    shutil.rmtree(kept)


def main():
    with tempfile.TemporaryDirectory(prefix="atelie-mcp-") as folder:
        session(Path(folder)), without_file(Path(folder)), refused_to_open(Path(folder)), cards(Path(folder))
    print(f"{checks} conferências, {wrong} erros")
    sys.exit(1 if wrong else 0)


main()
