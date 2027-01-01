# SPDX-License-Identifier: GPL-3.0-or-later
"""Espera os pedidos do Ateliê dentro de um Blender sem janela: roda cada script num espaço limpo e devolve o que ele imprimiu e as peças que entregou, ou o erro com a linha.

    blender --background --factory-startup --python espera.py      com o canal em ATELIE_CANAL; quem sobe é o Ateliê

O canal e as mensagens estão em docs/programa-ao-lado.md. Erro de script nunca encerra este programa: só o pedido de sair e o canal fechado, que
é o Ateliê indo embora. Quem põe este script à prova é o teste `sidecar_blender`, de testes/nucleo/sidecar.cpp.
"""
import contextlib
import io
import os
import socket
import sys
import traceback

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # o Blender não põe a pasta do script entre as dos módulos
import bloco

CHANNEL = 2                                                 # a versão das mensagens; é a mesma de nucleo/include/atelie/sidecar.h
MOST = 16 << 20                                             # teto de uma mensagem, em bytes
MOST_SAID = 1 << 20                                         # teto do que um script imprime, em letras
MOST_PIECES = 64                                            # teto de peças num pedido


def receive(reader):
    """A próxima mensagem, ou None quando o canal fechou. O que chega fora do formato é erro: dali em diante não há como se entender."""
    head = reader.readline(10)
    if not head:
        return None
    if not head.endswith(b"\n") or not head[:-1].isdigit() or int(head) > MOST:
        raise ValueError("o canal trouxe algo que não é mensagem")
    body = reader.read(int(head))
    return body if len(body) == int(head) else None


def send(channel, body, blocks=()):
    """Manda a mensagem e, junto dela, os descritores dos blocos de memória (SCM_RIGHTS). O Ateliê fica com a cópia dele; a daqui é de quem chamou."""
    data = b"%d\n" % len(body) + body
    sent = socket.send_fds(channel, [data], list(blocks)) if blocks else 0
    channel.sendall(data[sent:])


def clean():
    """Deixa o Blender vazio: sem o que o último script criou, e sem o cubo, a luz e a câmera de partida.

    Abre o arquivo vazio de fábrica, em uns 5 ms. As preferências ficam: voltar também a elas custa 50 ms por pedido."""
    bpy.ops.wm.read_homefile(use_empty=True, use_factory_startup=True)


def line_of(error, name):
    """A linha do script em que o erro se deu: a mais funda que é dele, e não a de uma biblioteca que ele chamou."""
    if isinstance(error, SyntaxError) and error.filename == name:
        return error.lineno or 0
    found = 0
    for frame, line in traceback.walk_tb(error.__traceback__):
        if frame.f_code.co_filename == name:
            found = line
    return found


def problem(line, what, said=""):
    what = what.encode("utf-8", "replace")
    return b"erro %d %d\n" % (line, len(what)) + what + said.encode("utf-8", "replace")


def run(name, text, measures):
    """Roda o script com as medidas e devolve a resposta e os blocos das peças que ele entregou. O que ele fizer de errado vira resposta, e nunca erro deste programa."""
    said, error, blocks = io.StringIO(), None, []

    def deliver(piece):
        """`entregar(objeto)`, para o script: a malha do objeto vai ao Ateliê pela memória, junto com a resposta."""
        if len(blocks) >= MOST_PIECES:
            raise ValueError("um pedido entrega até %d peças" % MOST_PIECES)
        blocks.append(bloco.write(piece))

    space = {"__name__": "__main__", "__file__": name, "medidas": measures, "entregar": deliver}  # um espaço novo: nada do script anterior aparece aqui
    try:
        with contextlib.redirect_stdout(said), contextlib.redirect_stderr(said):
            exec(compile(text, name, "exec"), space)
    except BaseException as caught:                         # também sys.exit() e Ctrl+C: o script não decide quando este programa acaba
        if not isinstance(caught, SystemExit) or caught.code not in (None, 0):
            error = caught
    said = said.getvalue()
    if len(said) > MOST_SAID:
        said = said[:MOST_SAID] + "\n[o script imprimiu mais que isto, e o resto foi cortado]\n"
    if error is None:
        return b"certo %d\n" % len(blocks) + said.encode("utf-8", "replace"), blocks
    for block in blocks:                                    # com erro, nenhuma peça vai
        os.close(block)
    return problem(line_of(error, name), traceback.format_exception_only(type(error), error)[-1].strip(), said), []


def answer(body):
    import tomllib                                          # aqui, e não no topo: um Blender velho ainda diz a versão dele antes de ser recusado
    head, _, rest = body.partition(b"\n")
    words = head.decode("utf-8", "replace").split(" ", 2)
    if len(words) < 3 or words[0] != "rodar" or not words[1].isdigit() or int(words[1]) > len(rest):
        return problem(0, "pedido que este programa não entende: " + head[:80].decode("utf-8", "replace")), []
    try:
        measures, text = tomllib.loads(rest[:int(words[1])].decode("utf-8")), rest[int(words[1]):].decode("utf-8")
    except ValueError as wrong:                             # texto que não é UTF-8, ou medidas que não são TOML
        return problem(0, "pedido estragado: %s" % wrong), []
    return run(words[2], text, measures)


def main():
    if "ATELIE_CANAL" not in os.environ:
        raise SystemExit(__doc__)
    channel = socket.socket(fileno=int(os.environ["ATELIE_CANAL"]))
    reader = channel.makefile("rb")
    clean()
    try:
        send(channel, b"pronto %d %s" % (CHANNEL, ".".join(map(str, bpy.app.version)).encode()))
        while True:
            body = receive(reader)
            if body is None or body == b"sair":
                break
            reply, blocks = answer(body)
            try:
                send(channel, reply, blocks)
            finally:
                for block in blocks:                        # o Ateliê já tem os dele: fechados aqui, a memória é solta quando ele acabar de ler
                    os.close(block)
            clean()                                         # depois de responder: o pedido não espera a limpeza, e o Blender parado fica leve
    except OSError:
        pass                                                # o Ateliê fechou o canal no meio de uma mensagem


if __name__ == "__main__":
    main()
