# 2026-10-30: WidgetPlayerInfo from source, chunk #53 done

**Done**
- `Code/FrontEnd/WidgetPlayerInfo.cpp` matches (35 of 35 functions) and moved from `wip/` to `src/`; `make` stays
  identical. It was #53's last unit.
- `Draw` needed two changes:
  - The swipe-colour condition tests `!m_bDontAllowWeaponChange` before `!m_bInVehicleDontAllowWeaponChange`
    (both after `!m_bFreeAiming`). That kept the two bitfield tests of the flags halfword apart, and the camera-mode
    switch and the weapon-slot loop's tail went back into place with them. The line table agrees: the second bit's
    test sits at column 152 of line 140, about where the `&&` after `m_bDontAllowWeaponChange` falls.
  - `CRect::Width`/`Height` (`src/Code/Maths/Rect.h`) use `fabsf` instead of `CMaths::Abs`. The original's line table
    puts their `vabs` at `rect.h:44` and the unit's DWARF has no inlined `CMaths::Abs`; ours left the inner inline's
    `DBG_VALUE` between a `cmp r0, #0` and its `beq` (`if (CWorld::Players[1].pPed)`), so no `cbz`. The whole build
    stays identical with the header change.

**Learned**
- The IR experiment settled the condition: replacing our merged `and i16 %x, 2056` test with a test of bit 3 and a
  block ending in `or i1` (bit 11's compare, the `bool`'s compare) and compiling that back with `tools/cc.sh --c`
  gave the original's code. An `or i1` of two compares comes from SimplifyCFG folding a cheap test into the block
  before it, so the term with a load had to come between the bits. New symptom:
  `docs/symptoms/bitfield-tests-merged-across-and-chain.md`; the `CRect` case extends
  `docs/symptoms/nested-inline-getter-blocks-cbz.md`.
- A `cmp`/`beq` where the original has `cbz` that survives every source change near it: print the MIR before
  `arm-cp-islands` (`-mllvm -print-before=arm-cp-islands -mllvm -filter-print-funcs=...`) and look for a
  `DBG_VALUE` between the two.

**Next**
- Chunk #53 is complete.
