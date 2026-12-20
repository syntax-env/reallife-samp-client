# OpenAL Soft 1.15.1 with Apportable's Android backend (vendored, with the game's changes)

Built into the original as one unit, the unity build `Code/Android/OpenALSoftInt.c`, which included these sources
from `C:/Projects/OSWrapper/OAL/Soft/`. Not decompiled or counted, except War Drum's `alConfigMob.c` (no public
source; decompiled under `src/OSWrapper/OAL/Soft/`, counted under Platform). `make` links the unit from here
(`config/thirdparty.csv`: all 424 functions match, the library is identical), and `tools/verify-thirdparty.sh` builds
it on its own. See `docs/third-party.md#openal-soft`.

- **Upstream:** <https://openal-soft.org/openal-releases/openal-soft-1.15.1.tar.bz2>,
  sha256 `0e29a162f0841ccb4135ce76e92e8a704589b680a85eddf76f898de5236eb056`.
- **Apportable's backend:** [apportable/openal-soft](https://github.com/apportable/openal-soft) (on OpenAL Soft
  1.12.854) at commit `9658f0dc274eafa596dc55dd83f5decbf85f1497` (2013-07-18, the last), `jni/OpenAL/Alc/`:
  - `android.c` sha256 `667e3ce3a92623d489661b39a9a4c6f5eaaab13ba9ebba1c9ac1a18277d1eb30`, here `Alc/backends/`
  - `audiotrack.c` sha256 `4c1101e5c5a440ddf33fe3ed330d70a99c2f85b4156093889a104d5729c4a7d5`, here `Alc/backends/`
  - `apportable_openal_funcs.h` sha256 `f1e2d59ac07eb6ad2433eee9c0ca0a98d8dc0583f4821142513912ab1092ab6c`, here
    `OpenAL32/Include/` (where the original had it: its `Include/`)
- **Ours:** `config.h` (upstream's is made by CMake from `config.h.in`: the choices recovered from the original's
  code) and `OpenALSoftInt.c`, our reconstruction of the unity build's wrapper (include order, `__FILE__`).
- **The game's changes** (`../patches/openal-soft-1.15.1/`, one diff per file, against 1.15.1 or Apportable's file):
  - `android.c`, `audiotrack.c`: the backend ported to 1.15.1's backend API (`ALCenum` open, a separate start,
    `DevFmt` channel and sample types, `ERR` logging, the default lock functions), the JavaVM taken from the game
    (`GetJavaVM`, through `OpenAL_Android_Init`) on first use, the mixing thread paused by the game's
    `IsAndroidPaused`, no suspend/resume hooks and an empty probe.
  - `ALc.c`: the `audiotrack` backend after OpenSL; `AudioSetHRTF`, `PauseOpenSLES`, `alcGetDeviceReferenceCount`,
    `alcDeviceEnableHrtfMOB` (and the last two in `alcFunctions` with `alSetConfigMOB`); the configuration read
    through `alConfigMob.c` (`MOB_ReadALConfig`, `MOB_Local_ConfigValue*`) except `excludefx` and `format`; HRTF
    tracked in the device's new `ex.HrtfEnabled`.
  - `alMain.h`: `ALCdevice_EX` (`HrtfEnabled`) at the end of the device, `<android/log.h>`, `alConfigMob.h`, the
    new functions' prototypes.
  - `ALu.c`: the mixers follow `ex.HrtfEnabled` (`useHRTF`) instead of `Device->Hrtf`.
  - `hrtf.c`, `panning.c`: their configuration through `alConfigMob.c`.
  - `helpers.c`: `al_print` also logs to logcat (tag `OpenAL_alSource.c`).
  - `opensl.c`: `alc_opensl_pause_player` (for `PauseOpenSLES`); the three OpenSL ES 1.1 result codes and
    `SL_BYTEORDER_NATIVE`, which the NDK's OpenSL ES 1.0.1 headers lack, left out.
  - Unity build name clashes: `alEffect.c`'s `null_*` are `alEffect_null_*`, `mixer.c`'s `LoadData` is
    `LoadData_Mix`.
  - `alAuxEffectSlot.c`: one line less before its assert (its `__LINE__`, 476); which line is unconfirmed.
  The other files' line numbers aren't the original's (the edits are placed where the code needs them, not
  line for line; the DWARF's lines show where War Drum's were).
- **Taken:** the sources the original's DWARF file table has and the headers they include (`Alc/backends/` for the
  backends, where upstream has them), `README` and `COPYING`.
- **Left out:** the other backends (ALSA, OSS, PulseAudio, CoreAudio, DirectSound, ...), `mixer_sse.c` and
  `mixer_neon.c` (no SIMD mixers in the original), `include/AL/efx-creative.h`, the utilities and examples
  (`utils/`, `examples/`), the build files (`CMakeLists.txt`, `cmake/`, `config.h.in`, `XCompile.txt`, ...),
  `alsoftrc.sample`, `env-vars.txt`, `hrtf.txt`; of Apportable's fork everything but the three files above (its
  1.12.854 library, Java glue, makefiles).
- **Licence:** GNU LGPL version 2 or later (`COPYING`; each source's header). Apportable's `audiotrack.c` carries the
  same header; `android.c` and `apportable_openal_funcs.h` have none and come from the same LGPL project. The LGPL
  allows redistributing the source with its notices, which are kept.

`tools/vendor-thirdparty.sh` re-creates this directory from the tarball, Apportable's three files, `config.h`,
`OpenALSoftInt.c` and the patches, and diffs it.
