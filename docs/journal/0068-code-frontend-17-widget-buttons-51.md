# 2026-10-20: Code/FrontEnd, 17 widget buttons (#51)

**Done**

- 17 of the chunk's 24 units build from `src/`: the `WidgetButton*` classes AutoHydraulics, BasketballShoot, Drop,
  HelpText, Horn, MissionCancel, MissionStart, Rocket, School, SkipCutscene, Sprint, SwapWeapons, Swim, Targeting,
  VCShoot (its file name has a space), VehicleShoot and Zoom.
  - Each unit also emits the weak copies of `CWidget`'s inline virtuals and of its own inline destructor and
    `GetName`; all of them match.
- `wip/Code/FrontEnd/WidgetButtonAttack.cpp` has 20 of 22 functions (see Learned).
- Left: `Widget`, `WidgetButton`, `WidgetButtonAnimated`, `WidgetButtonAnimatedArcade`, `WidgetButtonEnterCar` and
  `WidgetButtonHydraulics`.
- Headers:
  - `Widget.h` and `WidgetButton.h` are complete: layouts, all 35 vtable slots and the inline virtual bodies from
    the original's copies. `tools/vtables.py` matches all 20 vtables.
  - `TouchInterface.h` has both widget enums, the statics and `GetWidget`.
  - Also: `CSprite2d`'s destructor, `CStats::GetStatValue`, and `CRect::Width`/`Height` with the original's `Abs`.

**Learned**

- An inline virtual defined in a class header is emitted as a weak copy in every unit that emits a vtable
  using it. The header's bodies must be exact: every widget unit compares them.
- `== true` on a `bool`-returning call gives `cmp r0, #1` (the original's form in these units). A plain `if (f())`
  tests against 0.
- A clamp `n > 0 ? (n < 255 ? n : 255) : 0` gives `cmp #1; blt` and lets a constant arm skip the clamp; other
  spellings don't.
- Unresolved (`WidgetButtonAttack`): a 47-case switch returning string literals. The original compiles it to a
  `tbb` jump table, both standalone and inlined; ours always becomes a `switch.table` lookup table of pointers.

**Next**

- `WidgetButton`, `Widget` and the remaining buttons (#51).
