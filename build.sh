#!/usr/bin/env bash
# =============================================================================
#  BatCut - compilación en Linux
#
#  Uso:   ./build.sh [release|debug] [--clean] [--install-deps] [--test]
#
#    --install-deps   instala con sudo las dependencias que falten
#                     (apt, dnf, pacman o zypper)
#    --clean          borra build/linux antes de compilar
#    --test           ejecuta las pruebas del motor al terminar
#
#  Variables opcionales:
#    QT_DIR   carpeta de una instalación de Qt 6 (p. ej. ~/Qt/6.8.3/gcc_64)
# =============================================================================
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$ROOT/build/linux"
CONFIG=Release
CLEAN=0
INSTALL_DEPS=0
RUN_TESTS=0

for arg in "$@"; do
    case "${arg,,}" in
        release) CONFIG=Release ;;
        debug) CONFIG=Debug ;;
        --clean) CLEAN=1 ;;
        --install-deps) INSTALL_DEPS=1 ;;
        --test) RUN_TESTS=1 ;;
        -h|--help) sed -n '2,14p' "$0"; exit 0 ;;
        *) echo "Argumento desconocido: $arg" >&2; exit 2 ;;
    esac
done

bold() { printf '\033[1m%s\033[0m\n' "$*"; }
err()  { printf '\033[31mERROR:\033[0m %s\n' "$*" >&2; }
warn() { printf '\033[33mAVISO:\033[0m %s\n' "$*" >&2; }
have() { command -v "$1" >/dev/null 2>&1; }

bold "==== BatCut: compilación $CONFIG para Linux ===="

# -----------------------------------------------------------------------------
# 1) Dependencias
# -----------------------------------------------------------------------------
bold "[1/3] Comprobando dependencias..."

has_qt6() {
    [[ -n "${QT_DIR:-}" && -d "${QT_DIR}/lib/cmake/Qt6" ]] && return 0
    have pkg-config && pkg-config --exists Qt6Widgets 2>/dev/null && return 0
    for d in /usr/lib/cmake/Qt6 /usr/lib/*/cmake/Qt6 /usr/lib64/cmake/Qt6 /usr/local/lib/cmake/Qt6; do
        [[ -f "$d/Qt6Config.cmake" && -d "$(dirname "$d")/Qt6Widgets" ]] && return 0
    done
    return 1
}

missing=()
have cmake || missing+=(cmake)
{ have c++ || have g++ || have clang++; } || missing+=(compilador)
has_qt6 || missing+=(qt6)
{ have ffmpeg && have ffprobe; } || missing+=(ffmpeg)

if ((${#missing[@]})); then
    pre=()
    if have apt-get; then
        pre=(sudo apt-get update)
        cmd=(sudo apt-get install -y build-essential cmake ninja-build pkg-config qt6-base-dev qt6-multimedia-dev libgl-dev ffmpeg)
    elif have dnf; then
        cmd=(sudo dnf install -y gcc-c++ cmake ninja-build pkgconf-pkg-config qt6-qtbase-devel qt6-qtmultimedia-devel ffmpeg)
    elif have pacman; then
        cmd=(sudo pacman -S --needed --noconfirm base-devel cmake ninja qt6-base qt6-multimedia ffmpeg)
    elif have zypper; then
        cmd=(sudo zypper install -y gcc-c++ cmake ninja qt6-base-devel qt6-multimedia-devel ffmpeg)
    else
        err "Faltan: ${missing[*]}. Instálalos con el gestor de paquetes de tu distribución."
        exit 1
    fi
    if ((INSTALL_DEPS)); then
        ((${#pre[@]})) && "${pre[@]}"
        "${cmd[@]}"
    else
        err "Faltan: ${missing[*]}"
        echo "  Instálalos con:   ${cmd[*]}"
        echo "  o vuelve a ejecutar:  ./build.sh --install-deps"
        exit 1
    fi
fi

# -----------------------------------------------------------------------------
# 2) Compilar
# -----------------------------------------------------------------------------
bold "[2/3] Compilando..."
((CLEAN)) && rm -rf "$BUILD_DIR"
generator=()
have ninja && generator=(-G Ninja)
prefix=()
[[ -n "${QT_DIR:-}" ]] && prefix=(-DCMAKE_PREFIX_PATH="$QT_DIR")
cmake -S "$ROOT" -B "$BUILD_DIR" "${generator[@]}" -DCMAKE_BUILD_TYPE="$CONFIG" "${prefix[@]}"
cmake --build "$BUILD_DIR" --parallel

# -----------------------------------------------------------------------------
# 3) Pruebas
# -----------------------------------------------------------------------------
if ((RUN_TESTS)); then
    bold "[3/3] Ejecutando las pruebas del motor..."
    (cd "$BUILD_DIR" && ./batcut_tests -silent)
else
    bold "[3/3] Pruebas omitidas (usa ./build.sh --test para ejecutarlas)"
fi

bold "==== Listo: $BUILD_DIR/BatCut ===="
echo "     Ejecútalo con ./run.sh"
