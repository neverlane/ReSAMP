#!/bin/bash
# the linux build of workflows/build.yml, takes RENDERER, CONFIG and OUT, the binaries' folder
set -e

# gl runs on sse4.2 cpus, vulkan wants avx2
if [ "$RENDERER" = VULKAN ]; then CPU=x86-64-v3; else CPU=x86-64-v2; fi

LTO=ON
case "$CONFIG" in
    Debug) FLAGS="-O0 -g"; LTO=OFF ;;
    Release) FLAGS="-O3 -fno-semantic-interposition -DNDEBUG" ;;
    RelWithDebInfo) FLAGS="-O3 -fno-semantic-interposition -g -DNDEBUG" ;;
    MinSizeRel) FLAGS="-Os -fno-semantic-interposition -DNDEBUG" ;;
esac
FLAGS="$FLAGS -march=$CPU"
NAME=${CONFIG^^}

sudo apt-get update
sudo apt-get install -y ninja-build ccache \
    libcurl4-openssl-dev libfreetype-dev libfontconfig-dev libvorbis-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxss-dev libxtst-dev libxfixes-dev \
    libwayland-dev wayland-protocols libxkbcommon-dev libdecor-0-dev libegl-dev libgl-dev libdrm-dev libgbm-dev \
    libpulse-dev libasound2-dev libpipewire-0.3-dev libdbus-1-dev libibus-1.0-dev libudev-dev \
    lazarus

# ubuntu has no sdl3 package: the submodule's, static, so the binary needs no libSDL3
cmake -S third-party/SDL -B build/sdl -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS_RELEASE="-O3 -march=$CPU -DNDEBUG" \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DCMAKE_INSTALL_PREFIX="$PWD/build/sdl-install"
cmake --build build/sdl --target install

LINK="-Wl,-O1 -Wl,--gc-sections -Wl,--as-needed"
cmake -S . -B build/ci -G Ninja \
    -DCMAKE_BUILD_TYPE="$CONFIG" \
    -DGTA_RENDERER="$RENDERER" \
    -DCMAKE_C_COMPILER_LAUNCHER=ccache \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DCMAKE_PREFIX_PATH="$PWD/build/sdl-install" \
    -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=$LTO \
    "-DCMAKE_C_FLAGS_$NAME=$FLAGS" \
    "-DCMAKE_CXX_FLAGS_$NAME=$FLAGS" \
    "-DCMAKE_EXE_LINKER_FLAGS_$NAME=$LINK" \
    "-DCMAKE_MODULE_LINKER_FLAGS_$NAME=$LINK"

cmake --build build/ci --target gta_sa cleo sampfuncs moonloader imgzst

# setup-lazarus' sourceforge debs don't install on ubuntu, its own lazarus does
mkdir -p tools/exgui/release/win64
lazbuild --build-mode=Release64 --os=linux --cpu=x86_64 --ws=gtk2 tools/exgui/samp.lpi
cp tools/exgui/release/win64/samp "$OUT/"

# the symbols go to a .debug next to each binary, which gdb finds through its debuglink
split_symbols()
{
    objcopy --only-keep-debug --compress-debug-sections=zlib "$1" "$2"
    objcopy --strip-debug --add-gnu-debuglink="$2" "$1"
}
cd "$OUT"
case "$CONFIG" in
    Debug | RelWithDebInfo)
        split_symbols gta_sa gta_sa.debug
        for p in cleo sampfuncs moonloader; do (cd plugins && split_symbols $p.so2 $p.debug); done
        ;;
esac
chmod +x gta_sa
