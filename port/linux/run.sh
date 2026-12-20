#!/usr/bin/env bash
# Runs the built game from any directory, preparing the data directory the first time. Set GTASA_DATA to use another.
set -euo pipefail

root=$(cd "$(dirname "$(realpath "$0")")/../.." && pwd)
cd "$root"

if [[ ! -x build/linux/gtasa ]]; then
  echo "build/linux/gtasa isn't built: see port/linux/README.md" >&2
  exit 1
fi

export GTASA_DATA=${GTASA_DATA:-$root/gamedata}
if [[ ! -e $GTASA_DATA/main.obb ]]; then
  obb=data/oob/com.rockstargames.gtasa
  port/linux/setup-data.sh gtasa-v2.10.apk "$obb/main.8.com.rockstargames.gtasa.obb" \
    "$obb/patch.8.com.rockstargames.gtasa.obb" "$GTASA_DATA"
fi

# NixOS keeps its 32-bit GL drivers here
if [[ -d /run/opengl-driver-32 ]]; then
  export LD_LIBRARY_PATH=/run/opengl-driver-32/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
  export __EGL_VENDOR_LIBRARY_DIRS=${__EGL_VENDOR_LIBRARY_DIRS:-/run/opengl-driver-32/share/glvnd/egl_vendor.d}
  export LIBGL_DRIVERS_PATH=${LIBGL_DRIVERS_PATH:-/run/opengl-driver-32/lib/dri}
fi

exec build/linux/gtasa "$@"
