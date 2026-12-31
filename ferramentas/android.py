#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Faz o APK de um jogo, assinado com uma chave de teste, para instalar pelo cabo.

    android.py exemplos/ola               compila, monta e confere build-android/ola.apk
    android.py exemplos/ola --instalar    e põe no aparelho ligado no cabo, e abre
    android.py --conferir ARQUIVO.apk     só confere um APK pronto

Precisa do kit do Android (ANDROID_HOME) com o NDK (ANDROID_NDK_HOME) e de um JDK. O que o jogo diz de si está em android.toml, na pasta dele.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import tomllib
import zipfile
from pathlib import Path
from xml.sax.saxutils import quoteattr

import pesado
from comum import ROOT, Problem

MINIMUM, TARGET = 29, 36                                    # Android 10, e o que a loja exige em 2026: docs/plataformas.md
PAGE = 16384
ABI = "arm64-v8a"
LIBRARY = f"lib/{ABI}/libjogo.so"
SCREENS = {"deitada": "sensorLandscape", "em-pe": "sensorPortrait", "livre": "fullSensor"}
# As que todo Android 10 tem. Outra que apareça aqui faria o jogo fechar ao abrir.
SYSTEM_LIBRARIES = {"libandroid.so", "liblog.so", "libc.so", "libm.so", "libdl.so"}
# O que o sistema e a parte em Java procuram na biblioteca, pelo nome.
ENTRIES = ["ANativeActivity_onCreate", *(f"Java_io_github_cytsts_atelie_AtelieActivity_{name}" for name in ("nativeOnAlertClosed", "nativeThermalEvent"))]


class Kit:
    """Onde está cada ferramenta, ou o que falta."""

    def __init__(self):
        home = Path(os.environ.get("ANDROID_HOME") or Path.home() / "Android" / "Sdk")
        self.home = home
        newest = lambda folder: max((p for p in folder.glob("*") if re.fullmatch(r"[\d.]+", p.name)), key=lambda p: [int(n) for n in p.name.split(".")], default=folder / "?")
        self.tools = newest(home / "build-tools")
        self.ndk = Path(os.environ.get("ANDROID_NDK_HOME") or newest(home / "ndk"))
        self.jar = home / "platforms" / f"android-{TARGET}" / "android.jar"
        for path, what in ((self.jar, f"a plataforma {TARGET}"), (self.tools / "aapt2", "as build-tools"), (self.ndk / "build/cmake/android.toolchain.cmake", "o NDK")):
            if not path.exists():
                raise Problem(f"falta {what} do kit do Android em {home}: instale pelo sdkmanager e aceite os termos")
        for name in ("javac", "keytool", "cmake", "ninja"):
            if not shutil.which(name):
                raise Problem(f"falta o {name}")

    def where(self):
        return {"ANDROID_HOME": str(self.home), "ANDROID_NDK_HOME": str(self.ndk)}

    def llvm(self, name):
        return next((self.ndk / "toolchains/llvm/prebuilt").glob(f"*/bin/llvm-{name}"))


def run(*command, **options):
    done = subprocess.run([str(c) for c in command], capture_output=True, text=True, **options)
    if done.returncode:
        raise Problem(f"{Path(str(command[0])).name} falhou:\n{(done.stdout + done.stderr)[-3000:]}")
    return done.stdout


