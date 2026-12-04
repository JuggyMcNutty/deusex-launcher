#!/usr/bin/env bash
# sdl_vulkan_shaders.sh: SDL's Vulkan renderer's shaders for the console,
# sdl3/vulkan/VULKAN_*.{vert,frag} compiled by glslang to SPIR-V into
# sdl3/vulkan/xenon_vulkan_shaders.h, which sdl3/vulkan/SDL_shaders_vulkan.c
# includes (README.md, the launcher on the GPU). Run after changing a shader;
# the header is kept, so a build needs no glslang.
#
#   ports/xbox360/tools/sdl_vulkan_shaders.sh
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DIR="$HERE/../sdl3/vulkan"
command -v glslangValidator >/dev/null || { echo "error: no glslangValidator" >&2; exit 1; }
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
out="$tmp/xenon_vulkan_shaders.h"
{
    printf '/* Written by ports/xbox360/tools/sdl_vulkan_shaders.sh from VULKAN_*.vert and\n'
    printf ' * VULKAN_*.frag by glslang: their SPIR-V words. Do not edit. */\n'
} > "$out"
for src in VULKAN_VertexShader.vert VULKAN_PixelShader_Colors.frag VULKAN_PixelShader_Textures.frag; do
    name="XENON_${src%.*}"
    name="${name/VULKAN_/}"
    # glslang prints its errors on stdout: shown where it fails, else dropped
    glslangValidator -V --quiet "$DIR/$src" -o "$tmp/$src.spv" >"$tmp/glslang.log" 2>&1 ||
        { cat "$tmp/glslang.log" >&2; echo "error: $src did not compile" >&2; exit 1; }
    python3 -I - "$tmp/$src.spv" "$name" >> "$out" <<'PY'
import struct, sys
data = open(sys.argv[1], 'rb').read()
words = struct.unpack('<%dI' % (len(data) // 4), data)
print('static const uint32_t %s[] = {' % sys.argv[2])
for i in range(0, len(words), 8):
    print('    ' + ','.join('0x%08x' % w for w in words[i:i + 8]) + ',')
print('};')
PY
done
mv "$out" "$DIR/xenon_vulkan_shaders.h"
echo "written: $DIR/xenon_vulkan_shaders.h"
