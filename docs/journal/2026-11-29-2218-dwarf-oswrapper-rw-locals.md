# 2026-11-29: DWARF pass over OSWrapperInt and five RenderWare units

**Done.** I fixed locals, scopes and inlined calls against the original's DWARF in `Code/Android/OSWrapperInt.cpp` (the
OS wrapper's unity build: `ANDKeyboard`, `ANDMain`, `ANDThread`, `LIBZipFile`, `nv_event`, `TouchSenseImm`,
`war_gamepad`, `war_game_service`, `war_media`), `RQES2Buffer.cpp`, `EmuImmRendering.cpp`, `rpuvanim.cpp`,
`bamateri.cpp` and `opengllights.cpp`. The bytes are unchanged on both architectures.

**Learned.**
- When a local is at function scope in the original but sits in an `if` block in ours, the original usually returns
  early (`if (!x) return ...;`) rather than wrapping the rest in the `if`. The opposite also happens: a local in a
  block with no condition is a bare `{ ... }` (RenderWare's `RWAPIFUNCTION` bodies, `NVEventTouchEvent`). The rows
  check (instructions whose line or column disagree with the original's, matched one-to-one by line) got better in
  every case.
- `ZIPFile::Initialize`'s first loop keeps `strLen` as `const 0` in the original. That fits
  `unsigned short strLen = 0; memcpy(&strLen, ...)`: LLVM 5's mem2reg drops the debug value of a memcpy into a
  promoted alloca, and only the initialiser is left.
- A local the original has but never really uses (a `= const N` location, or no location at all) can be declared
  without changing the bytes: `RQ_Command_rqVertexStateCreate`'s `state`/`vBuffer`/`iBuffer`/`desc`, and
  `emu_glEndInternal`'s `totalStride`.

**Unconfirmed.** `ZIPFile::Initialize` uses `readIntoMemory` (`const 1` in the original) as
`if (readIntoMemory && fileSize < 0x200000)`. The DWARF only shows that it was declared before the `if` on the index
file. To verify, line 113's column (22) should match the original's condition text.

**Not done.** `nv_matrix.cpp`, `nv_hhdds.cpp` and the other NVIDIA files are vendored under `thirdparty/nvidia-tegra`
and stay as they are. Also left are the `order`-only differences and a few location-list shapes: `maxRead`,
`basepathLen`, `new_usec`, `NvAPKGets`'s `size`, `findData*`, `CurrentKey`, `maskOnly`, `DrawIndexed`'s `offset`,
`UVAnimRead`'s `matExt`, `totalStride`'s `r5` range, `attenuationParams` and `lightingEnabled`.

**Note for parallel agents.** `git stash` is shared by every worktree of the repository. Two agents stashing at
the same time can pop each other's changes, which happened here once and was undone. Don't use `git stash` to build
a baseline. Copy the `build/cc` objects from before the change instead.
