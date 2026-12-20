# The 32-bit Linux build's environment: nix-shell port/linux/shell.nix
{ pkgs ? import <nixpkgs> { } }:

let
  i686 = pkgs.pkgsi686Linux;
in
(i686.mkShell.override { stdenv = i686.clangStdenv; }) {
  nativeBuildInputs = [ pkgs.cmake pkgs.ninja pkgs.python3 pkgs.pkg-config pkgs.unzip ];
  buildInputs = [ i686.SDL2 i686.libglvnd i686.openal ];
}
