# 2026-11-02: FAKEMATCH cleanup, batch G1 (frontend, camera, effects)

## Done

- **#813** `CCamera::IsItTimeForNewcam` (`Camera.cpp`): the cases are back in the line table's order (0-8, 15-29)
  with five stacked empty labels (`case 9: ... case 13: break;`) in the 50-line gap between case 8 and case 15. The
  FAKEMATCH (a permuter-found case order) is gone.
- **#807** `LanguageScreen()` (`MobileMenu.cpp`): the no-op `(void)Japenese;` is now an `if (IsJapaneseBuild())
  AddItem(<Japanese>) else { <the rest> }` around everything after English, with `IsJapaneseBuild()` an inline that
  returns false. Still FAKEMATCH (the condition is invented), but the shape is the line table's: lines 3299-3301
  leave no code and everything after English is a tab deeper than English.
- **#847** `CMenuManager::CheckRedefineControlInput` (`Frontend_PC.cpp`): line 2277's test is `(*pControlEdit) !=
  rsNULL` (from its columns); the FAKEMATCH on line 2301's `||` order stays, with what the columns say.
- **#1106** (`DrawBackground`), **#936** (`RenderMirrorBuffer`), **#956** (`PostEffects` clamps): not solved;
  findings posted on the issues.

## Learned

- The end literal pool lists the switch's cases in reverse case-list order (instruction selection visits the switch's
  successors from the list's last case), so it counts the empty labels: six labels for 9-14 moved case 24 (whose
  inlined `Process_DW_DogFightCam` loads `TheCamera`) into the gap, five leave it last
  (`docs/symptoms/literal-pool-order-counts-the-empty-labels.md`). `tools/emptycases.py`'s relocation check can't
  see this when the misplaced entries are GOT words of one symbol: compare the pools with `tools/anno.py`.
- The location of a `||` chain's merged `or` is the first `||` operator's column (the operator after the first
  operand), whatever the grouping: so a condition's columns give the first operand's length.
- A comparison's instructions sit at the expression's start, a dereference at its `*`, the member load at its name:
  `cmp` at 8, `ldr [r3]` at 9 and the member load at 10 means `(*pControlEdit)`.
- A file-scope `static bool` that nothing writes is deleted by GlobalOpt but keeps its `DW_TAG_variable` (no location,
  no constant value: `bInputDialogActive` in `MobileMenu.cpp`), so a folded-away flag would show in the DWARF; an
  inline function returning a constant doesn't.
- `PostEffects` clamps (#956): without `peid()` the module-level InstCombine before the inliner folds the MIN's
  duplicate compare (52 fcmps to 40 in `Render`) and the SimplifyCFG after it makes 27 selects (9 with `peid()`);
  the calls are what keeps the MIN a branch until jump threading.

## Next

- #807, #847, #1106, #936, #956 stay open (see their issues' newest comments).
