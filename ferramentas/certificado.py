# SPDX-License-Identifier: MIT
"""O certificado: um recibo do validador, assinado, dentro da história do git. Explicação em docs/certificado.md.

Ele mora na mensagem de um commit vazio, logo depois do commit que certifica. Assim vai junto em todo clone, sem servidor nem arquivo à parte.
"""
import json
import re
import subprocess
import tempfile
from pathlib import Path

from comum import ROOT, Problem, digest, git, is_ancestor, tip

SIGNERS = "validador/assinantes"
TITLE = "chore(certificado): "
# Assinatura feita com a mesma chave para outro fim, como entrar num servidor, não vale aqui.
SPACE = "atelie"
ARMOR = re.compile(r"-----BEGIN SSH SIGNATURE-----.*?-----END SSH SIGNATURE-----", re.S)


def tree(commit):
    return git("rev-parse", f"{commit}^{{tree}}")


def parents(commit):
    return git("log", "-1", "--format=%P", commit).split()


def read(commit):
    """O certificado que está neste commit, ou None. Só lê: quem confere é validar.py."""
    message, before = git("log", "-1", "--format=%B", commit), parents(commit)
    signature = ARMOR.search(message)
    if not message.startswith(TITLE) or not signature or len(before) != 1:
        return None
    try:
        data = json.loads(message[message.index("{"):signature.start()])
        receipt = data["recibo"]
        fits = receipt["commit"] == before[0] and receipt["arvore"] == tree(commit) == tree(before[0])
    except (ValueError, KeyError, TypeError):
        return None
    return {"dados": data, "recibo": receipt, "assinatura": signature[0]} if fits else None


def without(commit):
    """O commit de trabalho: pula os certificados que vieram depois dele."""
    while read(commit):
        commit = parents(commit)[0]
    return commit


def find(commit):
    """O certificado que vale para um commit: o dele, ou o do pedido que ele junta.

    O do pedido só vale se a junção não acrescenta nada: os mesmos arquivos, e nenhum commit de fora na história."""
    first, *others = parents(commit) or [""]
    if len(others) == 1 and tree(others[0]) == tree(commit) and is_ancestor(first, others[0]):
        commit = others[0]
    return read(commit)


def signers(commit):
    """Quem podia assinar naquele commit, no formato 'allowed_signers' do ssh-keygen."""
    done = subprocess.run(["git", "show", f"{commit}:{SIGNERS}"], cwd=ROOT, capture_output=True, text=True)
    return [line for line in done.stdout.splitlines() if line.strip() and not line.lstrip().startswith("#")]


def allowed(receipt):
    """Vale a lista da base, não a do pedido: ninguém entra na lista pela própria mudança.

    Se a base é de antes de haver lista, vale a do ponto em que o trabalho saiu da develop: na primeira versão, a base é a main, ainda vazia.
    Se nem ali havia, vale a da develop de agora. A primeira lista de todas não tem de onde vir, e se apresenta a si mesma."""
    commit, develop = receipt["commit"], tip("develop")
    if not signers(commit):
        raise Problem(f"{SIGNERS} está vazio: ninguém pode assinar")
    found = signers(receipt["base"])
    if not found and develop:
        shared = subprocess.run(["git", "merge-base", develop, commit], cwd=ROOT, capture_output=True, text=True).stdout.strip()
        found = shared and signers(shared) or signers(develop)
    return found or signers(commit)


def keygen(*args, data=None):
    try:
        return subprocess.run(["ssh-keygen", "-Y", *args], input=data, capture_output=True)
    except OSError:
        raise Problem("falta o ssh-keygen, que vem com o OpenSSH") from None


def signer(data, signature, names):
    """O nome de quem assinou, ou erro se a assinatura não vale ou não é de alguém da lista."""
    with tempfile.TemporaryDirectory(prefix="atelie-assinatura-") as place:
        listed, signed = Path(place) / "lista", Path(place) / "assinatura"
        listed.write_text("\n".join(names) + "\n", encoding="utf-8")
        signed.write_text(signature + "\n", encoding="utf-8")
        found = keygen("find-principals", "-s", str(signed), "-f", str(listed)).stdout.decode().splitlines()
        if not found:
            raise Problem(f"a chave que assinou não está em {SIGNERS} da base")
        done = keygen("verify", "-f", str(listed), "-I", found[0], "-n", SPACE, "-s", str(signed), data=digest(data).encode())
    if done.returncode:
        raise Problem("a assinatura não vale para este certificado: ele foi mexido")
    return found[0]


def sign(data, key):
    """Assina com o ssh-keygen, que pede a senha da chave no terminal. A senha nunca passa por aqui."""
    with tempfile.TemporaryDirectory(prefix="atelie-assinatura-") as place:
        path = Path(place) / "dados"
        path.write_text(digest(data), encoding="utf-8")
        try:
            done = subprocess.run(["ssh-keygen", "-Y", "sign", "-q", "-f", str(Path(key).expanduser()), "-n", SPACE, str(path)])
        except OSError:
            raise Problem("falta o ssh-keygen, que vem com o OpenSSH") from None
        if done.returncode:
            raise Problem("o ssh-keygen não assinou")
        return path.with_suffix(".sig").read_text(encoding="utf-8").strip()


def store(data, signature):
    receipt = data["recibo"]
    text = f"{TITLE}aprovado sobre {receipt['base'][:12]}\n\n{json.dumps(data, indent=1, ensure_ascii=False)}\n\n{signature}\n"
    git("commit", "-q", "--allow-empty", "--no-verify", "--cleanup=verbatim", "-m", text)
