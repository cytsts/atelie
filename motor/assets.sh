#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Compila as sombras e põe ao lado do programa o que o motor procura ali.
# Uso: assets.sh <pasta do programa> <arquivo>...     cada arquivo é uma .list de sombras ou uma letra .ttf
# Na .list, @FORGE@ vira a pasta motor/forge e @HERE@ a pasta da própria lista.
set -euo pipefail
export PYTHONWARNINGS=ignore
forge=$(cd "$(dirname "$0")/forge" && pwd) out=$1; shift
rm -rf "$out"/{Shaders,CompiledShaders}                    # a que saiu da lista não pode ficar servindo
mkdir -p "$out"/{Shaders,CompiledShaders,PipelineCaches,Debug,Logs,GPUCfg,Fonts}
compiler="$forge/Common_3/Graphics/ThirdParty/OpenSource/VulkanSDK/bin/Linux"
export FSL_COMPILER_VK="$compiler" FSL_COMPILER_LINUX_VK="$compiler"
for file in "$@"; do
  case $file in
    *.list)
      list="$out/Shaders/$(basename "$file")"
      sed "s|@FORGE@|$forge|; s|@HERE@|$(cd "$(dirname "$file")" && pwd)|" "$file" > "$list"
      python3 -B "$forge/Common_3/Tools/ForgeShadingLanguage/fsl.py" -l VULKAN -d "$out/Shaders" -b "$out/CompiledShaders" -i "$out/Shaders" --compile "$list" ;;
    *) cp -u "$file" "$out/Fonts/" ;;
  esac
done
# a escolha da placa e onde fica cada pasta
cp -u "$forge/GPUCfg/gpu.cfg" "$out/GPUCfg/"
cp -u "$forge/Common_3/OS/Windows/pc_gpu.data" "$out/gpu.data"
cat > "$out/PathStatement.txt" <<'P'
RD_SHADER_BINARIES = CompiledShaders/
RD_PIPELINE_CACHE = PipelineCaches/
RD_TEXTURES = Textures/
RD_COMPILED_MATERIALS = CompiledMaterials/
RD_MESHES = Meshes/
RD_FONTS = Fonts/
RD_ANIMATIONS = Animation/
RD_AUDIO = Audio/
RD_GPU_CONFIG = GPUCfg/
RD_LOG = Logs/
RD_SCRIPTS = Scripts/
RD_SCREENSHOTS = Screenshots/
RD_DEBUG = Debug/
RD_OTHER_FILES = ./
P
