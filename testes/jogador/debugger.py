# SPDX-License-Identifier: MIT
"""O depurador do jogador, pedido por pedido, com um cliente DAP pequeno e um projeto feito aqui.
Uso: debugger.py <jogador> [--janela]"""
import contextlib
import json
import os
import re
import select
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "motor"))
from virtual_screen import Screen  # noqa: E402

PLAYER, WINDOW = sys.argv[1], "--janela" in sys.argv
PASSWORD = "senha-de-prova-0123456789"
PROJECT = """# SPDX-License-Identifier: MIT
[projeto]
formato = 1
nome = "Prova do depurador"
cena = "cenas/inicio.cena.toml"
pontos_por_metro = 16
janela = [320, 240]
"""
SCENE = """# SPDX-License-Identifier: MIT
[cena]
formato = 1
nome = "Prova"
tipo = "2d"

[caixa]
nome = "Caixa"
lugar.em = [10, 20]
script.arquivo = "scripts/caixa.lua"
pulo.altura = 2
"""
RULES = """local regras = {}
function regras.dobro(n)
  local d = n * 2
  return d
end
return regras
"""
SCRIPT = """local regras = incluir("regras.lua")
local passos, dados = 0, {vida = 3, nome = "Ana", lista = {7, 8, 9}}
placar = 10

local rotina = coroutine.create(function(a)
  local volta = a
  while true do
    volta = volta + 1
    coroutine.yield(volta)
    dizer("volta " .. volta)
  end
end)

function comeco(eu)
  dizer("nasceu " .. eu)
end

function passo(segundos)
  passos = passos + 1
  dados.passo = passos
  local dobro = regras.dobro(passos)
  local _, volta = coroutine.resume(rotina, passos)
  if passos == 40 then quebra() end
  mudar("caixa", "pulo.altura", dobro + volta)
  dizer("passo " .. passos .. " " .. dobro .. " " .. math.random(1000000) .. " " .. restam() // 100000)
end

function quebra()
  pcall(error, "este ele segura")
  local nada
  return nada.campo
end
"""


def line(text, source=SCRIPT):
    return next(i for i, one in enumerate(source.splitlines(), 1) if text in one)


