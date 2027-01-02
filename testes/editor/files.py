# SPDX-License-Identifier: MIT
"""O painel Arquivos numa tela virtual: abrir a cena, o mapa, as fichas, o evento e o script com um clique, e o que não abre diz por quê; criar, mudar o nome e
a lixeira; trocar de cena e fechar com mudança por gravar sempre pergunta; abrir projeto e guardar como, com o caminho escrito, e desistir não muda nada.
Uso: files.py <atelie_editor_window> <pasta> [mapas|jogo]: com `mapas`, só o que há com um mapa por gravar; com `jogo`, do projeto novo ao pacote numa
janela só. O programa pode ser um que abra o editor noutra parte, como o do pacote instalado"""
import os, shutil, subprocess, sys, time, tomllib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "motor"))
from virtual_screen import Program, Screen
from hand import Hand
from picture import color, write_png

part = sys.argv[3] if sys.argv[3:] else ""
program, folder = sys.argv[1], Path(sys.argv[2]).resolve() / ("editor-arquivos" + (part and "-" + part))
shutil.rmtree(folder, ignore_errors=True)
game, other, layout, bin_ = folder / "jogo", folder / "outro", folder / "arrumacao", folder / "dados" / "Trash"
for name in ("arte", "mapas", "cenas", "fichas", "eventos", "scripts"):
    (game / name).mkdir(parents=True)
