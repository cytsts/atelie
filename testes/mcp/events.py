# SPDX-License-Identifier: MIT
"""Um agente monta um baú e uma loja só pelas ferramentas de evento do servidor MCP, num projeto sem eventos: começa, vê os comandos, olha a prévia, muda, erra,
desfaz, liga à peça, renomeia, confere, testa e grava. No fim, o que ficou no disco abre de novo, sem defeito, e os casos passam.

Uso: events.py <mcp> <cena> <foto>"""
import sys
import tempfile
import tomllib
from pathlib import Path

sys.argv.append(str(Path(__file__).resolve().parents[1] / "nucleo" / "fichas"))
import client  # noqa: E402
from client import Agent, check  # noqa: E402

SCENE = '[cena]\nformato = 1\ntipo = "2d"\n\n[bau-1]\nnome = "Baú"\nlugar.em = [40, 20]\n\n[ana]\nnome = "Ana"\nlugar.em = [80, 20]\n\n[heroi]\nnome = "Herói"\nlugar.em = [10, 20]\n'
LANGUAGE = '[idioma]\nformato = 1\nnome = "{}"\ngeral.oi = "{}"\n'

with tempfile.TemporaryDirectory() as folder:
    folder = Path(folder)
    for file, text in {"projeto.toml": '[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/a.cena.toml"\nidioma.base = "pt-BR"\n', "cenas/a.cena.toml": SCENE,
                       "idiomas/pt-BR.idioma.toml": LANGUAGE.format("Português do Brasil", "Olá"), "idiomas/en.idioma.toml": LANGUAGE.format("English", "Hello")}.items():
        (folder / file).parent.mkdir(exist_ok=True), (folder / file).write_text(text, encoding="utf-8")
    disk = lambda: {p.relative_to(folder).as_posix(): p.read_text(encoding="utf-8") for p in sorted(folder.rglob("*.toml"))}

    def good(tool, **with_):
        said, right = agent.call(tool, **with_)
        check(right, f"{tool} {with_}: {said}")
        return said

    agent = Agent("--pasta", folder, "cenas/a.cena.toml")
    check("eventos_comecar" in good("eventos_ver"), "sem eventos, a resposta diz como começar")
    before = disk()
    good("eventos_comecar", previa=True), check(disk() == before, "a prévia de começar não grava")
    good("eventos_comecar"), check((folder / "eventos/estado.toml").is_file() and (folder / "fichas/item.tipo.toml").is_file(), "começar cria o estado e o tipo de item")
    guide = good("eventos_ver", comandos=True)
    check(all(word in guide for word in ("\ndar: ", "\nloja: ", "\nescolha: ", "sem_chave=")), f"a lista diz os comandos e as condições: {guide[:300]}")
    before = disk()
    good("fazer", comandos=['criar_ficha tipo="item" nome="caldo"', 'mudar_ficha tipo="item" nome="caldo" campo="nome" valor="Caldo"', 'mudar peca="bau-1" campo="evento.nome" valor="bau"',
                            'mudar peca="bau-1" campo="valor.item" valor="caldo"', 'mudar peca="ana" campo="evento.nome" valor="loja"'])
    chest = ['evento nome="bau" titulo="Baú" pagina="fechado"', 'por pagina="fechado" texto="fala \\"Achei {nome.eu.item}!\\"\\ndar \\"eu.item\\" quantos=2\\nligar \\"eu.aberto\\""',
             'pagina nome="aberto"', 'mudar pagina="aberto" campo="chave" valor="eu.aberto"', 'por pagina="aberto" texto="fala \\"Está vazio.\\""']
    said = good("eventos_mudar", comandos=chest, previa=True)
    check('+ dar "eu.item" quantos=2' in said and '"bau"' not in good("eventos_ver").split("peças desta cena")[0] and "  bau," not in good("eventos_ver"), f"a prévia mostra as linhas, e nada muda: {said}")
    good("eventos_mudar", comandos=chest)
    check("2  dar \"eu.item\" quantos=2" in good("eventos_ver", evento="bau"), "o evento se lê com o número de cada linha")
    shop = ['chave nome="visitou" sobre="Já falou com a Ana"', 'texto chave="ana.oi" valor="Bom dia! O que vai ser?"', 'texto chave="ana.oi" valor="Good morning!" idioma="en"', 'evento nome="loja" titulo="A loja da Ana" pagina="aberta"',
            'mudar campo="quem" valor="Ana"', 'por pagina="aberta" texto="fala \\"@ana.oi\\"\\nligar \\"visitou\\"\\nloja [\\"caldo\\"]"']
    good("eventos_mudar", comandos=shop)
    said, right = agent.call("eventos_mudar", comandos=['evento nome="loja"', 'por pagina="aberta" texto="voar"', 'apagar_evento nome="bau"'])
    check(not right and "voar" in said and "bau" in good("eventos_ver"), f"de vários comandos, um errado recusa todos, com o motivo: {said}")
    good("eventos_mudar", comandos=['caso nome="bau" texto="agir \\"bau\\" peca=\\"bau-1\\"\\nespera item=\\"caldo\\" quantos=2 chave=\\"eu.aberto\\"\\nagir \\"bau\\" peca=\\"bau-1\\"\\nespera item=\\"caldo\\" quantos=2"',
                                    'caso nome="loja" texto="responde [\\"sair\\"]\\nagir \\"loja\\" peca=\\"ana\\"\\nespera chave=\\"visitou\\""'])
    said = good("eventos_conferir")
    check(said == "nenhum defeito", f"sem defeito: {said}")
    said, right = agent.call("eventos_testar")
    check(right and said.endswith("2 casos, 0 caíram"), f"os dois casos passam: {said}")
    check(good("eventos_testar", evento="bau").endswith("1 casos, 0 caíram"), "e dá para rodar só os de um evento")
    now = {name: text for name, text in disk().items() if name not in before}
    check(not now and disk() == before, f"nada vai para o disco antes de gravar: {sorted(now)}")
    good("eventos_renomear", tipo="chave", de="visitou", para="conhece-ana")
    check("conhece-ana" in good("eventos_ver", evento="loja") and "loja.evento.toml" in good("eventos_onde", tipo="chave", nome="conhece-ana"), "a chave troca de nome em quem usa, e se vê onde")
    good("desfazer"), check("conhece-ana" not in good("eventos_ver") and "visitou" in good("eventos_ver", evento="loja"), "o mesmo desfazer da cena desfaz o evento")
    good("refazer"), check("conhece-ana" in good("eventos_ver", evento="loja"), "e refazer o traz de volta")
    good("eventos_mudar", comandos=['evento nome="bau"', 'trocar pagina="fechado" linha=2 texto="dar \\"sumiu\\""'])
    said = good("eventos_conferir")
    check("eventos/bau.evento.toml: linha" in said and "sumiu" in said, f"o defeito vem com o arquivo e a linha: {said}")
    good("desfazer"), good("gravar_fichas"), good("gravar"), good("eventos_gravar")
    check({"eventos/bau.evento.toml", "eventos/loja.evento.toml", "testes/janela.eventos.toml"} <= set(disk()), f"gravado, está no disco: {sorted(disk())}")
    check(tomllib.loads(disk()["idiomas/en.idioma.toml"])["idioma"]["ana"]["oi"] == "Good morning!", "com o texto de cada idioma")
    agent = Agent("--pasta", folder, "cenas/a.cena.toml")
    check(good("eventos_conferir") == "nenhum defeito" and good("eventos_testar").endswith("2 casos, 0 caíram"), "aberto de novo, os casos passam do mesmo jeito")
    (folder / "eventos/loja.evento.toml").write_text(disk()["eventos/loja.evento.toml"].replace("loja [", "parar\nloja ["), encoding="utf-8")
    check("parar" in good("eventos_ver", evento="loja"), "o que outro programa gravou entre dois pedidos já entra")
    (folder / "eventos/de-fora.evento.toml").write_text("[evento]\nformato = 1\n\n[pagina.a]\n", encoding="utf-8")
    said = good("eventos_ver")
    check(said.startswith("aviso: outro programa mudou eventos/de-fora.evento.toml") and "aviso" not in good("eventos_ver"), f"e a resposta avisa, uma vez só: {said[:200]}")
    good("eventos_mudar", comandos=['evento nome="de-fora" titulo="Daqui"'])
    (folder / "eventos/de-fora.evento.toml").write_text("[evento]\nformato = 1\nnome = \"De lá\"\n\n[pagina.a]\n", encoding="utf-8")
    said = good("eventos_ver")
    check(said.startswith("aviso: eventos/de-fora.evento.toml mudou aqui e por fora") and "aviso" not in good("eventos_ver") + good("eventos_conferir"), f"mudado dos dois lados, também uma vez só: {said[:200]}")
    good("desfazer"), good("eventos_ver")
    good("eventos_mudar", comandos=[f'evento nome="e{i}"' for i in range(30)])
    for space in ("", " ", "\t "):
        said, right = agent.call("eventos_mudar", comandos=[f'{space}apagar_evento nome="e{i}"' for i in range(30)])
        check(not right and "apaga 30 eventos" in said, f"apagar muitos pede o sim, com espaço na frente ou sem: {said[:200]}")
    said, right = agent.call("eventos_mudar", comandos=['evento nome="../fora"', "parar"])
    check(not right and not list(folder.parent.glob("fora.evento.toml")), f"nada sai da pasta do projeto: {said}")
print(f"{client.checks} conferências, {client.wrong} erros")
sys.exit(client.wrong > 0)
