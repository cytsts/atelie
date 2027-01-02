#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Compila as sombras e põe ao lado do programa o que o motor procura ali.
# Uso: assets.sh <pasta do programa> <arquivo>...     cada arquivo é uma .list de sombras ou uma letra .ttf
# ATELIE_PARA=android faz os do celular: sombras para ele, e as pastas que o motor só lê ficam dentro do APK.
# Na .list, @FORGE@ vira a pasta motor/forge e @HERE@ a pasta da própria lista.
set -euo pipefail
export PYTHONWARNINGS=ignore
case ${ATELIE_PARA:-linux} in
  android) language=ANDROID_VULKAN devices=Android/android_gpu.data inside="bundled " ;;
  *) language=VULKAN devices=Windows/pc_gpu.data inside="" ;;
esac
forge=$(cd "$(dirname "$0")/forge" && pwd) out=$1; shift
rm -rf "$out"/{Shaders,CompiledShaders,Fonts}              # o que saiu da lista não pode ficar servindo
mkdir -p "$out"/{Shaders,CompiledShaders,PipelineCaches,Debug,Logs,GPUCfg,Fonts}
compiler="$forge/Common_3/Graphics/ThirdParty/OpenSource/VulkanSDK/bin/Linux"
export FSL_COMPILER_VK="$compiler" FSL_COMPILER_LINUX_VK="$compiler"
for file in "$@"; do
  case $file in
    *.list)
      list="$out/Shaders/$(basename "$file")"
      sed "s|@FORGE@|$forge|; s|@HERE@|$(cd "$(dirname "$file")" && pwd)|" "$file" > "$list"
      python3 -B "$forge/Common_3/Tools/ForgeShadingLanguage/fsl.py" -l $language -d "$out/Shaders" -b "$out/CompiledShaders" -i "$out/Shaders" --compile "$list" ;;
    *) cp "$file" "$out/Fonts/" ;;
  esac
done
# a escolha da placa e onde fica cada pasta
cp "$forge/GPUCfg/gpu.cfg" "$out/GPUCfg/"
cp "$forge/Common_3/OS/$devices" "$out/gpu.data"
[ -z "$inside" ] || mv "$out/gpu.data" "$out/GPUCfg/"      # o APK não tem a pasta ./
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
${inside}RD_OTHER_FILES = $([ -z "$inside" ] && echo ./ || echo GPUCfg/)
P
