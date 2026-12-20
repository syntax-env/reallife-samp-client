#!/usr/bin/env bash
# Maintenance only: the build uses the third-party files committed under thirdparty/ and downloads nothing
# (docs/third-party.md#vendored-copies). This re-creates them from upstream, to check them or to change one:
#
#   tools/vendor-thirdparty.sh            download (into build/vendor, checking every sha256), apply our changes
#                                         (thirdparty/patches/), take the files the build uses and diff them with
#                                         thirdparty/; the NDK binaries are only checked against their sha256s
#   tools/vendor-thirdparty.sh --ndk      also download the NDK binaries again (~62 MB of range reads) and diff them
#   tools/vendor-thirdparty.sh --update   write the result over thirdparty/ instead of diffing (keeps VENDOR.md files)
#
# Run it in the devenv shell (python3, curl, patch). Downloaded files are untrusted data: nothing from them is run,
# they're only unpacked, patched and compared.
set -euo pipefail
cd "$(dirname "$0")/.."
update=0 ndk=0
for arg; do
  case $arg in
    --update) update=1 ;;
    --ndk) ndk=1 ;;
    *) echo "usage: tools/vendor-thirdparty.sh [--ndk] [--update]" >&2; exit 2 ;;
  esac
done
up=build/vendor/upstream out=build/vendor/thirdparty
mkdir -p "$up"
rm -rf "$out"

fetch_tar() {  # url sha256 dir
  local archive=$up/$(basename "$1")
  [[ -f $archive ]] || { curl -sfL -o "$archive.tmp" "$1" && mv "$archive.tmp" "$archive"; }
  echo "$2  $archive" | sha256sum -c --quiet
  rm -rf "${up:?}/$3"; mkdir -p "$up/$3"
  tar xf "$archive" -C "$up/$3" --strip-components=1
}
take() {  # from to file...
  local from=$1 to=$2; shift 2
  for f; do mkdir -p "$(dirname "$to/$f")"; cp "$from/$f" "$to/$f"; done
}

# zlib 1.1.3, unmodified: the 14 files the original's DWARF has, the headers they include, README (the licence)
fetch_tar https://zlib.net/fossils/zlib-1.1.3.tar.gz cae5847bc0e1cf113d3f70d037400da3e47c2e2b7b1c96b0b08447a5fbb906f4 zlib-1.1.3
take "$up/zlib-1.1.3" "$out/zlib-1.1.3" README adler32.c compress.c crc32.c deflate.c deflate.h gzio.c infblock.c \
  infblock.h infcodes.c infcodes.h inffast.c inffast.h inffixed.h inflate.c inftrees.c inftrees.h infutil.c infutil.h \
  trees.c trees.h uncompr.c zconf.h zlib.h zutil.c zutil.h

# libjpeg 6b: the 47 files the original's DWARF has (10 of them compile to nothing with this configuration), the
# headers they include, README (the licence), our jconfig.h (6b ships none: it's made by its configure script), our
# jmorecfg.h changes and the game's jerror.c and jmemnobs.c changes
fetch_tar https://www.ijg.org/files/jpegsrc.v6b.tar.gz 75c3ec241e9996504fe02a9ed4d12f16b74ade713972f3db9e65ce95cd27e35d jpeg-6b
take "$up/jpeg-6b" "$out/jpeg-6b" README jcapimin.c jcapistd.c jccoefct.c jccolor.c jcdctmgr.c jchuff.c jchuff.h \
  jcinit.c jcmainct.c jcmarker.c jcmaster.c jcomapi.c jcparam.c jcprepct.c jcsample.c jctrans.c jdapimin.c jdapistd.c \
  jdatadst.c jdatasrc.c jdcoefct.c jdcolor.c jdct.h jddctmgr.c jdhuff.c jdhuff.h jdinput.c jdmainct.c jdmarker.c \
  jdmaster.c jdpostct.c jdsample.c jdtrans.c jerror.c jerror.h jfdctflt.c jidctflt.c jinclude.h jmemmgr.c jmemnobs.c \
  jmemsys.h jmorecfg.h jpegint.h jpeglib.h jutils.c jversion.h jcphuff.c jdmerge.c jdphuff.c jfdctfst.c jfdctint.c \
  jidctfst.c jidctint.c jidctred.c jquant1.c jquant2.c
cp thirdparty/jpeg-6b/jconfig.h "$out/jpeg-6b/"
for p in jmorecfg.h jerror.c jmemnobs.c; do
  patch -s --no-backup-if-mismatch -d "$out/jpeg-6b" -p1 < "thirdparty/patches/jpeg-6b/$p.patch"
done

