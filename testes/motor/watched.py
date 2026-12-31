# SPDX-License-Identifier: MIT
"""O ninja vigia tudo o que o assets.sh usa: mudou o compilador de sombras ou a lista de placas, o que depende deles se refaz.

Uso: watched.py NINJA PASTA/build.ninja SAÍDA
"""
import subprocess
import sys
from pathlib import Path

USED = ("motor/assets.sh", "motor/shaders/atelie.list", "motor/shaders/Panel.srt.h", "motor/fonts/NotoSans-Regular.ttf", "ForgeShadingLanguage/fsl.py",
        "Graphics/FSL/defaults.h", "GPUCfg/gpu.cfg", "Windows/pc_gpu.data", "-assets.ok.txt")

ninja, plan, output = sys.argv[1:]
said = subprocess.run([ninja, "-C", Path(plan).parent, "-t", "query", output], capture_output=True, text=True, check=True).stdout.split("outputs:")[0].splitlines()
lost = [name for name in USED if not any(line.strip().endswith(name) for line in said)]
sys.exit(f"ERRO: o ninja não vigia {', '.join(lost)}" if lost else 0)
