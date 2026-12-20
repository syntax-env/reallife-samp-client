# 2026-11-03: the weapon crosshairs explained (#1666)

**Done**

- Comments only. The units already read naturally.
  - `clearTargetTimer`'s states: -1 while a target is marked, a hide time during the 400 ms fade-out, and 0 once
    hidden.
  - Crosshair type 1 is the flight lock-on: a spinning marker closes in, and `m_bLockedOn` is set once it reaches
    the centre.
  - The default crosshair is three triangles, which spin and fly apart while fading out. In co-op, an off-screen
    target gets an arrow at the screen's edge instead.
  - The two-player in-car shooting crosshair has a lock-on box that shrinks and brightens on the nearest target.
  - That block dereferences `p2ndPed` before its NULL check. This is marked `// original bug:` and kept.
  - WeaponInfo.cpp: the TEC9 shares the micro uzi's skill stat.
- Checks: `make` is identical, and the format check passes.
