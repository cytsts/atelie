#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""As extensões, em Lua e em C++: o que dão ao script, o que cada defeito diz, e que nada de fora carrega sem o sim. Uso: extensions.py CORREDOR TESTAR PASTA_DO_JOGADOR"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
RUNNER, RULES, PLAYER = (Path(path).resolve() for path in sys.argv[1:4])
sys.path.insert(0, str(ROOT / "ferramentas"))
import exportar  # noqa: E402
import extensao  # noqa: E402

LETTER = ROOT / "motor/fonts/NotoSans-Regular.ttf"
TOOL = ROOT / "ferramentas/extensao.py"
failed = 0


def check(right, what, more=""):
    global failed
    failed += not right
    print(("  ok    " if right else "  CAIU  ") + what + ("" if right else f"\n{more}"))


def game(folder, uses, script, more="", scenes=None):
    """Um projeto de uma cena só, com o script na cena."""
    (folder / "cenas").mkdir(parents=True, exist_ok=True)
    (folder / "projeto.toml").write_text(f'[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/a.cena.toml"\npontos_por_metro = 16\nextensoes.usa = {uses}\n{more}', encoding="utf-8")
    for name, text in {"a": script, **(scenes or {})}.items():
        (folder / f"cenas/{name}.cena.toml").write_text(f'[cena]\nformato = 1\nnome = "{name}"\ntipo = "2d"\nscript.arquivo = "cenas/{name}.lua"\n', encoding="utf-8")
        (folder / f"cenas/{name}.lua").write_text(text, encoding="utf-8")
    return folder


def lua(folder, name, code, offers="[]", more="", version="1.0.0"):
    place = folder / "extensoes" / name
    place.mkdir(parents=True, exist_ok=True)
    (place / "extensao.toml").write_text(f'[extensao]\nformato = 1\nnome = "{name}"\nversao = "{version}"\narquivo = "{name}.lua"\noferece = {offers}\n{more}', encoding="utf-8")
    (place / f"{name}.lua").write_text(code, encoding="utf-8")


def play(folder, steps=3, env=None):
    done = subprocess.run([RUNNER, folder, str(steps), LETTER], capture_output=True, text=True, env=env or os.environ, timeout=120)
    return done.stdout if done.returncode == 0 else f"saiu com {done.returncode}\n{done.stdout}{done.stderr}"


def tool(*args, env=None):
    return subprocess.run([sys.executable, "-B", TOOL, *map(str, args)], capture_output=True, text=True, env=env or os.environ, stdin=subprocess.DEVNULL)


