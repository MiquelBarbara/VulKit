#!/bin/sh
set -eu

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

# An explicit override takes priority over the Vulkan SDK and PATH.
slangc=${SLANGC_EXECUTABLE:-}
if [ -z "$slangc" ] && [ -n "${VULKAN_SDK:-}" ] && [ -x "$VULKAN_SDK/bin/slangc" ]; then
    slangc="$VULKAN_SDK/bin/slangc"
fi
if [ -z "$slangc" ]; then
    slangc=$(command -v slangc || true)
fi
if [ -z "$slangc" ]; then
    echo "Error: slangc was not found. Install the Vulkan SDK, add slangc to PATH, or set SLANGC_EXECUTABLE." >&2
    exit 1
fi

mkdir -p "$script_dir/shaders"
exec "$slangc" "$script_dir/shader.slang" \
    -target spirv -profile spirv_1_4 -emit-spirv-directly \
    -fvk-use-entrypoint-name -entry vertMain -entry fragMain \
    -o "$script_dir/shaders/slang.spv"
