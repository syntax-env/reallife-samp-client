# 2026-10-30: NVIDIA's Tegra helpers from upstream, and the game is C++14

Chunk #32 (the OS wrapper's unity build, `wip/Code/Android/OSWrapperInt.cpp`), helpers part. The user decided to
bring NVIDIA's samples pack helpers in from upstream instead of decompiling them.

## Done

- `tools/fetch-thirdparty.sh` fetches 17 files of the Tegra Android Samples Pack's `libs/jni` (SDK v10.10) from
  amitahire/Tegra_NDK_HeightMap at a pinned commit, each checked against its sha256, into
  `build/thirdparty/nvidia-tegra-v10.10`, and copies them to `build/thirdparty/nvidia-tegra` with
  `thirdparty/nvidia-tegra/oswrapper.patch` (the game's changes; `docs/third-party.md#nvidia-tegra-helpers`).
- The placeholders `nv_glesutil/nv_images.cpp`, `nv_hhdds.cpp`, `nv_log.cpp`, `nv_math.cpp`, `nv_matrix.cpp`,
  `nv_quat.cpp` and `nv_shader.cpp` include the pack's files (`#include <nvidia-tegra/nv_math/nv_matrix.cpp>`).
  `tools/configure.py`'s `INCLUDES` became `FLAGS` (any extra flag by source prefix); the unity build gets
  `-Isrc/OSWrapper/OS_AND/BUILD/jnilibs` (the original's include path, War Drum's headers first),
  `-Ibuild/thirdparty/nvidia-tegra`, `-Ibuild/thirdparty` and `-DNDEBUG`.
- All 84 helper functions match; `nv_thread.cpp` (decompiled) 4 of 5 with the pack's `__sleep`. The unity build went
  from 419/455 to 504/538 matching functions. `NVEventAppInit` calls `nv_shader_init()` first, which puts the
  2-byte function where the original has it.
- `tools/cc.sh` uses `-std=gnu++14`.

## Learned

- **The pack version is SDK v10.10**: the files say so, they match with a few changes, and `nv_thread`'s `__sleep`
  is v10.10's loop (the DWARF has its locals), not the older recursive one.
- **The mirror is a student project's copy:** its `nv_shader.cpp` binds attribute names, comments out a log call and
  adds `nv_load_program_from_strings`. The patch undoes that; the original has none of it.
- **The game's changes:** War Drum's 4-argument `NvFOpen`, an empty `nv_shader_init()`, no `extern "C"` (all C++
  names), and `NvMultRotRadMatf` without the pack's bug (copying an uninitialised temporary over the result).
- **The game is C++14.** `new T[n]` with a signed `n` gets a negative-count check (`cmp.w r0, #-1; movle`) up to
  C++11 and none in C++14; the original never has it, NVIDIA's unmodified `nv_hhdds.cpp` included. With `gnu++14`
  everywhere `make` stayed identical and the `wip/` drafts gained exactly those 4 functions, lost none. The
  unsigned casts written for this symptom (`CBug::BeginField`, `BreakableStreamRead`, `war_game_service.cpp`) give
  the same code either way.
- **The OS wrapper was built with `NDEBUG`:** the original's `NvInvMatf` and `NvMultMatf` have no `assert` calls.
- The ~20 counted functions blocked by the helpers' sizes still don't match: what's left between them and their
  call targets are the other functions whose code differs (`OS_FileOpen` +8 bytes, `OS_FileSetPosition` −68,
  `NVEventAppMain` +200, `findDataMatch` −6, ...; the draft's first comment).

## Decided

- The helpers' sources are fetched, never committed; only the patch is ours.
- `nv_thread` stays decompiled: the pack's `nv_thread.c` is C, and War Drum rewrote it as C++ with thread naming.
- No `tools/verify-thirdparty.sh` check for the helpers: they only build inside the unity build.

## Next

- The codegen differences in the draft's first comment; then the blocked functions should match unchanged.
- Whoever builds or verifies the unit needs `tools/fetch-thirdparty.sh` run again (CI does it).
