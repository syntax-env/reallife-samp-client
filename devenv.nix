{ pkgs, ... }:

let
  ndk = pkgs.callPackage ./nix/android-ndk-r15c.nix { };
  ndkRoot = "${ndk}/share/android-ndk";
  ndkLlvm = "${ndkRoot}/toolchains/llvm/prebuilt/linux-x86_64/bin";

  # expose the NDK clang as ndk-clang/ndk-clang++ so it doesn't shadow the host llvm
  ndkClang = pkgs.writeShellScriptBin "ndk-clang" ''exec ${ndkLlvm}/clang "$@"'';
  ndkClangxx = pkgs.writeShellScriptBin "ndk-clang++" ''exec ${ndkLlvm}/clang++ "$@"'';
in
{
  packages = with pkgs; [
    # original toolchain: Android clang 5.0.300080 (NDK r15c)
    ndkClang
    ndkClangxx
    # tools/cc.sh runs the original compiler, the Windows NDK r15c clang.exe, under wine (64-bit, the minimal build); flock
    # serialises the creation of its prefix
    wine64Packages.minimal
    util-linux

    # tools/build-debug-clang.sh builds the original compiler with these
    cmake
    ninja

    # archive / file inspection
    unzip
    zstd  # tools/orig.py: orig/<arch>/pieces.tar.zst
    file
    binutils

    # ELF + DWARF tooling that understands ARM/AArch64 (llvm-dwarfdump, llvm-objdump, llvm-readelf...)
    llvmPackages.llvm

    # clang-format for tools/format.sh (the same version as nix/format-shell.nix, which CI uses)
    clang-tools

    # the sandbox tools/verify-pr.sh compiles pull requests in
    bubblewrap

    # disassembly / decompilation
    ghidra
    jadx
    apktool
  ];

  # pyelftools for DWARF parsing, capstone for disassembly
  languages.python = {
    enable = true;
    package = pkgs.python3.withPackages (ps: with ps; [ pyelftools capstone ]);
  };

  # readelf output is localized otherwise, which breaks grepping
  env.LC_ALL = "C";

  env.ANDROID_NDK_HOME = ndkRoot;
  env.ANDROID_NDK_ROOT = ndkRoot;

  # GCC 4.9 binutils (arm-linux-androideabi-as/ld...) used by the NDK clang to assemble and link
  enterShell = ''
    export PATH="$PATH:${ndkRoot}/toolchains/arm-linux-androideabi-4.9/prebuilt/linux-x86_64/bin:${ndkRoot}/toolchains/aarch64-linux-android-4.9/prebuilt/linux-x86_64/bin"
  '';
}
