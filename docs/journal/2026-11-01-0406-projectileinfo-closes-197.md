# 2026-11-01: ProjectileInfo.cpp matches and moves to src/ (closes #197)

## Done

- `CProjectileInfo::AddProjectile` matches (2384 bytes; it was 2348 with the owner and `ProjType` in each other's
  registers). ProjectileInfo.cpp builds from `src/`, the last unit of chunk #197. Three changes, each from the line
  table or the DWARF:
  - the player-camera branch writes the matrix two assignments per line (line 311's columns 12 and 60:
    `mat.xy = ...Front.x;  mat.xz = ...Up.x;`, then y on 312 and z on 313), not all of Front then all of Up;
  - the owner's no-collision fix-up is a `switch (pEntProjOwner->GetType())` with a copy of the body per case,
    `ENTITY_TYPE_OBJECT` first: a single inlined `GetType`, all compares on line 560 (the `switch`'s column) and the
    bodies merged into line 0; the `||` chain became a range check;
  - `fTransY = fTransZ = 0` in the GRENADE case (unused): their location lists start at that case's first
    instruction and the DWARF lists them after Elasticity. No code change.

## Learned

- The register swap was not an allocator tie: `-debug-only=regalloc` showed both values split many times; the
  instruction order of one branch decided it. Columns far apart on one line (`311:12`, `311:60`) mean two statements
  on that line (`docs/symptoms/two-assignments-per-line-from-columns.md`).
- A small switch tests last the case whose block follows the switch block, i.e. the first case written
  (`lowerWorkItem`'s fall-through swap; `docs/symptoms/switch-first-case-block-is-tested-last.md`).
- Unexplained, harmless: the original attributes `&mat.GetForward()` (pFireDirn branch, line 328 column 23) to the
  caller's line, ours to the inlined `GetForward` (`tools/dwcmp.py` lists it as an extra inlined call); lines 328-330
  all have their `=` at column 27.
