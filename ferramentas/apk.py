#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz o APK de um jogo 2D, ou de um exemplo do Ateliê, para Android 10 ou mais novo. Compila, monta, assina com uma chave de teste e confere.

    apk.py PASTA                     um projeto 2D, com o jogador
    apk.py ola                       um programa deste repositório, pelo nome que ele tem no CMake
    apk.py PASTA --abi x86_64        para o emulador do computador; pode repetir, e vão todos no mesmo APK

O kit do Android (SDK, com build-tools, uma plataforma e o NDK) é da Google e não vem com o Ateliê: diga onde ele está em ANDROID_HOME. Como usar: docs/exportar.md
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path
from xml.sax.saxutils import quoteattr

import exportar
from comum import INSTALLED, ROOT, Problem, read_toml
from pacote import tool

SOURCES = ROOT / "motor/android"                            # a janela, em Java, e o manifesto
LEAST, TARGET = 29, 36                                      # a versão do Android mais velha em que abre, e aquela para que foi feito; as mesmas do manifesto
PAGE = 16384                                                # os aparelhos novos têm páginas de memória deste tamanho, e só abrem o que está alinhado a ele
ABIS = {"arm64-v8a": "aarch64-linux-android", "x86_64": "x86_64-linux-android"}
READ_INSIDE = ("CompiledShaders", "GPUCfg", "PathStatement.txt")  # o motor lê de dentro do APK; o resto sai dele quando o jogo abre
ALIGNS = 35                                                 # o build-tools mais velho cujo zipalign sabe alinhar a 16 KB
TEST_KEY = Path(os.environ.get("XDG_DATA_HOME") or Path.home() / ".local/share") / "atelie/chave-de-teste-android.p12"
TEST_PASSWORD = "android"                                   # a de toda chave de teste do Android: não protege nada, e por isso com ela não se publica


class Kit:
    """As ferramentas do Android nesta máquina, sempre na versão mais nova que houver."""
    def __init__(self, folder=""):
        folder = folder or os.environ.get("ANDROID_HOME", "")
        if not folder:
            raise Problem("não sei onde está o kit do Android: ponha a pasta dele em ANDROID_HOME, ou diga com --sdk")
        root = Path(folder).expanduser().resolve()
        if not root.is_dir():
            raise Problem(f"o kit do Android não está em {root}: confira ANDROID_HOME ou --sdk")
        build, platform, self.ndk = (self.newest(root / part, has) for part, has in (("build-tools", "aapt2"), ("platforms", "android.jar"), ("ndk", "build/cmake/android.toolchain.cmake")))
        lacks = [what for what, found in ((f"build-tools;{TARGET}.0.0", build if build and self.number(build) >= (ALIGNS,) else None), (f"platforms;android-{TARGET}", platform if platform and self.number(platform) >= (TARGET,) else None), ("ndk", self.ndk)) if not found]
        if lacks:
            raise Problem(f"no kit do Android falta: {', '.join(lacks)}. Instale pelo sdkmanager ou pelo Android Studio")
        java = Path(os.environ["JAVA_HOME"]) / "bin" if os.environ.get("JAVA_HOME") else None
        self.java = {name: str(java / name) if java and (java / name).is_file() else shutil.which(name) for name in ("java", "javac", "keytool")}
        if absent := [name for name, path in self.java.items() if not path]:
            raise Problem(f"falta o Java para desenvolver (JDK 17 ou mais novo): não achei {', '.join(absent)}, nem em JAVA_HOME nem no PATH")
        self.platform, self.build = platform / "android.jar", build
        self.clang = next((self.ndk / "toolchains/llvm/prebuilt").glob("*/bin"))

    @staticmethod
    def number(path):
        return tuple(map(int, re.findall(r"\d+", path.name)))

    @classmethod
    def newest(cls, folder, has):
        return max((path for path in folder.glob("*") if (path / has).is_file()), key=cls.number, default=None)

    def __call__(self, name, *args):
        """Uma ferramenta do build-tools. As que são em Java acham o java pelo PATH."""
        return tool(str(self.build / name), *map(str, args), PATH=f"{Path(self.java['java']).parent}:{os.environ['PATH']}")

    def llvm(self, name, *args):
        return tool(str(self.clang / f"llvm-{name}"), *map(str, args))


