# A constant the code never uses, first in a location list, is a dead initialiser

Family: 4.11

**Symptom:** the bytes match, but `tools/dwcmp.py --loclists` shows the original with a constant the code never reads
where ours has none: `=0 r11` or `=0xffffffff r0` against ours `r11` or `r0`, `const=0` against ours `-`, or a
`const=N` on a local nothing uses (`tools/locals.py`'s `= const N`). An unsigned 8-bit `255` is printed as
`18446744073709551615`.

**Try:** an initialiser at the declaration that the code overwrites before reading it, or never reads:
- `=K rX`: `result = -1` in `RxClusterGetAttributes` (the `else` that set it goes away), `state = 0` in
  `RpWorldPluginAttach`, `triggered = FALSE` in `RtAnimInterpolatorAddAnimTime`, `RwReal length = 0.0f;`, and
  `CWidgetRegionRhythmSelect::Update`'s `nBeatType = -1`. A constant first step is the same thing (`size = 20;
  size += ...;`, `fWidth = 0.25f; fWidth *= ...` in `FindWheelWidth`, `fRate = PED_SLOPE_RETURN_RATE; fRate =
  CMaths::Pow(fRate, ...)` in `CPed::CalculateNewVelocity`).
- `const=0` against `-`: a flag initialised and later assigned from a call (`bool b = false; ... b = Call();`), or a
  local that holds a tail call's result (`result = _rpOpenGLLightPluginAttach(); return result;` in
  `_rxWorldDevicePluginAttach`). Only the initialiser keeps a location.
- An unused `const=N`: `UInt8 CurrentType = 255;` in `CBrightLights::Render` and `CShinyTexts::Render` (the switches
  read the member themselves), `DrawMessages`' `fAlpha` (`=1f`), `CPointLights::RenderFogEffect`'s
  `decreaseFogTexBanding = 0`.

A constant range that starts in the middle of the function and runs to its end isn't an initialiser (that would
give a `DW_AT_const_value` or start at the entry). It's an assignment at that point: `SearchDist = 30.0f;` where
`GenerateEmergencyServicesCar`'s accident branch starts (`[0x1b0, end) = 30.0f`).

**Why:** a later value with no location of its own (a phi of the call's result, a value mem2reg drops) leaves only
the initialiser's `dbg.value`. So the constant is what the source wrote at the declaration, even where no
instruction holds it.

**Not always free:** `bool first = false;` in `RenderFontBuffer` and `float Width = 0.0f;` in `GetCharacterSize`
changed the code, `ProcessCommands1500To1599`'s `iDecisionMakerIndex = -1` cost 11 disagreeing rows, and
`SetEditableMaterialsCB`'s `index = -1` moved a row to line 0. Check bytes and rows (`tools/lines.py --cols`) for
each one.

Sources: `docs/journal/2026-11-29-2303-dwarf-rw-initialisers.md`, `2026-11-29-2210-dwarf-event-objects.md`,
`2026-11-29-2224-dwarf-control-1.md`, `2026-11-29-2156-dwarf-renderer-specialfx-shadows-streaming.md`,
`2026-11-29-2257-dwarf-rw-rq-native.md`, `2026-11-30-0011-dwarf-control-saveload-small-units.md`,
`2026-11-30-0038-dwarf-rw-rest-1.md`, `2026-11-29-2256-dwarf-widget-initialisers.md`,
`2026-11-29-2336-dwarf-vehicles-core.md`, `2026-11-30-0037-dwarf-pedsp-1.md`, `2026-11-30-0047-dwarf-animq-3.md`,
`2026-11-29-2217-dwarf-renderer-font-glass-realtimeshadow-plates.md`,
`2026-11-30-0010-dwarf-control-scripts-onsctime-curves-carai.md`, `2026-11-30-0051-dwarf-core-frontend-2.md`.
