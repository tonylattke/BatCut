#!/usr/bin/env bash
# BatCut - ejecutar en Linux. Compila primero si el ejecutable no existe o el código cambió.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXE="$ROOT/build/linux/BatCut"

if [[ ! -x "$EXE" ]] || [[ -n "$(find "$ROOT/src" "$ROOT/assets" "$ROOT/CMakeLists.txt" -newer "$EXE" -print -quit)" ]]; then
    echo "Compilando BatCut con build.sh..."
    "$ROOT/build.sh"
fi

exec "$EXE" "$@"
