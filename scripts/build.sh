#!/usr/bin/env bash
set -euo pipefail
repo="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
mode=${1:-baseline}
case "$mode" in
    baseline|serial-bench|micro-ros) ;;
    *) printf '%s\n' 'Usage: build.sh {baseline|serial-bench|micro-ros} [CMake options]' >&2; exit 2 ;;
esac
if (( $# )); then shift; fi
export PATH="$repo/local/python-tools/cmake/data/bin:$repo/local/python-tools/bin:$PATH"
if [[ -f "$repo/local/prepare_board_serial.py" && "$mode" != baseline ]]; then
    python3 "$repo/local/prepare_board_serial.py"
fi
build=${CONTROLLER_BUILD_DIR:-"$repo/build-$mode"}
cmake -S "$repo" -B "$build" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$repo/cmake/arm-none-eabi.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCONTROLLER_MODE="$mode" "$@"
cmake --build "$build"
read -r origin length < <(sed -n -E 's/.*FLASH \(rx\) : ORIGIN = ([^,]*), LENGTH = (.*)/\1 \2/p' "$build/controller.ld")
serial=()
if [[ "$mode" != baseline ]]; then serial=(--serial); fi
python3 "$repo/tests/integration/check_elf.py" "$build/controller.elf" \
    --origin "$origin" --flash-size "$length" "${serial[@]}"
arm-none-eabi-size "$build/controller.elf"
