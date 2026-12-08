#!/bin/bash
set -euo pipefail

# Compila e abre o aplicativo Debug, independentemente da pasta atual.
project_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$project_dir"

if ! command -v cmake >/dev/null 2>&1; then
    echo "CMake não encontrado. Instale com: brew install cmake" >&2
    exit 1
fi

# As dependências são locais; o script não baixa código automaticamente.
cmake --preset macos-debug
cmake --build --preset macos-debug --target PortoPedalboard --parallel "${JOBS:-4}"
open "$project_dir/build/macos-debug/apps/standalone/PortoPedalboard_artefacts/Debug/Retro Board.app"
