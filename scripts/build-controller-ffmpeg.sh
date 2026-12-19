#!/usr/bin/env bash
# Run at the repository root on a fresh MSYS2 UCRT64 builder.
set -euo pipefail
fetch() {
    curl -fsSL --retry 4 "https://codeload.github.com/FFmpeg/$1/tar.gz/$2" -o "$1.tar.gz"
    echo "$3  $1.tar.gz" | sha256sum -c -
    mkdir "$4"
    tar -xzf "$1.tar.gz" --strip-components=1 -C "$4"
}
fetch FFmpeg 946fcce07b6dcd0331c8cc609192aeff5e1924f8 0aa2b1de2a5698b20a23e93d539a9a8e82ca0117496c5bdf05d198805f42bb3b ffmpeg-src
fetch nv-codec-headers 0a6fba9a2820628b8103464f4c8753ee05838baa 1d2070546de622fd6074a99d4b283e727988b7c3624ef85f97b88962264314d2 nv-headers
make -C nv-headers PREFIX="$MINGW_PREFIX" install
git apply --directory=ffmpeg-src scripts/flatpak/0001-vulkan-ignore-frames-without-hw-context.patch
cd ffmpeg-src
# Some Vulkan SDKs omit the portability subset name. FFmpeg only uses it
# as a string to probe the device, so keep the same optional runtime check.
sed -i '/^static const VulkanOptExtension optional_device_exts/i#ifndef VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME\n#define VK_KHR_PORTABILITY_SUBSET_EXTENSION_NAME "VK_KHR_portability_subset"\n#endif' libavutil/hwcontext_vulkan.c
./configure --prefix="$MINGW_PREFIX" --disable-static --enable-shared \
    --disable-programs --disable-doc --disable-debug --disable-everything \
    --disable-avfilter --disable-avdevice --disable-swscale --disable-network \
    --enable-avformat --enable-avcodec --enable-avutil --enable-swresample \
    --enable-decoder=h264,hevc,h264_cuvid,hevc_cuvid --enable-parser=h264,hevc \
    --enable-ffnvcodec --enable-cuvid --enable-nvdec --enable-vulkan \
    --enable-hwaccel=h264_vulkan,hevc_vulkan,h264_d3d11va,hevc_d3d11va,h264_d3d11va2,hevc_d3d11va2,h264_nvdec,hevc_nvdec,h264_dxva2,hevc_dxva2,h264_d3d12va,hevc_d3d12va
for codec in H264 HEVC; do
    for feature in DECODER CUVID_DECODER D3D11VA_HWACCEL NVDEC_HWACCEL VULKAN_HWACCEL; do
        grep -Fx "#define CONFIG_${codec}_${feature} 1" config_components.h
    done
done
make -j"$(nproc)"
make install
