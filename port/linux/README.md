# Linux port

A native i386 Linux build of the game: SDL2 for the window, input and GL context, the game's existing OpenGL ES 2
renderer for graphics, and the system's OpenAL for audio. You need your own copy of the game's APK and OBBs.

## Building and running

```sh
nix-shell port/linux/shell.nix
cmake -S port/linux -B build/linux -G Ninja
ninja -C build/linux
port/linux/setup-data.sh gtasa-v2.10.apk \
  data/oob/com.rockstargames.gtasa/main.8.com.rockstargames.gtasa.obb \
  data/oob/com.rockstargames.gtasa/patch.8.com.rockstargames.gtasa.obb gamedata
GTASA_DATA=gamedata build/linux/gtasa
```

Once it's built, `port/linux/run.sh` does the last two steps for you, from any directory.

`GTASA_DATA` is the data directory (default `gamedata`, relative to where you run it). User files go in
`$XDG_DATA_HOME/gtasa`, or `~/.local/share/gtasa`.

32-bit GL drivers have to be installed. On NixOS that's `hardware.graphics.enable32Bit = true;`, and outside a
`nix-shell`-built environment it may need
`LD_LIBRARY_PATH=/run/opengl-driver-32/lib __EGL_VENDOR_LIBRARY_DIRS=/run/opengl-driver-32/share/glvnd/egl_vendor.d`.

## Controls

Keyboard and mouse use the game's own PC layout (`CHIDKeyboardPC`): WASD to move, mouse to look, left click to attack,
Tab to enter a vehicle, Space to jump, Shift to sprint. A gamepad takes over on its first button press.

## How it's put together

`src/` is shared with the matching build, whose output is compared byte for byte, line tables included, so this build
doesn't edit it:

- `platform/OSWrapperLinux.cpp` is the counterpart of `Code/Android/OSWrapperInt.cpp`. It keeps the plain POSIX files
  of the OS wrapper (`ANDMain`, `ANDFile`, `ANDThread`...) and the `LIB_` layer.
- `platform/SDL.cpp` replaces what was below them: `nv_event`, `nv_apk_file`, `war_gamepad`, `war_media`, and the
  pointer and keyboard files.
- `platform/Stubs.cpp` has the Android services with nothing behind them here.
- `include/` has the Android headers' types, and `gtasa_linux_compat.h`, force-included for what the NDK's headers
  brought in transitively.
- `patches/` has the few source changes that can't be avoided, applied to copies at configure time. A patch that stops
  applying fails the configure.

The on-screen controls are hidden by the game's own logic: with a keyboard or gamepad HID active,
`CTouchInterface::DrawAll` skips the widgets the HID replaces. `UpdateInputMode` puts the game on the keyboard HID at
startup, as there's no touch screen, and `patches/` extends what's replaced to the contextual buttons. The radar, the
weapon icon and the prompts with `WIDGET_FLAG_RENDER_WHEN_IMPLEMENT_HID` are still drawn.

## Known limitations

- Movies aren't played: `AND_PlayMovie` is a stub, so the callers see one that ended at once.
- Social Club, cloud saves, billing, achievements and haptics are stubs.
- 32-bit only. For x86_64, `src/OSWrapper/arch64define.h` and `Code/Core/Pools.h` test `__aarch64__` for their 64-bit
  forms, and those are most of what doesn't compile.
- `NvFOpen` misreads a storage path containing `/android`, in any case of its first letter: keep `XDG_DATA_HOME`
  clear of one.
