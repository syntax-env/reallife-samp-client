# PC forms, wave 25: HUD, pickups, world, radar, garages, entity, clouds

## Done

Issues #2610, #2611, #2612, #2613, #2614, #2617 and #2618 (forms the PC 1.0 build matches with, checked against
Android's binary). Every form went in: both builds stay byte-identical, the DWARF is unchanged or better, and the
rows' columns now line up with the original's (ours are the original's plus 3 per indent level, 4 spaces against a
tab).

- `CHud::DrawFadeState`: the clamp as two `if`s. The DWARF gets better: `alpha`'s location list (`=255 d0 =0 d0`)
  and `state`'s and `timer`'s now have the original's shapes (dwcmp's `loc!` lines for them are gone).
- `CPickups::DoCollectableEffects`/`DoMineEffects`: `Brightness = 0.5f + 0.5f * CMaths::Sin(...)`.
- `CWorld::TriggerExplosionSectorList`: the vehicle clamp's `(fEffectRadius - fDistance) * 2.0f / fEffectRadius`:
  the `-`, `*` and `/` rows are 13 and 7 columns apart, as in the original.
- `CRadar::SetEntityBlip`: the colour as an if/else (PC's `BLIPTYPE_CHAR` first), `nCoordBlipAppearance` stored
  after `nBlipSprite` (its row now matches the original's).
- `CGarage::Update`: `(State == GSTATE_OPENING && Openness > 0.4f) || State == GSTATE_OPEN`, all five rows in place.
- `CEntity::LivesInThisNonOverlapSector`: a macro, `SECTOR_FROM_COORD(f)` (name ours, unconfirmed), for the two
  midpoints, and for `nLeft`/`nBottom`/`nRight`/`nTop` too. Their rows (`rect`'s loads) are at the start of the
  right-hand side in the original, where a plain `rect.left` puts them at the member name. All six lines' rows now
  match. The return is `(x == nMiddleX) && (y == nMiddleY)`.
- `CClouds::Update`: PC's three lines; every row matches.

## Learned

- A merged `a == X || a == Y` (range check `subs`/`cmp`) takes the `||`'s column in an `if`. In a ternary
  assignment it takes the statement's `=`. In `SetEntityBlip` the original's row is at 2181:35, 3 columns right
  of where either form puts it with two tabs (32). So the exact text there (spacing, brackets, CHAR or CAR first)
  is **unconfirmed**. The `while` above it has an unexplained extra column too (2171:31, `bTrackingBlip` at 30).
- `LivesInThisNonOverlapSector`'s return rows are 2 columns right of `\treturn (x == nMiddleX) && ...`. The gaps
  between them fit that order, so something 2 characters wide comes before it (unconfirmed).
- In the original, the pickups' Sin argument rows are 1 column further right than this text puts them. The
  `(u_native)` cast's 10 characters fit the rest of the line.
- Loads of a struct member (`rect.left`) take the member name's column. A row at the start of the expression
  means a macro (or a call) wraps it.

## Decided

- `SECTOR_FROM_COORD` is defined in `Entity.cpp` above its only user. The other files that write
  `CMaths::Floor(x / 50.0f + 60.0f)` out (carctrl, pedpath, Collision) weren't checked: they're outside these issues.

## Next

- Check whether carctrl's, pedpath's and Collision's sector computations go through the same macro (rows at the
  start of each `Floor` argument's expression).
