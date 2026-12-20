# Locals at function scope after a test mean an early return, a block over the body an `if`

Family: 4.11

**Symptom:** `tools/dwcmp.py --scopes` reports `scope!` for locals the original has at depth 0 (function) and ours
at depth 1, inside an `if (x) { ... }` that wraps the rest of the function, or the reverse: the original has one
lexical block over the whole body (or over everything after a test) where ours has the locals at function scope. The
bytes match either way.

**Try:**
- **Function scope after a test:** the original returns early on the opposite test and declares the rest at the
  function's level: `if (pThreatPed == NULL) { return NULL; }` in four `CGroupEventHandler::Compute*Response`
  functions, `if (m_Color.alpha == 0) return;` in four widget `Draw`s (`WidgetWager.cpp`), `if (!m_Color.alpha)
  return;` in `CWidgetSlider::Draw`, `BreakableStreamRead`, `CAEMP3Decoder::SetCursor`, `CTimer::Resume`. In a loop
  the same thing is a `continue`: `if (GetRwObject() == NULL) { continue; }` in the three `CPedGroupPlacer::
  Place*Group` loops, `CPed::PreRenderAfterTest`'s splash loop, `CTaskComplexProstituteSolicit::ControlSubTask`'s nearby-ped
  loop.
- **One block over the body:** `if (flag) { ... } return x;`, not an early return on `!flag`:
  `_rpGeometryNativeSize`/`Write`, `RQ_Command_rqTargetScissor`, `CWanted::SetPursuitCop`'s `if
  (CanCopJoinPursuit(pCopPed) == true) { ... }`, `CAEMP3BankLoader::Initialise`, `ReferenceAnims`/`DereferenceAnims`'
  `if (!m_animsReferenced) { ... }`.
- **A block from the first statement after an early return to the end:** an `if (...) { ...; return; } else { rest
  }` (`CRestart::FindClosest*RestartPoint`).

Read the columns before choosing: an early return's `!` and operands sit where `if (!x) return;` puts them
(`CWidgetSlider::Draw`, `CPostEffects::InfraredVisionStoreAndSetLightsForHeatObjects`' `if (!m_bInfraredVision ||
m_bInCutscene) return;`), and the line gaps between the test and the first declaration must leave room for the
`return`. In the widget `Draw`s the early return also gave the return path's epilogue rows (`WidgetWager.cpp:228` and
a line-0 row) as in the original.

**Not always free:** re-indenting a block makes clang-format wrap lines elsewhere, which moves rows (wrap them back
with `// clang-format off` around that statement, as in `Process_1rstPersonPedOnPC`). `LoadZoneVehicle`'s locals are
at function scope, but its `if` is a positive test at one column in every inlined copy, and the early return cost
rows, so it stayed. `CTaskComplex*::Serialize`'s `slot` is the same symptom in a header
(`serialize-slot-at-function-scope-is-an-early-return.md`).

Sources: `docs/journal/2026-11-29-2004-dwarf-population-pedgroup-messages.md`,
`2026-11-29-2218-dwarf-oswrapper-rw-locals.md`, `2026-11-29-2256-dwarf-widget-early-returns.md`,
`2026-11-29-2257-dwarf-rw-rq-native.md`, `2026-11-30-0051-dwarf-core-frontend-2.md`,
`2026-11-30-0011-dwarf-control-saveload-small-units.md`, `2026-11-29-2218-dwarf-audio-loaders.md`,
`2026-11-29-2340-dwarf-renderer-effects-interiors.md`, `2026-11-29-2326-dwarf-renderer-animation-1.md`,
`2026-11-30-0037-dwarf-pedsp-1.md`, `2026-11-29-2241-dwarf-task-allocator-gangs-player-seek.md`,
`2026-11-29-2210-dwarf-event-objects.md`, `2026-11-29-2256-dwarf-core-pedmodelinfo.md`,
`2026-11-29-2220-dwarf-camera-hid-radar-physical-pools.md`,
`2026-11-29-2156-dwarf-renderer-specialfx-shadows-streaming.md`.
