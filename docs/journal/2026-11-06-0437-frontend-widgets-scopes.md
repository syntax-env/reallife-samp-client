# 2026-11-06: FrontEnd widgets and Radar closing pass; `dwcmp --scopes` finds source shapes for free

**Done.** Closing intent passes for Radar.cpp (#1527) and FrontEnd 10/17 (#1521) in #2296, and FrontEnd 11/17
(#1522, the WidgetRegion units). Every unit now lists the original CU's enums (`tools/cuenums.py`) and is clean
under `tools/dwcmp.py -a --types --inlined --scopes`.

**Learned.**
- `dwcmp --scopes` turns up control-flow shapes that cost no bytes, and the fix is mechanical:
  - a local in a block of its own with a few bytes of range at the declaration's line
    (`{54 +0x10..+0x1a}: pVeh`) is a declaration in an `if`'s condition: `if (CVehicle *pVeh = ...)`;
  - locals the original has at function depth that ours has inside an `if` are an early return
    (`if (!a || !b) return;`) where we wrapped the body (CWidgetRegionResponse::Update; the line table's
    column 2 for the following statements agrees);
  - locals the original has in a block that runs to the function's end, where ours follow an `else return;`,
    are the rest of the function wrapped in `if (flag) { ... }` (CWidgetRegionRhythmSelect::Update).
  All three compiled to the same bytes on armv7 and arm64.
- `calls-extra: CWeapon::GetWeaponType` and the like: the original reads the member directly at that site
  (`m_eWeaponType`); `calls-extra: CMaths::Min/Abs` is the `MIN`/`ABS` macro; an inlined `CMaths::Min`'s
  `v1`/`v2` location lists swapped (one `=const`) is the arguments the other way round. Each changed no bytes.

**Next.** #1515 (MobileMenu.cpp: the list in its last `Released.` comment) and #1528 (MenuSystem.cpp's read; its
naming issue #384 is closed, so the unit is free) remain in this area.
