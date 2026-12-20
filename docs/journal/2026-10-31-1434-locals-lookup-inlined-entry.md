# 2026-10-31: locals.py and dwcmp.py find functions that start with an inlined call

**Done:** `tools/locals.py`'s `Dwarf.lookup` (which `tools/dwcmp.py` uses) now finds the subprogram for 550
functions it reported as "no DWARF", e.g. `CStreaming::GetModelCDName`, `CStreaming::SetSpecialCharIsDeletable`,
`CWaterLevel::SyncWater`, `CWaterLevel::FindNearestWaterAndItsFlow`, `CPed::GetBikeRidingSkill`,
`CalculateColPointInsideBox`.

**Learned:**

- **The DIEs were fine; the lookup wasn't.** These functions' concrete DIEs are ordinary (`DW_AT_low_pc` at the
  symbol's address, the name through `DW_AT_abstract_origin` or `DW_AT_specification`, real locals).
  `llvm-dwarfdump --lookup=ADDR` prints the innermost subprogram *or inlined call* covering the address, and the
  first instruction of each of these functions comes from an inlined call, so it printed only a
  `DW_TAG_inlined_subroutine` and the tool, which looked for a `DW_TAG_subprogram` in that output, gave up.
- The lookup now parses the compile unit (as before) and takes its subprogram whose `DW_AT_low_pc` (or a
  `DW_AT_ranges` start) is the symbol's address, falling back to the subprogram enclosing whatever DIE
  `--lookup` printed (never needed over the whole library).
- **Measured over every sized FUNC symbol of the original (17,201 addresses):** "no DWARF" went from 563 to 13 (10
  libgcc assembly routines such as `__aeabi_dcmpeq` whose compile unit has no subprogram, 3 with no compile unit).
  The 16,638 functions found before resolve to the same DIE. `dwcmp.py -a` over the streaming, WaterLevel and
  clouds objects and `locals.py` on 20 functions that already worked print the same as before (the only lines
  that changed were the "no DWARF" ones).
- `tools/lines.py` uses `--lookup` only for the compile unit's line table, which it always prints: not affected.
  `defsites.py`, `dwarf2h.py`, `inline_code.py`, `inline_users.py` and `report.py` read the whole dump by tag and
  name, not through this lookup: not affected.
- Two symptom files said `locals.py` may print "no DWARF" for such functions; they now just point at it.
