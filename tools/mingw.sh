#!/usr/bin/env bash
# Entorno de build: gcc de MSYS2 MINGW64 primero en PATH (ver psxrecomp/docs/WINDOWS_TOOLCHAIN_TRAPS.md)
# + CMake/Ninja de VS Build Tools 2022. Uso: tools/mingw.sh <comando> [args...]
VSCM="/c/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/Common7/IDE/CommonExtensions/Microsoft/CMake"
export PATH="/c/msys64/mingw64/bin:$VSCM/CMake/bin:$VSCM/Ninja:$PATH"
export CC=gcc CXX=g++
export CMAKE_PREFIX_PATH="C:/msys64/mingw64"
exec "$@"
