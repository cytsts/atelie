# SPDX-License-Identifier: MIT
"""Um agente de fora, de ponta a ponta: abre o servidor MCP, lista as ferramentas, cria uma peça, move, desfaz e confere a cena, só pela entrada e saída padrão.
Depois confere o que fez sem ler a cena inteira: o resumo e as medidas, com um modelo de tamanho sabido, e o teto de tamanho das respostas.
Por fim faz o mesmo com as fichas do jogo: cria, muda, tem um campo errado recusado com o motivo, desfaz e grava.
A foto, aqui, é só a recusa de quando não há placa de vídeo: a foto de verdade está em photo.py, que usa o agente daqui.

Uso: client.py <mcp> <cena> <foto> <fichas de exemplo>"""
import base64
import json
import os
import re
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

SERVER, SCENE_TOOL, DRAWER, CARDS = (Path(one).resolve() for one in sys.argv[1:5])
GUIDE = Path(__file__).resolve().parents[2] / "docs" / "mcp.md"
FIXED = {"desfazer", "refazer", "fazer", "ver", "gravar", "resumo", "medidas", "foto",
         "eventos_ver", "eventos_mudar", "eventos_renomear", "eventos_onde", "eventos_conferir", "eventos_testar", "eventos_gravar", "eventos_comecar"}  # as ferramentas que não são comando
TAUGHT = {"trazer", "revestir"}                             # a ferramenta `cena` os ensina ao editor dela, e o servidor ainda não: docs/materiais.md
MOST_TEXT = 32768                                           # o teto, em bytes, do texto de uma resposta: o guia diz este número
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
    def __init__(self, *arguments, **environment):
        self.server = subprocess.Popen([SERVER, *arguments], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env={**os.environ, **environment})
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
    check(TAUGHT <= set(known) and not TAUGHT & set(tools), f"trazer e revestir existem na ferramenta cena, e o servidor ainda não os oferece: {sorted(TAUGHT & set(tools))}")
    known = {name: parameters for name, parameters in known.items() if name not in TAUGHT}
    check(len(known) >= 12 and set(known) <= set(tools), f"todo comando do núcleo é uma ferramenta; faltam {sorted(set(known) - set(tools))}")
    for name, (needed, optional) in known.items():
        schema = tools.get(name, {}).get("inputSchema", {})
        check(schema.get("required", []) == needed and sorted(schema.get("properties", {})) == sorted(needed + optional), f"{name} pede o mesmo que o núcleo: {schema}")
    check(set(tools) - set(known) == FIXED, f"e o que não é comando são só estas: {sorted(set(tools) - set(known))}")
    check(all(re.fullmatch(r"[a-zA-Z0-9_-]{1,64}", name) and tool.get("description") for name, tool in tools.items()), "todo nome serve a qualquer agente, e toda ferramenta diz para que serve")
    guide = GUIDE.read_text(encoding="utf-8")
    check(all(f"| `{name}` |" in guide for name in set(tools) - set(known)), "o guia conta as ferramentas que não são comando")
    check(hello.get("protocolVersion") in guide and "2024-11-05" in guide, "e as versões do protocolo que o servidor fala")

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


