# SPDX-License-Identifier: MIT
"""Abre um pacote como outra pessoa abriria: noutra pasta, com ambiente limpo e sem a pasta do projeto à vista."""
import os, shutil, subprocess, sys, tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "ferramentas"))
CARDS = ("/dev/dri", "/dev/nvidia0", "/dev/nvidiactl", "/dev/nvidia-modeset", "/dev/nvidia-uvm")


def unpack(package, folder):
    with tarfile.open(package) as tar:
        tar.extractall(folder, filter="data")
    return next(Path(folder).iterdir())


def boxed(folder, command, over=(), **more):
    """O comando, dentro de uma caixa que só tem o sistema e a pasta do pacote, aberta como '/outra pasta'. Sem o bwrap, só o ambiente é limpo.

    `over` são pastas com um usr/, postas por cima do do sistema, como se os pacotes estivessem instalados, e só de leitura: aí a caixa é obrigatória."""
    env = {"PATH": "/usr/bin:/bin", "HOME": "/tmp", "LANG": "C.UTF-8", **{key: os.environ[key] for key in ("VK_DRIVER_FILES", "VK_ICD_FILENAMES") if key in os.environ}, **more}
    box = ["bwrap", "--die-with-parent", "--unshare-pid", "--ro-bind", "/usr", "/usr", "--ro-bind", "/etc", "/etc", "--proc", "/proc", "--dev", "/dev", "--ro-bind", "/sys", "/sys", "--tmpfs", "/tmp", "--ro-bind-try", "/tmp/.X11-unix", "/tmp/.X11-unix"]
    if over:
        at = box.index("--ro-bind")
        box[at:at + 3] = ["--overlay-src", "/usr", *(part for folder in over for part in ("--overlay-src", f"{folder}/usr")), "--ro-overlay", "/usr"]
    for name in ("bin", "sbin", "lib", "lib64"):
        path = Path("/", name)
        box += ["--symlink", os.readlink(path), str(path)] if path.is_symlink() else ["--ro-bind-try", str(path), str(path)]
    for card in CARDS:
        box += ["--dev-bind-try", card, card]
    box += ["--bind", str(folder), "/outra pasta", "--chdir", "/"]
    if shutil.which("bwrap") and subprocess.run([*box, "true"], capture_output=True).returncode == 0:
        assert subprocess.run([*box, "test", "-e", str(ROOT)]).returncode, "a caixa vê a pasta do projeto"
        return [*box, *(part.replace("PACOTE", "/outra pasta") for part in command)], env
    if over:
        print("pulado: esta máquina não põe uma pasta por cima do /usr com o bwrap"), sys.exit(77)
    print("aviso: sem o bwrap, o pacote abre fora da caixa, e a pasta do projeto continua à vista")
    return [part.replace("PACOTE", str(folder)) for part in command], env
