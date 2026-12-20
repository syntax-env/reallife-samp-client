# An `if` condition's declaration has its own block, a `while`'s doesn't

Family: 4.11

**Symptom:** `tools/dwcmp.py --scopes` shows the original with a lexical block that holds a single pointer (a widget,
a sprite, a vehicle, a `strrchr` result) and starts at the call that sets it, often running to the end of the
function. Ours declares the pointer at the enclosing scope and tests it on the next line, so the block is `missing`.

**Try:** declare it in the condition: `if (CWidget *pListText = CTouchInterface::GetWidget(...))` (the cheat menus in
`cheat.cpp`), `if (CVehicle *pVeh = FindPlayerVehicle(-1, false))` in both hydraulics buttons, `if (CSprite2d *pSprite
= CHID::GetHelpSprite(...))` (`MobileMenu.cpp`), `if (char *pszTitle = strrchr(...))` in `CSprite2d::SetTexture`,
`CWidgetWager::Draw`'s five roulette widgets, `CHud::DrawHelpText`, `CRadar::DrawRadarMap`'s `pWidgetRadar`.

**Why:** clang 5 emits a lexical block for an `if` statement's condition variable. A block that only holds other
blocks is dropped from the DWARF (its children are hoisted), so a block that seems to hold nothing but the pointer
is this form. A `while (T *p = ...)` gets no block. A pointer that the original keeps in a loop's block is `while
(true) { p = ...; if (p == NULL) break; ... }` (found in the `script4`/`script5`/`script11` pass). Where the original's block is
declared on a header's line (`RenderCredits`' skip widget at `TouchInterface.h:524`), the condition came from a
macro whose name the DWARF doesn't give.

Sources: `docs/journal/2026-11-29-2220-dwarf-camera-hid-radar-physical-pools.md`,
`2026-11-29-2241-dwarf-core-frontend-small-units.md`, `2026-11-29-2256-dwarf-widget-early-returns.md`,
`2026-11-29-2256-dwarf-widget-initialisers.md`, `2026-11-29-2340-dwarf-renderer-effects-interiors.md`,
`2026-11-29-2358-dwarf-control-tag-record-cheat-gangwars-roadblocks-lights.md`,
`2026-11-29-2341-dwarf-control-scripts-entryexits-shopping.md`, `2026-11-30-0024-dwarf-core-frontend-1.md`,
`2026-11-30-0047-dwarf-animq-3.md`.
