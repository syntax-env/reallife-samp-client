# 2026-11-30: #2815 cleanup: ABA_FLAG_* where the DWARF has them, the sector grid in Renderer

**Done** (the cross-directory part of #2815):

- The seven units that still spelled `CAnimBlendAssociation`'s flag bits with our `ASSOC_*` macros now use the
  DWARF's `ABA_FLAG_*` (the anonymous enum, AnimBlendAssociation.h:49): PedFight, PedIntelligence,
  TaskCarAccessories, TaskCollisionResponse, TaskPolice and TaskSecondary had the enum only in the original's
  compile unit (`tools/cuenums.py`: it goes from "only in the original" to shared in each); TaskAnims already had
  it from its other uses. No `.cpp` uses the `ASSOC_*` macros now; they stay in the header (not renamed), with
  its comment updated.
- World.h's sector names in Renderer's Shadows.cpp and glass.cpp (the Renderer agent's directory, free now).

**Checks:** `make` and `make ARCH=arm64` identical; `tools/cuenums.py --brief` over the changed objects shows no
"only in ours"; `tools/format.sh --check` clean.
