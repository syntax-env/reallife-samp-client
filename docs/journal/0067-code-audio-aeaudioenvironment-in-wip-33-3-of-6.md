# 2026-10-20: Code/Audio AEAudioEnvironment in wip (#33, 3 of 6)

**Done**

- `wip/Code/Audio/AEAudioEnvironment.cpp` has the whole unit: 6 functions, 3 matching, and both data tables. The
  1,280-float path-loss table and the reverb map were generated from the original's bytes. The file's header
  lists what is left.
- New headers: `AEAudioEnvironment.h` (complete) and a partial `audiozones.h`.

**Learned**

- A `switch` on an `Int16` field loads it sign-extended (`ldrsh`); `if (mode == 7 || ...)` on a copied `Int16`
  local loads it zero-extended (`ldrh`).
- Unresolved: a clamp of a `phi` value that the original keeps as three selects with no `vmin`/`vmax`. Every
  spelling tried folds into `vmax`/`vmin` here (`wip` header).

**Next**

- `Code/FrontEnd` (8/17) (#51): `Widget` and the 23 button classes.
