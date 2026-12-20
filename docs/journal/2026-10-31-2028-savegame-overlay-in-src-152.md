# 2026-10-31: savegame_overlay.cpp builds from src/ (#152)

**Done:** `Code/SaveLoad/savegame_overlay.cpp` moved from `wip/` to `src/`; `make` is identical. Stacked on #973,
which made its `CTaskComplexSeekEntity<T>::ControlSubTask` copies match.
- `ShowSaveLog` was `const bool ShowSaveLog = false;`: internal linkage, unused, so never emitted. The original
  exports it (`R`, `DW_AT_external`, savegame_overlay.cpp:114). `GenericGameStorage.h` now declares it `extern`.
  That was the whole link difference.
- `CTaskComplexUseClosestFreeScriptedAttractorRun`/`Sprint` (`TaskBasic.h`) get their inline destructors, `Clone`,
  `GetTaskType` and `Serialize` (all weak in the original, linked from `EventHandler`): the original's
  savegame_overlay CU has concrete (address-0, discarded) DIEs for both `Serialize`s, each inlining `AddDataFence`.
  With them, our object emits exactly the original CU's 426 concrete subprograms and its 150 inlined `AddDataFence`
  copies. The `EventHandler` draft's 8 copies match.

**Learned:** the earlier reading of this unit's failure (#973's journal: "13 `::Serialize` COMDAT copies inline
`AddDataFence` where the original's call it, and some win the link") was wrong. Comparing `nm -S` of both libraries
showed every function the same size and one symbol missing (`ShowSaveLog`): the shorter `.dynsym`/`.dynstr` moved
`.text` 0x20 earlier and its alignment padding made it 0x50 longer. The original's discarded `Serialize` copies in this
CU did inline `AddDataFence` (44 inlined ranges at address 0 in its DWARF). funcdiff reports them (and other units'
discarded copies: `TaskCollisionResponse`, `TaskPartner`, `TaskEmergencyServices`, `TaskCar`) as differing because
it compares every copy with the linked one, which comes from another unit: expected, not a mismatch. No
`-debug-only=inline` trace was needed. Symptom file: `docs/symptoms/unused-const-global-dropped-shifts-every-section.md`.

**Decided:** no FAKEMATCH added. The two existing ones stay (#809, #810), now referenced in the source.

**Next:** chunk #152 is done. The `EventHandler` draft (#116) gains the attractor tasks' copies.
