#!/bin/sh
# The upscaler the releases carry for Mods > "Build the HD movies mod": Real-ESRGAN's
# own builds (realesrgan-ncnn-vulkan, MIT) with its small video model
# (realesr-animevideov3, BSD-3), fetched into port/build/upscaler/windows
# and port/build/upscaler/linux, checked against the sums below.
set -e
cd "$(dirname "$0")/../port"
from=https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424
get() {  # name in the URL, our folder, sha256, the program's files
    out=build/upscaler/$2
    [ -e "$out/.done" ] && return
    mkdir -p "$out/models"
    zip=build/upscaler/$1.zip
    [ -s "$zip" ] || curl -fsSL -o "$zip" "$from-$1.zip"
    echo "$3  $zip" | sha256sum -c - >/dev/null
    unzip -oqj "$zip" $4 -d "$out"
    unzip -oqj "$zip" models/realesr-animevideov3-x4.bin models/realesr-animevideov3-x4.param -d "$out/models"
    chmod 755 "$out"/realesrgan-ncnn-vulkan*
    touch "$out/.done"
}
get windows windows abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d "realesrgan-ncnn-vulkan.exe vcomp140.dll"
get ubuntu linux e5aa6eb131234b87c0c51f82b89390f5e3e642b7b70f2b9bbe95b6a285a40c96 "realesrgan-ncnn-vulkan"