# libpng 1.6.34, unmodified: the 15 files the original's DWARF has, the headers they include, LICENSE, and
# pnglibconf.h (made by its build; the shipped scripts/pnglibconf.h.prebuilt is the original's configuration)
fetch_tar https://download.sourceforge.net/libpng/libpng-1.6.34.tar.gz 574623a4901a9969080ab4a2df9437026c8a87150dfd5c235e28c94b212964a7 libpng-1.6.34
take "$up/libpng-1.6.34" "$out/libpng-1.6.34" LICENSE png.c pngerror.c pngget.c pngmem.c pngpread.c pngread.c pngrio.c \
  pngrtran.c pngrutil.c pngset.c pngtrans.c pngwio.c pngwrite.c pngwtran.c pngwutil.c png.h pngconf.h pngdebug.h \
  pnginfo.h pngpriv.h pngstruct.h
cp "$up/libpng-1.6.34/scripts/pnglibconf.h.prebuilt" "$out/libpng-1.6.34/pnglibconf.h"

# libmpg123 1.13.3, built as one unit through the game's Code/Android/MPG123.c: the 24 sources the original's unity
# build includes, the headers they include, COPYING and AUTHORS (the licence), with mpg123 1.25.3's layer3.c in place
# of 1.13.3's (the game's: its line numbers are 1.25.3's to 1.25.6's, which have the same file) and the game's changes
# to five files (thirdparty/patches/mpg123-1.13.3/). Mobile/ is the game's configuration directory: our config.h and
# mpg123.h (after upstream's ports/MSVC++/) next to upstream's mpg123.h.in, and MPG123.c is our reconstruction of the
# unity file (docs/third-party.md#mpg123-1133-configuration)
fetch_tar https://downloads.sourceforge.net/project/mpg123/mpg123/1.13.3/mpg123-1.13.3.tar.bz2 \
  6d7b3394e837b1c79854efe64ec2800f88d115d108ec53c3fa384182cc1d9a27 mpg123-1.13.3
fetch_tar https://downloads.sourceforge.net/project/mpg123/mpg123/1.25.3/mpg123-1.25.3.tar.bz2 \
  c24848dd1fcaf6900a2b1f5549996904f75fe6e05de982da655f8c626b375644 mpg123-1.25.3
mp=$out/mpg123-1.13.3
take "$up/mpg123-1.13.3" "$mp" COPYING AUTHORS
take "$up/mpg123-1.13.3/src/libmpg123" "$mp/src/libmpg123" compat.c dct64.c equalizer.c feature.c format.c frame.c \
  icy.c icy2utf8.c id3.c index.c layer1.c layer2.c libmpg123.c ntom.c optimize.c parse.c readers.c stringbuf.c \
  synth.c synth_8bit.c synth_real.c synth_s32.c tabinit.c compat.h debug.h decode.h frame.h getbits.h getcpuflags.h \
  huffman.h icy.h icy2utf8.h id3.h index.h intsym.h l2tables.h mpg123lib_intern.h optimize.h parse.h reader.h \
  sample.h synth.h synth_8bit.h synth_mono.h synth_ntom.h synths.h true.h
take "$up/mpg123-1.25.3/src/libmpg123" "$mp/src/libmpg123" layer3.c
take "$up/mpg123-1.13.3/src/libmpg123" "$mp/Mobile" mpg123.h.in
cp thirdparty/mpg123-1.13.3/MPG123.c "$mp/"
cp thirdparty/mpg123-1.13.3/Mobile/config.h thirdparty/mpg123-1.13.3/Mobile/mpg123.h "$mp/Mobile/"
for p in compat.c frame.c icy2utf8.c index.c readers.c; do
  patch -s --no-backup-if-mismatch -d "$mp" -p1 < "thirdparty/patches/mpg123-1.13.3/$p.patch"
done

