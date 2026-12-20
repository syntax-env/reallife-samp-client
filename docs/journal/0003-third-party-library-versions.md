# 2026-10-18: Third-party library versions

**Done**

- Confirmed the versions of the remaining third-party libraries and updated [third-party.md](third-party.md).
- Applied the policy for third-party code with no available source: it's counted, under the Platform area.
- Updated the progress baseline in [binaries.md](binaries.md) and [progress-tracking.md](progress-tracking.md).

**Learned**

- **OpenAL Soft is upstream 1.15.1**, from the `1.1 ALSOFT 1.15.1` string. It isn't Apportable's fork, which is
  based on 1.12.854. The game has every 1.15.1 file it uses, plus Apportable's AudioTrack backend (`android.c`,
  `audiotrack.c`) and a custom `alConfigMob.c`.
- **libjpeg is 6b.** The struct layout is pre-v7, and 6b-only functions (`jpeg_write_m_header`) are present. It was
  built with a customised `jmorecfg.h` (no `jpeg_save_markers`, no progressive JPEG), and its `.C` files were compiled
  as C++.
- **libpng 1.6.34 and zlib 1.1.3** are confirmed by their internals as well as their version strings.
- **NVIDIA code is from an old Tegra samples pack** built around NvEvent (`com.nvidia.devtech.NvEventQueueActivity`).
  The math, DDS, image, shader, log and thread helpers match a later pack by function names. NvEvent itself
  (`nv_event`, `nv_syscaps`, `nv_util`) has no public source we could find: NVIDIA rewrote it incompatibly, and the
  copies on GitHub are in SA-MP mods of this game. `nv_file` / `nv_apk_file` have functions no public copy has.
- The binary contains the original object file names (`ARM-Android-NVIDIA/OSWFinalRelease/*.o`), which should help
  reconstruct the build configuration and link order.

**Decided**

- **RenderWare is counted, as its own area.**
- Third-party code with no available source (NvEvent, the modified NVIDIA file helpers, `alConfigMob.c`: 82
  functions, 20,494 bytes) is decompiled and counted in the Platform area.
- Progress baseline: **15,721 functions, 3,987,406 bytes.** Excluded third-party: 1,477 functions, 491,788 bytes.

**Next**

- Recover the compile flags, starting with the libraries whose source and version are now known.
