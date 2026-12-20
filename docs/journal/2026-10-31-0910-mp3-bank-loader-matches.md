# 2026-10-31: AEMP3BankLoader matches (#33); script9 (#106) and AEAudioEnvironment leads

**Done**
- `Code/Audio/AEMP3BankLoader.cpp` builds from `src/` (27/27, `make` identical). `LoadTask::TryLoadSound`'s
  silence-trimming loops took their conditions from the line table's columns:
  - first loop: `while (*data > -testVal && *data < testVal && dataSize > 1024)`. The `dataSize` test's branch has
    the second `&&`'s column (47), so it is the last term; with it in the middle, the first two terms merge and
    InstCombine makes a range check of the two sample tests.
  - third loop: `short *end = data + (dataSize / 2 - 1); while (*end > -testVal && dataSize > 1024 && *end < testVal)
    { dataSize -= 2; end--; }`. The load is at the condition's first column (11) and its first operand is 15
    characters wide, which fits `*end > -testVal`, not `end[-1] > -testVal`.
- `wip/Code/Audio/AEAudioEnvironment.cpp` stays at 3/6; its first comment has the new clamp lead.
- #106 (`script9.cpp`): no source change (nothing matched more); the draft's first comment has what was found.

**Learned**
- New symptom: `docs/symptoms/and-chain-term-order-decides-which-tests-merge.md`. The first SimplifyCFG works on the
  alloca form, where a term folds into the previous term's block only if it costs at most one instruction besides
  its compare, so the term order decides which tests end up together.
- `TryLoadSound`'s third loop: `data + (dataSize / 2 - 1)` and `&data[dataSize / 2 - 1]` match. The line table's
  `/` column fits `data + dataSize / 2 - 1` better (one column off), but that spelling gives another loop: InstCombine
  folds the preheader's and the latch's `gep -1` into the phi. **Unconfirmed** which spelling the original has.
- `CAEAudioEnvironment::GetPositionRelativeToCamera`: the DWARF's location list puts `fDistToPlayer` in `s0` right
  after the `vsqrt`, before the `vadd` of -0.5 (which is at line 0, so a pass made it). So `fDistToPlayer` holds the
  plain `Magnitude()`, and the subtraction most likely belongs to the clamp's argument with `fDistToPlayer` starting
  at 0.5f (InstCombine moves the subtraction into the phi, which gives the original's phi of 0 and sqrt - 0.5). The
  three selects then need InstCombine's `foldOpIntoPhi` on `0 > MIN(...)`, with the first MIN still a phi whose
  incoming value isn't a phi. Every spelling tried still gives `vmin`/`vmax` or compares the first MIN with 0
  (`MAX(0.0f, MIN(fDistToPlayer - 0.5f, 0.5f))`, MIN/MAX orders, double constants, const globals).
- `script9.cpp` (#106) can't move to `src/` even with `ProcessCommands1600To1699` from the original: script9 is the
  first object that defines `CTaskComplexSeekEntity<CEntitySeekPosCalculatorRadiusAngleOffset>`'s `ControlSubTask`
  and `CreateNextSubTask`, so its copies are the linked ones, and the header's template bodies don't match yet
  (1548 vs 1552 and 404 vs 408 bytes). The relink showed it (`.text` 16 bytes short).
- `ProcessCommands1600To1699` case 1666: with the TempVec lines before GetAt, the case gets the original's control
  flow (GetAt's null results go straight to the end) and the function the original's size, but that contradicts the
  line table (GetAt at 3970, TempVec at 3972-3974) and case 1668 then shrinks further. Before JumpThreading, our
  GetAt phi block holds 3 loads, 4 float operations and 2 bitcasts (TempVec is split into `i32` slices) ahead of the
  null test, over the limit of 6. Other spellings tried: `TempVec = CVector(...)`, `!= NULL`, z first, `* -PI`.

**Next**
- AEAudioEnvironment: find the spelling that keeps the first MIN a phi until InstCombine (an argument costing more
  than two instructions in the alloca form, whose subtraction isn't folded into `fDistToPlayer`'s phi first).
  `GetDopplerRelativeFrequency` is the same size as the original and could go to `config/nonmatching.csv` once the
  rest of the unit matches.
- script9: match `TaskSeekEntity.h`'s `ControlSubTask`/`CreateNextSubTask` (the `TaskSeekEntity.cpp` chunk) first.