# OpenAL Soft 1.15.1: the sources the original's unity build (Code/Android/OpenALSoftInt.c) includes, the headers they
# include, README and COPYING (the LGPL), plus Apportable's Android AudioTrack backend (android.c, audiotrack.c,
# apportable_openal_funcs.h) from apportable/openal-soft at a pinned commit, fetched file by file; our config.h and our
# reconstruction of the unity build's wrapper (OpenALSoftInt.c); the game's changes (thirdparty/patches/openal-soft-1.15.1/,
# the backend ported to 1.15.1's API among them)
fetch_tar https://openal-soft.org/openal-releases/openal-soft-1.15.1.tar.bz2 0e29a162f0841ccb4135ce76e92e8a704589b680a85eddf76f898de5236eb056 openal-soft-1.15.1
take "$up/openal-soft-1.15.1" "$out/openal-soft-1.15.1" README COPYING Alc/ALc.c Alc/ALu.c Alc/alcConfig.c \
  Alc/alcDedicated.c Alc/alcEcho.c Alc/alcModulator.c Alc/alcReverb.c Alc/alcRing.c Alc/alcThread.c Alc/bs2b.c \
  Alc/helpers.c Alc/hrtf.c Alc/hrtf_tables.inc Alc/mixer.c Alc/mixer_c.c Alc/mixer_defs.h Alc/mixer_inc.c \
  Alc/panning.c Alc/backends/loopback.c Alc/backends/null.c Alc/backends/opensl.c OpenAL32/alAuxEffectSlot.c \
  OpenAL32/alBuffer.c OpenAL32/alEffect.c OpenAL32/alError.c OpenAL32/alExtension.c OpenAL32/alFilter.c \
  OpenAL32/alListener.c OpenAL32/alSource.c OpenAL32/alState.c OpenAL32/alThunk.c OpenAL32/Include/alAuxEffectSlot.h \
  OpenAL32/Include/alBuffer.h OpenAL32/Include/alEffect.h OpenAL32/Include/alError.h OpenAL32/Include/alFilter.h \
  OpenAL32/Include/alListener.h OpenAL32/Include/alMain.h OpenAL32/Include/alSource.h OpenAL32/Include/alThunk.h \
  OpenAL32/Include/alu.h OpenAL32/Include/bs2b.h include/AL/al.h include/AL/alc.h include/AL/alext.h \
  include/AL/efx.h include/AL/efx-presets.h
ap=$up/apportable-openal-soft-9658f0d
apurl=https://raw.githubusercontent.com/apportable/openal-soft/9658f0dc274eafa596dc55dd83f5decbf85f1497/jni/OpenAL/Alc
while read -r sum file to; do
  if [[ ! -f $ap/$file ]]; then
    mkdir -p "$ap"
    curl -sfL -o "$ap/$file.tmp" "$apurl/$file"
    mv "$ap/$file.tmp" "$ap/$file"
  fi
  echo "$sum  $ap/$file" | sha256sum -c --quiet
  mkdir -p "$out/openal-soft-1.15.1/$to"
  cp "$ap/$file" "$out/openal-soft-1.15.1/$to/"
