# 2026-11-04: FAKEMATCH cleanup by compiler traces: PostEffects, font, fxLoad, AnimManager, Frontend

Issues #956, #865, #372, #1085, #1106. None solved; every FAKEMATCH stays, with the trace in its comment and in a
`Released.` comment on the issue. `make` is identical; no code changed.

**Done**

- `CFont::PrintChar`: `Width = 1.0f;` in the `case 0..2` block, as the DWARF's constant range for `Width` says
  (`docs/symptoms/constant-location-from-an-unrelated-branch-to-the-end.md`); the location lists now agree on armv7
  and arm64. The code doesn't change.
- Trace notes added to the five FAKEMATCH comments.

**Learned**

- #865 (`PrintChar`'s `h`): without `h`, the Korean block at the first JumpThreading after inlining is `zext, add,
  trunc, load J, load K, or, load R`: exactly 6 non-debug instructions above the Russian load, the
  `available-load-scan-limit` default (`FindAvailableLoadedValue`, Loads.cpp; only debug intrinsics are skipped).
  The form without `h` matches byte for byte with `-mllvm -available-load-scan-limit=5` (also 4, 3 and 2), so the
  original had at least one more non-debug instruction in that block at that point. Lowering such a limit by one is a
  quick way to confirm a scan-limit mechanism. The original's `s22` (the Korean block's height term) is the inlined
  `GetHeight(true)`'s `ScaleY * 32 * 0.5` from the function's entry (line 1931).
- #956 (`peid()`): bounds made opaque (`peid(hi)`, `peid(lo)`, both) miss. `multiplier * peid(col.red)` (with
  `peid(col.red)` in the re-clamps) matches, and `peid(multiplier)` in the first group matches too. But the
  re-clamps need it on the field. So what `peid` supplies is a may-write call between the loads of the escaped `col`'s
  fields until the inliner: the pre-inliner EarlyCSE can't CSE a load across it.
- #372 (`LoadFxProject`): with `-mllvm -combiner-global-alias-analysis` the all-indexed stores merge P, C, '.' and
  't' into one word (348 bytes). So the original had P and C on one chain, but not '.' and 't'. A merged store takes
  the line of its lowest offset (`MergeStoresOfConstantsOrVecElts`: `SDLoc(StoreNodes[0])` after sorting by offset).
  So lines 62 and 67 can't be ordered from the line table.
- #1085 (`LoadAnimFile`): the FAKEMATCH store also gives `bFirstNode` a phi with 0 at the switch's end (from the
  EarlyCSE dump on), which is folded later. What reaches isel is `call RwStreamRead; dbg.value(i8 0); br` in the
  peeled case 4. `ScheduleDAGSDNodes::EmitSchedule` puts it before the terminator. `ARMConstantIslands::
  optimizeThumb2Branches` then won't fold a `tCMPi8 #0` that isn't right before the `tBcc`.
- #1106 (`DrawBackground`): `CodeGenModule::GetOrCreateLLVMFunction` creates a function's `llvm::Function` at its
  first reference, and that fixes its place in the module. This holds for an external function defined later too.
  `CodeGenFunction::EmitIfStmt` drops a constant-false `if` body that has no labels. So the original's references
  reached the IR (not `if (0)`), and nothing left says what they computed.

**Next**

- #865: find which statement at lines 934-936 gives one non-debug instruction ahead of GetJIndex that GVN removes.
  Check it with the scan limit at its default.
- #956: find the may-write call that sits per use of the colour field.
