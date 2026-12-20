# 2026-11-04: FAKEMATCH cleanup round 4: AEVehicleAudioEntity, PostEffects, VisibilityPlugins, font, fxLoad

Issues #731, #956, #1713, #865, #372. `make` and `make ARCH=arm64` identical before and after; FAKEMATCH comments
62 to 61.

## Done

- **#1713 `CVisibilityPlugins::FrustumSphereCB`: solved.** The copy is four scalar member copies, radius first:
  `sphere.radius = pModel->GetColModel().GetBoundRadius();` then `sphere.center.x = (pModel->GetColModel().
  GetBoundOffset()).x;` and y, z. Matches armv7 (92 bytes) and arm64 (108) without `aligned(16)` or the invented
  pointer, and `dwcmp --inlined --loclists --scopes --frame --types` finds nothing. The evidence: the vector store and
  load take the first scalar copy's DebugLoc, and 1576:18 is `sphere.center.x`'s `=`; GetColModel's surviving
  inlined copy is at 1575 and GetBoundOffset's at 1576, so the radius copy (GetBoundRadius leaves no code) is on the
  line before; the load's column 61 needs two more characters than the plain `...GetBoundOffset().x` (59), which the
  parentheses give, as in the same function's `return (RwCameraFrustumTestSphere(ms_pCamera, &sphere) !=
  rwSPHEREOUTSIDE);` (its call at 1582:10 and `!=` at 1582:57 need that parenthesis too; now in the source).
- **#731 `DummySlot` local: mechanism found, spelling still open.** A dead read of `m_DummySlot` before the call
  (`(void)(m_DummySlot != -1);`) gives the original's IR (the slot read first) on both builds with no extra local in
  the DWARF: EarlyCSE meets the read first and reuses its load for the call's argument, then deletes the compare. The
  load takes the call's row, so the line table doesn't object. It replaces the DWARF-contradicted local in both
  functions; still FAKEMATCH, since what the read was isn't known.
- **#865 `CFont::PrintChar`:** not solved. New: the DWARF puts `CharacterIsSpace`, `Texx`, `Texy` and `Width` in a
  lexical block, and the line table agrees (915's `||` at column 22 and 953's AddToBuffer at column 4 are one tab
  deeper than the source had them); the source now has that block (no code change, `dwcmp --scopes` clean). The
  `static int ShowLog` the DWARF has at 929 doesn't help: an `if (ShowLog)` block folds before JumpThreading
  (GlobalOpt) and changes nothing. The original keeps the height term in `s22` from before GetJIndex (`vadd s2, s22,
  s16` = `y + h`), so an early height computation is what the original did; how, without a local, is open.
- **#956 PostEffects `peid()`:** not solved. All eight operand orders of `MAX(MIN())`/`MIN(MAX())` and three
  nested-ternary clamps miss on both builds; `peid()` around the MIN instead of `x` misses. The macro is now spelled
  `MAX(MIN(peid(x), hi), lo)` (the same code as the old expanded form).
- **#372 `LoadFxProject`:** not solved. The stores are at lines 61-67, 35 lines after `strlen` (26), and the shared
  base `add r0, r5` is the `x` store's `txdFilename[len]` (65:2). Splitting the IR block before the stores changes
  nothing.

## Learned

- A dead read just before a call reorders the call's argument loads (`docs/symptoms/dead-read-before-a-call-orders-
  its-argument-loads.md`).
- A vectorised copy's line-table columns are its first scalar copy's, and the copies whose accessors joined the vector
  load leave no inlined-subroutine entries (`docs/symptoms/vectorised-copy-columns-name-the-first-scalar-copy.md`).
- The coordinator noted the shared original was overwritten 12:12-12:20 UTC; this session's results were rerun after
  the restore (caches are keyed by size and mtime).

## Next

- #731: what dead read the original had (an assert macro that evaluates its condition in release?). Other files with
  an unexplained dead read (`carctrl.cpp`'s `(void)(LanesToChooseFrom - 1)`) may share the macro.
- #865: an early height expression without a local (the free lines 934-936).
- #956, #372: as in their `Released.` comments.
