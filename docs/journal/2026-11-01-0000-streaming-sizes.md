# 2026-10-31: streaming functions to the original's size (#65)

**Done**
- `wip/Code/Renderer/streaming.cpp`: 101/127 to 106/127 (funcdiff). Seven functions differed in size; four now
  match and the rest are within a few register-allocation bytes. Most fixes are logic, checked against the binary:
  - `DeleteLeastUsedEntityRwObject` matches: the player test is `pPlayerPed == NULL ||
    pPlayerPed->m_nPedFlags.bInVehicle || pPlayerPed->m_pEntityStandingOn != pEntity` (the draft had `!bInVehicle`
    and `m_pMyVehicle`), and `dist` is computed before the `m_pLod` walk (line 4228, before 4232).
  - `RemoveModel` matches: the vehicle test is its own `if` after the ped one, not an `else if` (line 1485's column
    is an `if`'s).
  - `GetNextFileOnCd` matches: the position comes from `ms_aInfoForModel[index].GetCdPosn()` (one more GOT load of
    `ms_aInfoForModel`, as the original has), and the window test is `posn < nextPosnOnCd && posn >= cdPosn`
    (columns 12/27/35 fit that text exactly).
  - `ConvertBufferToObject` matches: the atomic path always closes and reopens the stream (`RwStreamClose` and a new
    `pStream` from `_rwStreamInitialize` in the same scope as `pUVDict`, used by `LoadAtomicFile`), not only when
    there's no UV dictionary; and the whole model branch is `if (animBlockIndex == -1 ||
    GetAnimationBlock(animBlockIndex)->m_loaded) { if (animBlockIndex != -1) AddAnimBlockRef(...); ... } else
    { fail }` (the failure lines 1771-1777 follow the success path; `docs/symptoms/bool-phi-from-a-retested-condition.md`).
  - `RequestModelStream` (same size before, 8 bytes short now): the skip loop passes `startPosn` to
    `GetCdPosnAndSize` (it shares `startPosn`'s stack slot; `posn` has no location in the DWARF), tests the flag
    before the range (`docs/symptoms/ands-and-hoisted-index-from-a-test-written-first.md`), the request loop is
    `for (i = 0; i < 16 && index != -1; i++)` without `pToLoad` (no location: unused), and the buffer test is
    `totalSize > ms_streamingBufferSize && i > 0` (the two columns are 23 apart in both).
  - `StreamZoneModels` (60 to 36 bytes short): the replacement search copies `index = ms_pedsLoaded[i]` and picks
    into `index2` after the loop, which ends with `i = 0; while (ms_pedsLoaded[i] >= 0) i++;`
    (`docs/symptoms/value-kept-across-a-call-is-a-local-copy.md`); on a zone change `ms_pedsLoaded[i] = -1` only
    for the slots that held a model. Everything outside the gang loop is now identical.
  - `StreamZoneModels_Gangs` (56 to 8 bytes short): `ms_loadedGangs |= mask` / `&= ~mask` in each branch (it's
    never assigned wholesale), and the car part runs only when `m_LoadedGangCars[i].CountMembers() <= 0`, as
    `if ((requiredGangCars & mask) && !(ms_loadedGangCars & mask)) ... else if (!(requiredGangCars & mask) &&
    (ms_loadedGangCars & mask)) ...`.

**Learned**
- A loop counter's `DW_AT_const_value 0` isn't evidence: full unrolling and loop strength reduction leave only its
  first `dbg.value` (`IndexToBeRemoved`, `Index` in `StreamZoneModels`).
- `ands` with an unused result instead of `tst` means the `and` was selected in another block than its compare.

**Next**
- The unit still can't move to `src/`: `RequestModelStream`, `StreamZoneModels` and `StreamZoneModels_Gangs` differ
  in size by register allocation only (the draft's first comment has the details). The regalloc debug trace
  (`-debug-only=regalloc`) on their loops is the next tool to try.