def compiled(kit, abi, target):
    """Compila o programa para um processador e devolve a pasta com ele e o que vai ao lado."""
    build = ROOT / f"build/android-{abi}"
    steps = (["cmake", "-S", ROOT, "-B", build, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={kit.ndk}/build/cmake/android.toolchain.cmake", f"-DANDROID_ABI={abi}", f"-DANDROID_PLATFORM=android-{LEAST}", "-DANDROID_STL=c++_static"],
             ["cmake", "--build", build, "--target", target])
    for step in steps:
        try:
            done = subprocess.run(list(map(str, step)), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        except FileNotFoundError:
            raise Problem("falta o comando cmake") from None
        if done.returncode:
            raise Problem(f"não compilou para {abi}:\n{done.stdout[-4000:]}")
    if not (build / target / "libatelie.so").is_file():
        raise Problem(f"{target} não vira aplicativo: no CMakeLists.txt dele, use atelie_executable e atelie_program com FOLDER \"${{CMAKE_BINARY_DIR}}/{target}\"")
    return build / target


def test_key(kit):
    """A chave de teste fica na pasta da pessoa, fora do repositório, e é sempre a mesma: assim a versão nova se instala por cima da velha."""
    if not TEST_KEY.exists():
        TEST_KEY.parent.mkdir(parents=True, exist_ok=True)
        tool(kit.java["keytool"], "-genkeypair", "-keystore", str(TEST_KEY), "-storetype", "PKCS12", "-storepass:env", "ATELIE_SENHA", "-alias", "teste", "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000",
             "-dname", "CN=Chave de teste do Atelie", ATELIE_SENHA=TEST_PASSWORD)
        TEST_KEY.chmod(0o600)
    return TEST_KEY


def manifest(ident, name, version, icon, side):
    parts = [int(part) for part in version.split(".")]
    number = sum(part * scale for part, scale in zip(parts, (1_000_000, 1_000, 1)))
    fills = {"ID": ident, "NUMBER": str(number), "VERSION": version, "ICON": 'android:icon="@mipmap/icone"' if icon else "", "SIDE": side}
    text = (SOURCES / "AndroidManifest.xml").read_text(encoding="utf-8")
    for key, value in fills.items():
        text = text.replace(f"@{key}@", value)
    return text.replace('"@NAME@"', quoteattr(f"\\{name}" if name[0] in "@?" else name))  # com @ ou ? no começo, o Android procuraria outra coisa


def side(game):
    """Para que lado a tela fica: com `celular.gira`, acompanha o aparelho; sem ele, deitada ou em pé, pela janela que o projeto pede."""
    project = read_toml(game / "projeto.toml").get("projeto", {}) if game else {}
    phone = project.get("celular", {})
    if not isinstance(phone, dict) or not isinstance(phone.get("gira", False), bool):
        raise Problem("em projeto.toml, `celular` é uma tabela, e `celular.gira` é true ou false")
    if phone.get("gira"):
        return "fullUser"
    window = project.get("janela")
    wide = not (isinstance(window, list) and len(window) == 2 and all(isinstance(side, int) for side in window)) or window[0] >= window[1]
    return "sensorLandscape" if wide else "sensorPortrait"


def export(what, kit, abis=("arm64-v8a",), name="", ident="", icon=None, out=exportar.OUT, version="1.0"):
    """Faz o APK, confere e devolve onde ele ficou."""
    if INSTALLED:
        raise Problem("o APK se faz do código do Ateliê, e este aqui veio instalado de um pacote: baixe o repositório")
    game = Path(what).resolve() if Path(what).is_dir() else None
    if not game and not re.fullmatch(r"[a-z_]+", str(what)):
        raise Problem(f"não achei a pasta do jogo: {what}")
    if game and not (game / "projeto.toml").is_file():
        raise Problem(f"falta projeto.toml em {what}: a pasta de um jogo tem esse arquivo, e novo.py faz uma")
    if game and Path(out).resolve().is_relative_to(game):
        raise Problem("o APK ficaria dentro da pasta do jogo, e iria junto no próximo: escolha outro lugar com --para")
    name, short = exportar.named(name or game and exportar.project_name(game) or str(what))
    ident = ident or f"atelie.jogo_{short.replace('-', '_')}"
    if not re.fullmatch(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+", ident):
        raise Problem(f"--id é como com.exemplo.jogo, em letras minúsculas sem acento, e não '{ident}'")
    if not re.fullmatch(r"\d{1,3}(\.\d{1,3}){0,2}", version) or not any(map(int, version.split("."))):
        raise Problem(f"--versao é de um a três números com ponto, como 1.2, e não '{version}'")
    if icon and (Path(icon).suffix != ".png" or not Path(icon).is_file()):
        raise Problem("no Android o ícone é um arquivo .png")
    files = exportar.tree(game, "dados") if game else {}
    if native := [part for part in files if part.startswith("dados/extensoes/") and part.endswith(".so")]:
        raise Problem(f"{native[0]} é uma extensão em C++ para Linux, e no Android ela não abre")

    programs = {abi: compiled(kit, abi, "jogador" if game else str(what)) for abi in abis}
    first = programs[abis[0]]
    inside = {part: path for folder in ("Fonts", *READ_INSIDE) for part, path in
              (exportar.tree(first / folder, f"programa/{folder}") if (first / folder).is_dir() else {f"programa/{folder}": first / folder}).items()} | files
    chosen, carded = exportar.licensed(first / "libatelie.so", inside, game, Path(icon) if icon else exportar.DRAWN, str(kit.clang / "llvm-nm"))
    assets = {part.removeprefix("programa/"): path.read_bytes() for part, path in inside.items()}
    unpacked = sorted(part for part in assets if part.split("/")[0] not in READ_INSIDE)
    if odd := [part for part in unpacked if "\n" in part]:
        raise Problem(f"{odd[0]!r}: o nome do arquivo tem quebra de linha")
    mark = hashlib.sha256(b"".join(part.encode() + b"\0" + hashlib.sha256(assets[part]).digest() for part in unpacked)).hexdigest()
    assets |= {"arquivos.txt": "\n".join([mark, *unpacked, ""]).encode(), "argumentos.txt": b"dados\n" if game else b"",
               "CREDITOS.txt": exportar.rights(exportar.credits(name, chosen, carded), chosen).encode()}

    with tempfile.TemporaryDirectory() as place:
        place = Path(place)
        (place / "AndroidManifest.xml").write_text(manifest(ident, name, version, icon, side(game)), encoding="utf-8")
        resources = []
        if icon:
            (place / "res/mipmap-xxxhdpi").mkdir(parents=True)
            shutil.copyfile(icon, place / "res/mipmap-xxxhdpi/icone.png")
            kit("aapt2", "compile", "--dir", place / "res", "-o", place / "res.zip")
            resources = [place / "res.zip"]
        bare, aligned = place / "bare.apk", place / "aligned.apk"
        kit("aapt2", "link", "-I", kit.platform, "--manifest", place / "AndroidManifest.xml", "--debug-mode", "-o", bare, *resources)
        tool(kit.java["javac"], "-nowarn", "-Xlint:-options", "--release", "11", "-classpath", str(kit.platform), "-d", str(place / "classes"), *map(str, SOURCES.glob("*.java")))
        kit("d8", "--release", "--min-api", LEAST, "--lib", kit.platform, "--output", place, *(place / "classes").rglob("*.class"))
        entries = {"classes.dex": (place / "classes.dex").read_bytes()} | {f"assets/{part}": data for part, data in assets.items()}
        for abi, folder in programs.items():
            kit.llvm("strip", "-o", place / "stripped.so", folder / "libatelie.so")
            entries[f"lib/{abi}/libatelie.so"] = (place / "stripped.so").read_bytes()
        with zipfile.ZipFile(bare, "a") as apk:
            for part, data in sorted(entries.items()):      # a biblioteca vai sem comprimir: o sistema a abre de dentro do APK
                apk.writestr(zipfile.ZipInfo(part), data, zipfile.ZIP_STORED if part.startswith("lib/") else zipfile.ZIP_DEFLATED)
        kit("zipalign", "-f", "-P", PAGE // 1024, 4, bare, aligned)
        target = Path(out).resolve() / f"{short}-android.apk"
        target.parent.mkdir(parents=True, exist_ok=True)
        kit("apksigner", "sign", "--ks", test_key(kit), "--ks-pass", f"pass:{TEST_PASSWORD}", "--v4-signing-enabled", "false", "--out", target, aligned)
    if wrong := check(target, kit, abis):
        target.unlink()
        raise Problem("o APK saiu errado, e foi apagado: " + "; ".join(wrong))
    print(f"{target}\n  {target.stat().st_size / 1e6:.1f} MB, {ident}, versão {version}, para {', '.join(abis)}; {len(chosen)} peças de fora nos créditos")
    print("  conferido: Android 10 ou mais novo, páginas de 16 KB, assinatura e bibliotecas do sistema")
    print("  a chave é de teste: serve para instalar num aparelho seu, não para publicar")
    return target


def check(apk, kit, abis):
    """O que se pode dizer de um APK sem aparelho. Devolve o que está errado."""
    wrong = []
    said = kit("aapt2", "dump", "badging", apk)
    for what, asked in ((f"Android mínimo {LEAST}", f"(?:minSdkVersion|sdkVersion):'{LEAST}'"), (f"Android alvo {TARGET}", f"targetSdkVersion:'{TARGET}'")):
        if not re.search(asked, said):
            wrong.append(f"o manifesto não diz {what}")
    native = " ".join(re.findall(r"^(?:alt-)?native-code: (.*)$", said, re.M))
    if set(re.findall(r"'(.*?)'", native)) != set(abis):
        wrong.append(f"os processadores são {native or 'nenhum'}, e não {', '.join(abis)}")
    for what, args in (("alinhado a 16 KB", ("zipalign", "-c", "-P", PAGE // 1024, 4, apk)), ("assinado", ("apksigner", "verify", "--min-sdk-version", LEAST, apk))):
        try:
            kit(*args)
        except Problem as problem:
            wrong.append(f"não está {what}: {problem}")
    with zipfile.ZipFile(apk) as packed, tempfile.TemporaryDirectory() as place:
        for entry in packed.infolist():
            if not entry.filename.endswith(".so"):
                continue
            if entry.compress_type != zipfile.ZIP_STORED:
                wrong.append(f"{entry.filename} está comprimida, e o sistema não a abre de dentro do APK")
            wrong += [f"{entry.filename}: {what}" for what in check_library(packed.extract(entry, place), kit, entry.filename.split("/")[1])]
    return wrong


def check_library(library, kit, abi):
    """Os pedaços alinhados à página, a porta de entrada no lugar, e tudo o que falta vem de biblioteca do sistema."""
    wrong = []
    steps = [int(line.split()[-1], 16) for line in kit.llvm("readelf", "-lW", library).splitlines() if line.split()[:1] == ["LOAD"]]
    if not steps or any(step % PAGE for step in steps):
        wrong.append(f"pedaços alinhados a {sorted(set(steps))}, e não a {PAGE}")
    names = lambda path, which: {line.split()[-1].split("@")[0] for line in kit.llvm("nm", "-D", which, path).splitlines() if line.strip()}
    if "ANativeActivity_onCreate" not in names(library, "--defined-only"):
        wrong.append("falta ANativeActivity_onCreate, por onde o Android entra")
    system, given = kit.clang.parent / f"sysroot/usr/lib/{ABIS[abi]}/{LEAST}", set()
    for needed in re.findall(r"\(NEEDED\).*\[(.*)\]", kit.llvm("readelf", "-dW", library)):
        if (system / needed).is_file():
            given |= names(system / needed, "--defined-only")
        else:
            wrong.append(f"pede {needed}, que não é do sistema")
    undefined = {line.split()[-1].split("@")[0] for line in kit.llvm("nm", "-D", "--undefined-only", library).splitlines() if line.split()[:1] == ["U"]}
    if lacks := sorted(undefined - given):
        wrong.append(f"ninguém tem {', '.join(lacks[:5])}")
    return wrong


def main(args):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("jogo", help="a pasta do jogo ou, para um exemplo, o nome do programa")
    parser.add_argument("--abi", action="append", choices=tuple(ABIS), help="o processador; sem ele, arm64-v8a, o dos celulares")
    parser.add_argument("--nome", default="", help="o nome embaixo do ícone; sem ele, o do projeto.toml")
    parser.add_argument("--id", default="", help="o nome único do aplicativo, como com.exemplo.jogo: com outro, é outro aplicativo")
    parser.add_argument("--icone", help=".png quadrado, de 192 pontos ou mais; sem ele, o do sistema")
    parser.add_argument("--versao", default="1.0", help="de um a três números, como 1.2: aumente-a a cada entrega")
    parser.add_argument("--para", default=exportar.OUT, help="onde pôr o APK; sem ele, out/pacotes")
    parser.add_argument("--sdk", default="", help="a pasta do kit do Android; sem ele, ANDROID_HOME")
    asked = parser.parse_args(args)
    export(asked.jogo, Kit(asked.sdk), tuple(dict.fromkeys(asked.abi or ["arm64-v8a"])), asked.nome, asked.id, asked.icone, asked.para, asked.versao)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv[1:]))
    except Problem as problem:
        sys.exit(f"erro: {problem}")
