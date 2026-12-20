# 2026-10-30: Radar DrawEntityBlip, logic fixes and structure (#59)

A closer pass on `wip/Code/FrontEnd/Radar.cpp` (67/70). The count is unchanged, but `DrawEntityBlip` had two logic
slips, fixed here, and is closer (4232 to 4228 bytes against 4240, 84% to 86% of the instructions aligned).

## Done

- **Logic:** the runway sprite's angle on the map is `dir * PI / 180.0f`, with `dir` the airstrip's `dir` at
  location 1 and `dir - 90.0f` elsewhere (the draft had a constant -90). Off the map it's
  `(dir - 90.0f) * -PI / 180.0f - gTransformHeading` (the draft had `-90.0f - dir`, which mirrors the angle). Both
  come from the original's `vadd` with -90.0 and its `vmoveq` on `airstrip_location == 1` (lines 1323-1331).
- The BLIPTYPE_CHAR case assigns `pEntity` in an `else` of `if (bInVehicle)` inside `if (pPed)`. The tail is
  `if (!bDrawSpriteBlip) { if (!nBlipSprite) {...} } else if (nBlipSprite) {...}`, which follows the line table
  (1289, 1291, then 1390-1394 last). The searchlight radius is `Radius * (Width() / m_radarRange) * 0.6f`.

## Left

The first comment of the draft says what's left in `DrawEntityBlip` (a register choice at line 1135, the runway-light
test at line 1309), `DrawBlips` and `DrawRotatingRadarSprite`. #59 stays open.
