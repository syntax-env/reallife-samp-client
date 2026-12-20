# 2026-11-02: FAKEMATCH cleanup, batch A (audio, OS wrapper, text, font)

## Done

- **#806** `TouchSense::run` (TouchSenseImm.cpp, OS wrapper unity build): the natural `while (!m_stopThread)` loop
  matches (538/538 functions in OSWrapperInt.o), with `rv` declared in the `if` block as the DWARF has it and
  `m_stopThread = true;` in place of the breaks. FAKEMATCH removed.
- **#733** `CAEVehicleAudioEntity::ProcessDummyHovercraft`: the Gas/Brake tests go after the whole
  `if (GetStatus() == STATUS_PLAYER)` block, at one tab as their columns say (10208:5, 10210:5). FAKEMATCH removed.
- Released with notes (no fix): #732 (ProcessDummyTrainEngine), #802 (LoadMissionPackText), #865 (PrintChar),
  #891 (RequestPedConversation), #1266 (OS_ConvertUTF16toUTF8). The issue comments list what was tried.

## Learned

- Both fixes came from the line table's columns, read with the file's mixed `if(` / `if (` styles in mind: a
  condition's compare carries the column of the condition's start, so `\tif(X` (one tab) and `\t\tif(X`/`\tif (X`
  differ by one. `docs/symptoms/test-after-a-block-copied-into-one-branch.md` and
  `docs/symptoms/stop-flag-loop-retested-only-after-calls.md`.
- `ProcessDummyTrainEngine` (#732): the clamp macro at 9325:12 is `fRatio = MACRO(` at two tabs, and the original's
  `fRatio` has no constant-0 location, so the derailed path doesn't assign it; the direction line fits
  `if (... == 0) fLinearSpeed *= -1;` (`*=` at 58).
- `CFont::PrintChar` (#865): the original needs at least three more non-debug instructions in the Korean block before
  GetJIndex's language loads at the first JumpThreading (its load scan is 6 instructions). The DWARF's `ShowLog` is a
  block-scope `static` (line 929) that GlobalOpt removed. GetJIndex's line table has `if(R)` as its own `if` at one tab
  and a dead block with `found`/`i` at 165-166.
- `OS_ConvertUTF16toUTF8` (#1266): instcombine's first pass visits only the 1-byte block after the 2-byte block, so the
  zext's missing user was there (or later in the 2-byte block); 72 combinations of casts, loop conditions and 1-byte
  forms ruled out.

## Next

- #732: try the direction and clamp inside a block with the load (the two-tab clamp), the derailed path reaching them
  another way.
- #865: find what three instructions the Korean block had before `GetJIndex` (lines 925-936).
