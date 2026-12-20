# 2026-11-03: ServiceAmbientGunFire's fog-horn fade window (#1387)

**Done**

- `CAEGlobalWeaponAudioEntity::ServiceAmbientGunFire`, cases 2 and 4: the empty `else if (pFogHorn) {}` after each
  expiry block is now `else if (pFogHorn && CTimer::GetTimeInMilliseconds() > LastTime +
  AE_FOG_HORN_FULL_VOLUME_LENGTH) {}`. The two `// FAKEMATCH` comments are gone.
- Checks: AEGlobalWeaponAudioEntity.o is 5/5 (3624 bytes), `make` is identical, and the format check passes.

**Learned**

- The line table says the `else` path is in the source. Its body left no code:
  - Case 2's expiry block has rows at 320 (the `if`), 322 (`if (pFogHorn)`, col 9, four tabs), 323 (`StopSound`,
    col 16) and 324 (`State = 3`, col 11). The next row is case 3's `if` at 336.
  - Case 4's block is 356-360, and case 5's first row is 373.
  - So 11 and 12 lines follow each block with no rows: a `}`, then an `else if (...)` with a body that compiled to
    nothing (commented out or dead), `break;` and the next `case`.
- `AE_FOG_HORN_FULL_VOLUME_LENGTH` (3000) and `AE_FOG_HORN_VOLUME_DEC` (0.1) are declared and never used. A fade
  window after full volume is what they describe, so the test uses the first. What the body did isn't known: any
  code there would have left rows.
- Without the `else` path the function no longer matches (4/5), as the issue says.
- The unit's own rows are file index 1 in the line table (`llvm-dwarfdump --debug-line`, fourth column). Grouping
  them by line shows which lines have no code at all.
