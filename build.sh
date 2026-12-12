#!/usr/bin/env bash
# Builds Floodline. Usage: ./build.sh [win|linux|all]   (needs: git, gcc, python3 -m pip install ziglang)
set -e
cd "$(dirname "$0")"
TARGET=${1:-win}
RL=deps/raylib
SRC="src/main.c src/sim.c src/levels.c src/combat.c src/tree.c src/audio.c src/music.c src/par.c src/updater.c"
MODS="rcore rshapes rtextures rtext rmodels raudio utils rglfw"
mkdir -p build deps
[ -d $RL ] || git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git $RL

if [ "$TARGET" = win ] || [ "$TARGET" = all ]; then
  ZCC="python3 -m ziglang cc -target x86_64-windows-gnu"
  if [ ! -f deps/win/libraylib.a ]; then
    mkdir -p deps/win
    for f in $MODS; do $ZCC -O2 -c $RL/src/$f.c -o deps/win/$f.o -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -I$RL/src/external/glfw/include -w; done
    python3 -m ziglang ar rcs deps/win/libraylib.a deps/win/*.o
  fi
  $ZCC -O2 -ffast-math -o build/FloodlineTD.exe $SRC res/app.rc -I$RL/src deps/win/libraylib.a \
    -lopengl32 -lgdi32 -lwinmm -lwininet -lshell32 -luser32 -lkernel32 -Wl,--subsystem,windows
  cp build/FloodlineTD.exe FloodlineTD.ex_
  echo "built FloodlineTD.ex_"
fi

if [ "$TARGET" = linux ] || [ "$TARGET" = all ]; then
  if [ ! -f deps/lin/libraylib.a ]; then
    mkdir -p deps/lin
    for f in $MODS; do gcc -O2 -c $RL/src/$f.c -o deps/lin/$f.o -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -D_GNU_SOURCE -D_GLFW_X11 -I$RL/src/external/glfw/include -w; done
    ar rcs deps/lin/libraylib.a deps/lin/*.o
  fi
  gcc -O2 -ffast-math -o build/floodline $SRC -I$RL/src deps/lin/libraylib.a -lGL -lm -lpthread -ldl -lrt -lX11
  echo "built build/floodline"
fi
