#!/usr/bin/env bash
# Build the confirmed third-party libraries with the original flags and diff them against libGTASA.so.
# The sources are the copies committed under thirdparty/. Expected: zlib 75/75, libjpeg 189/189, libpng 438/438,
# mpg123 272/272, OpenAL Soft 424/424 (its unity build Code/Android/OpenALSoftInt.c, with the game's alConfigMob.c
# from src/; docs/third-party.md). All are also linked from source by `make` (config/thirdparty.csv); this checks each
# library on its own. funcdiff ignores the bytes the linker fills in, so a call to another function (libjpeg's
# jmemnobs.c calls the game's CMemoryMgr, not malloc) only shows in `make`'s compare.
set -euo pipefail
cd "$(dirname "$0")/.."
src=thirdparty out=build/obj/thirdparty orig=lib/armeabi-v7a/libGTASA.so
# without the game files, an identical build of the library is the original
[[ -f $orig ]] || orig=build/libGTASA.so
export src out

# file lists from the original's DWARF compile units
zlib="adler32 compress crc32 deflate gzio infblock infcodes inffast inflate inftrees infutil trees uncompr zutil"
jpeg="jcapimin jcapistd jccoefct jccolor jcdctmgr jchuff jcinit jcmainct jcmarker jcmaster jcomapi jcparam jcprepct
  jcsample jctrans jdapimin jdapistd jdatadst jdatasrc jdcoefct jdcolor jddctmgr jdhuff jdinput jdmainct jdmarker
  jdmaster jdpostct jdsample jdtrans jerror jfdctflt jidctflt jmemmgr jmemnobs jutils
  jcphuff jdmerge jdphuff jfdctfst jfdctint jidctfst jidctint jidctred jquant1 jquant2"
png="png pngerror pngget pngmem pngpread pngread pngrio pngrtran pngrutil pngset pngtrans pngwio pngwrite pngwtran
  pngwutil"

printf '%s\n' $zlib | xargs -P "$(nproc)" -I{} tools/cc.sh --lib --c "$src/zlib-1.1.3/{}.c" "$out/zlib/{}.o" -w
printf '%s\n' $jpeg | xargs -P "$(nproc)" -I{} tools/cc.sh --lib --c++ "$src/jpeg-6b/{}.c" "$out/jpeg/{}.o" -w
# libpng with config/thirdparty.csv's flags: zlib's headers, no NEON code and the game's -ffinite-math-only
printf '%s\n' $png | xargs -P "$(nproc)" -I{} tools/cc.sh --lib --c "$src/libpng-1.6.34/{}.c" "$out/png/{}.o" -w \
  -I"$src/zlib-1.1.3" -ffinite-math-only -DPNG_ARM_NEON_OPT=0

# mpg123: one unity file (our reconstruction of the game's Code/Android/MPG123.c), with the game's configuration
# (Mobile/) and the game's flags: -ffinite-math-only, which the library flags leave out
tools/cc.sh --lib --c "$src/mpg123-1.13.3/MPG123.c" "$out/mpg123/MPG123.o" -I"$src/mpg123-1.13.3/Mobile" \
  -ffinite-math-only -w

# OpenAL Soft: one unit, with its config/thirdparty.csv row's flags
oal=$(awk -F, '$1 == "Code/Android/OpenALSoftInt.c" {print $3}' config/thirdparty.csv)
# shellcheck disable=SC2086
tools/cc.sh --lib --c "$src/openal-soft-1.15.1/OpenALSoftInt.c" "$out/openal/OpenALSoftInt.o" $oal -w

for lib in zlib jpeg png mpg123 openal; do
  echo "== $lib"
  python tools/funcdiff.py -q "$orig" "$out/$lib"/*.o || true
done
