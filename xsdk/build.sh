#!/bin/bash
# Builds xsdk/build/FBANextPlus.xex in Docker: XSDK_DIR=<xSDK checkout> xsdk/build.sh
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
: "${XSDK_DIR:?set XSDK_DIR to a checkout of https://github.com/xenosworks/xsdk}"
MBEDTLS_DIR="${MBEDTLS_DIR:-$XSDK_DIR/../mbedtls-xenon}"
CURL_DIR="${CURL_DIR:-$XSDK_DIR/../curl-xenon}"
for library in "$MBEDTLS_DIR" "$CURL_DIR"; do
	[ -f "$library/CMakeLists.txt" ] || { echo "$library: not there (CONTRIBUTING.md, \"Building\")" >&2; exit 1; }
done
docker image inspect xsdk-toolchain >/dev/null 2>&1 || docker build -t xsdk-toolchain -f "$root/xsdk/Dockerfile" "$XSDK_DIR"
docker run --rm -v "$root:/src" -v "$XSDK_DIR:/xsdk" -v "$MBEDTLS_DIR:/mbedtls:ro" -v "$CURL_DIR:/curl:ro" xsdk-toolchain bash -euc '
	[ -f /xsdk/build/libxsdk.a ] || make -C /xsdk -j"$(nproc)" TOOLCHAIN=/opt/xsdk-gcc/bin/powerpc-xsdk-elf-
	cmake -S /src/xsdk -B /src/xsdk/build -G Ninja -DCMAKE_TOOLCHAIN_FILE=/xsdk/cmake/xsdk.cmake \
		-DXSDK_TOOLCHAIN=/opt/xsdk-gcc -DCMAKE_BUILD_TYPE=Release
	cmake --build /src/xsdk/build -- -k 0'