done <<'END'
667e3ce3a92623d489661b39a9a4c6f5eaaab13ba9ebba1c9ac1a18277d1eb30 android.c Alc/backends
4c1101e5c5a440ddf33fe3ed330d70a99c2f85b4156093889a104d5729c4a7d5 audiotrack.c Alc/backends
f1e2d59ac07eb6ad2433eee9c0ca0a98d8dc0583f4821142513912ab1092ab6c apportable_openal_funcs.h OpenAL32/Include
END
cp thirdparty/openal-soft-1.15.1/config.h thirdparty/openal-soft-1.15.1/OpenALSoftInt.c "$out/openal-soft-1.15.1/"
for p in thirdparty/patches/openal-soft-1.15.1/*.patch; do
  patch -s --no-backup-if-mismatch -d "$out/openal-soft-1.15.1" -p1 < "$p"
done

# NVIDIA's Tegra Android samples pack helpers (libs/jni, SDK v10.10). NVIDIA no longer offers the pack;
# amitahire/Tegra_NDK_HeightMap has its libs/jni, fetched file by file at a pinned commit (the files the OS wrapper's
# unity build includes), with the game's changes (thirdparty/patches/nvidia-tegra/oswrapper.patch)
nv=$up/nvidia-tegra-v10.10
nvurl=https://raw.githubusercontent.com/amitahire/Tegra_NDK_HeightMap/726c7809998e441aa0e0900b7520ce9fc73008ac/RollingWave3/libs/jni
nvfiles=()
while read -r sum file; do
  if [[ ! -f $nv/$file ]]; then
    mkdir -p "$(dirname "$nv/$file")"
    curl -sfL -o "$nv/$file.tmp" "$nvurl/$file"
    mv "$nv/$file.tmp" "$nv/$file"
  fi
  echo "$sum  $nv/$file" | sha256sum -c --quiet
  nvfiles+=("$file")
done <<'END'
bf64f2784da6ce51dc220e76b19b353f3fe534efbd71fb2113789e7783df69c4 nv_global.h
2e6751186b15f23059d7c2408edd6f807d59e284bdcf0354334a220ed2f8d0bf nv_types.h
cc9c7dc4f6b3276559952d6a189d6b737ba4aa6a22c14c1863edadaca3301e5d nv_glesutil/nv_images.cpp
0c01e7c0cbace6b27c1c8affcc1b05bee9e126f9527eb7cfbc13676cf3e90093 nv_glesutil/nv_images.h
f6809ee430025b425a328c158b9320321cd3df7c316413c56d6f7843a7bfd5a9 nv_hhdds/nv_hhdds.cpp
9f012137326ea70b03fffa254ba871eeaee4154baf096191064571b48f2376c6 nv_hhdds/nv_hhdds.h
84f2eb5ffe04476a9c9debcefa85a5dd3218b0052627e78b790c6158b50dd9d0 nv_hhdds/nv_hhdds_internal.h
23a782c32b1bf3bfc532e2d2f4d45043957eae93439e25052cd7c2d35292c6b4 nv_log/nv_log.cpp
5e8fd071962c053d07138a4635581df911503abea6cb3433b7c492de5bb1f2d2 nv_log/nv_log.h
aa68e7d19c8975531a5bab0de1b21ee35e8a3bb0e22163de5ab2a720a9041c2d nv_math/nv_math.cpp
848fe8697f0a8cce3600eee3588a6e1e5cd042a95c938746e2a925b9b9b85e76 nv_math/nv_math.h
1c502a5d940ea5824645d4b0ef6b71b92c87225f36723bec0f51103febe4da6e nv_math/nv_matrix.cpp
cb6dbfd08f67f4049b7e37e48f5b8aa2d2075875da109b3f6a4969dccf027913 nv_math/nv_matrix.h
ce30d18fe989c81c887ace89d85cc348d3b846a1de62ca5d55dd070401683f85 nv_math/nv_quat.cpp
d8e3165edfadd07d5be032fad2a71c106f652e4edf9d6bae7949c94e6c23108b nv_math/nv_quat.h
11637a77ed7daad67d3f6213add0dff209da1a55700d9420fb406e12d3e71bce nv_shader/nv_shader.cpp
3b961e7a5a5d8e3cb1ca4261e3f3515f57f6789330f34e3ab5abc3532e5a327f nv_shader/nv_shader.h
END
take "$nv" "$out/nvidia-tegra" "${nvfiles[@]}"
patch -s --no-backup-if-mismatch -d "$out/nvidia-tegra" -p1 < thirdparty/patches/nvidia-tegra/oswrapper.patch

# The Windows NDK r15c's clang.exe (the original's compiler, run under wine by tools/cc.sh) with the DLL it needs and
# its builtin headers, in the NDK's layout (toolchains/llvm/prebuilt/windows-x86_64 as llvm/), and its libgcc.a (the
# relink's, tools/split.py), fetched from the 850 MB archive with range reads. Their sha256s:
# thirdparty/ndk-r15c-windows/llvm.sha256 and below
libgcc_sum=749c8afaa67b31a307b52d54ca1f16e1d156163a663c4c96cfdcbc685a7b03e2
sums=$PWD/thirdparty/ndk-r15c-windows/llvm.sha256
ndkdirs=()
if ((ndk)); then
  zip=https://dl.google.com/android/repository/android-ndk-r15c-windows-x86_64.zip
  win=android-ndk-r15c/toolchains/llvm/prebuilt/windows-x86_64
  o=$out/ndk-r15c-windows
  python3 tools/zipmember.py "$zip" \
    android-ndk-r15c/toolchains/arm-linux-androideabi-4.9/prebuilt/windows-x86_64/lib/gcc/arm-linux-androideabi/4.9.x/armv7-a/libgcc.a \
    "$o/libgcc.a"
  python3 tools/zipmember.py "$zip" --tree "$win/lib64/clang/5.0.300080/include" "$o/llvm/lib64/clang/5.0.300080/include"
  mkdir -p "$o/llvm/bin"
  for f in clang.exe libwinpthread-1.dll; do python3 tools/zipmember.py "$zip" "$win/bin/$f" "$o/llvm/bin/$f"; done
  cp "$sums" "$o/llvm.sha256"
  echo "$libgcc_sum  $o/libgcc.a" | sha256sum -c --quiet
  (cd "$o/llvm" && sha256sum -c --quiet "$sums")
  ndkdirs=(ndk-r15c-windows)
fi
# the committed copies, every file listed (nothing extra in llvm/)
echo "$libgcc_sum  thirdparty/ndk-r15c-windows/libgcc.a" | sha256sum -c --quiet
(cd thirdparty/ndk-r15c-windows/llvm && sha256sum -c --quiet "$sums" &&
  [[ $(find . -type f | wc -l) == $(wc -l < "$sums") ]]) || { echo "thirdparty/ndk-r15c-windows/llvm has extra files" >&2; exit 1; }

status=0
for d in zlib-1.1.3 jpeg-6b libpng-1.6.34 mpg123-1.13.3 openal-soft-1.15.1 nvidia-tegra "${ndkdirs[@]}"; do
  if ((update)); then
    mkdir -p "thirdparty/$d"
    find "thirdparty/$d" -mindepth 1 -maxdepth 1 ! -name VENDOR.md -exec rm -rf {} +
    cp -r "$out/$d/." "thirdparty/$d/"
    echo "updated thirdparty/$d"
  elif diff -r -x VENDOR.md "$out/$d" "thirdparty/$d"; then
    echo "thirdparty/$d: same as upstream with our changes"
  else
    status=1
  fi
done
exit $status
