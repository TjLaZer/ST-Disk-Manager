#!/bin/bash
# Cross-builds the universal app without Apple's SDK: needs python3 -m ziglang, llvm-lipo and rcodesign.
# On a Mac with Xcode's tools, "./build.sh native" uses Apple's own headers and tools instead.
set -e; cd "$(dirname "$0")"; T=../third_party; B=${B:-/tmp/stdm_mac}; APP="$B/ST Disk Manager.app"; mkdir -p $B
INC="-I$T/ancient/api -I$T/ancient/api/ancient -I$T/ancient/src -I$T/miniz -I$T/lhasa/public -I$T/lhasa"
CPP="$(ls ../src/{disk,disasm,media,pack,crunch,floppy,bootmenu,extras}.cpp $T/ancient/src/*.cpp $T/ancient/src/common/*.cpp)"; C="$(ls ../src/st/st{code,make,view}.c $T/miniz/*.c $T/lhasa/*.c | grep -vE 'lh_new_decoder|tree_decode|bit_stream_reader|pma_common')"
FW="-framework AppKit -framework Foundation -framework CoreFoundation -framework CoreGraphics -framework ImageIO -lobjc"; BIN=""
NEW="$(ls -t *.h ../src/*.h ../src/st/*.h ../src/st/menu.c build.sh | head -1)"      # everything is made again after a change to any of these
for a in x86_64 arm64; do
  O=$B/$a; mkdir -p $O; [ $a = arm64 ] && V=11.0 || V=10.13
  if [ "$1" = native ]; then CXX="clang++ -arch $a -mmacosx-version-min=$V -DREAL_COCOA"; CC="clang -arch $a -mmacosx-version-min=$V"; L=""
  else Z=$([ $a = arm64 ] && echo aarch64 || echo x86_64)-macos.$V; CXX="python3 -m ziglang c++ -target $Z"; CC="python3 -m ziglang cc -target $Z"; L="-Fstubs -Lstubs -Wl,-undefined,dynamic_lookup -s"; fi
  export CXX CC INC O NEW; comp(){ o="$O/$(echo "$1" | tr '/.' '__').o"; [ "$o" -nt "$1" ] && [ "$o" -nt "$NEW" ] && exit 0; case "$1" in */st/*.c) $CC -O2 -w -fno-strict-aliasing $INC -c "$1" -o "$o";; *.c) $CC -O2 $INC -c "$1" -o "$o";; *) $CXX -std=c++20 -O2 $INC -c "$1" -o "$o";; esac; }; export -f comp
  printf '%s\n' main.mm ui.mm art.mm hostui.mm $CPP $C | xargs -P3 -I{} bash -c 'comp {}'
  $CXX -O2 $O/*.o -o $B/stdm_$a $L $FW; [ "$1" = native ] || python3 fixsdk.py $B/stdm_$a; BIN="$BIN $B/stdm_$a"
done
rm -rf "$APP"; mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources/licences"; cp Info.plist "$APP/Contents/"; printf 'APPL????' > "$APP/Contents/PkgInfo"; cp AppIcon.icns "$APP/Contents/Resources/"; cp ../licences/* "$APP/Contents/Resources/licences/"
if [ "$1" = native ]; then lipo -create $BIN -output "$APP/Contents/MacOS/STDiskManager"; codesign -f -s - "$APP"; else ${LIPO:-llvm-lipo-18} -create $BIN -output "$APP/Contents/MacOS/STDiskManager"; chmod +x "$APP/Contents/MacOS/STDiskManager"; ${RCODESIGN:-rcodesign} sign "$APP" 2>&1 | tail -1; fi
