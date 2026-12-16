#!/usr/bin/env bash
# Local CMake build/test helper for the Miami Nights C++17 / SDL2 project.
# Usage: ./build_local.sh [--source DIR] [--build-dir DIR] [--skip-tests]
set -Eeuo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
source_dir="$script_dir"
build_dir="$script_dir/build-local"
run_tests=1

usage() {
  cat <<'EOF'
Usage: ./build_local.sh [options]

Options:
  --source DIR      Project source root (default: directory containing this script)
  --build-dir DIR   CMake build directory (default: <source>/build-local)
  --skip-tests      Build only; do not run CTest
  -h, --help        Show this help

Builds a Release configuration, runs the available CTest suite, and requires
that a native MiamiNights or MiamiNightsPC executable was generated.
EOF
}

while (($#)); do
  case "$1" in
    --source)
      (($# >= 2)) || { echo "ERROR: --source needs a directory." >&2; exit 2; }
      source_dir="$2"; shift 2 ;;
    --build-dir)
      (($# >= 2)) || { echo "ERROR: --build-dir needs a directory." >&2; exit 2; }
      build_dir="$2"; shift 2 ;;
    --skip-tests) run_tests=0; shift ;;
    -h|--help) usage; exit 0 ;;
    *) echo "ERROR: Unknown option: $1" >&2; usage >&2; exit 2 ;;
  esac
done

source_dir="$(cd -- "$source_dir" 2>/dev/null && pwd)" || {
  echo "ERROR: Project source directory does not exist: $source_dir" >&2; exit 2;
}
if [[ "$build_dir" != /* ]]; then build_dir="$source_dir/$build_dir"; fi

for required in CMakeLists.txt src/main.cpp src/engine/PlatformSDL.cpp tests/test_engine.cpp assets; do
  if [[ ! -e "$source_dir/$required" ]]; then
    echo "ERROR: Required project input is missing: $source_dir/$required" >&2
    echo "Restore/extract the supplied project source archive before building." >&2
    exit 2
  fi
done

if ! command -v cmake >/dev/null 2>&1; then
  echo "ERROR: CMake is not installed. Install CMake 3.16 or newer, then rerun this script." >&2
  exit 2
fi
cmake_version="$(cmake --version | head -n1)"
printf 'CMake: %s\n' "$cmake_version"

if ! command -v c++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1 && ! command -v clang++ >/dev/null 2>&1; then
  echo "ERROR: No C++ compiler (c++, g++, or clang++) was found on PATH." >&2
  exit 2
fi

if [[ "$(uname -s)" == Linux* ]] && command -v pkg-config >/dev/null 2>&1 && ! pkg-config --exists sdl2; then
  echo "WARNING: pkg-config cannot find SDL2. CMake may build core tests only; the script will fail if the game executable is not generated." >&2
  echo "         Debian/Ubuntu: install libsdl2-dev. Fedora: install SDL2-devel." >&2
fi

printf '\nConfiguring Release build...\n'
cmake -S "$source_dir" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release
printf '\nCompiling...\n'
cmake --build "$build_dir" --parallel

if ((run_tests)); then
  printf '\nRunning automated tests...\n'
  ctest --test-dir "$build_dir" --output-on-failure
else
  printf '\nSkipping CTest as requested.\n'
fi

executable=""
for candidate in \
  "$build_dir/MiamiNights" \
  "$build_dir/MiamiNightsPC" \
  "$build_dir/Release/MiamiNights" \
  "$build_dir/Release/MiamiNightsPC"; do
  if [[ -f "$candidate" && -x "$candidate" ]]; then executable="$candidate"; break; fi
done
if [[ -z "$executable" ]]; then
  echo "ERROR: Build and tests completed, but no runnable MiamiNights or MiamiNightsPC executable was generated." >&2
  echo "Check that SDL2 development files are installed and CMake found SDL2." >&2
  exit 1
fi
printf '\nSUCCESS: executable generated: %s\n' "$executable"
printf 'Host architecture: %s (this is a native build for the current system, not a Windows x64 build).\n' "$(uname -m)"
