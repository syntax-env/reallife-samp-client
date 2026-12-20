# Audio deep dive: #33 closes, #41's UpdateParameters, #40 still open

## Done
- `Code/Audio/AEAudioEnvironment.cpp` builds from `src/` (5/6, `make` identical; this branch includes #893's
  AEMP3BankLoader, so #33 closes once both merge). `GetPositionRelativeToCamera` matched with three changes:
  the clamp reads the compile unit's non-const statics (`MAX(0.0f, MIN(fDistToPlayer - AE_MIN_MIKE_DIST_TO_PLAYER,
  AE_BOOM_MIKE_LENGTH))`); `fDistToPlayer` gets its 0.5f in an `else` (the DWARF has no constant range for it, and
  an `else` block that only holds the dbg.value is removed with it); `MikePosition = TheCamera.GetPosition() +
  fBoomMikeLength * CameraMatrix.GetForward()` (the reverse order commutes one `vmul`; the DWARF inlines
  `operator*(float, const CVector &)` directly). The other statics (`AE_COS_CONE_ANGLE`, `AE_COS_REAR_CONE_ANGLE`,
  `AE_MAX_DIRNL_MIKE_ATTN`, `AE_1ST_PERSON_PULLBACK_DIST`) are used where their values appear; the table and the
  reverb map are defined where the DWARF's lines put them (after the functions that use them first), which fixed a
  `$d` order difference in `.symtab`.
- `GetDopplerRelativeFrequency` (same size) is in `config/nonmatching.csv`: the original merges all four tests into
  one `or` tree with the camera call's test last; none of 17 term orders and groupings did.
- #41 (separate pull request): the same statics finding matched `CAEWeatherAudioEntity::UpdateParameters`.

## Learned
- Non-const statics that the DWARF lists with no location matter for clamps: their loads keep the MIN/MAX
  diamonds from the first SimplifyCFG (`docs/symptoms/clamp-macro-selects-from-non-const-statics.md`). Worth checking
  the compile unit's `DW_TAG_variable`s before trying clamp spellings.
- `CAESoundManager::RequestNewSound` (#40, no change): the original's found path ends in a `ret` at 1535:6 and the
  not-found path in a separate `ret` whose `movs r0, #0` has the closing brace's line (1566:1); the merged epilogue is
  line 0, so the IR had two rets. Clang gives a `ret` the location of the `return` it came from only when the return
  block is elided into a single `return`'s block (one use) or a dominating store is found; dropping `return NULL`
  (function-scope `i`) gives 224 bytes, with a `for`-scoped `i` 232 bytes but no `movs r0, #0` (the not-found path
  returns undef). Dead conditions in the found path (`if (i < 300)`, `if (pRequestedSound)` with both sides
  returning, a dead store on one side) and unused locals in nested scopes all stay at 236.

## Next
- RequestNewSound: a source whose found `return` is the function's only `return` statement yet whose loop exit still
  returns 0 (the 1535:6 location says the found `ret` kept its `return` statement's location).
- AddAudioEvent (#41): register allocation only; the DWARF has no statics for its constants.