class Client:
    def __init__(self, where):
        if where.startswith("/"):
            self.socket = socket.socket(socket.AF_UNIX)
            self.socket.connect(where)
        else:
            self.socket = socket.create_connection(where.rsplit(":", 1))
        self.socket.settimeout(20)
        self.data, self.seq, self.events = b"", 0, []

    def raw(self, data):
        self.socket.sendall(data)

    def message(self):
        """A próxima mensagem; nada se o outro lado fechou."""
        while True:
            head, found, rest = self.data.partition(b"\r\n\r\n")
            if found:
                size = int(re.fullmatch(rb"Content-Length: (\d+)", head)[1])
                if len(rest) >= size:
                    self.data = rest[size:]
                    return json.loads(rest[:size])
            try:
                more = self.socket.recv(65536)
            except ConnectionResetError:
                return None
            if not more:
                return None
            self.data += more

    def send(self, command, **arguments):
        self.seq += 1
        body = json.dumps({"seq": self.seq, "type": "request", "command": command, "arguments": arguments}).encode()
        self.raw(b"Content-Length: %d\r\n\r\n" % len(body) + body)
        return self.seq

    def ask(self, command, fine=True, **arguments):
        seq = self.send(command, **arguments)
        while (m := self.message()) is not None:
            if m["type"] == "event":
                self.events.append(m)
                continue
            assert m["request_seq"] == seq and m["command"] == command, m
            assert m["success"] == fine, m
            return m.get("body", {}) if fine else m["message"]
        raise AssertionError(f"{command}: a conexão acabou")

    def event(self, name):
        """O próximo aviso com este nome. Os de antes dele já foram vistos, menos os `output`, que ficam em `said`."""
        while True:
            while self.events:
                m = self.events.pop(0)
                self.said.append(m["body"]) if m["event"] == "output" else None
                if m["event"] == name:
                    return m["body"]
            m = self.message()
            assert m is not None, f"a conexão acabou antes de {name}: {(folder / 'erros.txt').read_text()[-600:]}"
            self.events.append(m)

    said = None

    def enter(self, *points, filters=None, **more):
        self.said = []
        assert self.ask("initialize", adapterID="atelie")["supportsConditionalBreakpoints"]
        self.ask("attach", senha=PASSWORD, **more)
        self.event("initialized")
        if points:
            self.points("scripts/caixa.lua", *points)
        if filters is not None:
            self.ask("setExceptionBreakpoints", filters=filters)
        self.ask("configurationDone")
        return self

    def points(self, file, *points):
        wanted = [p if isinstance(p, dict) else {"line": p} for p in points]
        return self.ask("setBreakpoints", source={"path": str(self.folder / file)}, breakpoints=wanted)["breakpoints"]

    def stopped(self, reason, at=None, file="scripts/caixa.lua"):
        why = self.event("stopped")
        frame = self.stack()[0]
        assert why["reason"] == reason, (why, frame)
        assert frame["source"]["path"] == str(self.folder / file) and at in (None, frame["line"]), (reason, at, frame)
        return frame

    def stack(self):
        return self.ask("stackTrace", threadId=1)["stackFrames"]

    def go(self, how, reason, at=None, file="scripts/caixa.lua"):
        self.ask(how, threadId=1)
        return self.stopped(reason, at, file)

    def scope(self, name, frame=1):
        number = next(s["variablesReference"] for s in self.ask("scopes", frameId=frame)["scopes"] if s["name"].startswith(name))
        return number, self.inside(number)

    def inside(self, number):
        return {v["name"]: v for v in self.ask("variables", variablesReference=number)["variables"]}

    def value(self, expression, frame=1):
        return self.ask("evaluate", expression=expression, frameId=frame)["result"]