def box(file, wide, deep, tall):
    """Um modelo de tamanho sabido: uma caixa com um canto na origem. No glTF o y é que sobe; no Ateliê, o z."""
    corners = [(x, y, z) for x in (0, wide) for y in (0, tall) for z in (0, -deep)]
    faces = [0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3]
    data = b"".join(struct.pack("<3f", *corner) for corner in corners) + struct.pack("<36H", *faces)
    model = {"asset": {"version": "2.0"}, "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
             "bufferViews": [{"buffer": 0, "byteLength": 96}, {"buffer": 0, "byteOffset": 96, "byteLength": 72}],
             "accessors": [{"bufferView": 0, "componentType": 5126, "type": "VEC3", "count": 8, "min": [0, 0, -deep], "max": [wide, tall, 0]}, {"bufferView": 1, "componentType": 5123, "type": "SCALAR", "count": 36}],
             "materials": [{"doubleSided": True, "pbrMetallicRoughness": {"baseColorFactor": [0.9, 0.05, 0.05, 1], "metallicFactor": 0}}],
             "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}], "nodes": [{"mesh": 0}], "scenes": [{"nodes": [0]}], "scene": 0}
    file.parent.mkdir(parents=True, exist_ok=True)
    file.write_text(json.dumps(model), encoding="utf-8")


def looking(folder):
    """O agente confere o que fez: o resumo e as medidas são da cena como ela está agora, com o tamanho dos modelos, e não do arquivo gravado."""
    box(folder / "modelos" / "caixa.gltf", 2, 1, 3)
    (folder / "vazia.cena.toml").write_text(START.partition("[mesa]")[0], encoding="utf-8")
    agent = Agent("--pasta", str(folder), "vazia.cena.toml")
    crate, good = agent.call("criar", nome="Caixa", em=[5, 0, 0])
    check(good and agent.call("mudar", peca=crate, campo="malha.arquivo", valor="modelos/caixa.gltf")[1], "uma peça que mostra o modelo")
    lamp, _ = agent.call("criar", nome="Lampião", pai=crate, em=[1, 0, 4])

    said, good = agent.call("resumo")
    summary = json.loads(said) if good else {}
    check(summary.get("arquivo") == "vazia.cena.toml" and summary.get("pecas") == 2 and summary.get("faltam") == [] and summary.get("tipos_de_fora") == 0, f"o resumo é da cena como está, e o arquivo ainda não tem peça nenhuma: {said[:300]}")
    check(summary.get("de_m") == [5, 0, 0] and summary.get("ate_m") == [7, 1, 4] and [summary.get(side) for side in ("largura_m", "profundidade_m", "altura_m")] == [2, 1, 4], f"com o tamanho do modelo: {said[:400]}")
    check("Lampião" in {kind["tipo"] for kind in summary.get("tipos", [])} and len(said.encode()) <= MOST_TEXT, "e um tipo por linha")

    said, good = agent.call("medidas", pecas=[crate, "Lampião"], sozinhas=True)
    measures = json.loads(said) if good else {}
    first, second = (measures.get("pecas") or [{}, {}])[:2]
    check(first.get("peca") == crate and first.get("nome") == "Caixa" and first.get("lugar_m") == [5, 0, 0] and first.get("de_m") == [5, 0, 0] and first.get("ate_m") == [7, 1, 3], f"a caixa sozinha tem o tamanho do modelo: {first}")
    check([first.get(side) for side in ("largura_m", "profundidade_m", "altura_m")] == [2, 1, 3] and second.get("peca") == lamp and second.get("lugar_m") == [6, 0, 4], f"e o lampião, pedido pelo nome, está onde o pai o põe: {second}")
    check(measures.get("distancia") == {"entre_lugares_m": 4.1231, "entre_caixas_m": 1} and measures.get("ficaram_de_fora") == 0 and measures.get("faltam") == [], f"duas peças trazem a distância: {measures.get('distancia')}")
    said, good = agent.call("medidas", pecas=[crate])
    check(good and json.loads(said)["pecas"][0]["ate_m"] == [7, 1, 4], "sem pedir sozinha, a caixa conta o lampião que está nela")
    check(agent.call("girar", peca=crate, giro=[0, 0, 90])[1] and agent.call("escalar", peca=crate, escala=2)[1], "virada e com o dobro do tamanho")
    said, good = agent.call("medidas", pecas=[crate], sozinhas=True)
    turned = json.loads(said)["pecas"][0] if good else {}
    check([turned.get(side) for side in ("largura_m", "profundidade_m", "altura_m")] == [2, 4, 6] and turned.get("lugar_m") == [5, 0, 0], f"a caixa vira e cresce com a peça: {turned}")

    for arguments, why in (({"pecas": ["sofa"]}, "medidas: não há peça sofa"), ({}, "medidas: pecas é uma lista com pelo menos um texto"), ({"pecas": [crate], "sozinhas": "sim"}, "medidas: sozinhas: é true ou false"),
                           ({"pecas": [crate], "de": "longe"}, "medidas: não usa de")):
        said, good = agent.call("medidas", **arguments)
        check(not good and said.startswith(why), f"medidas {arguments} é recusado com o motivo: {said}")
    check(agent.call("mudar", peca=lamp, campo="malha.arquivo", valor="modelos/nao-ha.glb")[1], "um modelo que não existe")
    said, good = agent.call("resumo")
    check(good and [missing.partition(":")[0] for missing in json.loads(said)["faltam"]] == ["modelos/nao-ha.glb"], f"o resumo diz o modelo que falta, e mede o resto: {said[-300:]}")
    said, good = agent.call("medidas", pecas=[crate] * 60)
    check(good and len(json.loads(said)["pecas"]) == 50 and json.loads(said)["ficaram_de_fora"] == 10, "o pedido de medidas tem teto, e diz quantas ficaram de fora")

    # O teto do texto, pela porta de verdade: uma cena que não cabe numa resposta vem em partes, e as partes dão a cena.
    made, good = agent.call("fazer", comandos=[f'criar nome="Estaca {n}" numero="estaca-{n + 1000}" em=[{n}, 2, 0]' for n in range(900)])
    check(good, f"novecentas estacas de uma vez: {made[:200]}")
    parts, text, good = [], *agent.call("ver")
    while good and "\n# cortado: ficaram de fora " in text and len(parts) < 50:
        body, _, note = text.rpartition("# cortado: ficaram de fora ")
        parts.append(body)
        check(len(text.encode()) <= MOST_TEXT and int(note.split()[0]) > 0, f"cada parte cabe no teto e diz quantas peças ficaram de fora: {note}")
        text, good = agent.call("ver", desde=re.search(r'desde="([^"]+)"', note)[1])
    whole = tomllib.loads("".join(parts) + text) if good else {}
    check(len(parts) >= 1 and len(text.encode()) <= MOST_TEXT and len(whole) == 903 and whole.get("estaca-1899", {}).get("lugar") == {"em": [899, 2, 0]}, f"ver traz a cena grande em {len(parts) + 1} partes, que juntas são a cena inteira")
    said, good = agent.call("ver", desde="sofa")
    check(not good and said == "ver: desde: não há peça sofa", f"e recusa começar de uma peça que não há: {said}")
    said, good = agent.call("resumo")
    check(good and len(said.encode()) <= MOST_TEXT and json.loads(said)["pecas"] == 902, "o resumo da cena grande cabe no teto")
    check(str(MOST_TEXT) in GUIDE.read_text(encoding="utf-8") or "32 KiB" in GUIDE.read_text(encoding="utf-8"), "o guia diz o teto do texto")
    check(agent.close() == 0, "fechada a entrada, o servidor sai sem erro")


def no_card(folder):
    """Sem placa de vídeo, nem a imitada, a foto é recusada com o motivo, e o servidor continua de pé: só ela precisa da placa."""
    nowhere = str(folder / "nao-ha.json")                   # é aqui que o Vulkan procura as placas; não há nenhuma
    (folder / "caixote.cena.toml").write_text(START + 'malha.arquivo = "modelos/caixa.gltf"\n', encoding="utf-8")
    for arguments, why in (((), "foto: não há placa de vídeo"), (("--foto", str(DRAWER)), "foto: não há placa de vídeo"), (("--foto", str(folder / "nao-ha")), "foto: não achei o programa que desenha")):
        agent = Agent("--pasta", str(folder), *arguments, "caixote.cena.toml", VK_DRIVER_FILES=nowhere, VK_ICD_FILENAMES=nowhere)
        said, good = agent.call("foto", lugar=[6, -8, 5], alvo=[1, 0.5, 1.5])
        check(not good and said.startswith(why), f"sem placa, ou sem o programa, a foto é recusada com o motivo ({arguments}): {said}")
        check(agent.ask("ping").get("result") == {} and agent.call("resumo")[1] and agent.call("medidas", pecas=["mesa"])[1], "e o servidor segue: o resumo e as medidas não precisam de placa")
        said, good = agent.call("foto", lugar=[6, -8, 5], alvo=[1, 0.5, 1.5], largura=4096)
        check(not good and said == "foto: largura: 4096 passa do limite, que vai de 64 a 1024", f"o teto de cada lado da foto: {said}")
        check(agent.close() == 0, "fechada a entrada, o servidor sai sem erro")
    guide = GUIDE.read_text(encoding="utf-8")
    check("1024" in guide and "2097152" in guide and "`--foto`" in guide, "o guia diz o teto da foto, em pontos e em bytes, e como dizer onde está o programa que desenha")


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

    # Mais fichas do que cabem numa resposta: vêm em partes, e as partes são o arquivo.
    (kept / "heroi.fichas.toml").write_text(before, encoding="utf-8")
    foes = (kept / "inimigo.fichas.toml").read_text(encoding="utf-8") + "".join(f'\n[zangao-{n:04d}]\nnome = "Zangão {n}"\nvida = {n + 1}\n' for n in range(2000))
    (kept / "inimigo.fichas.toml").write_text(foes, encoding="utf-8")
    agent = Agent("--pasta", str(folder))
    parts, text, good = [], *agent.call("ver_fichas", tipo="inimigo")
    while good and "\n# cortado: ficaram de fora " in text and len(parts) < 50:
        body, _, note = text.rpartition("# cortado: ficaram de fora ")
        parts.append(body)
        check(len(text.encode()) <= MOST_TEXT and "… cortado" not in text and int(note.split()[0]) > 0, f"cada parte cabe no teto e diz quantas fichas ficaram de fora: {note}")
        text, good = agent.call("ver_fichas", tipo="inimigo", desde=re.search(r'desde="([^"]+)"', note)[1])
    whole = ("".join(parts) + text).split("\n\n", 1)[1]
    check(good and len(parts) >= 2 and len(text.encode()) <= MOST_TEXT and whole == foes, f"ver_fichas traz as duas mil em {len(parts) + 1} partes, que juntas são o arquivo")
    check(agent.close() == 0, "e o servidor sai sem erro")
    shutil.rmtree(kept)


def permissions(folder):
    """O que pede o sim da pessoa, pela porta de verdade: recusado sem --liberar, e feito com ele. Código livre ainda não tem ferramenta: o teste dele está em server.cpp."""
    home, away = folder / "jogo", folder / "fora"
    home.mkdir(), away.mkdir()
    (home / "fase.cena.toml").write_text(START, encoding="utf-8"), (away / "porta.cena.toml").write_text(START, encoding="utf-8")
    box(away / "caixa.gltf", 2, 1, 3)
    (home / "vizinho").symlink_to(away, target_is_directory=True)
    stones = [f'criar nome="Pedra {n}" numero="pedra-{n}" pai="mesa"' for n in range(10)]
    yes = "O agente não pode dar esse sim"

    agent = Agent("--pasta", str(home), "fase.cena.toml")
    check(agent.call("fazer", comandos=stones)[1], "dez pedras na mesa")
    full = agent.scene()
    for tool, arguments, why, word in (("apagar", {"peca": "mesa"}, "apagar: apaga 11 peças num pedido", "apagar-em-massa"), ("fazer", {"comandos": ['apagar peca="mesa"']}, "fazer: apaga 11 peças num pedido", "apagar-em-massa"),
                                       ("usar", {"arquivo": "vizinho/porta.cena.toml", "numero": "p"}, "usar: p, cena.arquivo: vizinho/porta.cena.toml: está fora da pasta", "fora-da-pasta")):
        said, good = agent.call(tool, **arguments)
        check(not good and said.startswith(why) and yes in said and said.endswith("--liberar " + word) and agent.scene() == full, f"{tool} pede o sim, e nada muda: {said}")
    check(not agent.call("usar", arquivo="../fora/porta.cena.toml")[1] and not agent.call("usar", arquivo=str(away / "porta.cena.toml"))[1] and agent.scene() == full, "com .. ou com o caminho inteiro também não")
    check(agent.call("mudar", peca="mesa", campo="malha.arquivo", valor="vizinho/caixa.gltf")[1], "a mesa mostra um modelo de fora")
    said, good = agent.call("foto", lugar=[6, -8, 5], alvo=[1, 0.5, 1.5])
    check(not good and said.startswith("foto: mesa, malha.arquivo: vizinho/caixa.gltf: está fora da pasta") and yes in said, f"e a foto dela pede o sim: {said}")
    said, good = agent.call("resumo")
    summary = json.loads(said) if good else {}
    check(summary.get("altura_m") == 0 and len(summary.get("faltam", [])) == 1 and yes in summary["faltam"][0], f"o resumo não mede o modelo de fora, e diz por quê: {summary.get('faltam')}")
    (home / "fase.cena.toml").unlink(), (home / "fase.cena.toml").symlink_to(away / "roubada.toml")
    said, good = agent.call("gravar")
    check(not good and said.startswith("gravar: fase.cena.toml: está fora da pasta") and not (away / "roubada.toml").exists(), f"o arquivo que virou atalho para fora não é gravado: {said}")
    check(agent.close() == 0, "fechada a entrada, o servidor sai sem erro")

    (home / "fase.cena.toml").unlink(), (home / "fase.cena.toml").write_text(START, encoding="utf-8")
    agent = Agent("--liberar", "apagar-em-massa", "--pasta", str(home), "--liberar", "fora-da-pasta", "fase.cena.toml")
    check(agent.call("fazer", comandos=stones)[1] and agent.call("apagar", peca="mesa")[1] and agent.scene().keys() == {"cena"}, "com o sim de quem abriu, apaga as onze")
    check(agent.call("usar", arquivo="vizinho/porta.cena.toml")[1] and agent.close() == 0, "e usa a cena de fora")

    # As fichas: a pasta, cada arquivo dela e o que se grava antes de trocar, também por atalho.
    own, others, heroes = home / "fichas", away / "fichas", "heroi.fichas.toml"
    shutil.copytree(CARDS, others)
    opened = lambda *extra: subprocess.run([SERVER, "--pasta", str(home), *extra], input="", capture_output=True, text=True, timeout=20)
    own.symlink_to(others, target_is_directory=True)
    done = opened()
    check(done.returncode == 1 and done.stderr.startswith("fichas: fica fora da pasta do projeto") and "--liberar fora-da-pasta" in done.stderr, f"a pasta de fichas que é atalho para fora não abre: {done.returncode} {done.stderr}")
    check(opened("--liberar", "fora-da-pasta").returncode == 0, "e com o sim abre")
    own.unlink(), shutil.copytree(CARDS, own)
    (own / heroes).unlink(), (own / heroes).symlink_to(others / heroes)
    done = opened()
    check(done.returncode == 1 and done.stderr.startswith(f"fichas/{heroes}: fica fora da pasta do projeto"), f"nem o arquivo de fichas que é: {done.returncode} {done.stderr}")
    (own / heroes).unlink(), shutil.copyfile(CARDS / heroes, own / heroes)
    agent = Agent("--pasta", str(home))
    check(agent.call("mudar_ficha", tipo="heroi", nome="lia", campo="vida", valor=77)[1], "a ficha muda na memória")
    for trap, target in ((own / heroes, others / heroes), (own / (heroes + ".parte"), away / "roubada.toml")):
        kept = trap.read_bytes() if trap.exists() else None
        trap.unlink(missing_ok=True), trap.symlink_to(target)
        said, good = agent.call("gravar_fichas")
        check(not good and said.startswith(f"gravar_fichas: {heroes}: está fora da pasta do projeto") and yes in said and (others / heroes).read_bytes() == (CARDS / heroes).read_bytes() and not (away / "roubada.toml").exists(), f"{trap.name} virou atalho para fora, e nada é gravado: {said}")
        trap.unlink()
        if kept is not None:
            trap.write_bytes(kept)
    check(agent.call("gravar_fichas") == ("gravado em fichas", True) and "vida = 77" in (own / heroes).read_text(encoding="utf-8") and agent.close() == 0, "sem atalho, grava")
    shutil.rmtree(own)

    (home / "atalho.cena.toml").symlink_to(away / "porta.cena.toml")
    for arguments, why in ((["atalho.cena.toml"], "fora da pasta do projeto"), ([str(away / "porta.cena.toml")], "fora da pasta do projeto"), (["--liberar", "tudo", "fase.cena.toml"], "não há o que liberar com o nome tudo"), (["--liberar"], "uso: mcp")):
        done = subprocess.run([SERVER, "--pasta", str(home), *arguments], input="", capture_output=True, text=True, timeout=20)
        check(done.returncode == 2 and why in done.stderr and not done.stdout, f"{arguments} não abre, e diz por quê: {done.returncode} {done.stderr}")
    done = subprocess.run([SERVER, "--pasta", str(home), "--liberar", "fora-da-pasta", "../fora/porta.cena.toml"], input="", capture_output=True, text=True, timeout=20)
    check(done.returncode == 0, f"com o sim, a cena de fora abre: {done.stderr}")
    guide = GUIDE.read_text(encoding="utf-8")
    check(all(f"`--liberar {word}`" in guide for word in ("codigo", "apagar-em-massa", "fora-da-pasta")) and "mais de 10 peças" in guide, "o guia diz o que pede o sim e como a pessoa o dá")


def main():
    with tempfile.TemporaryDirectory(prefix="atelie-mcp-") as folder:
        session(Path(folder)), looking(Path(folder)), no_card(Path(folder)), without_file(Path(folder)), refused_to_open(Path(folder)), cards(Path(folder)), permissions(Path(folder))
    print(f"{checks} conferências, {wrong} erros")
    sys.exit(1 if wrong else 0)


if __name__ == "__main__":
    main()
