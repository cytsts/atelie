# SPDX-License-Identifier: MIT
"""Grava os pacotes: .tar.gz, .deb e .rpm, da mesma lista de arquivos. Quem diz o que vai dentro é exportar.py, para um jogo, e empacotar.py, para o Ateliê.

A lista é nome -> (bytes, se é programa); bytes None é uma pasta vazia. Num .deb ou .rpm, o nome é o lugar no sistema: usr/bin/atelie. A mesma lista dá o
mesmo pacote: ordem, data, dono e permissão são fixos. O .deb é escrito aqui mesmo, e sai em qualquer Linux; o .rpm precisa do rpmbuild.
"""
import gzip
import hashlib
import io
import os
import re
import shlex
import subprocess
import tarfile
import tempfile
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

from comum import Problem

DATE = 315532800                                            # 01/01/1980: a data de dentro do pacote não pode mudar a cada vez
# O que todo Linux de mesa já tem, e o pacote do Debian que o traz. Levar junto atrapalharia: o driver da placa precisa das dele, e não das nossas.
# O Ubuntu 24.04 e o Debian 13 mudaram o nome de dois; o de antes vale também.
DEBIAN = {**dict.fromkeys(("libc.so.6", "libm.so.6", "libdl.so.2", "libpthread.so.0", "librt.so.1", "ld-linux-x86-64.so.2"), "libc6"), "libstdc++.so.6": "libstdc++6", "libgcc_s.so.1": "libgcc-s1",
          "libX11.so.6": "libx11-6", "libXrandr.so.2": "libxrandr2", "libgtk-3.so.0": "libgtk-3-0t64 | libgtk-3-0", "libglib-2.0.so.0": "libglib2.0-0t64 | libglib2.0-0", "libudev.so.1": "libudev1",
          "libvulkan.so.1": "libvulkan1", "libdbus-1.so.3": "libdbus-1-3"}
# GLIBCXX_3.4.N e CXXABI_1.3.N -> a versão do pacote libstdc++6 que a tem; antes da primeira, a 11 serve.
CPP = {"GLIBCXX": {30: "12", 31: "13", 32: "13.2", 33: "14", 34: "15"}, "CXXABI": {14: "13", 15: "14", 16: "15"}}
# O que se abre só na hora, ou se chama como comando: o som, copiar e colar, e o driver de quem não tem placa. Sem eles o programa abre assim mesmo.
RECOMMENDED = {"deb": ("mesa-vulkan-drivers", "libasound2t64 | libasound2", "libpulse0", "xclip", "wl-clipboard"), "rpm": ("mesa-vulkan-drivers", "alsa-lib", "pulseaudio-libs", "xclip", "wl-clipboard")}
MENU = """[Desktop Entry]
Type=Application
Name={title}
Exec=/usr/bin/{name}
Icon={name}
Categories={kind};
Terminal=false
"""


@dataclass
class Package:
    name: str                                               # o do pacote, da pasta em /usr/lib e do comando: letras sem acento, algarismos e -
    version: str
    title: str                                              # como aparece no menu
    about: str
    maker: str
    licence: str
    kind: str                                               # a categoria do menu
    icon: tuple[str, bytes]                                 # .svg ou .png, e o arquivo
    rights: str                                             # os créditos, com o texto de cada licença
    system: set[str]                                        # as bibliotecas do sistema que os programas pedem
    versions: dict[str, tuple[int, ...]]                    # GLIBC, GLIBCXX e CXXABI -> a mais nova que eles pedem
    inside: dict[str, tuple[bytes | None, bool]]            # a partir de /usr/lib/NOME
    commands: dict[str, str]                                # nome em /usr/bin -> a linha que o sh roda
    more: dict[str, tuple[str, ...]] = field(default_factory=dict)  # "deb" e "rpm" -> o que mais ele pede

    def files(self):
        """O lugar de cada arquivo no sistema: a mesma lista para o .deb e o .rpm. Nada fica fora dela, e por isso desinstalar tira tudo."""
        suffix, icon = self.icon
        place = f"usr/share/icons/hicolor/scalable/apps/{self.name}.svg" if suffix == ".svg" else f"usr/share/pixmaps/{self.name}{suffix}"
        menu = MENU.format(title=self.title, name=self.name, kind=self.kind)
        return {f"usr/lib/{self.name}/{part}": entry for part, entry in self.inside.items()} | {f"usr/bin/{name}": (f"#!/bin/sh\n{line}\n".encode(), True) for name, line in self.commands.items()} | {
            place: (icon, False), f"usr/share/applications/{self.name}.desktop": (menu.encode(), False), f"usr/share/doc/{self.name}/copyright": (self.rights.encode(), False)}


