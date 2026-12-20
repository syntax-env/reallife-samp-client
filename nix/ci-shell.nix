# The build's tools without the reverse-engineering ones (Ghidra, jadx...): what CI needs to run `make` and
# tools/report.py. Mirrors devenv.nix, on the nixpkgs devenv.lock pins; keep the two in step.
#
#   nix-shell nix/ci-shell.nix --run make
{ pkgs ? import (builtins.fetchTarball {
    url = "https://github.com/cachix/devenv-nixpkgs/archive/760b85220489f69855e6df78a6d1dad5873f8bf6.tar.gz";
    sha256 = "sha256-4AdYH2HoD21mys5lk9NoDcM2Z7iPeEUjxJeGE3Pw278=";
  }) { } }:

let
  # only the parts the build uses (tools/cc.sh, tools/split.py, tools/split64.py)
  ndk = pkgs.callPackage ./android-ndk-r15c.nix {
    components = [
      "toolchains/llvm/prebuilt/linux-x86_64"
      "toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64"
      "toolchains/aarch64-linux-android-4.9/prebuilt/linux-x86_64"
      "sysroot"
      "platforms/android-24/arch-arm"
      "platforms/android-24/arch-arm64"
      "sources/cxx-stl/llvm-libc++/include"
      "sources/cxx-stl/llvm-libc++/libs/armeabi-v7a"
      "sources/cxx-stl/llvm-libc++abi/include"
      "sources/android/support/include"
    ];
  };
  ndkRoot = "${ndk}/share/android-ndk";
  ndkLlvm = "${ndkRoot}/toolchains/llvm/prebuilt/linux-x86_64/bin";
  ndkClang = pkgs.writeShellScriptBin "ndk-clang" ''exec ${ndkLlvm}/clang "$@"'';
  ndkClangxx = pkgs.writeShellScriptBin "ndk-clang++" ''exec ${ndkLlvm}/clang++ "$@"'';
in
pkgs.mkShell {
  packages = with pkgs; [
    ndkClang
    ndkClangxx
    # tools/cc.sh: the Windows NDK clang.exe under wine, flock (as in devenv.nix)
    wine64Packages.minimal
    util-linux
    unzip
    zstd  # tools/orig.py: orig/<arch>/pieces.tar.zst
    binutils
    gnumake
    curl
    llvmPackages.llvm
    (python3.withPackages (ps: with ps; [ pyelftools capstone ]))
  ];

  LC_ALL = "C";
  ANDROID_NDK_HOME = ndkRoot;
  ANDROID_NDK_ROOT = ndkRoot;

  shellHook = ''
    export PATH="$PATH:${ndkRoot}/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64/bin"
  '';
}
