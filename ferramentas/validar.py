#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Valida um commit e entrega um hash que se repete em qualquer máquina. Limites em docs/validador.md.

    validar.py rodar [--base RAMO] [--versao]     valida o commit atual e grava o recibo; refaz só o que mudou desde a última vez
    validar.py rodar --completa                   o mesmo, do zero: é a que vale antes de juntar
    validar.py rodar --aqui                       confere a pasta como está, sem recibo
    validar.py conferir RECIBO [--refazer] [--base RAMO] [--validador-novo]
    validar.py certificar [RECIBO] [--chave ARQUIVO] [--base RAMO] [--versao]
                                                  valida, assina e guarda o certificado num commit vazio
    validar.py confiar [COMMIT] [--refazer] [--pedido] [--base RAMO] [--validador-novo]
                                                  confere a corrente de certificados; só roda tudo com --refazer
    validar.py tempos                             quanto cada etapa tem demorado nesta máquina
"""
import argparse
import contextlib
import csv
import fcntl
import io
import json
import os
import platform
import re
import shutil
import statistics
import subprocess
import sys
import tarfile
import tempfile
import time
import tomllib
from pathlib import Path

import certificado
import pesado
from comum import ROOT, Problem, digest, git, is_ancestor, read_toml, tip
from lembranca import Memory, mark

STEPS = "validador/etapas.toml"
# Tudo o que decide o resultado. Mudou um destes, mudou o validador. Arquivo novo na lista não muda o resumo de commit antigo, que não o tem.
JUDGES = (STEPS, certificado.SIGNERS, "ferramentas/certificado.py", "ferramentas/comum.py", "ferramentas/conferir.py", "ferramentas/ctest.py",
          "ferramentas/lembranca.py", "ferramentas/mapa.py", "ferramentas/pesado.py", "ferramentas/planejamento.py", "ferramentas/testes.py", "ferramentas/validar.py")
RECEIPT = {"formato", "commit", "arvore", "base", "certificado_da_base", "lista", "certificados", "validador", "versao", "etapas", "nao_cobre", "resultado"}
LIMIT_S = 600
TIMES = Path(os.environ.get("ATELIE_TEMPOS") or Path(os.environ.get("XDG_STATE_HOME") or Path.home() / ".local/state") / "atelie/tempos.csv")


def judge_at(commit):
    """Resumo do validador que está dentro de um commit. Vazio se o commit ainda não o tinha."""
    listed = git("ls-tree", "-r", commit, "--", *JUDGES)
    return digest(sorted(line.split()[2:] for line in listed.splitlines())) if listed else ""


def find_base(name, commit):
    """A ponta do ramo de destino, que o trabalho precisa trazer: assim o que se testa é igual ao que fica depois da junção."""
    found = tip(name)
    if not found:
        raise Problem(f"não achei o ramo '{name}': diga outro com --base")
    if not is_ancestor(found, commit):
        raise Problem(f"o ramo não traz a '{name}' mais nova ({found[:12]}): junte-a ao seu ramo e valide de novo")
    return found


def paused(base):
    """Quem decide a pausa é a base, nunca a mudança que está sendo validada."""
    return bool(git("ls-tree", base, "--", STEPS)) and steps_at(base).get("certificado") == "pausado"


def base_certificate(base):
    """O hash do certificado da base, que prende um no outro. Só falta no começo, antes de haver lista de assinantes, e na pausa."""
    found = certificado.find(base)
    if not found and certificado.signers(base) and not paused(base):
        raise Problem(f"{base[:12]} devia ter certificado e não tem: certifique-o antes de trabalhar sobre ele")
    return found["recibo"]["hash"] if found else ""


def joined(base, commit, used):
    """Os certificados que este commit traz desde a base. Pedido sem certificado, ou feito sobre outra base, não junta.

    A exceção é a main, que volta para a develop depois de cada versão: ela já foi publicada, com certificado e base próprios."""
    found, main = [], tip("main")
    for line in git("rev-list", "--first-parent", "--parents", f"{base}..{commit}").splitlines():
        current, *before = line.split()
        done = certificado.find(current)
        # Daqui para trás já foi certificado. Um que ficou para trás quando a lista mudou não conta: segue procurando.
        # A pergunta é sobre a lista deste recibo, não a de hoje, para o hash se repetir.
        if done and holds(done) and (done["recibo"]["lista"] == used or used and is_ancestor(done["onde"], used)):
            return [done["recibo"]["hash"], *found]
        for other in before[1:]:
            if is_ancestor(other, base) or paused(base):
                continue
            request = certificado.find(other)
            published = bool(main) and is_ancestor(other, main)
            if not request or request["recibo"]["base"] != base and not published:
                raise Problem(f"{current[:12]} junta um pedido sem certificado sobre a base {base[:12]}")
            check_certificate(request)
            found.insert(0, request["recibo"]["hash"])
    return found


def note_time(commit, step, seconds, memory, good):
    """Uma linha por etapa, só nesta máquina: o recibo não guarda tempo. Sem onde gravar, a validação segue."""
    try:
        TIMES.parent.mkdir(parents=True, exist_ok=True)
        with open(TIMES, "a", newline="", encoding="utf-8") as file:
            csv.writer(file).writerow([time.strftime("%Y-%m-%d %H:%M:%S"), commit[:12], step, f"{seconds:.1f}", f"{memory / pesado.GIGA:.2f}", "passou" if good else "falhou"])
    except OSError:
        pass


def show_times(_options):
    """O que mais gasta vem primeiro. O tempo de sempre é o do meio, que um dia de máquina cheia não estraga."""
    times = {}
    try:
        with open(TIMES, newline="", encoding="utf-8") as file:
            for line in csv.reader(file):
                if len(line) == 6 and re.fullmatch(r"\d+\.\d", line[3]):  # uma linha cortada no meio não esconde as outras
                    times.setdefault(line[2], []).append(float(line[3]))
    except OSError:
        raise Problem("ainda não há tempos nesta máquina: rode validar.py rodar, ou ferramentas/gate") from None
    print(f"{'etapa':36}{'vezes':>6}{'de sempre':>11}{'maior':>9}{'última':>9}{'soma':>10}")
    for step, all_ in sorted(times.items(), key=lambda pair: -sum(pair[1])):
        print(f"{step:36}{len(all_):6}{statistics.median(all_):9.1f} s{max(all_):7.1f} s{all_[-1]:7.1f} s{sum(all_) / 60:6.1f} min")
    print(f"\ncada linha: {TIMES}")
    return 0


def only(folder, wanted, place):
    """Põe em `place` só o que a etapa diz que olha. Se ela precisar de mais alguma coisa, falha, e a lista se corrige."""
    for pattern in wanted:
        found = [path for path in folder.glob(pattern) if "__pycache__" not in path.parts]
        if not found:
            raise Problem(f"{STEPS}: não há nada em '{pattern}'")
        for file in [file for path in found for file in (path.rglob("*") if path.is_dir() else [path])]:
            if file.is_file() and "__pycache__" not in file.parts:
                copy = Path(place, file.relative_to(folder))
                copy.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(file, copy)
    return [path for path in Path(place).rglob("*") if path.is_file()]


def run_steps(folder, values, release, build=None):
    """Roda tudo mesmo se algo falhar, para mostrar todos os problemas de uma vez."""
    passed, ok, turn = [], True, pesado.Turn()
    commit = values.get("commit", "") or "pasta"
    # Na pasta de quem programa, fica ao lado da build dele e só compila o que mudou. No Docker o caminho é outro, e o CMake não divide a mesma.
    build = build or folder / (not values and os.environ.get("ATELIE_MONTAGEM") or "build-validador")
    memory = Memory(build)
    if (build / "CMakeCache.txt").exists() and not memory.has("máquina", mark("máquina", [], build)):
        shutil.rmtree(build)                               # trocou o compilador ou o driver: o ninja não percebe
        memory = Memory(build)
    memory.keep({"máquina": mark("máquina", [], build)})
    with tempfile.TemporaryDirectory(prefix="atelie-casa-") as home:
        env = {"PATH": os.environ["PATH"], "HOME": home, "LANG": "C.UTF-8", "PYTHONDONTWRITEBYTECODE": "1", "GIT_CEILING_DIRECTORIES": str(folder.parent),  # sem isto, o git acharia o repositório de fora
               **{name: os.environ[name] for name in ("ATELIE_MEMORIA", "ATELIE_PROCESSADORES") if name in os.environ}}
        try:
            for step in read_toml(folder / STEPS)["etapa"]:
                if step.get("quando", "sempre") == "versao" and not release:
                    continue
                in_repository, name = step.get("onde", "copia") == "repositorio", step["nome"]
                if in_repository and not values:
                    continue
                if step.get("depois", name) not in [name, *passed]:
                    ok = False
                    print(f"parada  {name}: antes precisa passar '{step['depois']}'")
                    continue
                need = step.get("precisa")
                if need and not (has_card() if need == "placa" else has_software_card()):
                    print(f"pulada  {name}: não há {'placa de vídeo' if need == 'placa' else need} aqui")
                    continue
                if step.get("pesada"):
                    start = time.monotonic()
                    turn.take()
                    if time.monotonic() - start > 1:
                        note_time(commit, "espera na fila", time.monotonic() - start, 0, True)
                if need == "placa" and not pesado.card_is_free():
                    ok = False
                    print(f"FALHOU  {name}: outro programa está usando a placa de vídeo. Tente de novo quando ele acabar")
                    continue
                command = [part.format(**values, montagem=build, vagas=pesado.jobs()) for part in step["comando"]]
                start = time.monotonic()
                with tempfile.TemporaryDirectory(prefix="atelie-etapa-") as place:
                    where, done = ROOT if in_repository else folder, ""
                    if "olha" in step:
                        done, where = mark([step["comando"], step["olha"]], only(folder, step["olha"], place), place), place
                        if memory.has(name, done):
                            print(f"igual   {name}: já passou com o mesmo conteúdo")
                            passed.append(name)
                            continue
                    good, output, most = pesado.run(command, where, env, LIMIT_S)
                spent = time.monotonic() - start
                note_time(commit, name, spent, most, good)
                said = output.splitlines()[-1:] if step["comando"][1:2] == ["ferramentas/ctest.py"] else []  # quantos rodou, e quantos já tinham passado
                print(", ".join([f"{'passou ' if good else 'FALHOU '} {name}", f"em {spent:.1f} s", *([f"com até {most / pesado.GIGA:.1f} GB"] if step.get("pesada") else []), *said]), flush=True)
                if good:
                    passed.append(name)
                    if done:
                        memory.keep({name: done})
                else:
                    ok = False
                    print("\n".join(f"        {line}" for line in output.splitlines()[-25:]))
        finally:
            turn.give()
    return passed, ok


def has_card():
    """Uma placa que este programa pode abrir. Dentro do Docker e das caixas dos agentes não há."""
    for path in Path("/dev/dri").glob("renderD*"):
        try:
            os.close(os.open(path, os.O_RDWR))
            return True
        except OSError:
            pass
    return False


def has_software_card():
    """A placa imitada pelo processador: devagar, mas desenha igual onde não há nenhuma."""
    return any(Path("/usr/share/vulkan/icd.d").glob("lvp_icd*.json"))


def promised(steps, release):
    """As etapas que rodam em qualquer máquina: só elas vão no recibo. As que precisam de placa de vídeo reprovam onde há placa, e não contam."""
    return [step["nome"] for step in steps["etapa"] if (step.get("quando", "sempre") == "sempre" or release) and not step.get("precisa")]


def unpack(tar, place):
    """Deixa em `place` só os arquivos do commit. O que não mudou fica como estava, com a hora de antes: é por ela que o ninja sabe o que refazer."""
    members = {member.name.rstrip("/"): member for member in tar.getmembers()}
    for path in sorted(place.rglob("*"), reverse=True):
        member = members.get(path.relative_to(place).as_posix())
        if not member or path.is_symlink() != member.issym() or path.is_dir() != member.isdir():
            path.rmdir() if path.is_dir() and not path.is_symlink() else path.unlink()
    for name, member in members.items():
        path = place / name
        if member.isfile() and path.is_file() and path.stat().st_size == member.size and bool(path.stat().st_mode & 0o100) == bool(member.mode & 0o100) \
                and path.read_bytes() == tar.extractfile(member).read() or member.issym() and path.is_symlink() and os.readlink(path) == member.linkname:
            continue
        path.unlink(missing_ok=True) if not member.isdir() else None
        tar.extract(member, place, filter="data")
        if member.isfile():
            os.utime(path)                                 # a hora do commit é mais velha que a do compilado, e a mudança passaria despercebida


@contextlib.contextmanager
def workplace(fresh):
    """Onde se põe o commit e onde se compila: numa pasta nova, que some no fim, ou na desta cópia, que guarda o que já passou."""
    if fresh:
        with tempfile.TemporaryDirectory(prefix="atelie-valida-") as place:
            yield Path(place) / "fonte", Path(place) / "montagem"
        return
    place = ROOT / "out/validador"
    (place / "fonte").mkdir(parents=True, exist_ok=True)
    with open(place / "vez", "a", encoding="ascii") as file:  # duas ao mesmo tempo, na mesma cópia, trocariam os arquivos uma da outra
        fcntl.flock(file, fcntl.LOCK_EX)
        yield place / "fonte", place / "montagem"


def validate(commit, base, release, used=None, fresh=True):
    """Roda só com os arquivos do commit e devolve o recibo, ou None se algo falhou. Sem `fresh`, refaz só o que mudou desde a última vez."""
    if judge_at("HEAD") != judge_at(commit) or git("status", "--porcelain"):
        raise Problem("o validador desta pasta não é o do commit, ou há mudança não guardada: vá para o commit com a pasta limpa")
    used = certificado.current_list() if used is None else used
    before, requests = base_certificate(base), joined(base, commit, used)
    packed = subprocess.run(["git", "archive", "--format=tar", commit], cwd=ROOT, capture_output=True, check=True).stdout
    with workplace(fresh) as (source, build):
        with tarfile.open(fileobj=io.BytesIO(packed)) as tar:
            source.mkdir(exist_ok=True)
            unpack(tar, source)
        passed, ok = run_steps(source, {"base": base, "commit": commit}, release, build)
    if not ok:
        return None
    # Sem hora nem máquina: por isso o hash se repete.
    data = {"formato": 2, "commit": commit, "arvore": certificado.tree(commit), "base": base, "certificado_da_base": before,
            "lista": used,
            "certificados": requests, "validador": judge_at(commit), "versao": release,
            "etapas": [name for name in promised(steps_at(commit), release) if name in passed],
            "nao_cobre": steps_at(commit).get("nao_cobre", []), "resultado": "aprovado"}
    return {**data, "hash": digest(data)}


def steps_at(commit):
    return tomllib.loads(git("show", f"{commit}:{STEPS}"))


def check_receipt(receipt):
    """O recibo está inteiro, fala de um commit que existe aqui e traz todas as etapas. Não prova que elas rodaram."""
    try:
        data = {key: value for key, value in receipt.items() if key != "hash"}
        if set(data) != RECEIPT:
            raise Problem(f"recibo ilegível: campo a mais ou a menos: {', '.join(map(repr, sorted(set(data) ^ RECEIPT)))}")
        commit, base = data["commit"], data["base"]
        if not all(re.fullmatch("[0-9a-f]{40}|[0-9a-f]{64}", point) for point in (commit, base, data["lista"] or base)):
            raise Problem("recibo ilegível: commit, base e lista são o hash completo de um commit")
        if digest(data) != receipt["hash"] or data["formato"] != 2 or data["resultado"] != "aprovado":
            raise Problem("o recibo foi alterado: o hash não bate")
        known = git("rev-parse", "--verify", f"{commit}^{{commit}}") == commit
        if not known or certificado.tree(commit) != data["arvore"] or not is_ancestor(base, commit):
            raise Problem("o recibo não fala deste commit")
        if judge_at(commit) != data["validador"]:
            raise Problem("o recibo foi feito com outro validador")
        steps = steps_at(commit)
        if data["etapas"] != promised(steps, data["versao"]) or data["nao_cobre"] != steps.get("nao_cobre", []):
            raise Problem("o recibo não traz todas as etapas")
        if data["certificado_da_base"] != base_certificate(base):
            raise Problem(f"a corrente se quebra: o certificado da base {base[:12]} é outro")
        if data["lista"]:
            base_certificate(data["lista"])
    except (KeyError, TypeError, AttributeError) as problem:
        raise Problem(f"recibo ilegível: {problem}") from None
    return commit, base


def check_certificate(found):
    """Devolve quem assinou."""
    check_receipt(found["recibo"])
    return certificado.signer(found["dados"], found["assinatura"], certificado.allowed(found["recibo"], found["onde"]))


def holds(found):
    try:
        return bool(check_certificate(found))
    except Problem:
        return False


def check_request(receipt, options):
    """O que só vale para um pedido que ainda vai entrar: a base é a ponta de agora, e o validador não mudou."""
    if receipt["base"] != find_base(options.base, receipt["commit"]):
        raise Problem(f"a base mudou desde o recibo: valide de novo sobre '{options.base}'")
    if receipt["lista"] != certificado.current_list():
        raise Problem("a lista de quem assina mudou: traga a develop e valide de novo")
    if judge_at(receipt["base"]) != receipt["validador"] and not options.validador_novo:
        raise Problem("esta mudança mexe no validador: a manutenção precisa ler e usar --validador-novo")


def certify(options):
    commit = certificado.without(git("rev-parse", "HEAD"))
    if commit != git("rev-parse", "HEAD"):
        raise Problem("este commit já está certificado")
    # Antes da parte demorada.
    key = options.chave or subprocess.run(["git", "config", "user.signingkey"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
    if not key:
        raise Problem("diga a chave com --chave, ou uma vez com: git config user.signingkey ARQUIVO")
    if not certificado.signers(commit):
        raise Problem(f"{certificado.SIGNERS} está vazio: ninguém pode assinar")
    if options.recibo:
        receipt, where = read_receipt(options.recibo), "não informado: assinado a partir de um recibo pronto"
        if check_receipt(receipt) != (commit, find_base(options.base, commit)):
            raise Problem("o recibo é de outro commit ou de outra base")
        if git("status", "--porcelain"):
            raise Problem("há mudança não guardada")
    else:
        receipt = validate(commit, find_base(options.base, commit), options.versao)
        where = f"{platform.system()} {platform.machine()}"
        if not receipt:
            print("\nREPROVADO: sem certificado")
            return 1
    data = {"recibo": receipt, "sistema": where}
    signature = certificado.sign(data, key)
    name = certificado.signer(data, signature, certificado.allowed(receipt))
    certificado.store(data, signature)
    print(f"\nCERTIFICADO {commit[:12]} por {name}\nhash   {receipt['hash']}")
    return 0


def trust(options):
    """Segue a corrente do commit até o começo. Confia em quem assinou; quem não confia usa --refazer."""
    commit = git("rev-parse", "--verify", f"{options.commit}^{{commit}}")
    found = certificado.find(commit)
    if not found:
        raise Problem(f"{commit[:12]} não tem certificado" + ("; ele está pausado, veja docs/certificado.md" if paused(commit) else ""))
    if options.pedido:
        check_request(found["recibo"], options)
    receipt, name = found["recibo"], check_certificate(found)
    # Segue as duas pontas de cada um: a base, e o commit de onde veio a lista de quem assina.
    waiting, seen, names = [found], set(), set()
    while waiting:
        found = waiting.pop()
        if found and found["recibo"]["hash"] not in seen:
            seen.add(found["recibo"]["hash"])
            names.add(check_certificate(found))
            waiting += [certificado.find(point) for point in (found["recibo"]["base"], found["recibo"]["lista"]) if point]
    total = len(seen)
    if options.refazer:
        again = validate(receipt["commit"], receipt["base"], receipt["versao"], receipt["lista"])
        if not again or again["hash"] != receipt["hash"]:
            raise Problem("refeito aqui, o resultado foi outro")
        print("refeito aqui, com o mesmo hash\n")
    print(f"CONFIÁVEL {commit[:12]}, assinado por {name}\n"
          f"passou     {', '.join(receipt['etapas'])}\n"
          f"não cobre  {', '.join(receipt['nao_cobre']) or 'nada declarado'}\n"
          f"corrente   {total} certificado(s) até o começo, por {', '.join(sorted(names))}\n"
          f"hash       {receipt['hash']}")
    return 0


def run(options):
    if options.aqui:
        return 0 if run_steps(ROOT, {}, options.versao)[1] else 1
    commit = certificado.without(git("rev-parse", "HEAD"))
    fresh = options.completa or options.versao             # uma versão nunca sai de resultado guardado
    receipt = validate(commit, find_base(options.base, commit), options.versao, fresh=fresh)
    if not receipt:
        print("\nREPROVADO: sem recibo")
        return 1
    path = ROOT / "out" / "recibos" / f"{commit[:12]}{'-versao' if options.versao else ''}.json"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(receipt, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"\nAPROVADO {commit[:12]}\nhash   {receipt['hash']}\nrecibo {path.relative_to(ROOT)}\nmodo   {'do zero' if fresh else 'só o que mudou; antes de juntar, rode com --completa'}")
    return 0


def read_receipt(path):
    try:
        return json.loads(Path(path).read_text(encoding="utf-8"))
    except (OSError, ValueError) as problem:
        raise Problem(f"recibo ilegível: {problem}") from None


def check(options):
    receipt = read_receipt(options.recibo)
    commit, base = check_receipt(receipt)
    claimed = receipt["hash"]
    check_request(receipt, options)
    if options.refazer:
        again = validate(commit, base, receipt["versao"])
        if not again or again["hash"] != claimed:
            raise Problem("refeito aqui, o resultado foi outro")
    print(f"CONFERE {commit[:12]} {claimed}" + ("" if options.refazer else "\n        só o recibo; para provar o resultado, use --refazer"))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(required=True, metavar="comando")
    first = commands.add_parser("rodar")
    first.add_argument("--base", default="develop")
    first.add_argument("--versao", action="store_true")
    first.add_argument("--aqui", action="store_true")
    first.add_argument("--completa", action="store_true")
    first.set_defaults(action=run)
    second = commands.add_parser("conferir")
    second.add_argument("recibo")
    second.add_argument("--base", default="develop")
    second.add_argument("--refazer", action="store_true")
    second.add_argument("--validador-novo", action="store_true")
    second.set_defaults(action=check)
    third = commands.add_parser("certificar")
    third.add_argument("recibo", nargs="?")
    third.add_argument("--chave")
    third.add_argument("--base", default="develop")
    third.add_argument("--versao", action="store_true")
    third.set_defaults(action=certify)
    fourth = commands.add_parser("confiar")
    fourth.add_argument("commit", nargs="?", default="HEAD")
    fourth.add_argument("--pedido", action="store_true")
    fourth.add_argument("--refazer", action="store_true")
    fourth.add_argument("--base", default="develop")
    fourth.add_argument("--validador-novo", action="store_true")
    fourth.set_defaults(action=trust)
    commands.add_parser("tempos").set_defaults(action=show_times)
    options = parser.parse_args()
    return options.action(options)


if __name__ == "__main__":
    pesado.close_when_told()
    pesado.give_way()
    try:
        sys.exit(main())
    except Problem as problem:
        sys.exit(f"erro: {problem}")
