# Android NDK r15c (15.2.4203891), ships "Android clang version 5.0.300080",
# the exact NDK libGTASA.so was built with (its DWARF references C:/NVPACK/android-ndk-r15c).
#
# components: when set, a list of paths under the NDK's root to keep (CI's shell, nix/ci-shell.nix). Only those are
# unpacked and patched: a few hundred MB instead of 3 GB, which is most of a CI run's time otherwise.
{ stdenv, lib, fetchurl, fetchzip, unzip, autoPatchelfHook, ncurses5, zlib, libxml2, components ? null }:

let
  url = "https://dl.google.com/android/repository/android-ndk-r15c-linux-x86_64.zip";
in
stdenv.mkDerivation {
  pname = "android-ndk";
  version = "r15c";

  src =
    if components == null then
      fetchzip {
        inherit url;
        sha256 = "0phydh9ddy3c8j7k49iwpjg5n3mfh1qpm0qh6ciah0hikwasfx2j";
      }
    else
      fetchurl {
        inherit url;
        sha256 = "0g5ssb0s5k78vncsas5h9s86k0x1cs9vj9v7lfa65grkcya8h5zh";
      };

  unpackPhase = lib.optionalString (components != null) ''
    unzip -q "$src" ${lib.concatMapStringsSep " " (c: "'android-ndk-r15c/${c}/*'") components}
    cd android-ndk-r15c
  '';

  nativeBuildInputs = [ autoPatchelfHook ] ++ lib.optional (components != null) unzip;
  buildInputs = [ stdenv.cc.cc.lib ncurses5 zlib libxml2 ];

  # bundled tools we don't use (python 2 helpers, renderscript, simpleperf...) may want libs we don't provide
  autoPatchelfIgnoreMissingDeps = true;

  dontBuild = true;
  dontStrip = true;

  installPhase = ''
    mkdir -p $out/share
    cp -r . $out/share/android-ndk
  '';

  meta = {
    description = "Android NDK r15c";
    homepage = "https://developer.android.com/ndk/downloads/older_releases";
    license = lib.licenses.asl20;
    platforms = [ "x86_64-linux" ];
  };
}
