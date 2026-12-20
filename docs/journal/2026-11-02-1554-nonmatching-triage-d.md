# 2026-11-02: nonmatching triage, batch D (script, front end, text, effects)

Followed the triage pass's leads on four `config/nonmatching.csv` rows (#1198, #1213, #1233, #1206). None matches
yet. All four rows stay; their notes are updated.

**Done**

- `CRunningScript::ProcessCommands2300To2399` (script12.cpp, #1198): every stack slot now matches (ratio 0.994 ->
  0.999). The only difference left is two `vstr`s in case 2361 (the rotation's x is stored after its y).
  - The DWARF gives `TempVec` sp+0x24 and `CentreVec` no location. But the original's code keeps a second vector at
    sp+0x18 in 2361 (the position), 2376, 2384 and 2396 (the particle position; the velocity is at sp+0x24).
  - So those cases use `CentreVec`, and `TempVec` is declared first.
  - `fHeading = 0.0f` at its declaration (the triage's other lead) changes nothing, so it isn't in.
- `CText::LoadMissionPackText` (text.cpp, #1233):
  - Declared the unused locals the DWARF lists for the inlined `CKeyArray::Load`, `CData::Load` and
    `ReadChunkHeader` (`C`, `SizeRead`, `CharacterFromFile`, `loop`). `dwcmp` no longer reports them missing. The
    code doesn't change.
  - Rechecked the FAKEMATCH (#802). Key-first is still 4 bytes long and otherwise matches (ratio 0.98), so Text-first
    stays.
- `CWidgetMissionTimers::Draw` (#1213) and `FxEmitterBP_c::RenderHeatHaze` (#1206): diagnosed only, notes updated.

**Learned**

- A local with `[no location]` can still own a stack slot. Here it is the slot the DWARF gives a block local of
  another case (`pNearestEffect`). Read the slots from the code (symptom
  `docs/symptoms/no-location-local-shares-another-locals-slot.md`).
- 2361's multiply and divide sit on one line-table column per component (a `DEGTORAD`-like macro). That changes no
  code, and neither does any order of the three statements. Copying the position as `*(CVector *)&ScriptParams[2]`
  makes the function 8 bytes long.
- LoadMissionPackText, Key-first:
  - The line table's `||` column (1371:24) fits `while (!bReadKeyChunk || !bReadTextChunk)`.
  - `-debug-only=block-placement` (with the main checkout's debug clang through `CC_DEBUG_CLANG`) shows why
    Key-first is 4 bytes long. `findBestLoopTop` picks the TKEY flag's copy block as the chunk loop's top, because it
    is the only single-successor predecessor of the chunk-header block inside the loop.
  - The original lays out the TKEY body first and falls through the copy block into the header.
- CWidgetMissionTimers::Draw:
  - Ours reloads `this` into `sb` (from sp+0x70) in the block where the `== 1` body and the `AsciiToGxtChar` branch
    meet. The original keeps `this` spilled at sp+0x58 through the loop.
  - Because of that block, block placement chains the Ascii branch into the latch and appends the atoi/switch
    chain after it. `rotateLoop` then moves that chain above the loop header.
  - So this is a register allocation difference, not a block-order one.
- RenderHeatHaze:
  - The two raster variables come out swapped between the slots: ours keeps the loop-carried `pRaster` at sp+0xbc
    and reloads it into r4 early in the loop body; the original keeps it at sp+0xc0 and loads it right before the
    test.
  - Ours also spills `pRaster` around the first `RenderBegin` and sets `r8 = 0` inside the loop, where the
    original sets it once before the loop.
  - Render's order of the change block, either order of the test's operands, and an unconditional
    `pRaster = pNewRaster` after the `if` (4 bytes short) don't fix it.

**Next**

- script12: the store order of 2361's rotation is the last difference. Try `-debug-only=pre-RA-sched` or the DAG
  chain for the two `vstr`s.
- MissionTimers and RenderHeatHaze are register allocation problems. A `-debug-only=regalloc` trace of `this` (and
  of `pRaster`) is the next step.
