# clang-format for tools/format.sh, on the same nixpkgs pin as devenv.lock and nix/ci-shell.nix, so local runs and CI
# agree on the formatting.
#
#   nix-shell nix/format-shell.nix --run 'tools/format.sh --check'
{ pkgs ? import (builtins.fetchTarball {
    url = "https://github.com/cachix/devenv-nixpkgs/archive/760b85220489f69855e6df78a6d1dad5873f8bf6.tar.gz";
    sha256 = "sha256-4AdYH2HoD21mys5lk9NoDcM2Z7iPeEUjxJeGE3Pw278=";
  }) { } }:

pkgs.mkShell {
  packages = [ pkgs.clang-tools pkgs.git ];
  LC_ALL = "C";
}
