# SPDX-License-Identifier: MIT
"""O comando que testa as regras de um jogo sem tela: passa no projeto novo, repete a partida gravada, e a regra errada de propósito reprova.
Uso: testar.py <testar>"""
import os
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RULES = """-- Palitos: tira de 1 a 3.
local regras = {}
function regras.nova(quantos) return {palitos = quantos, vez = 1, lances = {}} end
function regras.tirar(jogo, n)
  if n < 1 or n > 3 or n > jogo.palitos then error("não pode tirar " .. n) end
  jogo.palitos = jogo.palitos - n
  jogo.vez = 3 - jogo.vez
  jogo.lances[#jogo.lances + 1] = n
end
return regras
"""
TESTS = """local regras = incluir("regras/palitos.lua")
function pensa(n) return incluir("regras/palitos.lua").nova(n).palitos end

teste("a vez passa", function()
  local jogo = regras.nova(5)
  regras.tirar(jogo, 2)
  assert(jogo.palitos == 3 and jogo.vez == 2, "a vez não passou")
end)
teste("um teste comprido, em pedaços, e a conta ao lado", function()
  for _ = 1, 30 do for _ = 1, 100000 do end coroutine.yield() end
  local veio
  pensar("pensa", 9, function(r, erro) veio = erro or r end)
  coroutine.yield()
  assert(veio == 9, veio)
end)
teste("guardar e recuperar", function()
  assert(recuperar() == nil, "cada teste começa do zero")
  guardar(regras.nova(5))
  assert(recuperar().palitos == 5)
end)

local function jogar(partida)
  local jogo = regras.nova(partida.palitos)
  for _, n in ipairs(partida.lances) do regras.tirar(jogo, n) end
  return jogo
end
repetir("curta", jogar, {palitos = 7, lances = {3, 1, 2}})
"""


def run(code, *options, **more):
    done = subprocess.run([sys.argv[1], *map(str, options)], capture_output=True, text=True, timeout=60, **more)
    assert done.returncode == code, f"{options}: saiu com {done.returncode}, e era {code}:\n{done.stdout}{done.stderr}"
    return done.stdout + done.stderr


def has(text, *parts):
    for part in parts:
        assert part in text, f"falta {part!r} em:\n{text}"


