#!/bin/bash
# Writes the DAT that goes in each release, xsdk/build/FBANextPlus-<core version>-arcade.dat. It needs only Docker.
set -euo pipefail

root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$root/xsdk/build/tests"
mkdir -p "$build"
version="$(awk '/define VER_/ { printf "%s%s", dot, $3; dot = "." }' "$root/src/burn/version.h")"
name="FBANextPlus-$version-arcade.dat"

docker build -q -t fbanextplus-tests "$root/xsdk/tests" >/dev/null
docker run --rm --init -v "$root:/src:ro" -v "$build:/build" -v "$root/xsdk/build:/out" fbanextplus-tests bash -c '
	set -e
	cmake -S /src/xsdk/tests -B /build/little -G Ninja -DCMAKE_BUILD_TYPE=Release >/build/little.log
	cmake --build /build/little --target dat >/build/little.log || { tail -n 20 /build/little.log; exit 1; }
	/build/little/dat "/out/$1"' bash "$name"
echo "$root/xsdk/build/$name"
