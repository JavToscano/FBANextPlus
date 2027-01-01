#!/bin/bash
# Builds xsdk/build/FBANextPlus.xex in Docker: XSDK_DIR=<xSDK checkout> xsdk/build.sh
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
: "${XSDK_DIR:?set XSDK_DIR to a checkout of https://github.com/xenosworks/xsdk}"
docker image inspect xsdk-toolchain >/dev/null 2>&1 || docker build -t xsdk-toolchain -f "$root/xsdk/Dockerfile" "$XSDK_DIR"
docker run --rm -v "$root:/src" -v "$XSDK_DIR:/xsdk" xsdk-toolchain bash -euc '
	[ -f /xsdk/build/libxsdk.a ] || make -C /xsdk -j"$(nproc)" TOOLCHAIN=/opt/xsdk-gcc/bin/powerpc-xsdk-elf-
	cmake -S /src/xsdk -B /src/xsdk/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=/xsdk/cmake/xsdk.cmake \
		-DXSDK_TOOLCHAIN=/opt/xsdk-gcc -DCMAKE_BUILD_TYPE=Release
	cmake --build /src/xsdk/build -- -k 0'
