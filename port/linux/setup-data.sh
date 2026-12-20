#!/usr/bin/env bash
# Prepares a data directory from your copy of the game: the APK's assets, extracted, and links to the OBBs.
#
#   port/linux/setup-data.sh <game.apk> <main.obb> <patch.obb> [data directory, default gamedata]
set -euo pipefail

apk=$1 main=$2 patch=$3 out=${4:-gamedata}
mkdir -p "$out"
unzip -qo "$apk" 'assets/*' -d "$out"
ln -sf "$(realpath "$main")" "$out/main.obb"
ln -sf "$(realpath "$patch")" "$out/patch.obb"
echo "$out is ready: run the game with GTASA_DATA=$out"
