# NVIDIA Tegra Android samples pack helpers, SDK v10.10 (vendored, with the game's changes)

Built into the original's OS wrapper unity build (`Code/Android/OSWrapperInt.cpp`, from
`C:/Projects/OSWrapper/OS_AND/BUILD/jnilibs/`): `nv_glesutil/nv_images`, `nv_hhdds`, `nv_log`, `nv_math`
(`nv_math`, `nv_matrix`, `nv_quat`) and `nv_shader`; with the changes below all 84 of their functions match. The unit
includes them through placeholders under `src/OSWrapper/OS_AND/BUILD/jnilibs` (`tools/configure.py`'s `FLAGS`). See
`docs/third-party.md#nvidia-tegra-helpers`.

- **Upstream:** NVIDIA no longer offers the samples pack. These are from the copy of its `libs/jni` in
  [amitahire/Tegra_NDK_HeightMap](https://github.com/amitahire/Tegra_NDK_HeightMap), commit
  `726c7809998e441aa0e0900b7520ce9fc73008ac`, directory `RollingWave3/libs/jni`, fetched file by file; each file's
  sha256 is in `tools/vendor-thirdparty.sh`.
- **Our changes** (the game's, as the original's code shows them): `../patches/nvidia-tegra/oswrapper.patch`, applied
  to the files here. War Drum's `NvFOpen` signature in `nv_hhdds.cpp` and `nv_shader.cpp`, an empty
  `nv_shader_init()`, no `extern "C"` in `nv_hhdds.h`/`nv_log.h`/`nv_log.cpp`, `NvMultRotRadMatf` writing its result
  directly, the mirror's own `nv_shader.cpp` changes undone, and `NVHHDDSAllocData`'s mip pointers added in a
  pointer-sized `NvOffset` (the arm64 build's 64-bit add). The patch's header explains each.
- **Taken:** the 17 files the unit includes. **Left out:** the rest of the pack (`nv_file`, `nv_apk_file`,
  `nv_event`, `nv_thread`, `nv_util`, ...: War Drum's versions are decompiled under `src/` and `wip/`).
- **Licence: unconfirmed.** Each file says "Copyright (c) 2007-2012, NVIDIA CORPORATION. All rights reserved." with
  a warranty disclaimer and no redistribution terms; the pack's own licence agreement isn't in the copy they're taken
  from. They're vendored by the maintainer's decision; check the pack's licence before publishing the repository.

`tools/vendor-thirdparty.sh` re-creates this directory from the pinned files and the patch, and diffs it.
