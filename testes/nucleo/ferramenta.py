# SPDX-License-Identifier: MIT
"""O contrato de ferramenta é TOML de verdade, e o programa `ferramenta` diz o que entendeu: o que ele aceita, o leitor do Python aceita e lê igual."""
import random
import re
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

from toml import VALUES, damaged

TOOL, HERE = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parent
SAMPLE, GUIDE = HERE / "parede.ferramenta.toml", HERE.parent.parent / "docs" / "contrato-de-ferramenta.md"
errors = 0


def check(good, what):
    global errors
    if not good:
        errors += 1
        print(f"ERRO: {what}")


def run(*args):
    done = subprocess.run([TOOL, *map(str, args)], capture_output=True, text=True)
    return done.returncode, done.stdout


def understood(said):
    """O que o programa escreveu depois da primeira linha é TOML: o valor de cada medida, na ordem."""
    return tomllib.loads("\n".join(said.splitlines()[1:]))


def commands():
    code, said = run(SAMPLE)
    first = said.splitlines()[0] if said else ""
    check(code == 0 and first == f'{SAMPLE}: certa, "Parede com porta", roda "parede.py", 8 medidas', f"o exemplo é aceito, e a primeira linha diz o que ele é: {said}")
    check("largura = 4  # metros, de 1 a 12, de 0.25 em 0.25" in said and 'material = "pedra"  # escolha, uma de ["pedra", "tijolo", "taipa"]' in said and "porta = true  # sim" in said, f"cada medida sai com o limite dela: {said}")
    code, said = run(SAMPLE, "largura=5.5", "porta=false", 'material="taipa"')
    check(code == 0 and understood(said) == {"largura": 5.5, "altura": 2.8, "fiadas": 12, "porta": False, "inclinacao": 0, "material": "taipa", "semente": 1, "desgaste": 0.2}, f"com valores, diz com quais ela rodaria: {said}")
    for args, says in ((["largura=20"], "largura: 20 passa do limite, que vai de 1 a 12"), (["fiadas=4.5"], "fiadas: 4.5 não é inteiro"), (["espessura=1"], "espessura: a ferramenta não tem esta medida"),
                       (["material=taipa"], "material: "), (["largura"], "largura: escreva medida=valor"), (["largura=5", "largura=6"], "largura: veio duas vezes"), (["largura=5 6"], "largura: sobrou algo"),
                       (["=5"], "toml: =5: escreva medida=valor"), (["largura =5"], "toml: largura =5: escreva medida=valor")):   # sem nome, ou com espaço nele, a resposta mostra o argumento inteiro
        code, said = run(SAMPLE, *args)
        check(code == 1 and says in said and "certa" not in said, f"{args} é recusado com o motivo, e não com valores: {said}")
    check(run()[0] == 2 and run("--ajuda")[0] == 2, "sem arquivo, ensina o uso")
    with tempfile.TemporaryDirectory(prefix="atelie-ferramenta-") as folder:
        text = SAMPLE.read_text(encoding="utf-8")
        for field in ("de = 1\n", "ate = 12\n", "padrao = 4\n"):    # o "pronto quando", visto de fora: sem limite ou sem padrão, o programa recusa e diz qual
            file = Path(folder) / "sem.ferramenta.toml"
            file.write_text(text.replace(field, "", 1), encoding="utf-8")
            code, said = run(file)
            check(code == 1 and said.startswith(f"{file}: linha 9, medidas.largura, {field.split()[0]}: falta") and "certa" not in said, f"sem '{field.strip()}', é recusada dizendo qual medida e qual campo: {said}")
        other = Path(folder) / "parede.toml"
        other.write_text(text, encoding="utf-8")
        check(run(other)[0] == 1, "arquivo com outro nome não é contrato")
        bare = Path(folder) / ".ferramenta.toml"
        bare.write_text(text, encoding="utf-8")
        check(run(bare)[0] == 1 and subprocess.run([TOOL, bare.name], cwd=folder, capture_output=True).returncode == 1, "nem o que se chama só .ferramenta.toml, sem nome antes")


def guide():
    """O guia não mente: o exemplo dele é aceito, e o programa responde letra por letra o que está escrito lá."""
    blocks = re.findall(r"```(\w*)\n(.*?)```", GUIDE.read_text(encoding="utf-8"), re.S)
    contract = next(body for kind, body in blocks if kind == "toml")
    accepted = next(body for _, body in blocks if ": certa, " in body)
    refused = next(body for _, body in blocks if ": linha " in body).splitlines()
    with tempfile.TemporaryDirectory(prefix="atelie-ferramenta-") as folder:
        def say(text, *args):
            (Path(folder) / "parede.ferramenta.toml").write_text(text, encoding="utf-8")
            return subprocess.run([TOOL, "parede.ferramenta.toml", *args], capture_output=True, text=True, cwd=folder).stdout
        check(say(contract) == accepted, f"o exemplo do guia dá a resposta do guia: {say(contract)}")
        said = [say(contract.replace("ate = 12\n", "")), say(contract, "largura=20"), say(contract, "espessura=1")]
        check(len(refused) == 3 and said == [line + "\n" for line in refused], f"as recusas do guia são as do programa: {said}")


def same(text, said):
    """O Python lê do arquivo as mesmas medidas, na mesma ordem e com o mesmo padrão que o programa disse."""
    try:
        data = tomllib.loads(text)
    except tomllib.TOMLDecodeError as error:
        return f"o Python não aceita: {error}"
    measures = data.get("medidas", {})
    if understood(said) != {name: measure["padrao"] for name, measure in measures.items()} or list(understood(said)) != list(measures):
        return "o Python lê outras medidas"
    return "" if f'{len(measures)} medida' in said.splitlines()[0] and data["ferramenta"]["formato"] == 1 else "o Python lê outra ferramenta"


def fuzz():
    dice, sample = random.Random(6), SAMPLE.read_text(encoding="utf-8")
    texts = [sample] + [sample.replace("padrao = 4\n", f"padrao = 4\npasso = {value}\n", 1).replace("passo = 0.25\n", "", 1) for value in VALUES]
    texts += [sample.replace('"pedra", "tijolo", "taipa"]', f'"pedra", {value}]', 1) for value in VALUES]
    texts += [damaged(dice, sample) for _ in range(500)]
    accepted = 0
    with tempfile.TemporaryDirectory(prefix="atelie-ferramenta-") as folder:
        for i, text in enumerate(texts):
            file = Path(folder) / f"{i:04}.ferramenta.toml"
            file.write_text(text, encoding="utf-8")
            code, said = run(file)
            accepted += code == 0
            problem = same(text, said) if code == 0 else "" if code == 1 and said.startswith(f"{file}: ") else "recusou sem dizer por quê"
            check(not problem, f"{problem}\n{text}\n---- dito:\n{said}")
    check(50 < accepted < len(texts) - 50, f"o sorteio precisa dar aceitos e recusados: {accepted} de {len(texts)}")
    return len(texts), accepted


commands()
guide()
count, accepted = fuzz()
print(f"{count} arquivos, {accepted} aceitos, {errors} erros")
sys.exit(1 if errors else 0)
