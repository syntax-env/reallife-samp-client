# 2026-10-30: AEAmbienceTrackManager from source, AEMP3BankLoader 26/27 in wip

**Done**
- `Code/Audio/AEAmbienceTrackManager.cpp` matches (11 of 11 functions) and builds from `src/`; `make` stays
  identical. Its header gets the inline constructor (`m_nHardwareClientHandle = -1; Reset();`): the global is in
  `.data` with exactly what that leaves (GlobalOpt evaluates the constructor, `Reset` included, and the empty
  destructor's `__cxa_atexit` goes away). `src/Code/Audio/AudioTracks.h` is the reference header (the unit's DWARF
  has the `AudioTracks` enum; the zone sounds 4..67 are data-file values with no enum).
- `wip/Code/Audio/AEMP3BankLoader.cpp`: 26 of 27 functions match; `LoadTask::TryLoadSound` (1048 of 1064 bytes) is
  left, only its silence-trimming loops (the file's first comment has the details). New header
  `src/Code/Audio/AEMP3BankLoader.h` (from the reference).
- Shared headers: `OSArray` (`LIBArray.h`) gets `Reserve`, `AddArray` and the `const operator[]` bodies, and `Clear`
  now runs each element's destructor (the DWARF shows `LoadedBankData`'s destructor inlined in `Clear`; for trivial
  types the loop is deleted, and the whole build stays identical). `ZIPFile::GetFilename` is inline
  (`LIBZipFile.h:45`, as the DWARF says).
- `wip/Code/Audio/AEAudioEnvironment.cpp` is unchanged at 3 of 6; ~25 more spellings of the boom-mike clamp were
  tried (below).

**Learned**
- `OSArray::AddArray` only matched with `(dataPtr + numEntries)[i] = Items[i];` (`dataPtr[numEntries + i]` and
  `dataPtr[i + numEntries]` give another loop, counting up instead of down).
- `CAEMP3BankLoader::GetSoundBuffer` keeps the slot in a register because the original binds it to a reference,
  `const LoadedBankData &slot = bankSlots[BankSlotID];` (the DWARF names `slot`); indexing `bankSlots` twice
  reloads it after the store through `frequency`.
- `UpdateAmbienceTrackAndVolume` matched its 1916 bytes at once except for its frame; the columns of the line table
  gave most of the expressions (e.g. `fMaxAudioZoneVolume = fMaxAudioZoneVolume + (20.0f * CMaths::Log10(...))`,
  with the `+` and `*` at the columns the code has), and `AudioZoneSound`'s `DW_AT_const_value(-1)` said it is
  initialised at its declaration. New symptoms: `docs/symptoms/two-locals-on-one-line-stack-order.md`,
  `merged-stores-order-follows-the-last-statement.md`, `inline-helper-returns-the-adjusted-value.md`,
  `shifted-compare-is-ult-a-multiple.md`.
- `TryLoadSound`'s trimming condition is `isMP3 && (LoopStartOffset > -1 || length < 1000)`: the first draft read
  the two branches the wrong way round (both jump *into* the loop). Matching the shifted compare fixed the logic too.
- The clamp in `CAEAudioEnvironment::GetPositionRelativeToCamera` is all on line 157 at one column (23), so it is
  most likely a macro. The original's three selects are what InstCombine makes of `MAX(0.0f, MIN(d, 0.5f))` when the
  inner `MIN` has one use (`fcmp (select c1, d, 0.5), 0` folded into the select); ours CSEs the macro's two copies of
  `MIN` early (EarlyCSE after the first SimplifyCFG turned them into selects), so InstCombine sees two uses and the
  backend makes `vmin`/`vmax`. Unconfirmed: what keeps the two copies apart in the original.
- In `TryLoadSound`'s first loop the original keeps `*data > -testVal`, `dataSize > 1024` and `*data < testVal` as
  three branches; ours folds the first two already in the first SimplifyCFG (alloca form) and the third after
  EarlyCSE, then InstCombine merges the two `*data` tests into a range check.

**Next**
- `TryLoadSound`'s loops and `AEAudioEnvironment`'s clamp may share a cause: a source shape that keeps a value from
  being CSEd (or a block from being folded) before InstCombine. Try IR experiments (`-S -emit-llvm` at `-O0 -Xclang
  -disable-O0-optnone`, edit, then `tools/cc.sh` on the `.ll` at `-O2`) to find what IR gives the original, then a
  source for it.
- Chunk #33 is left with `AEMP3BankLoader` (26/27) and `AEAudioEnvironment` (3/6) in `wip/`.
