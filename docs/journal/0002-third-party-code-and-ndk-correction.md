# 2026-10-18: Third-party code and NDK correction

**Done**

- Wrote `tools/cu_coverage.py`, which assigns every function symbol to the DWARF compile unit covering its address.
- Inventoried the third-party code in `libGTASA.so`. Documented in the new [third-party.md](third-party.md).
- Switched the devenv from NDK r16b to **r15c** (`nix/android-ndk-r15c.nix`).
- Corrected the code size figures in [binaries.md](binaries.md) and [progress-tracking.md](progress-tracking.md).

**Learned**

- **The NDK is r15c, not r16b.** The DWARF include paths reference `C:/NVPACK/android-ndk-r15c` thousands of times,
  in both builds. r15c and r16b both report clang `5.0.300080`, so the version string couldn't tell them apart.
- All code except 3 CRT stubs has a compile unit: the third-party libraries were compiled from source with the game,
  not linked in prebuilt.
- Third-party libraries identified: OpenAL Soft (Apportable fork, built as a unity build), libpng 1.6.34 and
  zlib 1.1.3 (inside the RenderWare SDK tree), mpg123 1.13.3 (unity build), IJG libjpeg (probably 6b), and NVIDIA
  Tegra samples code (`nv_*`) compiled into the OS wrapper's unity build. 1,559 functions, 512,282 bytes.
- The earlier function count (29,645 functions, 4,250,150 bytes) was wrong: `nm` missed weak symbols and counted some
  addresses twice. The correct total is 17,201 functions, 4,479,254 bytes.

**Decided**

- **Third-party code we can source is not decompiled and not counted in progress.** It's built from upstream source
  and verified to match once.
- RenderWare (`RWMBR`) and War Drum's OS wrapper can't be sourced, so they're decompiled and counted, each as its own
  area. Whether RenderWare should count as game progress is still open.
- Progress baseline: 15,639 functions, 3,966,912 bytes.

**Next**

- Recover the compile flags by matching small leaf functions. Third-party libraries built from known source are a
  good way to do this: the source is given, so only the flags vary.
