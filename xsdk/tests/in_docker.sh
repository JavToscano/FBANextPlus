#!/bin/bash
# The part of run.sh inside Docker: builds both benches, runs them, and reports.
set -euo pipefail
options=()
while [ "$1" != -- ]; do
	options+=("$1")
	shift
done
shift
tests=/src/xsdk/tests
jobs="${JOBS:-$(nproc)}"

echo "Building"
cmake -S $tests -B /build/little -G Ninja -DCMAKE_BUILD_TYPE=Release >/build/little.log
cmake -S $tests -B /build/big -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Linux \
	-DCMAKE_SYSTEM_PROCESSOR=ppc -DCMAKE_C_COMPILER=powerpc-linux-gnu-gcc \
	-DCMAKE_CXX_COMPILER=powerpc-linux-gnu-g++ >/build/big.log
for order in big little; do
	if ! cmake --build /build/$order >/build/$order.log 2>&1; then
		grep -E 'error|undefined' /build/$order.log | head -n 20
		exit 1
	fi
done

names=()
if [ $# -gt 0 ]; then
	list="$(python3 $tests/report.py names "$@")"
	mapfile -t names <<<"$list"
fi
rm -rf /results/big.txt /results/little.txt /results/pictures /tmp/pictures
for order in big little; do
	echo "Running the $order-endian build"
	emulator=()
	[ $order = big ] && emulator=(qemu-ppc -L /usr/powerpc-linux-gnu)
	show=()
	if [ -n "$PICTURES" ]; then
		mkdir -p /tmp/pictures/$order
		show=(-p /tmp/pictures/$order)
	fi
	${emulator[@]+"${emulator[@]}"} /build/$order/bench -j "$jobs" "${options[@]}" "${show[@]}" "${names[@]}" \
		| sort >/results/$order.txt
done
[ -z "$PICTURES" ] || python3 $tests/report.py pictures /tmp/pictures /results/pictures
python3 $tests/report.py locate /build/big/bench /results/big.txt
python3 $tests/report.py locate /build/little/bench /results/little.txt
python3 $tests/report.py builds /results | tee /results/report.txt
if [ -d /before ]; then
	python3 $tests/report.py changes /before /results | tee /results/changes.txt
fi
