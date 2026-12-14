#!/usr/bin/env bash
# Builds Floodline.app for macOS (universal: Apple Silicon + Intel). Run on a Mac with Xcode command line tools.
# Usage: ./build_mac.sh   ->  FloodlineMac.zip (the app) + FloodlineMac.bin (the signed executable the updater downloads)
set -e
cd "$(dirname "$0")"
RL=deps/raylib
SRC="src/main.c src/sim.c src/levels.c src/combat.c src/tree.c src/audio.c src/music.c src/par.c src/updater.c"
MODS="rcore rshapes rtextures rtext rmodels raudio utils"
FW="-framework Cocoa -framework IOKit -framework CoreVideo -framework OpenGL -framework CoreAudio -framework AudioToolbox -framework CoreFoundation"
MIN=-mmacosx-version-min=11.0
mkdir -p build deps
[ -d $RL ] || git clone --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git $RL

for A in arm64 x86_64; do
  O=deps/mac-$A
  if [ ! -f $O/libraylib.a ]; then
    mkdir -p $O
    for f in $MODS; do clang -arch $A $MIN -O2 -c $RL/src/$f.c -o $O/$f.o -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -I$RL/src/external/glfw/include -w; done
    clang -arch $A $MIN -O2 -x objective-c -c $RL/src/rglfw.c -o $O/rglfw.o -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -I$RL/src/external/glfw/include -w
    ar rcs $O/libraylib.a $O/*.o
  fi
  clang -arch $A $MIN -O2 -ffast-math -o build/floodline-$A $SRC -I$RL/src $O/libraylib.a $FW
done

APP=build/Floodline.app
rm -rf $APP
mkdir -p $APP/Contents/MacOS $APP/Contents/Resources
lipo -create -output $APP/Contents/MacOS/Floodline build/floodline-arm64 build/floodline-x86_64
cp res/floodline.icns $APP/Contents/Resources/Floodline.icns
cat > $APP/Contents/Info.plist <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleName</key><string>Floodline</string>
  <key>CFBundleDisplayName</key><string>Floodline</string>
  <key>CFBundleExecutable</key><string>Floodline</string>
  <key>CFBundleIdentifier</key><string>io.github.binjin-maker.floodline</string>
  <key>CFBundleIconFile</key><string>Floodline</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>1.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>LSMinimumSystemVersion</key><string>11.0</string>
  <key>LSApplicationCategoryType</key><string>public.app-category.strategy-games</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
codesign --force --deep -s - $APP
cp $APP/Contents/MacOS/Floodline FloodlineMac.bin
rm -f FloodlineMac.zip
(cd build && ditto -c -k --keepParent Floodline.app ../FloodlineMac.zip)
lipo -info FloodlineMac.bin
echo "built FloodlineMac.zip"
