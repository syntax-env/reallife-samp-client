# 2026-11-29: DWARF pass over Peds (attractors, geometry, types, task records, debug), Weapon and two audio entities

**Done.** Debug info of `PedAttractor.cpp`, `PedGeometryAnalyser.cpp`, `PedType.cpp`, `PedTaskRecord.cpp`,
`PedDebugVisualiser.cpp`, `Weapons/Weapon.cpp`, `Audio/AEVehicleAudioEntity.cpp` and
`Audio/AEPedSpeechAudioEntity.cpp` brought closer to the original's, bytes unchanged: loop counters declared where
the original declares them (function scope or the enclosing block), `const` dropped or added to match
(`iNoOfHitPoints`, `vVecToTarget`, `const CPed *p`, `const CAcquaintance &a`), `int32` against `int` typedefs, the
locals the original names (`CAcquaintance &a`, `pRecord`, `moveState`, `pool`/`pPed`/`k`, `vPos`, `v1`, `N` in
`GetTailOfQueue`'s else block), early returns where the original's locals sit at function scope after the test
(`DoFixedMachineGuns`), and declaration orders by line (the `GetVolumeFor*`/`GetFrequencyFor*` statics come after
the locals).

**Learned.** On one line, the DWARF lists register locals in the order of their first `DBG_VALUE` in the code, not
in the source's order, so `dwcmp`'s `order:` for locals on one line can't be fixed by reordering that line; on
separate lines, the declaration lines decide. (**Corrected 2026-11-30:** separate lines don't change the rule; the
listing follows each local's first value there too, and the declaration lines only decide when each local is first
assigned at its declaration: `docs/symptoms/locals-are-listed-in-the-order-of-their-first-value.md`.) Declaring locals on one line that the original has on one line
(`float ForwardX, ForwardY, Length;` in `FireFixedMachineGuns`) clears it. Swapping two address-taken locals
(`BankID`/`SoundID`) or two loop counters' declarations can move stack slots or registers: check bytes after every
reorder.

**Next.** What's left is mostly location lists (constants the original keeps or drops, flags with no location) and
one-line orders that follow the code.
