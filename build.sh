#!/bin/sh
# Build the port: fetch the runtime (git submodule), configure with devkitPro
# and produce zombieinfection.nro. Nothing else is required: the runtime is
# pinned as a submodule, so a plain clone plus this script is enough.
set -e
cd "$(dirname "$0")"

if [ ! -f runtime/CMakeLists.nx.txt ]; then
    echo "[*] fetching the runtime submodule..."
    git submodule update --init --recursive
fi

: "${DEVKITPRO:?set DEVKITPRO to your devkitPro installation}"

cmake -S runtime -B build_nx -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake" \
    -DCMAKE_BUILD_TYPE=Release \
    -DIOSRT_TARGET=nx \
    -DIOSRT_BUILD_FULL=ON \
    -DIOSRT_BUILD_SMOKE=OFF \
    -DIOSRT_GAME_DIR="$PWD/game/zombieinfection"
cmake --build build_nx

cp build_nx/zombieinfection.nro .
echo "[+] built: $(pwd)/zombieinfection.nro"
echo "    copy it to sdmc:/switch/zombieinfection_nx/zombieinfection.nro"
