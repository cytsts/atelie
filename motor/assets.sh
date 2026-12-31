#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Compila as sombras e põe ao lado do programa o que o motor procura ali.
# Uso: assets.sh <pasta do programa> [--android] <arquivo>...     cada arquivo é uma .list de sombras ou uma letra .ttf
# Na .list, @FORGE@ vira a pasta motor/forge e @HERE@ a pasta da própria lista.
set -euo pipefail
export PYTHONWARNINGS=ignore
forge=$(cd "$(dirname "$0")/forge" && pwd) out=$1; shift
language=VULKAN cards=Windows/pc_gpu.data inside= here=./ shaders="$out/Shaders"
if [ "$1" = --android ]; then                               # o que o programa lê vai dentro do aplicativo; o texto das sombras, não
  language=ANDROID_VULKAN cards=Android/android_gpu.data inside="bundled " here= shaders="$out/../Shaders"; shift
  mkdir -p "$shaders" "$out"/{CompiledShaders,GPUCfg,Fonts}
else
  mkdir -p "$out"/{Shaders,CompiledShaders,PipelineCaches,Debug,Logs,GPUCfg,Fonts}
fi
compiler="$forge/Common_3/Graphics/ThirdParty/OpenSource/VulkanSDK/bin/Linux"
export FSL_COMPILER_VK="$compiler" FSL_COMPILER_LINUX_VK="$compiler"
for file in "$@"; do
  case $file in
    *.list)
      list="$shaders/$(basename "$file")"
      sed "s|@FORGE@|$forge|; s|@HERE@|$(cd "$(dirname "$file")" && pwd)|" "$file" > "$list"
      python3 -B "$forge/Common_3/Tools/ForgeShadingLanguage/fsl.py" -l $language -d "$shaders" -b "$out/CompiledShaders" -i "$shaders" --compile "$list" ;;
    *) cp -u "$file" "$out/Fonts/" ;;
  esac
done
# a escolha da placa e onde fica cada pasta
cp -u "$forge/GPUCfg/gpu.cfg" "$out/GPUCfg/"
cp -u "$forge/Common_3/OS/$cards" "$out/gpu.data"
cat > "$out/PathStatement.txt" <<P
${inside}RD_SHADER_BINARIES = CompiledShaders/
RD_PIPELINE_CACHE = PipelineCaches/
${inside}RD_TEXTURES = Textures/
${inside}RD_COMPILED_MATERIALS = CompiledMaterials/
${inside}RD_MESHES = Meshes/
${inside}RD_FONTS = Fonts/
${inside}RD_ANIMATIONS = Animation/
${inside}RD_AUDIO = Audio/
${inside}RD_GPU_CONFIG = GPUCfg/
RD_LOG = Logs/
${inside}RD_SCRIPTS = Scripts/
RD_SCREENSHOTS = Screenshots/
RD_DEBUG = Debug/
${inside}RD_OTHER_FILES = $here
P
