#!/usr/bin/env bash
# Linux/macOS port of build_app.ps1: build one ELF app from tools/elf_app/<name>/<name>.c.
#
# Usage (with ESP-IDF exported so riscv32-esp-elf-gcc is on PATH, or pass CC=...):
#   ./tools/elf_app/build_app.sh tools/elf_app/calculator
set -euo pipefail

[ $# -eq 1 ] || { echo "usage: $0 <app-directory>" >&2; exit 2; }
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
APP="$(cd "$1" && pwd)"
NAME="$(basename "$APP")"
SDK="$(cd "$SCRIPT_DIR/../../main/app_store" && pwd)"
COMMON="$SCRIPT_DIR/common"
CC="${CC:-riscv32-esp-elf-gcc}"
BIN="$(dirname "$(command -v "$CC")")"
READELF="$BIN/riscv32-esp-elf-readelf"
OBJCOPY="$BIN/riscv32-esp-elf-objcopy"
PY="${PYTHON:-python3}"
SRC="$APP/$NAME.c"
OUT="$APP/$NAME.elf"

[ -f "$APP/build_content.py" ] && "$PY" "$APP/build_content.py"

"$CC" -mabi=ilp32f -march=rv32imafc_zicsr_zifencei_zaamo_zalrsc_xesploop_xespv \
    -nostdlib -nostartfiles -ffreestanding -fPIC -shared -fdata-sections -ffunction-sections \
    '-Wl,--gc-sections,-e,app_main,--strip-all' -fvisibility=hidden -Os \
    "-I$SDK" "-I$COMMON" "$SRC" -o "$OUT"

# Only compiler-runtime imports listed in app_runtime_math.def may stay undefined.
allowed="$(sed -n 's/^XZ_APP_RUNTIME_MATH(\([A-Za-z0-9_]*\),.*/\1/p' "$SDK/app_runtime_math.def")"
while read -r sym; do
    if ! grep -qx "$sym" <<<"$allowed"; then
        rm -f "$OUT"
        echo "Unsupported runtime symbol: $sym" >&2
        exit 1
    fi
done < <("$READELF" --dyn-syms --wide "$OUT" | awk '$7 == "UND" && $8 != "" {print $8}')

ICON="$(mktemp)"
trap 'rm -f "$ICON"' EXIT
"$PY" "$SCRIPT_DIR/build_icon.py" "$APP/icon.pbm" "$ICON"
"$OBJCOPY" --add-section ".xz.app.icon=$ICON" --set-section-flags '.xz.app.icon=readonly,contents' "$OUT"
if [ -f "$APP/assets.bin" ]; then
    "$OBJCOPY" --add-section ".xz.app.assets=$APP/assets.bin" --set-section-flags '.xz.app.assets=readonly,contents' "$OUT"
fi
ls -l "$OUT"
