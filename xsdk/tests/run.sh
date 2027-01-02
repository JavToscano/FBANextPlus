#!/bin/bash
# Runs games with the core built for both byte orders, and compares them: ROMS=<folder> xsdk/tests/run.sh [options]
# [game or driver file...]. Without names, it runs every game there are ROMs for.
set -euo pipefail

usage() {
	cat <<-'TEXT'
		ROMS=<folder of .zip files> xsdk/tests/run.sh [options] [game or driver file...]

		  -f <frames>   how long each game runs (600)
		  -j <jobs>     how many run at once (one for each processor)
		  -g            guard each block of the games' memory, and fill the rest with garbage: finds more
		  -s            draw only one frame in four, as when skipping frames
	  -l            check save states: each game goes on, starts again, loads its state and goes on as before
	  -p            make pictures of both builds, side by side, every 300 frames
		  -o <folder>   where the results go (xsdk/build/tests/results)
		  -b <folder>   also compare with the results saved there

		For example: xsdk/tests/run.sh -p pbobble d_kaneko16.cpp
	TEXT
}

root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$root/xsdk/build/tests"
results="$build/results"
before=
jobs=
pictures=
options=()
while getopts f:j:gslpo:b:h option; do
	case $option in
	f) options+=(-f "$OPTARG") ;;
	j) jobs=$OPTARG ;;
	g) options+=(-g) ;;
	s) options+=(-s) ;;
	l) options+=(-l) ;;
	p) pictures=1 ;;
	o) results=$OPTARG ;;
	b) before=$OPTARG ;;
	h) usage; exit ;;
	*) usage >&2; exit 2 ;;
	esac
done
shift $((OPTIND - 1))
: "${ROMS:?set ROMS to the folder with the .zip files}"
[ -d "$ROMS" ] || { echo "$ROMS isn't a folder" >&2; exit 2; }
mkdir -p "$build" "$results"
results="$(cd "$results" && pwd)"
mounts=(-v "$root:/src:ro" -v "$build:/build" -v "$results:/results" -v "$(cd "$ROMS" && pwd):/roms:ro")
if [ -n "$before" ]; then
	before="$(cd "$before" && pwd)"
	[ "$before" != "$results" ] || { echo "-b has to be another folder than the results'" >&2; exit 2; }
	mounts+=(-v "$before:/before:ro")
fi

docker build -q -t fbanextplus-tests "$root/xsdk/tests" >/dev/null
docker run --rm --init "${mounts[@]}" -e JOBS="$jobs" -e PICTURES="$pictures" fbanextplus-tests \
	bash /src/xsdk/tests/in_docker.sh ${options[@]+"${options[@]}"} -- "$@"
echo "Results: $results"