def in_lua(tmp):
    print("em Lua")
    one = game(tmp / "lua", '["contagem", "dobro 1.1"]', 'function passo()\n  if contagem.acabou("x") then dizer("acabou em " .. dobro.de(21)) abrir("cenas/b.cena.toml") end\nend\nfunction comeco() contagem.comecar("x", 0.05) contagem.comecar("y", 1) dizer(tostring(select(2, dobro.nada()))) end',
               scenes={"b": 'function comeco() dizer("y " .. contagem.resta("y") * 60) end'})
    shutil.copytree(ROOT / "exemplos/extensoes/contagem", one / "extensoes/contagem")
    lua(one, "dobro", 'dobro = {}\nfunction dobro.de(n) return 2 * n end\nfunction dobro.nada() return nil, "por isto" end', '["de", "nada"]', version="1.2.0")
    said = play(one, 6)
    check(said.startswith("disse por isto\ndisse acabou em 42\ndisse y 5") and "defeito" not in said, "duas dão funções ao script, a contagem anda, acaba e continua na cena seguinte", said)

    luck = game(tmp / "sorte", '["sorte"]', 'function passo() dizer(sorte.tira()) end')
    lua(luck, "sorte", "sorte = {}\nfunction sorte.tira() return sortear(1, 1000000) .. ' ' .. math.random(1000000) end", '["tira"]')
    check(play(luck) == play(luck) and play(luck).count("disse") == 3, "a mesma semente dá a mesma partida", play(luck))

    script = 'function passo() dizer("segue") end'
    missing = play(game(tmp / "falta", '["nada", "velha 2.0", "pede", "nova", "a", "b"]', script))
    check("defeito projeto.toml, linha 6: extensoes.usa: nada: extensoes/nada/extensao.toml: não há esse arquivo" in missing and missing.count("segue") == 3, "a que falta: qual, arquivo e linha, e o jogo anda", missing)
    folder = tmp / "falta"
    lua(folder, "velha", "velha = {}", version="1.9.0")
    lua(folder, "pede", "pede = {}", more='pede = ["velha 1.0", "outra"]')
    lua(folder, "nova", "nova = {}", more='atelie = "999.0.0"')
    lua(folder, "a", "a = {}", more='pede = ["b"]')
    lua(folder, "b", "b = {}", more='pede = ["a"]')
    said = play(folder)
    check("velha: o jogo pede a 2.0.0, e a que há é a 1.9.0" in said, "versão que não há", said)
    check("extensão pede: extensoes/pede/extensao.toml, linha 7: pede outra, que não está ligada" in said and "extensão nova: extensoes/nova/extensao.toml, linha 7: pede o Ateliê 999.0.0" in said, "o que ela pede e falta, e o Ateliê mais novo", said)
    check("extensão a: " in said and "ou as duas se pedem" in said and said.count("segue") == 3, "duas que se pedem ficam de fora, sem travar", said)

    bad = game(tmp / "erra", '["cai", "laco", "come", "torta", "mover", "ralha"]', 'function passo()\n  local ok, why = pcall(ralha.nao)\n  dizer(tostring(why))\n  dizer("segue")\nend')
    lua(bad, "cai", "cai = {}\nfunction cai.passo()\n  local x = nil + 1\nend")
    lua(bad, "laco", "laco = {}\nfunction laco.passo()\n  while true do end\nend")
    lua(bad, "come", "come = {}\nfunction come.passo()\n  local t = {}\n  for i = 1, 1e9 do t[i] = ('x'):rep(1000000) .. i end\nend")
    lua(bad, "torta", "torta = {}\nfunction torta.passo( end")
    lua(bad, "mover", "mover = {}\nfunction mover.oi() end", '["oi"]')
    lua(bad, "ralha", 'ralha = {}\nfunction ralha.nao()\n  error("não pode")\nend', '["nao", "some"]')
    said = play(bad)
    for what, text in {"erro no passo dela": "extensão cai: parou: extensoes/cai/cai.lua, linha 3: ", "laço sem fim": "extensão laco: parou: extensoes/laco/laco.lua, linha 3: passou de", "memória": "extensão come: parou: extensoes/come/come.lua",
                       "texto com defeito": "extensão torta: extensoes/torta/torta.lua, linha 2: ", "nome de uma função do jogo": "extensão mover: o jogo já tem uma função com este nome", "oferece e não tem": "oferece some, e não há function ralha.some"}.items():
        check(text in said, what, said)
    check(said.count("disse ralha.nao: extensoes/ralha/ralha.lua, linha 3: não pode") == 3, "o erro comum é de quem chamou, e ela continua", said)
    check("teto de memória" in said, "o teto de memória vale para ela", said)

    spent = play(game(tmp / "teto", '["gasta"]', 'function passo()\n  for i = 1, 100 do gasta.muito() end\nend') if not lua(tmp / "teto", "gasta", "gasta = {}\nfunction gasta.muito() for i = 1, 200000 do end end", '["muito"]') else "", 1)
    check("cenas/a.lua, linha 2: passou de" in spent, "o que ela gasta sai do teto de quem a chamou", spent)

    outside = tmp / "fora"
    lua(tmp / "solta", "espia", "espia = {}")
    game(outside, '["espia"]', script)
    (outside / "extensoes").mkdir()
    (outside / "extensoes/espia").symlink_to(tmp / "solta/extensoes/espia")
    said = play(outside)
    check("espia" in said and "sai da pasta do projeto" in said and said.count("segue") == 3, "por um atalho para fora, não", said)

    notice = game(tmp / "aviso", '["fala"]', 'function acionou(nome) dizer(nome .. " " .. fala.diz()) end')
    lua(notice, "fala", 'fala = {}\nfunction fala.diz() return "ouvi" end\nfunction fala.passo() escurecer(0, 0.01) end', '["diz"]')
    check("defeito" not in play(notice), "o aviso que nasce dela não chega por cima dela", play(notice))


