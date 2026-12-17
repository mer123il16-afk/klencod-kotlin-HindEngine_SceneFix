#!/usr/bin/env bash
# Builds the native engine on the PC and runs the logic + OpenGL ES (software Mesa) tests.
# Needs: g++ (C++17), libgles-dev, libegl-dev, libgl1-mesa-dri, libegl-mesa0   (Ubuntu: apt install ...)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
CPP="$HERE/../../app/src/main/cpp"
OUT="${TMPDIR:-/tmp}/hind_native_tests"
mkdir -p "$OUT"
FLAGS="-std=c++17 -O1 -g -I$CPP/engine -I$CPP/third_party -I$HERE -I$HERE/stubs -I/usr/include/lua5.4"
g++ -std=c++17 -I"$CPP/engine" "$HERE/test_nav.cpp" -o "$OUT/nav" && "$OUT/nav"
g++ -std=c++17 -I"$CPP/engine" -I/usr/include/lua5.4 "$HERE/test_script.cpp" "$CPP/engine/Script.cpp" -llua5.4 -o "$OUT/script" && "$OUT/script"
for f in engine/Engine engine/SceneIO engine/Components engine/Physics engine/Ai engine/Script engine/Render engine/Model; do
  g++ $FLAGS -c "$CPP/$f.cpp" -o "$OUT/$(basename $f).o"
done
g++ $FLAGS -DWITH_GL "$HERE/test_main.cpp" "$HERE/test_logic.cpp" "$HERE/test_gl.cpp" "$OUT"/*.o -llua5.4 -lGLESv2 -lEGL -o "$OUT/run"
"$OUT/run"