with Screen() if WINDOW else contextlib.nullcontext() as screen, tempfile.TemporaryDirectory() as folder:
    folder = Path(folder).resolve()
    game = folder / "jogo"
    Client.folder = game
    environment = (screen.environment if WINDOW else dict(os.environ)) | {"XDG_DATA_HOME": str(folder / "pessoa")}
    for name, text in {"projeto.toml": PROJECT, "cenas/inicio.cena.toml": SCENE, "scripts/caixa.lua": SCRIPT, "regras.lua": RULES}.items():
        (game / name).parent.mkdir(parents=True, exist_ok=True), (game / name).write_text(text)

    @contextlib.contextmanager
    def opened(steps=60, where="0", window=False, code=0):
        """O jogo aberto, à espera de um depurador. Na saída, ele tem de acabar sozinho, com este código."""
        how = ("--tela", "320x240") if window else ("--sem-janela", "--semente", "7", "--passos", str(steps))
        with open(folder / "saida.txt", "w") as out, open(folder / "erros.txt", "w") as wrong:
            p = subprocess.Popen([PLAYER, game, *how, "--depurar", where], env=environment | {"ATELIE_DEPURAR_SENHA": PASSWORD}, stdout=out, stderr=wrong)
        try:
            end = time.time() + 30
            while not (found := re.search(r"esperando em (\S+)", (folder / "erros.txt").read_text())):
                assert p.poll() is None and time.time() < end, (folder / "erros.txt").read_text()
                time.sleep(.02)
            p.address = found[1]
            yield p
            assert p.wait(60) == code, f"saiu com {p.returncode}: {(folder / 'erros.txt').read_text()[-800:]}"
        finally:
            if p.poll() is None:
                p.kill(), p.wait()

    def output():
        return (folder / "saida.txt").read_text()

    def plain(steps):
        return subprocess.run([PLAYER, game, "--sem-janela", "--semente", "7", "--passos", str(steps)], env=environment, capture_output=True, text=True, timeout=60)

    if WINDOW:
        (game / "scripts/caixa.lua").write_text(SCRIPT.replace("passos == 40", "passos < 0"))  # aqui ninguém conta os passos
        with opened(window=True) as p:
            c = Client(p.address).enter()
            time.sleep(1.5)
            c.ask("pause", threadId=1)
            c.stopped("pause")
            screen.connect(), screen.focus()
            before = c.value("relogio()")
            steps = c.value("passos")
            screen.resize(400, 300)                         # a janela muda de tamanho com o script parado, e não cai
            time.sleep(1.5)
            assert p.poll() is None and c.value("passos") == steps and c.value("relogio()") == before, "o jogo andou parado"
            c.points("scripts/caixa.lua", line("passos = passos + 1"))
            c.go("continue", "breakpoint")
            assert int(c.value("passos")) <= int(steps) + 1, "o jogo correu para tirar o atraso"
            c.points("scripts/caixa.lua")
            c.ask("continue", threadId=1), time.sleep(.5)
            c.ask("pause", threadId=1), c.stopped("pause")
            assert int(c.value("passos")) > int(steps), "o jogo não voltou a andar"
            c.ask("terminate")
            assert c.event("exited")["exitCode"] == 0
        print("ok: na janela")
        sys.exit()

    # O começo também se depura. Linha sem código para na seguinte, e arquivo de fora não serve.
    with opened(code=1) as p:                               # acaba com um defeito, que é o erro de quebra()
        c = Client(p.address)
        assert "senha" in c.ask("threads", fine=False), "atendeu quem não deu a senha"
        c.said = []
        c.ask("initialize"), c.ask("attach", senha=PASSWORD), c.event("initialized")
        got = c.points("scripts/caixa.lua", line("function comeco") - 1, line('dizer("nasceu'), 999)
        assert [b.get("line") for b in got] == [line("function comeco"), line('dizer("nasceu'), None], got
        assert not c.points("../fora.lua", 1)[0]["verified"] and not c.points("/etc/passwd", 1)[0]["verified"]
        assert "rodando" in c.ask("stackTrace", fine=False, threadId=1)
        c.ask("configurationDone")
        c.stopped("breakpoint", line("function comeco"))
        c.go("continue", "breakpoint", line('dizer("nasceu'))
        number, mine = c.scope("Da função")
        assert mine["eu"]["value"] == '"caixa"' and mine["eu"]["type"] == "string", mine
        assert c.stack()[0]["name"] == "comeco"

        # Ponto em outro arquivo, com condição; entrar, passar por cima e sair.
        c.points("scripts/caixa.lua"), c.points("regras.lua", {"line": 3, "condition": "n == 5"})
        c.go("continue", "breakpoint", 3, "regras.lua")
        assert c.value("n") == "5" and c.value("passos", 2) == "5" and [f["name"] for f in c.stack()] == ["dobro", "passo"], c.stack()
        c.points("regras.lua")
        c.go("next", "step", 4, "regras.lua")
        assert c.value("d + 1") == "11"
        c.go("stepOut", "step", line("coroutine.resume"))
        assert c.value("dobro") == "10"

        # Entrar na corrotina: a pilha mostra a dela e a de quem a retomou.
        c.go("stepIn", "step", line('dizer("volta'))
        assert [f["line"] for f in c.stack()] == [line('dizer("volta'), line("coroutine.resume")], c.stack()
        assert c.value("volta") == "5" and c.value("dobro", 2) == "10"
        # Passar por cima do yield espera a corrotina voltar, no passo seguinte.
        for at in ("while true", "volta = volta + 1", "coroutine.yield"):
            c.go("next", "step")
            if c.stack()[0]["line"] == line("coroutine.yield"):
                break
        assert c.stack()[0]["line"] == line("coroutine.yield"), c.stack()
        c.go("next", "step", line('dizer("volta'))
        assert c.value("passos", 2) == "6"

        # As variáveis: dentro das tabelas, as de fora da função, as do script inteiro e os campos da peça. E mudar cada uma.
        c.points("scripts/caixa.lua", line("local dobro"))
        c.go("continue", "breakpoint", line("local dobro"))
        outer, out = c.scope("De fora")
        assert out["passos"]["value"] == "7" and out["dados"]["type"] == "table" and "rotina" in out, out
        data = out["dados"]["variablesReference"]
        assert c.inside(data)["nome"]["value"] == '"Ana"' and list(c.inside(c.inside(data)["lista"]["variablesReference"])) == ["[1]", "[2]", "[3]"]
        assert c.ask("setVariable", variablesReference=data, name="vida", value="2 + 3")["value"] == "5" and c.value("dados.vida") == "5"
        listed = c.inside(data)["lista"]["variablesReference"]
        c.ask("setVariable", variablesReference=listed, name="[2]", value="80")
        assert c.value("dados.lista") == "{7, 80, 9}"
        c.ask("setVariable", variablesReference=outer, name="passos", value="20")
        number, mine = c.scope("Da função")
        assert c.ask("setVariable", variablesReference=number, name="segundos", value="0.5")["value"] == "0.5" and c.value("segundos") == "0.5"
        everything, script = c.scope("Do script inteiro")
        assert script["placar"]["value"] == "10" and "passo" in script and "mover" not in script and "string" not in script, script
        c.ask("setVariable", variablesReference=everything, name="placar", value='"muito"')
        assert c.value("placar") == '"muito"'
        piece, fields = c.scope("Campos da peça")
        assert fields["nome"]["value"] == '"Caixa"' and fields["lugar.em"]["value"] == "[10, 20]", fields
        assert c.ask("setVariable", variablesReference=piece, name="lugar.em", value="{1, 2}")["value"] == "[1, 2]"
        assert c.value('ler("caixa", "lugar.em")[1]') == "1"
        assert "não há" in c.ask("setVariable", fine=False, variablesReference=number, name="nenhuma", value="1")
        assert "não tem" in c.ask("setVariable", fine=False, variablesReference=piece, name="pulo.nada", value="1")

        # Contas: o comando que muda, o erro que não chega ao jogo, e o laço sem fim que acaba.
        c.ask("evaluate", expression="dados.vida = passos", frameId=1)
        assert c.value("dados.vida") == "20" and c.value('"a\\n\\255"') == '"a\\n\\xFF"'
        assert "nil" in c.ask("evaluate", fine=False, expression="nada.x", frameId=1)
        assert "laço" in c.ask("evaluate", fine=False, expression="(function() while true do end end)()", frameId=1)
        assert "near" in c.ask("evaluate", fine=False, expression="1 +", frameId=1)
        c.ask("evaluate", expression="espia = function() return passos end", frameId=1)  # dura mais que a parada
        assert "pilha" in c.ask("evaluate", fine=False, expression="1", frameId=99)
        assert "conheço" in c.ask("dancar", fine=False)
        c.go("next", "step", line("coroutine.resume"))
        assert c.value("dobro") == "40" and c.value("espia()") == "nil"
        c.points("scripts/caixa.lua")

        # Para sozinho no erro, e só no que o script não segura.
        c.ask("continue", threadId=1)
        c.stopped("exception", line("return nada.campo"))
        assert [f["name"] for f in c.stack()] == ["quebra", "passo"] and c.value("passos", 2) == "40"
        assert "nada" in c.ask("exceptionInfo", threadId=1)["description"]
        c.ask("continue", threadId=1)
        assert c.event("exited")["exitCode"] == 1
        c.event("terminated")
        said = {(s["data"]["tipo"], s["output"].split(" ")[0], s.get("line"), s["source"]["path"]) for s in c.said}
        path = str(game / "scripts/caixa.lua")
        assert ("dizer", "nasceu", line('dizer("nasceu'), path) in said and ("dizer", "volta", line('dizer("volta'), path) in said, said
        assert any(s["data"]["tipo"] == "erro" and s["line"] == line("return nada.campo") and s["category"] == "stderr" for s in c.said), c.said

    # Com depurador e sem parar, o jogo é o mesmo: os sorteios, a cena e o que resta do teto.
    same = plain(39)
    assert same.returncode == 0 and same.stdout.count("passo ") == 39, same
    with opened(39) as p:
        c = Client(p.address).enter({"line": line("local dobro"), "condition": "passos < 0"})
        c.event("exited")
    assert output() == same.stdout, "com o depurador, o jogo deu outro resultado"
    with opened(39) as p:                                   # parar também não muda nada, nem gasta o teto
        c = Client(p.address).enter(line("local dobro"))
        for _ in range(39):
            c.stopped("breakpoint"), c.value("(function() for i = 1, 500000 do end end)()"), c.ask("continue", threadId=1)
        c.event("exited")
    assert output() == same.stdout, "parar mudou o jogo"

    # Uma conta que retoma a corrotina do script não para no ponto que há dentro dela, e o arquivo que o Lua não aguenta ler só não recebe ponto.
    (game / "fundo.lua").write_text("return " + "(" * 250 + "1" + ")" * 250 + "\n")
    with opened(5) as p:
        c = Client(p.address).enter(line("local dobro"), line('dizer("volta'))
        assert not c.points("fundo.lua", 1)[0]["verified"]
        c.stopped("breakpoint", line("local dobro"))
        for _ in range(2):
            assert c.value("coroutine.resume(rotina, 1)")
        assert c.value("passos") == "1", "a conta soltou o script"
        c.points("scripts/caixa.lua"), c.ask("continue", threadId=1), c.event("exited")

    # O erro que o script segura, o que ele não segura, ou nenhum: para-se no que foi pedido.
    for filters, stops in ((["seguro"], ["pcall(error"]), (["solto", "seguro"], ["pcall(error", "return nada.campo"]), ([], [])):
        with opened(code=1) as p:
            c = Client(p.address).enter(filters=filters)
            for text in stops:
                c.stopped("exception", line(text)), c.ask("continue", threadId=1)
            c.event("exited")

    # Passar por cima do fim da função para na próxima vez que o script rodar.
    with opened() as p:
        c = Client(p.address).enter(line('dizer("passo'))
        c.stopped("breakpoint"), c.points("scripts/caixa.lua")
        c.go("next", "step", line("dizer(\"passo") + 1)
        c.go("next", "step", line("passos = passos + 1"))
        assert c.value("passos") == "1"
        c.go("stepOut", "step", line("passos = passos + 1"))
        assert c.value("passos") == "2"
        c.ask("terminate")
        assert c.event("exited")["exitCode"] == 0
    assert "passo 4" not in output(), "terminate não acabou com o jogo"

    # O cliente que some no meio, com o script parado: o jogo segue até o fim, igual.
    with opened(39) as p:
        c = Client(p.address).enter(line("local dobro"))
        c.stopped("breakpoint"), c.socket.close()
    assert output() == same.stdout and "segue sem ele" in (folder / "erros.txt").read_text()
    with opened(39) as p:                                   # e o que sai direito
        c = Client(p.address).enter(line("local dobro"))
        c.stopped("breakpoint"), c.ask("disconnect")
    assert output() == same.stdout

    # Mensagem torta: o JSON estragado só perde aquela; o cabeçalho estragado acaba com a conexão.
    with opened(39) as p:
        c = Client(p.address).enter(line("local dobro"))
        c.stopped("breakpoint")
        for body in (b"{torto", b"[1, 2]", b'{"seq": 1, "type": "request"}', b"\xff\xfe", b"[" * 5000, b""):
            c.raw(b"Content-Length: %d\r\n\r\n" % len(body) + body)
            assert "recusada" in c.message()["body"]["output"], body
        for arguments in ({"breakpoints": 7}, {"source": 3, "breakpoints": [{"line": "a"}, None, {}]}, {"source": {"path": "a\0b"}, "breakpoints": [{"line": 1}]}):
            assert all(not b["verified"] for b in c.ask("setBreakpoints", **arguments)["breakpoints"])
        assert c.ask("variables", variablesReference=-5)["variables"] == [] and c.ask("variables", variablesReference=2000000000)["variables"] == []
        body = json.dumps({"seq": 77, "type": "request", "command": "threads"}).encode()
        for byte in b"Content-Length: %d\r\n\r\n" % len(body) + body:  # de byte em byte também chega
            c.raw(bytes([byte]))
        assert c.message()["request_seq"] == 77
        c.raw(b"GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n")
        assert "Content-Length" in c.message()["body"]["output"] and c.message() is None
    assert output() == same.stdout
    for bad in (b"Content-Length: 99999999999\r\n\r\n", b"Content-Length: -1\r\n\r\n", b"x" * 9000):
        with opened(1) as p:
            c = Client(p.address)
            c.raw(bad)
            assert "recusada" in c.message()["body"]["output"] and c.message() is None, bad
            Client(p.address).enter().event("exited")       # e a porta continua aberta para quem fala direito

    # Duas conexões: a muda não atrapalha, a da senha errada sai, e depois que um entra não entra mais ninguém.
    with opened(39) as p:
        mute, wrong, c = Client(p.address), Client(p.address), Client(p.address)
        assert "confere" in wrong.ask("attach", fine=False, senha="senha-errada-0123456789") and wrong.message() is None
        c.enter(line("local dobro"))
        c.stopped("breakpoint")
        assert mute.message() is None, "a outra conexão ficou aberta"
        try:
            Client(p.address)
            raise AssertionError("a porta continua aberta")
        except ConnectionRefusedError:
            pass
        assert "já entrou" in c.ask("attach", fine=False, senha=PASSWORD)
        c.points("scripts/caixa.lua"), c.ask("continue", threadId=1), c.event("exited")
    assert output() == same.stdout

    # O soquete do Unix: só de quem abriu, e some depois. O que já existe não se apaga.
    path = folder / "porta.soquete"
    with opened(1, where=str(path)) as p:
        assert p.address == str(path) and path.stat().st_mode & 0o777 == 0o600
        c = Client(p.address).enter()
        assert not path.exists()
        c.event("exited")
    with socket.socket(socket.AF_UNIX) as left:              # o que sobrou de um jogo encerrado à força não atrapalha o seguinte; o de um que ouve, sim
        left.bind(str(path)), left.listen(1)
        busy = subprocess.run([PLAYER, game, "--sem-janela", "--depurar", str(path)], env=environment | {"ATELIE_DEPURAR_SENHA": PASSWORD}, capture_output=True, text=True, timeout=30)
        assert busy.returncode == 2 and path.exists(), busy
    with opened(1, where=str(path)) as p:
        Client(p.address).enter().event("exited")
    path.write_text("meu")
    for where, password, why in ((str(path), PASSWORD, "não consegui criar"), ("0", "curta", "pelo menos 16"), ("0", None, "ATELIE_DEPURAR_SENHA"), ("70000", PASSWORD, "65535")):
        done = subprocess.run([PLAYER, game, "--sem-janela", "--depurar", where], env=environment | ({"ATELIE_DEPURAR_SENHA": password} if password else {}), capture_output=True, text=True, timeout=30)
        assert done.returncode == 2 and why in done.stderr, done
    assert path.read_text() == "meu"

    # Script que não se lê: para na linha do erro.
    (game / "scripts/caixa.lua").write_text("local a = 1\nlocal = 2\n")
    with opened(1, code=1) as p:
        c = Client(p.address).enter()
        c.stopped("exception", 2)
        c.ask("continue", threadId=1), c.event("exited")
print("ok")