def tool(*command, **environment):
    try:
        done = subprocess.run(command, capture_output=True, text=True, errors="replace", env={**os.environ, "LC_ALL": "C", **environment})
    except FileNotFoundError:
        raise Problem(f"falta o comando {command[0]}") from None
    if done.returncode:
        raise Problem(f"{command[0]}: {done.stderr.strip() or done.stdout.strip()}")
    return done.stdout


def versions(programs):
    """A mais nova de cada família de versões que os programas pedem à biblioteca do C e à do C++."""
    newest = {}
    for program in programs:
        for family, found in re.findall(r"\b(GLIBC|GLIBCXX|CXXABI)_(\d+(?:\.\d+)+)", tool("readelf", "-VW", str(program))):
            newest[family] = max(newest.get(family, (0,)), tuple(map(int, found.split("."))))
    return newest


def fill(tar, entries, before):
    """Ordem, data, dono e permissão são sempre os mesmos, venham os arquivos de onde vierem."""
    for name, (data, runs) in sorted(entries.items()):
        info = tarfile.TarInfo(f"{before}/{name}" if name else before)
        info.mtime, info.mode = DATE, 0o755 if runs or data is None else 0o644
        if data is None:
            info.type = tarfile.DIRTYPE
            tar.addfile(info)
        else:
            info.size = len(data)
            tar.addfile(info, io.BytesIO(data))


def pack(target, folder, entries):
    """Grava o .tar.gz."""
    target.parent.mkdir(parents=True, exist_ok=True)
    unfinished = target.with_name(target.name + ".parte")
    with open(unfinished, "wb") as raw, gzip.GzipFile("", "wb", 9, raw, mtime=0) as packed, tarfile.open(fileobj=packed, mode="w", format=tarfile.PAX_FORMAT) as tar:
        fill(tar, entries, folder)
    unfinished.replace(target)


# ---- .deb ----
def debian_needs(package):
    asked = {DEBIAN[library] for library in package.system}
    least = {"libc6": ".".join(map(str, package.versions.get("GLIBC", ())))}
    for family, known in CPP.items():
        if len(asks := package.versions.get(family, ())) > 2:
            if asks[2] > max(known):
                raise Problem(f"os programas pedem {family}_{'.'.join(map(str, asks))}, e não sei que libstdc++6 a tem: ponha-a na tabela CPP, em pacote.py")
            least["libstdc++6"] = max(least.get("libstdc++6", "11"), known.get(asks[2], "11"), key=lambda version: [int(part) for part in version.split(".")])
    return sorted([f"{name} (>= {least[name]})" if least.get(name) else name for name in asked] + list(package.more.get("deb", ())))


