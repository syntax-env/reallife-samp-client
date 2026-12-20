# 2026-11-02: FAKEMATCH cleanup, batch G2 (radar, weather, streaming, save/load overlays)

## Done

- **#1031, `Radar.cpp`:** the five matching functions whose locals and inlined calls differed from the DWARF now
  agree with it (`tools/dwcmp.py` reports none of them), all still matching:
  - `CalculateCachedSinCos`: `CVector OriginalFrontVect` and `float OriginalHeadingAngle = 0.0f` at the top (no
    `pTarget`/`fHeading`); the heading goes to `OriginalHeadingAngle`, `Sin`/`Cos` read it, and
    `gTransformHeading = OriginalHeadingAngle;` comes last (lines 2052-2055: the heading store is after the sine
    and cosine in the original's code too). `OriginalHeadingAngle` keeps its `const 0` in our DWARF.
  - `DrawMap`: one `float speed;` at the top of the player-vehicle block, and `CVector2D::ConvertTo2D(...)` around
    every `FindPlayerCentreOfWorldForMap` (column 45 at line 439, 47 in the switch's cases).
  - `SetRadarMarkerState`: a switch on the blip type assigning `pVehicle`, `pPed`, `pObj` from the pools' `GetAt`
    and nothing else; it still compiles to a bare `bx lr` and the DWARF matches (the uses are gone in the original).
  - `DrawCoordBlip`: the friend/enemy colour is `HudColour.GetIntColour(... == FRIEND ? 14 : 0)`, not a second
    inlined `GetRadarTraceColour(7, ...)`.
  - `InitFrontEndMap`: `vec2DRadarOrigin.x = vec2DRadarOrigin.y = 0.0f;` (line 478's columns 21 and 42).
- **#809, `CPools::SaveVehiclePool`:** the DWARF's declaration order (`PassengerFound` before `PassengerNumber`)
  matches with the passenger search written `while (PassengerNumber < 8 && !PassengerFound)`, which also puts the
  exit test on the `while` keyword's column as the original's line table does (1246:4). Both `IndexNo` locals are
  initialised to -1 at their declarations, which gives the original's location lists. FAKEMATCH removed.
- **#810, `CTask::CreateTask`:** FAKEMATCH marker dropped; the comment gives the evidence. The line table lists the
  enum one value per line (100-110 on 4661-4671, 208-218 on 4681-4691), so the unhandled values are commented-out
  lines with at least one live empty label. `tools/emptycases.py -k 1` (linux clang): one empty label matches before
  any of the first 19 cases (up to `TASK_SIMPLE_DEAD`) and nowhere after; 0 is the first such line.
- **#1142, `CFileLoader::LoadScene`:** a `default: break;` label in the switch replaces the dead `pEntity = NULL;`
  after it, with the same code and DWARF. Like the dead statement, the label leaves no code, so it isn't confirmed,
  but it needs no statement the DWARF can't support. `docs/decompiling.md` §4.5's row updated.
- **#1105, `CStreaming::RequestModelStream`:** the dead hard-drive block matches at every place tried (before the
  outer `if`, before or after the loop, the top, middle or end of the loop body) with the same code and DWARF, so
  the issue's own criterion ("confirm no shape can be told apart") is met: the marker is now an "Unconfirmed"
  comment with the evidence for the code's existence (the three `const 0` locals and `aIndex`, and the phi order).
- **#1087, `CWeather::Update`:** not solved; the assume stays. Fixed alongside: `bFadeIn = false; bFadeOut = true;`
  before `fFadeSpeed = ...` in the building branch gives `bFadeOut`'s original location list (`=0 =1`). Findings
  posted on the issue.

## Learned

- **`if (` against `if(` makes `if` conditions useless as depth markers** (already in §4.11). A first reading of
  `LoadScene`'s columns put its switch one tab deeper than its block, and `if (pLine != NULL) { switch ... }` matched
  (with the switch's range check on its own line); with the `if(` style that function uses, the switch is at its
  block's depth after all, so that guess was dropped. Check with keyword, assignment or call columns first.
- In `CWeather::Update` a single-term `if` condition's compare takes the condition's start column, while both orders
  of `||` give the remaining operand's compare the `||`'s column: the original's 648:7 points to a single-term
  `if (hCurrent >= hEnd)`.
- `SinkThenElseCodeToEnd` (r15c's `SimplifyCFG.cpp:1683`) accepts one conditional predecessor of the join at most:
  a second one, or a terminator that isn't a `br`/`switch`, stops the sinking. That's one of the few permanent
  blockers for #1087's store sinking, besides a store that differs (alignment, volatile).
- `tools/emptycases.py` takes `--cflags` for a scratch copy outside `src/` (`-Isrc -Isrc/Code/SaveLoad`), and runs
  with `GTASA_CLANG=linux` in about a minute for `savegame_overlay.cpp`'s 119 placements at `-j 8`.

## Decided

- #810 and #1105 lose their FAKEMATCH markers because nothing in the binary can tell the candidate shapes apart and
  the DWARF or line table supports the construct's existence (an empty label in an enum-ordered list; dead code
  writing the three const-0 locals). The maintainer may prefer to keep them marked; both comments say what's
  unconfirmed.

## Next

- #1087: look for a source shape with a single-term `if (hCurrent >= hEnd)` at 648 that still sends the building
  path to the fade-out arm, or one that gives the join a second conditional predecessor.
- `Radar.cpp` still has `--loclists`/`--scopes` hints in other functions (`SetMapCentreToPlayerCoords`'s block,
  `RemoveMapSection`'s `tex`, `DrawBlips`' `isContact`, the `pWidgetRadar` blocks); not part of #1031.