(other / "cenas").mkdir(parents=True), layout.mkdir()
SCENE = '[cena]\nformato = 1\ntipo = "2d"\n\n[caixa]\nnome = "Caixa"\nimagem.arquivo = "arte/caixa.png"\nlugar.em = [64, 96]\n'
GAME = '[projeto]\nformato = 1\nnome = "Prova"\ncena = "cenas/rua.cena.toml"\npontos_por_metro = 16\n'
write_png(game / "arte" / "folha.png", [[color(y // 16 * 16 + x // 16) for x in range(256)] for y in range(96)])
write_png(game / "arte" / "caixa.png", [[(230, 40, 40)] * 32 for _ in range(32)])
(game / "projeto.toml").write_text(GAME), (other / "projeto.toml").write_text(GAME.replace("Prova", "Outro"))
(game / "cenas" / "rua.cena.toml").write_text(SCENE), (game / "cenas" / "praia.cena.toml").write_text(SCENE.replace("caixa]", "bote]"))
(other / "cenas" / "rua.cena.toml").write_text('[cena]\nformato = 1\ntipo = "3d"\n\n[lado]\ncolisao.medida = [1, 1, 1]\n')
(game / "cenas" / "torta.cena.toml").write_text("[cena\n")
(game / "mapas" / "chao.mapa.toml").write_text('[mapa]\nformato = 1\nfolha.arquivo = "arte/folha.png"\nfolha.azulejo = [16, 16]\nfolha.colunas = 16\n\n[camada.chao]\nordem = -1\ny0.x0 = [1, 2, 3]\n')
(game / "fichas" / "item.tipo.toml").write_text('[tipo]\nformato = 1\nnome = "Itens"\n\n[campos.preco]\nnome = "Preço"\ntipo = "numero"\nde = 0\nate = 99\npadrao = 1\n')
(game / "fichas" / "item.fichas.toml").write_text("[fichas]\nformato = 1\n\n[pocao]\npreco = 5\n")
(game / "eventos" / "bau.evento.toml").write_text("[evento]\nformato = 1\n\n[pagina.primeira]\nfaz = '''\nesperar 1\nesperar 2\n'''\n")
(game / "scripts" / "heroi; touch x.lua").write_text("-- nada\n")
writer = folder / "escreve"
writer.write_text(f'#!/bin/sh\nprintf "%s\\n" "$#" "$@" > "{folder}/recebeu"\n'), writer.chmod(0o755)
(layout / "paineis.txt").write_text("atelie-paineis 1\nlado 0.45\n  abas 0 arquivos pecas\n  pilha 0.8\n    abas 0 vista mapa fichas eventos propriedades\n    abas 0 conversa exportar\n")
games = folder / "jogos"                                    # onde nascem os projetos novos
games.mkdir(), (folder / "fechada").mkdir(0o555), (games / "damas").mkdir(), (folder / "programas").mkdir(), (folder / "pacotes").mkdir()
# Um Python que demora quando se pede, e um xdg-open que só anota a pasta que abriria.
for name, does in (("python3", f'[ -e "{folder}/devagar" ] && exec sleep 60\nexec "{shutil.which("python3", path="/usr/bin") or sys.executable}" "$@"'), ("xdg-open", f'printf %s "$1" > "{folder}/aberta"')):
    (folder / "programas" / name).write_text(f"#!/bin/sh\n{does}\n"), (folder / "programas" / name).chmod(0o755)

with Screen() as t:
    t.environment["XDG_DATA_HOME"] = str(folder / "dados")

    def chord(*keys):
        for key in keys[:-1]:
            t.key(key, True)
        t.tap(keys[-1])
        for key in reversed(keys[:-1]):
            t.key(key, False)

    def opens(*where):
        global p, hand
        p = Program(program, t, "--tela", "1200x760", "--arrumacao", layout, *where, "--limite", "220")
        p.expect(lambda: "PRONTO" in p.said(), "o editor abriu", 20)
        hand = Hand(t, p)

    def click(name):
        """No meio de um lugar do painel, ou de uma resposta: o último que se disse dele."""
        hand.to(*(int(v) for v in p.last(name + " ")[len(name) + 1:].split()[:2])), t.button(1)

    file = lambda name: click("lugar de arquivo " + name)
    button = lambda name: click("lugar de " + name)
    answer = lambda name: click("resposta " + name)
    says = lambda: p.last("recado dos arquivos ")[20:]
    asks = lambda: p.last("pergunta ")[9:]
    scene = lambda: p.last("cena aberta ")[12:]
    rows = lambda: p.last("arquivos ")[9:].split("\t")
    front = lambda name: p.last(f"painel {name} ").endswith("frente")

    def write(text):
        """Por cima do que já estava no campo; de um caminho com o mesmo começo, só o que muda."""
        before = asks().partition("[")[2].partition("]")[0]
        same = len(os.path.commonprefix((before, text)))
        if same < 20:
            same = 0
            chord("Control_L", "a"), t.tap("BackSpace")
        for _ in before[same:] if same else "":
            t.tap("BackSpace")
        names = {".": "period", "-": "minus", "/": "slash", " ": "space"}
        for letter in text[same:]:
            if letter == "_":
                chord("Shift_L", "minus")
            elif letter.isupper():
                chord("Shift_L", letter.lower())
            else:
                t.tap(names.get(letter, letter))
        p.expect(lambda: f"[{text}]" in asks(), f"escreveu {text}")

    def move_piece():
        """Uma mudança por gravar: a cópia da peça da cena."""
        before = p.last("passos ")
        at = p.last("plana peça ").split()[-2:]
        hand.to(*(int(v) for v in at)), t.button(1), chord("Control_L", "d")
        p.expect(lambda: p.last("passos ") != before, "a cena mudou")

    def everything():
        opens(game)
        p.expect(lambda: "projeto.toml" in rows() and "cenas" in rows(), "o painel mostra a pasta do projeto")
        for name in ("cenas", "scripts", "mapas", "fichas", "eventos", "arte"):
            file(name)
        p.expect(lambda: {"cenas/praia.cena.toml", "mapas/chao.mapa.toml", "arte/caixa.png"} <= set(rows()), "um clique abre cada pasta")

        file("mapas/chao.mapa.toml")
        p.expect(lambda: front("mapa") and p.last("mapa página ").endswith("chao.mapa.toml"), "um clique abre o mapa, com a arte do projeto")
        file("fichas/item.fichas.toml")
        p.expect(lambda: front("fichas") and "escolhido" in p.last("tipo item "), "as fichas")
        file("eventos/bau.evento.toml")
        p.expect(lambda: front("eventos") and p.last("evento aberto ").startswith("evento aberto bau/"), "o evento")
        file("arte/caixa.png")
        p.expect(lambda: says().startswith("recusa arte/caixa.png é uma imagem"), "a imagem diz por que não abre")
        file("cenas/torta.cena.toml")
        p.expect(lambda: says().startswith("recusa Não abriu. ") and scene().endswith("rua.cena.toml"), "a cena com defeito diz qual é, e a de antes fica")
        file("cenas/praia.cena.toml")
        p.expect(lambda: front("vista") and scene().endswith("praia.cena.toml") and p.last("plana peça bote "), "um clique abre outra cena")
        assert p.last("plana defeitos ") == "plana defeitos -", p.last("plana defeitos ")

        file("scripts/heroi; touch x.lua")
        p.expect(lambda: "escolha o editor de texto" in says(), "sem editor de texto, nos testes, nada abre e se diz")
        button("texto"), p.expect(lambda: "comando do editor" in asks(), "pergunta qual")
        write(str(writer))
        t.tap("Return"), p.expect(lambda: asks() == "-", "escolheu")
        file("scripts/heroi; touch x.lua")
        p.expect(lambda: (folder / "recebeu").exists() and (folder / "recebeu").read_text() == f"1\n{game}/scripts/heroi; touch x.lua\n", "o script abre nele, num argumento só")
        assert (layout / "editor-de-texto.txt").read_text() == str(writer), "a escolha fica guardada"

        # trocar de cena com mudança por gravar: as três respostas
        move_piece(), file("cenas/rua.cena.toml")
        p.expect(lambda: asks().startswith("Falta gravar: a cena praia.cena.toml"), "trocar com mudança por gravar pergunta")
        t.tap("Escape")
        p.expect(lambda: asks() == "-" and scene().endswith("praia.cena.toml") and p.last("passos ") == "passos 1 0", "ficar não muda nada")
        file("cenas/rua.cena.toml"), p.expect(lambda: asks() != "-", "pergunta de novo"), answer("descartar")
        p.expect(lambda: scene().endswith("rua.cena.toml") and len(tomllib.loads((game / "cenas/praia.cena.toml").read_text())) == 2, "descartar troca, e o arquivo fica como era")
        move_piece(), file("cenas/praia.cena.toml"), p.expect(lambda: asks() != "-", "pergunta"), answer("gravar")
        p.expect(lambda: scene().endswith("praia.cena.toml") and len(tomllib.loads((game / "cenas/rua.cena.toml").read_text())) == 3, "gravar grava, e troca")

        # criar, mudar o nome e a lixeira
        file("cenas/praia.cena.toml"), button("criar"), p.expect(lambda: asks().startswith("Criar o qu"), "criar o quê"), answer("cena-2d")
        p.expect(lambda: "Fica em cenas/" in asks(), "e com que nome"), write("rua"), t.tap("Return")
        p.expect(lambda: "já há cenas/rua.cena.toml" in asks(), "o nome que já há é recusado, e a pergunta fica")
        write("gruta"), t.tap("Return")
        p.expect(lambda: scene().endswith("gruta.cena.toml") and "cenas/gruta.cena.toml" in rows(), "a cena nova nasce e abre")
        file("arte/caixa.png"), button("nome"), p.expect(lambda: "[caixa.png]" in asks(), "o nome de agora já vem escrito")
        write("cofre.png"), t.tap("Return")
        p.expect(lambda: "é citado em cenas/praia.cena.toml na linha 7, cenas/rua.cena.toml na linha 7" in asks(), "avisa quem cita")
        answer("trocar"), p.expect(lambda: says() == "arte/caixa.png agora é arte/cofre.png." and "arte/cofre.png" in rows(), "mudou")
        assert all('"arte/cofre.png"' in (game / f"cenas/{name}.cena.toml").read_text() for name in ("rua", "praia")), "quem cita acompanha"
        file("cenas/gruta.cena.toml"), button("nome"), p.expect(lambda: "[gruta.cena.toml]" in asks(), "a cena aberta também muda de nome"), write("mina.cena.toml"), t.tap("Return")
        p.expect(lambda: scene().endswith("mina.cena.toml") and not (game / "cenas/gruta.cena.toml").exists(), "e o editor vai com ela")
        button("lixeira"), p.expect(lambda: says().startswith("recusa A cena aberta fica"), "a cena aberta não vai para a lixeira")
        file("cenas/rua.cena.toml"), p.expect(lambda: scene().endswith("rua.cena.toml") and p.last("plana defeitos ") == "plana defeitos -", "a cena abre com a imagem de nome novo")
        file("arte/cofre.png"), button("lixeira"), p.expect(lambda: "é citado em" in asks(), "o que é citado avisa antes"), answer("desistir")
        p.expect(lambda: asks() == "-" and (game / "arte/cofre.png").exists(), "e desistir o deixa")
        file("scripts/heroi; touch x.lua"), t.tap("Delete")
        p.expect(lambda: (bin_ / "files" / "heroi; touch x.lua").exists() and "scripts/heroi; touch x.lua" not in rows(), "Delete manda para a lixeira do sistema")
        (game / "cenas" / "de-fora.cena.toml").write_text(SCENE)
        p.expect(lambda: "cenas/de-fora.cena.toml" in rows(), "o arquivo que outro programa cria aparece")

        # guardar como e abrir projeto, com o caminho escrito: no teste não há janela do sistema
        button("guardar"), p.expect(lambda: "[" + str(game) + "/cenas/rua.cena.toml]" in asks(), "sem a janela do sistema, escreve-se o caminho")
        t.tap("Escape"), p.expect(lambda: asks() == "-" and scene().endswith("rua.cena.toml"), "cancelar não muda nada")
        button("guardar"), p.expect(lambda: asks() != "-", "outra vez"), write(str(folder / "fora")), t.tap("Return")
        p.expect(lambda: "tem de ficar na pasta do projeto" in asks(), "fora do projeto, não"), write(str(game / "cenas" / "copia")), t.tap("Return")
        p.expect(lambda: scene().endswith("cenas/copia.cena.toml"), "guardou com outro nome, e é ela que está aberta")
        assert (game / "cenas/copia.cena.toml").read_bytes() == (game / "cenas/rua.cena.toml").read_bytes()
        button("projeto"), p.expect(lambda: asks().startswith("Abrir projeto"), "abrir projeto"), write(str(folder)), t.tap("Return")
        p.expect(lambda: "não há um projeto.toml" in asks(), "a pasta sem projeto.toml é recusada"), write(str(other)), t.tap("Return")
        p.expect(lambda: scene() == str(other / "cenas/rua.cena.toml") and "arte" not in rows() and p.last("peça lado "), "o outro projeto abriu, com a cena 3D dele")

        # fechar com mudança por gravar
        at = p.last("peça lado ").split()[2:4]
        hand.to(*(int(v) for v in at)), t.button(1), p.expect(lambda: p.last("escolhida ") == "escolhida lado", "escolheu a peça 3D"), chord("Control_L", "d")
        p.expect(lambda: p.last("passos ") == "passos 1 0", "mudou a cena")
        t.ask_to_close(), p.expect(lambda: asks().startswith("Falta gravar: a cena rua.cena.toml"), "fechar com mudança por gravar pergunta")
        answer("ficar"), p.expect(lambda: asks() == "-", "ficar fica")
        time.sleep(.3)
        assert p.p.poll() is None, "fechou mesmo assim"
        t.ask_to_close(), p.expect(lambda: asks() != "-", "e pergunta outra vez"), answer("gravar"), p.ends_well()
        assert len(tomllib.loads((other / "cenas/rua.cena.toml").read_text())) == 3, "gravou antes de fechar"
        opens(other / "cenas/rua.cena.toml"), t.ask_to_close(), p.ends_well()

    def with_maps():
        # só um mapa aberto, sem cena: pintar e fechar pergunta, e uma resposta basta
        chao = game / "mapas/chao.mapa.toml"
        def paint(column):
            before = p.last("mapa passos ")
            left, top, side = (float(v) for v in p.last("mapa canto ").split()[2:])
            t.tap("x"), hand.to(round(left + side * (column + .5)), round(top + side * .5)), t.button(1)
            p.expect(lambda: p.last("mapa passos ") != before, "apagou um lugar do mapa")
        opens(chao), p.expect(lambda: p.last("mapa canto "), "o mapa aparece")
        paint(1), t.ask_to_close(), p.expect(lambda: asks().startswith("Falta gravar: o mapa mapas/chao.mapa.toml"), "o mapa por gravar também pergunta")
        was = chao.read_text()
        answer("gravar"), p.ends_well()
        assert chao.read_text() != was, "gravou o mapa e fechou, sem reclamar da cena de exemplo"
        # com o mapa por gravar, abrir outro projeto pergunta por ele, e ficar o deixa como estava
        was = chao.read_text()
        opens(chao), p.expect(lambda: p.last("mapa canto "), "o mapa aparece"), paint(0), button("projeto")
        p.expect(lambda: asks().startswith("Abrir projeto"), "abrir projeto"), write(str(other)), t.tap("Return")
        p.expect(lambda: asks().startswith("Falta gravar: o mapa mapas/chao.mapa.toml"), "trocar de projeto pergunta pelo mapa"), answer("ficar")
        p.expect(lambda: asks() == "-" and p.last("mapa passos ") == "mapa passos 1 0", "e ficar o deixa como estava")
        t.ask_to_close(), p.expect(lambda: asks() != "-", "pergunta ao fechar"), answer("descartar"), p.ends_well()
        assert chao.read_text() == was, "descartar não grava"

    def from_new_to_package():
        t.environment |= {"HOME": str(folder), "PATH": f"{folder}/programas:{os.environ['PATH']}", "XDG_CONFIG_HOME": str(folder / "ajustes")}
        opens()                                             # sem projeto nenhum, como na primeira vez: a pasta proposta é a da pessoa
        gone = lambda: p.expect(lambda: asks() == "-", "a pergunta se foi")
        start = lambda: (button("novo"), p.expect(lambda: asks().startswith("O nome do jogo novo"), "pergunta o nome"))
        named = lambda name: (write(name), t.tap("Return"), p.expect(lambda: asks().startswith("Começar de qu"), "pergunta o molde"))
        mold = lambda which: (answer(which), p.expect(lambda: asks().startswith("Onde criar"), "pergunta a pasta"))

        # desistir em cada pergunta, e com ele já a criar
        start(), t.tap("Escape"), gone()
        start(), t.tap("Return"), p.expect(lambda: "escreva um nome" in asks(), "sem nome, não"), named("Ilha"), answer("desistir"), gone()
        start(), named("Ilha"), mold("2d"), t.tap("Escape"), gone()
        (folder / "devagar").touch()
        start(), named("Ilha"), mold("2d"), write(str(games)), t.tap("Return"), p.expect(lambda: asks().startswith("Criando Ilha"), "diz que está a criar"), t.tap("Escape")
        p.expect(lambda: asks() == "-" and says().startswith("recusa Parado."), "desistir o encerra")
        (folder / "devagar").unlink()
        assert [one.name for one in games.iterdir()] == ["damas"] and not any((games / "damas").iterdir()), "desistir deixou alguma coisa"

        # o nome recusado e a pasta que já existe voltam à pergunta do nome, com o motivo; e só ele se escreve outra vez
        start(), named("..."), mold("mesa"), write(str(folder / "nada")), t.tap("Return"), p.expect(lambda: "não há a pasta" in asks(), "a pasta que não existe é recusada")
        write(str(folder / "fechada")), t.tap("Return"), p.expect(lambda: "não posso gravar em" in asks(), "nem a que não aceita escrita")
        write(str(games)), t.tap("Return"), p.expect(lambda: "[...] o nome precisa de ao menos uma letra" in asks(), "o nome sem letra é recusado", 20)
        write("Damas"), t.tap("Return"), p.expect(lambda: f"[Damas] já existe {games}/damas" in asks(), "a pasta que já existe é recusada, também na demo", 20)
        assert not any((games / "damas").iterdir()), "mexeu na pasta que já existia"
        write("Trilha"), t.tap("Return"), p.expect(lambda: says() == "Projeto aberto: trilha." and "projeto.toml" in rows(), "a demo de mesa nasce e abre", 30)

        # com mudança por gravar, o projeto novo nasce e a pergunta é a mesma de abrir outro
        move_piece(), start(), named("Ilha do Sol"), mold("2d"), p.expect(lambda: f"[{games}]" in asks(), "já propõe a pasta ao lado do projeto de agora"), t.tap("Return")
        p.expect(lambda: asks().startswith("Falta gravar: "), "a mudança por gravar pergunta antes", 30), answer("ficar"), gone()
        assert says() == f"Projeto criado em {games}/ilha-do-sol." and f"{games}/trilha/" in scene(), says()
        button("projeto"), p.expect(lambda: asks().startswith("Abrir projeto"), "abrir projeto"), write(str(games / "ilha-do-sol")), t.tap("Return")
        p.expect(lambda: asks().startswith("Falta gravar: "), "pergunta"), answer("descartar")
        p.expect(lambda: says() == "Projeto aberto: ilha-do-sol.", "abriu o de 2D")

        # mexe na cena, grava e exporta
        drawn = Path(scene())
        had = len(tomllib.loads(drawn.read_text()))
        move_piece(), chord("Control_L", "s")
        p.expect(lambda: len(tomllib.loads(drawn.read_text())) == had + 1, "gravou a cópia")
        hand.to(*(int(v) for v in p.last("painel exportar ").split(" aba ")[1].split()[:2])), t.button(1)
        def press(name):
            at = lambda: next((one.split()[1:3] for one in p.last("exportar ").removeprefix("exportar ").split("\t") if one.startswith(name + " ")), None)
            p.expect(at, f"{name} aparece no painel de exportar"), hand.to(*(int(v) for v in at())), t.button(1)
        press("pasta"), p.expect(lambda: asks().startswith("Pasta do pacote"), "pergunta a pasta do pacote"), write(str(folder / "pacotes")), t.tap("Return"), gone()
        press("exportar"), p.expect(lambda: p.last("pacote ").startswith("pacote Pronto: ") and (folder / "aberta").exists(), "o pacote sai", 90)
        made = Path(p.last("pacote ").removeprefix("pacote Pronto: ").split(". Há")[0])
        assert made.parent == folder / "pacotes" and made.is_file(), made
        t.ask_to_close(), p.ends_well()

        # e o jogo dele roda longe daqui
        sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "exportar"))
        from outside import boxed, unpack
        line, env = boxed(unpack(made, folder / "pacotes/aberto"), ["PACOTE/jogar", "--sem-janela", "--tela", "640x360", "--passos", "30", "--foto", "PACOTE/foto.png"], DISPLAY=t.name)
        done = subprocess.run(line, env=env, cwd="/", capture_output=True, text=True, timeout=100)
        assert done.returncode == 0 and next((folder / "pacotes/aberto").glob("*/foto.png")).stat().st_size > 1000, f"o jogo do pacote não rodou: {done.stdout[-1500:]}{done.stderr[-1500:]}"

    {"": everything, "mapas": with_maps, "jogo": from_new_to_package}[part]()
print("o painel Arquivos abre, cria, muda e joga fora, e nada se perde calado" if part != "jogo" else "do projeto novo ao pacote, numa janela só")