def alone(tmp):
    print("sozinha")
    made = tool("nova", "lua", tmp, "conta")
    for folder in (tmp / "conta", ROOT / "exemplos/extensoes/contagem"):
        done = subprocess.run([RULES, folder], capture_output=True, text=True)
        check(done.returncode == 0 and "oferece o que promete" in done.stdout, f"testar {folder.name}", made.stderr + done.stdout + done.stderr)
    (tmp / "conta/extensao.toml").write_text((tmp / "conta/extensao.toml").read_text().replace('"total"', '"total", "falta"'))
    done = subprocess.run([RULES, tmp / "conta"], capture_output=True, text=True)
    check(done.returncode == 1 and "falta function conta.falta" in done.stdout, "testar diz o que ela prometeu e não tem", done.stdout)
    check(tool("nova", "lua", tmp, "conta").returncode and tool("nova", "lua", tmp, "Não").returncode, "nova não pisa no que há, nem aceita nome ruim")


def native(tmp):
    print("em C++")
    env = {**os.environ, "XDG_CONFIG_HOME": str(tmp / "config")}
    folder = game(tmp / "nativa", '["numero", "caminho"]', 'function passo() dizer(numero.mostrar(5)) dizer(select(2, pcall(caminho.achar, {0, 0}, {2, 0}))) end')
    (folder / "mapas").mkdir()
    shutil.copytree(ROOT / "exemplos/extensoes/caminho", folder / "extensoes/caminho", ignore=shutil.ignore_patterns("*.so"))
    made = tool("nova", "cpp", folder, "numero")
    check(made.returncode == 0, "nova cpp, na pasta de um jogo", made.stderr)
    for name in ("numero", "caminho"):
        done = tool("compilar", folder / "extensoes" / name, "--jogador", PLAYER, env=env)
        check(done.returncode == 0 and not done.stderr, f"compila {name}, sem aviso", done.stderr[-3000:])
    library = folder / "extensoes/numero/libnumero.so"
    said = play(folder, env=env)
    check(said.count("ainda não tem o seu sim") == 2, "sem o sim, não carrega, e diz como dar", said)
    check(tool("aceitar", folder, "numero", env=env).returncode == 1 and not (tmp / "config").exists(), "o sim não se dá sem terminal")
    for name in ("numero", "caminho"):
        tool("compilar", folder / "extensoes" / name, "--jogador", PLAYER, "--aceitar", env=env)
    said = play(folder, env=env)
    check("disse 0\n" in said and "disse 0.0333" in said and "a cena não tem mapa de azulejos" in said and "sim" not in said, "com o sim, dá a função, e anda a cada passo", said)
    check("pintou algo\npintou nada" in said, "pinta na tela, e a tecla dela responde", said)

    good = library.read_bytes()
    library.write_bytes(good + b"\0")
    check("extensão numero" in play(folder, env=env) and "ainda não tem o seu sim" in play(folder, env=env), "um byte a mais, e o sim já não vale")
    other = good.replace(b"interface 1,", b"interface 0,")
    library.write_bytes(other)
    said = play(folder, env=env)
    check(other != good and "foi compilada para outro: interface 0," in said, "a de outra interface é recusada antes de carregar, com o motivo", said)
    library.write_bytes(b"nada")
    check("não é uma extensão do Ateliê" in play(folder, env=env), "a que não é extensão")
    library.unlink()
    (tmp / "longe.so").write_bytes(good)
    library.symlink_to(tmp / "longe.so")
    said = play(folder, env=env)
    check("extensoes/numero/libnumero.so: fica fora da pasta do projeto" in said and "disse 0\n" not in said, "a aceita, mas por um atalho para fora, não", said)
    library.unlink()
    library.write_bytes(good)

    # No pacote: o sim vai ao lado do programa, e só para estes arquivos.
    inside = {"dados/extensoes/numero/libnumero.so": library}
    listed = extensao.carried(inside, RUNNER)
    check(re.fullmatch(r"[0-9a-f]{64} numero\n", listed) is not None, "o pacote leva a soma dela", listed)
    box = tmp / "pacote"
    box.mkdir()
    shutil.copy(RUNNER, box / "corredor")
    (box / extensao.LIST).write_text(listed)
    done = subprocess.run([box / "corredor", folder, "1", LETTER], capture_output=True, text=True, env={**env, "XDG_CONFIG_HOME": str(tmp / "ninguem")})
    check("disse 0\n" in done.stdout and "caminho.so: é código nativo" in done.stdout, "no jogo exportado, a dele carrega sem perguntar, e outra não", done.stdout)
    library.write_bytes(other)
    try:
        extensao.carried(inside, RUNNER)
        check(False, "a de outra interface não entra no pacote")
    except extensao.Problem as wrong:
        check("não foi compilada para este jogador" in str(wrong), "a de outra interface não entra no pacote", str(wrong))
    library.write_bytes(good)
    shutil.rmtree(folder / "extensoes/caminho")             # o pacote inteiro, com o jogador de verdade
    game(folder, '["numero"]', 'function passo() dizer(numero.mostrar(5)) end')
    if (PLAYER / "jogador").is_file():
        import tarfile
        try:
            target = exportar.export(PLAYER / "jogador", folder, out=tmp / "saida")
            with tarfile.open(target) as packed:
                names = {name.split("/", 1)[-1]: name for name in packed.getnames()}
                check(packed.extractfile(names[f"programa/{extensao.LIST}"]).read().decode() == listed and "dados/extensoes/numero/libnumero.so" in names, "exportar leva a biblioteca e o sim")
        except exportar.Problem as wrong:
            check(False, "exportar leva a biblioteca e o sim", str(wrong))

    # O caminho, num mapa de verdade: a parede do projeto novo obriga a dar a volta, ou não deixa.
    import novo
    world = novo.create("Mundo", tmp)
    shutil.copytree(ROOT / "exemplos/extensoes/caminho", world / "extensoes/caminho", ignore=shutil.ignore_patterns("*.so"))
    tool("compilar", world / "extensoes/caminho", "--jogador", PLAYER, "--aceitar", env=env)
    with open(world / "projeto.toml", "a", encoding="utf-8") as file:
        file.write('\nextensoes.usa = ["caminho"]\n')
    scene = next((world / "cenas").glob("*.cena.toml"))
    text = scene.read_text(encoding="utf-8")
    (world / "scripts/prova.lua").write_text('''function comeco()
  local free = {}
  for y = 0, 40 do for x = 0, 200 do if posso_ir({x, y}, {x + 1, y}) then free[#free + 1] = {x, y} end end end
  local from = free[1]
  local path = caminho.achar(from, {from[1] + 1, from[2]})
  dizer(path and #path .. " " .. path[1] - from[1] .. " " .. path[2] - from[2] or "sem")
  dizer(#caminho.achar(from, from))
  dizer(tostring(caminho.achar(from, {99999, 0}) == nil))
  dizer(select(2, pcall(caminho.achar, {1}, {2, 3})))
end
''', encoding="utf-8")
    scene.write_text(re.sub(r"(\[cena\]\n)", r'\1script.arquivo = "scripts/prova.lua"' + "\n", text, count=1), encoding="utf-8")
    said = play(world, env=env)
    check("disse 2 1 0\ndisse 0\ndisse true\ndisse " in said and "de: é {x, y}" in said, "caminho acha o vizinho, nada até si mesmo, e nil fora do mapa", said)


with tempfile.TemporaryDirectory(prefix="atelie-extensoes-") as place:
    for part in (in_lua, alone, native):
        (Path(place) / part.__name__).mkdir()
        part(Path(place) / part.__name__)
print(f"{failed} caíram" if failed else "tudo certo")
sys.exit(1 if failed else 0)