def read_game(folder):
    file = folder / "android.toml"
    if not file.is_file():
        raise Problem(f"falta {file}: copie o de exemplos/ola")
    game = tomllib.loads(file.read_text(encoding="utf-8"))
    if missing := {"id", "nome", "tela", "icone", "fundo"} - set(game):
        raise Problem(f"{file}: falta {', '.join(sorted(missing))}")
    if not re.fullmatch(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+", game["id"]):
        raise Problem(f"{file}: id é como io.github.nome.jogo, só com minúsculas, números e _")
    if game["tela"] not in SCREENS:
        raise Problem(f"{file}: tela é {', '.join(SCREENS)}")
    if not re.fullmatch(r"#[0-9a-fA-F]{6}", game["fundo"]):
        raise Problem(f"{file}: fundo é uma cor como #232a5c")
    return game


def version_code(version):
    """O número que o Android compara para saber qual é a mais nova: 0.12.3 vira 12003."""
    major, minor, patch = (int(n) for n in re.match(r"(\d+)\.(\d+)\.(\d+)", version).groups())
    if minor > 999 or patch > 999:
        raise Problem(f"a versão {version} não cabe no número do Android")
    return max(major * 1_000_000 + minor * 1000 + patch, 1)


def manifest(game, version):
    # enableOnBackInvokedCallback: no Android 16, sem isto o botão de voltar não chega ao jogo.
    return f"""<?xml version="1.0" encoding="utf-8"?>
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package={quoteattr(game["id"])} android:versionCode="{version_code(version)}" android:versionName={quoteattr(version)}>
  <uses-sdk android:minSdkVersion="{MINIMUM}" android:targetSdkVersion="{TARGET}"/>
  <uses-feature android:name="android.hardware.vulkan.version" android:version="0x401000" android:required="true"/>
  <uses-feature android:name="android.hardware.touchscreen" android:required="false"/>
  <uses-feature android:name="android.hardware.gamepad" android:required="false"/>
  <application android:label={quoteattr(game["nome"])} android:icon="@mipmap/icone" android:hasCode="true" android:extractNativeLibs="false" android:allowBackup="false"
      android:appCategory="game" android:enableOnBackInvokedCallback="false" android:theme="@android:style/Theme.NoTitleBar.Fullscreen">
    <activity android:name="io.github.cytsts.atelie.AtelieActivity" android:exported="true" android:launchMode="singleTask" android:screenOrientation="{SCREENS[game["tela"]]}"
        android:configChanges="orientation|screenSize|smallestScreenSize|screenLayout|keyboard|keyboardHidden|navigation|touchscreen|uiMode|density|fontScale|layoutDirection|locale">
      <meta-data android:name="android.app.lib_name" android:value="jogo"/>
      <intent-filter><action android:name="android.intent.action.MAIN"/><category android:name="android.intent.category.LAUNCHER"/></intent-filter>
    </activity>
  </application>
</manifest>
"""


def compile_game(kit, folder, build, jobs):
    run("cmake", "-S", ROOT, "-B", build, "-G", "Ninja", f"-DCMAKE_TOOLCHAIN_FILE={kit.ndk}/build/cmake/android.toolchain.cmake", f"-DANDROID_ABI={ABI}", f"-DANDROID_PLATFORM=android-{MINIMUM}")
    turn = pesado.Turn()
    if not jobs:
        turn.take()
    try:
        good, said, _most = pesado.run(["nice", "cmake", "--build", str(build), "--target", folder.name, f"-j{jobs or pesado.jobs()}"], ROOT, dict(os.environ), 900)
    finally:
        turn.give()
    if not good:
        raise Problem(f"não compilou:\n{said[-3000:]}")


def pack(kit, folder, game, build):
    """Do que foi compilado ao APK assinado, sem Gradle."""
    work, tools = build / f"{folder.name}-apk", kit.tools
    shutil.rmtree(work, ignore_errors=True)
    (work / "res/drawable").mkdir(parents=True), (work / "res/mipmap-anydpi").mkdir(), (work / "classes").mkdir()
    shutil.copy(folder / game["icone"], work / "res/drawable/icone.xml")
    (work / "res/drawable/fundo.xml").write_text(f'<shape xmlns:android="http://schemas.android.com/apk/res/android"><solid android:color="{game["fundo"]}"/></shape>\n')
    (work / "res/mipmap-anydpi/icone.xml").write_text('<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android"><background android:drawable="@drawable/fundo"/><foreground android:drawable="@drawable/icone"/></adaptive-icon>\n')
    (work / "AndroidManifest.xml").write_text(manifest(game, (ROOT / "VERSAO").read_text().strip()), encoding="utf-8")
    run(tools / "aapt2", "compile", "--dir", work / "res", "-o", work / "res.zip")
    run(tools / "aapt2", "link", "-I", kit.jar, "--manifest", work / "AndroidManifest.xml", "-A", build / folder.name / "assets", "-o", work / "base.apk", work / "res.zip")
    run("javac", "-Xlint:-options", "--release", "11", "-classpath", kit.jar, "-d", work / "classes", ROOT / "motor/android/AtelieActivity.java")
    run(tools / "d8", "--release", "--min-api", MINIMUM, "--lib", kit.jar, "--output", work, *(work / "classes").rglob("*.class"))
    run(kit.llvm("strip"), "-o", work / "libjogo.so", build / folder.name / "libjogo.so")
    with zipfile.ZipFile(work / "base.apk", "a") as z:
        z.write(work / "classes.dex", "classes.dex", zipfile.ZIP_DEFLATED)
        z.write(work / "libjogo.so", LIBRARY, zipfile.ZIP_STORED)
    run(tools / "zipalign", "-P", PAGE // 1024, "-f", 4, work / "base.apk", work / "alinhado.apk")
    key = build / "teste.keystore"                          # só serve para instalar pelo cabo; a de verdade é da tarefa da versão final
    if not key.exists():
        run("keytool", "-genkeypair", "-keystore", key, "-storepass", "android", "-alias", "teste", "-keyalg", "RSA", "-keysize", 2048, "-validity", 10000, "-dname", "CN=Teste")
    out = build / f"{folder.name}.apk"
    run(tools / "apksigner", "sign", "--ks", key, "--ks-pass", "pass:android", "--out", out, work / "alinhado.apk")
    return out


def look_inside(kit, library):
    """Do arquivo .so: se é arm64, o menor alinhamento, as bibliotecas que ele pede, os nomes que oferece e os que espera achar no sistema."""
    said = run(kit.llvm("readelf"), "--file-header", "--program-headers", "--needed-libs", "--dyn-syms", "--wide", library)
    aligned = [int(line.split()[-1], 16) for line in said.splitlines() if line.split()[:1] == ["LOAD"]]
    names = [(words[4], words[6] == "UND", words[7].split("@")[0]) for line in said.splitlines() if len(words := line.split()) > 7 and words[4] in ("GLOBAL", "WEAK")]
    offered, expected = {name for _, out, name in names if not out}, {name for bind, out, name in names if out and bind == "GLOBAL"}
    return "AArch64" in said, min(aligned, default=0), set(re.findall(r"^\s+(\S+\.so)$", said, re.M)), offered, expected


def system_names(kit):
    """Tudo o que o Android 10 oferece naquelas bibliotecas, segundo o kit."""
    folder = kit.llvm("strip").parents[1] / f"sysroot/usr/lib/aarch64-linux-android/{MINIMUM}"
    return set().union(*(look_inside(kit, folder / name)[3] for name in SYSTEM_LIBRARIES))


def check(kit, apk):
    """O que faz um APK não instalar, ou fechar ao abrir, e que se vê sem aparelho."""
    wrong = []
    with zipfile.ZipFile(apk) as z, open(apk, "rb") as raw:
        libraries = [i for i in z.infolist() if i.filename.startswith("lib/")]
        if [i.filename for i in libraries] != [LIBRARY]:
            wrong.append(f"as bibliotecas deviam ser só {LIBRARY}: {[i.filename for i in libraries]}")
        for i in libraries:
            raw.seek(i.header_offset + 26)
            offset = i.header_offset + 30 + sum(struct.unpack("<HH", raw.read(4)))
            if i.compress_type != zipfile.ZIP_STORED or offset % PAGE:
                wrong.append(f"{i.filename} tem de ir sem compressão e começar numa página de 16 KB")
            with tempfile.NamedTemporaryFile(suffix=".so") as copy:
                copy.write(z.read(i)), copy.flush()
                arm, aligned, asked, offered, expected = look_inside(kit, copy.name)
            if not arm:
                wrong.append(f"{i.filename} não é arm64")
            if aligned < PAGE:
                wrong.append(f"{i.filename} não serve a aparelho com páginas de 16 KB")
            if asked - SYSTEM_LIBRARIES:
                wrong.append(f"{i.filename} pede o que o Android não tem: {', '.join(sorted(asked - SYSTEM_LIBRARIES))}")
            if arm and (new := expected - system_names(kit)):
                wrong.append(f"{i.filename} chama o que o Android 10 não tem: {', '.join(sorted(new)[:5])}")
            if lost := [name for name in ENTRIES if name not in offered]:
                wrong.append(f"{i.filename} não oferece {', '.join(lost)}")
        inside = set(z.namelist())
        for need in ("classes.dex", "assets/PathStatement.txt", "assets/gpu.data", "assets/GPUCfg/gpu.cfg", "assets/Fonts/NotoSans-Regular.ttf", "assets/CompiledShaders/ANDROID_VULKAN/atelie-window.vert"):
            if need not in inside:
                wrong.append(f"falta {need}")
    about = run(kit.tools / "aapt2", "dump", "badging", apk)
    for line in (f"minSdkVersion:'{MINIMUM}'", f"targetSdkVersion:'{TARGET}'", f"native-code: '{ABI}'", "launchable-activity: name='io.github.cytsts.atelie.AtelieActivity'"):
        if line not in about:
            wrong.append(f"o APK não diz {line}")
    if permissions := re.findall(r"uses-permission: name='([^']+)'", about):
        wrong.append(f"o jogo pede permissões: {', '.join(permissions)}")
    if wrong:
        raise Problem(f"{apk} não serve:\n  " + "\n  ".join(wrong))
    run(kit.tools / "apksigner", "verify", "--min-sdk-version", MINIMUM, apk)


def install(game, apk):
    if not shutil.which("adb"):
        raise Problem("falta o adb, do kit do Android, no PATH")
    devices = [line.split()[0] for line in run("adb", "devices").splitlines()[1:] if line.endswith("\tdevice")]
    if len(devices) != 1:
        raise Problem(f"preciso de um aparelho só, com a depuração USB ligada; achei {len(devices)}")
    run("adb", "install", "-r", apk), run("adb", "shell", "am", "start", "-n", f"{game['id']}/io.github.cytsts.atelie.AtelieActivity")


def main():
    pesado.close_when_told()
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("jogo", nargs="?", type=Path, help="a pasta do jogo")
    options.add_argument("--instalar", action="store_true")
    options.add_argument("--conferir", type=Path, metavar="APK")
    options.add_argument("--em", type=Path, default=ROOT / "build-android", help="onde compilar")
    options.add_argument("--vagas", type=int, default=0, help="quanto compilar junto; só o validador usa, e quer dizer que a vez da máquina já é dele")
    o = options.parse_args()
    kit = Kit()
    if o.conferir:
        check(kit, o.conferir)
        return print(f"certo: {o.conferir}")
    if not o.jogo:
        options.error("diga a pasta do jogo")
    folder, build = o.jogo.resolve(), o.em.resolve()
    game = read_game(folder)
    compile_game(kit, folder, build, o.vagas)
    apk = pack(kit, folder, game, build)
    check(kit, apk)
    print(f"certo: {apk}, {apk.stat().st_size / 1e6:.1f} MB")
    if o.instalar:
        install(game, apk)
        print("instalado e aberto no aparelho")


if __name__ == "__main__":
    try:
        main()
    except Problem as p:
        sys.exit(str(p))
