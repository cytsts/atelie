# SPDX-License-Identifier: MIT
"""O APK, sem aparelho e sem compilar o motor: uma biblioteca de poucas linhas faz o papel do jogo. Precisa do kit do Android em ANDROID_HOME; sem ele, só as recusas que não o usam, e pulado."""
import contextlib
import io
import os
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "ferramentas"))
import apk
from comum import Problem

WHOLE = "#include <android/log.h>\n__attribute__((visibility(\"default\"))) void ANativeActivity_onCreate(void) { __android_log_print(4, \"jogo\", \"oi\"); }\n"


def refuses(part, call, *args, **more):
    try:
        with contextlib.redirect_stdout(io.StringIO()):
            call(*args, **more)
    except Problem as problem:
        assert part in str(problem), f"esperava '{part}' e veio: {problem}"
    else:
        raise AssertionError(f"deixou passar, e devia dizer: {part}")


def library(kit, folder, abi="arm64-v8a", code=WHOLE, flags=()):
    """O que a compilação deixa na pasta, com um programa de mentira."""
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "code.c").write_text(code)
    subprocess.run([kit.clang / "clang", f"--target={apk.ABIS[abi]}{apk.LEAST}", "-shared", "-fPIC", folder / "code.c", "-o", folder / "libatelie.so", *(flags or ["-llog"])], check=True)
    for name in ("CompiledShaders/um.vert", "GPUCfg/android_gpu.data", "PathStatement.txt"):
        (folder / name).parent.mkdir(exist_ok=True)
        (folder / name).write_text("x")
    (folder / "Fonts").mkdir(exist_ok=True)
    return folder


def refusals(place):
    """O que se recusa antes de precisar do kit."""
    os.environ.pop("ANDROID_HOME", None)
    refuses("ponha a pasta dele em ANDROID_HOME", apk.Kit)
    refuses("o kit do Android não está em", apk.Kit, place / "nada")
    refuses("falta: build-tools;36.0.0, platforms;android-36, ndk", apk.Kit, place)
    for part in ("build-tools/34.0.0/aapt2", "platforms/android-36/android.jar", "ndk/27.1/build/cmake/android.toolchain.cmake"):
        (place / "velho" / part).parent.mkdir(parents=True)
        (place / "velho" / part).touch()
    refuses("falta: build-tools;36.0.0. Instale", apk.Kit, place / "velho")
    (place / "vazia").mkdir()
    refuses("falta projeto.toml", apk.export, place / "vazia", None, out=place / "fora")
    game = place / "jogo"
    (game / "extensoes/a").mkdir(parents=True)
    (game / "projeto.toml").write_text('[projeto]\nnome = "Açaí & <Cia>"\njanela = [720, 1280]\n', encoding="utf-8")
    (game / "extensoes/a/a.so").write_text("x")
    refuses("extensoes/a/a.so é uma extensão em C++", apk.export, game, None, out=place / "fora")
    (game / "extensoes/a/a.so").unlink()
    (game / "cena.toml").write_text("oi")
    refuses("dentro da pasta do jogo", apk.export, game, None, out=game / "fora")
    refuses("--id é como", apk.export, game, None, ident="Com.Jogo", out=place / "fora")
    for version in ("1.0-beta", "0", "1.2.3.4"):
        refuses("--versao é de um a três números", apk.export, game, None, version=version, out=place / "fora")
    refuses("o ícone é um arquivo .png", apk.export, game, None, icon=place / "nada.svg", out=place / "fora")
    assert apk.side(None) == "sensorLandscape" and apk.side(game) == "sensorPortrait"
    (place / "gira").mkdir()
    (place / "gira/projeto.toml").write_text("[projeto]\njanela = [1280, 720]\ncelular.gira = true\n")
    assert apk.side(place / "gira") == "fullUser"
    for wrong in ("celular = 1", "celular.gira = 1"):
        (place / "gira/projeto.toml").write_text(f"[projeto]\n{wrong}\n")
        refuses("`celular` é uma tabela", apk.side, place / "gira")
    return game


def made(kit, game, place):
    """Um APK inteiro, para dois processadores, e o que há dentro."""
    apk.compiled = lambda kit, abi, target: library(kit, place / abi, abi)
    apk.TEST_KEY = place / "chave/teste.p12"
    with contextlib.redirect_stdout(io.StringIO()):
        done = apk.export(game, kit, tuple(apk.ABIS), version="2.3", out=place / "fora")
    assert done.name == "acai-cia-android.apk" and not apk.check(done, kit, tuple(apk.ABIS)), done
    said = kit("aapt2", "dump", "badging", done)
    for part in ("name='atelie.jogo_acai_cia' versionCode='2003000' versionName='2.3'", "application: label='Açaí & <Cia>'", "android.hardware.screen.portrait"):
        assert part in said, (part, said)
    with zipfile.ZipFile(done) as packed:
        listed = packed.read("assets/arquivos.txt").decode().split("\n")
        assert listed[1:] == ["dados/cena.toml", "dados/projeto.toml", ""] and len(listed[0]) == 64, listed
        assert packed.read("assets/argumentos.txt") == b"dados\n" and packed.read("assets/dados/cena.toml") == b"oi"
        assert {"assets/CREDITOS.txt", "assets/PathStatement.txt", "assets/GPUCfg/android_gpu.data", "assets/CompiledShaders/um.vert", "classes.dex"} <= set(packed.namelist())
    assert apk.check(done, kit, ("arm64-v8a",)) == ["os processadores são 'arm64-v8a' 'x86_64', e não arm64-v8a"]
    spoiled = place / "estragado.apk"
    spoiled.write_bytes(done.read_bytes())
    with zipfile.ZipFile(spoiled, "a") as packed:
        packed.writestr("assets/outro.txt", "posto depois de assinar")
    assert any("não está assinado" in what for what in apk.check(spoiled, kit, tuple(apk.ABIS)))


def spoiled_libraries(kit, place):
    """Cada defeito que só apareceria no aparelho."""
    for name, why, more in (("pages", "pedaços alinhados a [4096]", {"flags": ("-llog", "-Wl,-z,max-page-size=4096")}), ("door", "falta ANativeActivity_onCreate", {"code": "int nothing;\n"}),
                            ("lacks", "ninguém tem nobody_has", {"code": WHOLE + "void nobody_has(void);\nvoid call(void) { nobody_has(); }\n"}),
                            ("newer", "ninguém tem memfd_create", {"code": WHOLE + "int memfd_create(const char*, unsigned);\nint call(void) { return memfd_create(\"\", 0); }\n"})):
        wrong = apk.check_library(library(kit, place / name, **more) / "libatelie.so", kit, "arm64-v8a")
        assert len(wrong) == 1 and why in wrong[0], (name, wrong)
    library(kit, place / "other", flags=("-llog", "-Wl,-soname,libother.so"))
    wrong = apk.check_library(library(kit, place / "strange", flags=("-llog", "-Wl,--no-as-needed", place / "other/libatelie.so")) / "libatelie.so", kit, "arm64-v8a")
    assert wrong == ["pede libother.so, que não é do sistema"], wrong


home = os.environ.get("ANDROID_HOME", "")
with tempfile.TemporaryDirectory() as place:
    place = Path(place)
    game = refusals(place)
    try:
        kit = apk.Kit(home)
    except Problem as problem:
        print(f"pulado: {problem}"), sys.exit(77)
    made(kit, game, place)
    spoiled_libraries(kit, place)
print("o APK: certo")