def debian(package, target):
    """Um .deb é um arquivo `ar` com três dentro: a versão do formato, o controle e os arquivos. O dpkg não lê o tar no formato PAX."""
    files = package.files()
    folders = {parent.as_posix(): (None, False) for name in files for parent in PurePosixPath(name).parents if parent.name} | {"": (None, False)}
    size = sum(len(data or b"") // 1024 + 1 for data, _runs in files.values()) + len(folders)
    control = (f"Package: {package.name}\nVersion: {package.version}\nArchitecture: amd64\nMaintainer: {package.maker}\nInstalled-Size: {size}\nDepends: {', '.join(debian_needs(package))}\n"
               f"Recommends: {', '.join(RECOMMENDED['deb'])}\nSection: {'games' if package.kind == 'Game' else 'devel'}\nPriority: optional\nDescription: {package.title}\n {package.about}\n")
    sums = "".join(f"{hashlib.md5(data).hexdigest()}  {name}\n" for name, (data, _runs) in sorted(files.items()) if data is not None)
    parts = {"debian-binary": b"2.0\n", "control.tar.xz": {"": (None, False), "control": (control.encode(), False), "md5sums": (sums.encode(), False)}, "data.tar.xz": {**folders, **files}}
    with open(target, "wb") as out:
        out.write(b"!<arch>\n")
        for name, data in parts.items():
            if isinstance(data, dict):
                packed = io.BytesIO()
                with tarfile.open(fileobj=packed, mode="w:xz", format=tarfile.GNU_FORMAT) as tar:
                    fill(tar, data, ".")
                data = packed.getvalue()
            out.write(f"{name:<16}{DATE:<12}{0:<6}{0:<6}{100644:<8}{len(data):<10}`\n".encode() + data + b"\n" * (len(data) % 2))


# ---- .rpm ----
def fedora_needs(package):
    """O Fedora dá nome à própria biblioteca, e a cada versão dela: não é preciso saber em que pacote está."""
    asked = {f"{library}()(64bit)" for library in package.system}
    for family, library in (("GLIBC", "libc.so.6"), ("GLIBCXX", "libstdc++.so.6"), ("CXXABI", "libstdc++.so.6")):
        if family in package.versions:
            asked.add(f"{library}({family}_{'.'.join(map(str, package.versions[family]))})(64bit)")
    return sorted(asked) + list(package.more.get("rpm", ()))


def spec(package, stage):
    """A receita do rpmbuild: copiar o que já está arrumado em `stage`, sem mexer nos programas. O % que vem de fora é dobrado: sozinho, ele é ordem."""
    def plain(text):
        return str(text).replace("%", "%%")
    files = [f"/{name}" for name in sorted(package.files()) if not name.startswith(f"usr/lib/{package.name}/")]
    needs = "".join(f"Requires: {need}\n" for need in fedora_needs(package)) + "".join(f"Recommends: {name}\n" for name in RECOMMENDED["rpm"])
    return f"""%global debug_package %{{nil}}
%global __os_install_post %{{nil}}
%global _build_id_links none
%global source_date_epoch_from_changelog 0
%global use_source_date_epoch_as_buildtime 1
%global clamp_mtime_to_source_date_epoch 1
%global _buildhost atelie
Name: {package.name}
Version: {package.version}
Release: 1
Summary: {plain(package.title)}
License: {plain(package.licence)}
Packager: {plain(package.maker)}
AutoReqProv: no
{needs}
%description
{plain(package.about)}

%install
mkdir -p %{{buildroot}}
cp -a {plain(shlex.quote(str(stage)))}/. %{{buildroot}}/

%files
%defattr(-,root,root,-)
/usr/lib/{package.name}
%dir /usr/share/doc/{package.name}
{chr(10).join(files)}
"""


def fedora(package, target):
    with tempfile.TemporaryDirectory() as place:
        stage = Path(place, "arrumado")
        for name, (data, runs) in package.files().items():
            path = stage / name
            if data is None:
                path.mkdir(parents=True, exist_ok=True)
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            path.chmod(0o755 if runs or data is None else 0o644)
        for path in sorted(stage.rglob("*"), reverse=True):  # a pasta por último: gravar dentro muda a data dela
            if path.is_dir():
                path.chmod(0o755)
            os.utime(path, (DATE, DATE))
        recipe = Path(place, f"{package.name}.spec")
        recipe.write_text(spec(package, stage), encoding="utf-8")
        try:
            tool("rpmbuild", "-bb", "--target", "x86_64", "--define", f"_topdir {place}/rpm", "--define", f"_rpmdir {place}/pronto", str(recipe), SOURCE_DATE_EPOCH=str(DATE))
        except Problem as problem:
            if "falta o comando" in str(problem):
                raise Problem("falta o comando rpmbuild, que faz o .rpm. No Fedora: sudo dnf install rpm-build. No Debian e no Ubuntu: sudo apt install rpm") from None
            raise
        target.write_bytes(next(Path(place, "pronto").rglob("*.rpm")).read_bytes())


KINDS = {"deb": (debian, "{0.name}_{0.version}_amd64.deb"), "rpm": (fedora, "{0.name}-{0.version}-1.x86_64.rpm")}


def write(package, kind, out):
    """Grava o pacote na pasta `out`, e devolve onde ele ficou."""
    if not re.fullmatch(r"[0-9]+(\.[0-9]+)*", package.version):
        raise Problem(f"a versão é feita de números e pontos, como 1.0, e não '{package.version}'")
    make, named = KINDS[kind]
    target = Path(out).resolve() / named.format(package)
    target.parent.mkdir(parents=True, exist_ok=True)
    unfinished = target.with_name(target.name + ".parte")
    make(package, unfinished)
    unfinished.replace(target)
    return target
