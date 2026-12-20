# A clamp or `abs` with no inlined helper, where the macro changes the bytes

Family: 4.4

**Symptom:** `tools/dwcmp.py` reports `calls-extra: CMaths::Max` (or `Min`, `Abs`): the original has no inlined
helper there, so it used a macro or a libm call. But writing the `MAX`/`MIN`/`ABS` macro changes the bytes, or
makes the rows worse.

**Try:**
- **The macro with its operands the other way round.** `CRegisteredCorona::Update`'s fades are `MAX(0.0f, x)`, not
  `MAX(x, 0.0f)`: same bytes, and the rows went from 7 disagreeing instructions to 0.
- **A libm call where the value is computed once.** `MAX`/`ABS` evaluate their argument twice. Where the original
  calls the function in the argument once, it used `fabsf` (or `atan2f` and the like) directly:
  `CWidgetButtonHydraulics::Update`'s `fabsf(CTouchInterface::GetTouchDelta(nLastTouch).x)`, and `CAdjustableHUD`'s
  scale comparisons, whose argument holds `SCALE_*` macros that call `IsWideAspect()`. `fabsf` leaves no inline entry,
  as the original's DWARF has.
- **Leave it** when neither form keeps the bytes: `InteriorGroup_c::ArePathsLoaded`'s `MIN`/`MAX`, and one of
  `CRegisteredCorona::Update`'s two identical `CMaths::Max` statements, which the compiler merges.

Where the macro does keep the bytes, it is the answer (§4.11: an extra `CMaths::Min`/`Max`/`Abs` is a macro):
`CBouncingPanel::ProcessPanel`'s `MIN(..., MAX(...))`, `BreakObject.cpp`'s `SetBreakInfo`, `SetDrunkBlur`.

Sources: `docs/journal/2026-11-30-0026-dwarf-animq-1.md`, `2026-11-29-2256-dwarf-widget-initialisers.md`,
`2026-11-30-0051-dwarf-core-frontend-2.md`, `2026-11-29-2340-dwarf-renderer-effects-interiors.md`,
`2026-11-29-2354-dwarf-animation-effects-misc.md`, `2026-11-29-2339-dwarf-clumpload-door-lights.md`,
`2026-11-29-2210-dwarf-event-objects.md`, `2026-11-30-0047-dwarf-animq-3.md`.