with tempfile.TemporaryDirectory() as folder:
    game = Path(folder, "palitos")
    rules, tests, recording = game / "regras/palitos.lua", game / "testes/palitos.lua", game / "testes/partidas/curta.partida.toml"
    for path, text in ((rules, RULES), (tests, TESTS)):
        path.parent.mkdir(parents=True)
        path.write_text(text, encoding="utf-8")
    (game / "testes/apoio").mkdir()
    (game / "testes/apoio/mesa.lua").write_text("return {}\n", encoding="utf-8")  # o que os testes dividem não é teste

    has(run(1, game), "CAIU  partida curta", "testes/palitos.lua, linha 27: testes/partidas/curta.partida.toml: não há esse arquivo", "--gravar")
    has(run(0, game, "--gravar"), "4 testes, 0 caíram, 1 partida gravada")
    kept = recording.read_bytes()
    has(run(0, game), "ok    partida curta", "4 testes, 0 caíram")
    has(run(0, game, "--so", "vez"), "1 teste, 0 caíram")
    has(run(1, game, "--so", "não há"), "não há nenhum teste")

    # Os textos de idiomas/ também, no idioma do projeto. Com defeito, nada roda.
    words, asks = game / "idiomas/pt-BR.idioma.toml", game / "testes/textos.lua"
    words.parent.mkdir(exist_ok=True)
    older = words.read_text(encoding="utf-8") if words.exists() else None
    words.write_text('[idioma]\nformato = 1\nnome = "Português do Brasil"\nsapo.pula = "{1} pula {2} vezes"\n', encoding="utf-8")
    asks.write_text('teste("os textos", function()\n  assert(texto("sapo.pula", "O sapo", 2.5) == "O sapo pula 2,5 vezes", texto("sapo.pula", "O sapo", 2.5))\n  assert(not pcall(texto, "sapo.dorme"))\nend)\n', encoding="utf-8")
    has(run(0, game, "--so", "os textos"), "1 teste, 0 caíram")
    words.write_text('[idioma]\nformato = 1\n', encoding="utf-8")
    has(run(1, game, "--so", "os textos"), "pt-BR.idioma.toml")
    asks.unlink()
    words.unlink() if older is None else words.write_text(older, encoding="utf-8")

    # As fichas do projeto chegam ao teste, e o que um teste muda nelas não passa para o outro. Com defeito, nada roda.
    sheets, more = game / "fichas", game / "testes/fichas.lua"
    sheets.mkdir()
    (sheets / "bicho.tipo.toml").write_text('[tipo]\nformato = 1\nnome = "Bichos"\n\n[campos.vida]\ntipo = "inteiro"\nde = 1\nate = 99\npadrao = 5\n', encoding="utf-8")
    (sheets / "bicho.fichas.toml").write_text("[fichas]\nformato = 1\n\n[sapo]\nvida = 7\n", encoding="utf-8")
    seen = """teste("%s", function()
  assert(#fichas("bicho") == 1 and ficha("bicho", "sapo", "vida") == 7, "não vi o sapo")
  mudar_ficha("bicho", "sapo", "vida", 9)
end)
"""
    more.write_text(seen % "as fichas" + seen % "as fichas de novo", encoding="utf-8")
    has(run(0, game, "--so", "as fichas"), "2 testes, 0 caíram")
    (sheets / "bicho.fichas.toml").write_text("[fichas]\nformato = 1\n\n[sapo]\nvida = -7\n", encoding="utf-8")
    refused = run(1, game)
    has(refused, "fichas/bicho.fichas.toml: linha 5, sapo, vida: -7 passa do limite")
    assert "ok" not in refused, refused
    more.unlink()
    for file in sheets.iterdir(): file.unlink()
    sheets.rmdir()

    # Os demorados ficam à parte: só rodam quando se pede, e sozinhos.
    has(run(1, game, "--longos"), "testes/longos: não há nenhum teste")
    (game / "testes/longos").mkdir()
    (game / "testes/longos/muitas.lua").write_text("teste('muitas', function() error('demorou') end)\n", encoding="utf-8")
    has(run(0, game), "4 testes, 0 caíram")
    has(run(1, game, "--longos"), "testes/longos/muitas.lua\n  CAIU  muitas", "1 teste, 1 caiu")
    (game / "fase.txt").write_text("#@.#\n", encoding="utf-8")
    (game / "testes/longos/texto.lua").write_text("teste('texto', function() assert(ler_texto('fase.txt') == '#@.#\\n') end)\n", encoding="utf-8")
    has(run(0, game, "--longos", "--so", "texto"), "1 teste, 0 caíram")

    # A regra errada de propósito reprova: o teste dela, na linha dele, e a partida gravada, dizendo onde o fim mudou.
    rules.write_text(RULES.replace("3 - jogo.vez", "jogo.vez"), encoding="utf-8")
    has(run(1, game), "CAIU  a vez passa\n        testes/palitos.lua, linha 7: a vez não passou", "CAIU  partida curta", "testes/palitos.lua, linha 27: a partida acabou diferente da gravada: fim.vez: veio 1, e era 2", "4 testes, 2 caíram")
    assert recording.read_bytes() == kept, "só --gravar mexe na partida gravada"
    has(run(1, game, "--gravar"), "4 testes, 1 caiu, 1 partida gravada")
    has(run(0, game, "--so", "partida"), "1 teste, 0 caíram")
    recording.write_bytes(kept)

    # O começo que está no código só vale enquanto não há arquivo: a partida que a pessoa pôs ali fica, e a estragada reprova sem ser regravada.
    rules.write_text(RULES, encoding="utf-8")
    tests.write_text(TESTS.replace("palitos = 7, lances = {3, 1, 2}", "palitos = 9, lances = {1}"), encoding="utf-8")
    has(run(0, game, "--gravar"), "1 partida gravada")
    assert recording.read_bytes() == kept, "--gravar trocou a partida pelo começo do código"
    recording.write_bytes(kept + b"x")
    has(run(1, game, "--gravar"), "CAIU  partida curta", "a soma não bate")
    assert recording.read_bytes() == kept + b"x", "--gravar regravou o arquivo estragado"
    recording.write_bytes(kept)
    tests.write_text(TESTS, encoding="utf-8")

    # O fim é uma tabela, na função e no arquivo.
    for value, kind in (("nil", "nil"), ("3", "number")):
        tests.write_text(TESTS.replace("return jogo\n", f"return {value}\n"), encoding="utf-8")
        for option in ((), ("--gravar",)):
            has(run(1, game, *option), "testes/palitos.lua, linha 27: repetir: a função devolve uma tabela, com o fim da partida, e devolveu " + kind)
    tests.write_text(TESTS, encoding="utf-8")
    assert recording.read_bytes() == kept
    recording.write_text('formato = 1\njogo.tabela = "{\\"palitos\\": 7, \\"lances\\": [3, 1, 2], \\"fim\\": 3}"\n', encoding="utf-8")
    has(run(1, game), "curta.partida.toml: o campo fim da partida não é uma tabela")
    has(run(0, game, "--gravar"), "1 partida gravada")
    recording.write_bytes(kept)

    # A partida jogada de verdade tem nome e sorteios, que ficam.
    body = kept.decode().split("\n", 1)[1].replace('nome = "curta"', 'nome = "de sexta"').replace("jogo.tabela = ", 'jogo.sorteios = "{}"\njogo.tabela = ')
    real = f'soma = "{zlib.crc32(body.encode()):08x}"\n{body}'
    recording.write_text(real, encoding="utf-8")
    has(run(0, game, "--gravar"), "1 partida gravada")
    assert recording.read_text(encoding="utf-8") == real, recording.read_text(encoding="utf-8")
    recording.write_bytes(kept)

    # Nem por atalho se grava fora da pasta: o da pasta das partidas, com ou sem fim, e o do arquivo de passagem.
    outside = Path(folder, "fora")
    outside.mkdir()
    (outside / "alvo").write_text("meu", encoding="utf-8")
    passing = recording.with_name("curta.partida.toml.parte")
    for target in (outside / "alvo", outside / "novo"):
        passing.symlink_to(target)
        has(run(1, game, "--gravar"), "sai da pasta do projeto, por um atalho: não gravei")
        passing.unlink()
    recording.unlink()
    recording.parent.rmdir()
    for target in (outside, outside / "nova"):
        recording.parent.symlink_to(target)
        has(run(1, game, "--gravar"), "sai da pasta do projeto, por um atalho: não gravei")
        recording.parent.unlink()
    assert [p.name for p in outside.iterdir()] == ["alvo"] and (outside / "alvo").read_text(encoding="utf-8") == "meu", "gravou fora da pasta"
    recording.parent.mkdir()
    recording.write_bytes(kept)

    # Sem pasta temporária não há onde guardar: reprova, e a pasta atual fica limpa.
    here = Path(folder, "aqui")
    here.mkdir()
    for place in ("/proc", "/dev/null"):
        has(run(1, game, cwd=here, env={**os.environ, "TMPDIR": place}), "não consegui criar a pasta temporária")
    assert not list(here.iterdir()), "gravou na pasta atual"

    # Erro dentro da regra diz a linha dela; e o que não carrega, o laço sem fim e a partida estragada também reprovam.
    rules.write_text(RULES.replace("n > 3", "n > 2"), encoding="utf-8")
    has(run(1, game), "CAIU  partida curta\n        regras/palitos.lua, linha 5: não pode tirar 3")
    rules.write_text(RULES.replace("local regras = {}", "local regras = "), encoding="utf-8")
    has(run(1, game), "CAIU  não carregou\n        regras/palitos.lua, linha 3:")
    rules.write_text(RULES.replace("  jogo.vez = ", "  while true do end jogo.vez = "), encoding="utf-8")
    has(run(1, game), "regras/palitos.lua, linha 7: passou de 1000000 instruções", "ok    guardar e recuperar")
    rules.write_text(RULES, encoding="utf-8")
    recording.write_bytes(kept + b"x")
    has(run(1, game), "a soma não bate")
    recording.unlink()
    recording.symlink_to("/dev/null")
    has(run(1, game), "sai da pasta do projeto")
    (game / "testes/palitos.lua").write_text("teste('sem função')\n", encoding="utf-8")
    has(run(1, game), "testes/palitos.lua, linha 1: teste: é teste(")
    tests.write_text("-- teste comentado\n", encoding="utf-8")
    has(run(1, game), "CAIU  nenhum teste", "testes/palitos.lua: não chama teste nem repetir", "0 testes, 1 caiu")
    asks = "function pensa() return 7 end\n{}teste('pensa', function() {} end)\n"
    ask = "local c = pensar('pensa', 1, function(r) assert(r == 8) end) "
    for top, body, code in (("", ask, 1), (ask, "", 1), ("", ask + "cancelar(c)", 0)):
        tests.write_text(asks.format(top, body), encoding="utf-8")
        has(run(code, game), "acabou com uma conta de pensar sem entregar o resultado" if code else "1 teste, 0 caíram")
    (game / "testes/palitos.lua").unlink()
    has(run(1, game), "não há nenhum teste")
    has(run(2), "uso: testar")

    # O projeto novo já vem com um teste, que passa e que cai com a conta errada.
    subprocess.run([sys.executable, "-B", ROOT / "ferramentas/novo.py", "Jogo de prova", "--2d", "--em", folder], check=True, timeout=60, capture_output=True)
    fresh = Path(folder, "jogo-de-prova")
    has(run(0, fresh), "testes/animacao.lua", "2 testes, 0 caíram")
    sums = fresh / "regras/animacao.lua"
    sums.write_text(sums.read_text(encoding="utf-8").replace("and no_chao ", ""), encoding="utf-8")
    has(run(1, fresh), "CAIU  parado, no ar", "testes/animacao.lua, linha 11")
