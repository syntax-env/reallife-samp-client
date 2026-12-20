# PC forms, wave 25: CGameLogic's heading conversions as macros (#2619)

## Done

On top of #2573's `DEGTORAD` in `gamelogic.cpp` (#2557), added `#define RADTODEG(x) ((x) * 180.0f / PI)` (the text
`PedIK.cpp` and `TaskJumpFall.cpp` use) and wrote the heading conversions with the macros: the three
`NewHeading = RADTODEG(f2PlayerStartHeading);` in `CGameLogic::Update`, `SetHeading(DEGTORAD(SkipDestinationOrientation))`
in `UpdateSkip`, and `RADTODEG(pPlayerInfo->pPed->m_fCurrentHeading)` in `ResetStuffUponResurrection`'s call to
`RestorePlayerStuffDuringResurrection` (the issue's third bullet). `make` and `make ARCH=arm64` identical;
`dwcmp -a --types --inlined --scopes` and `cuenums.py` unchanged.

`lines.py --cols` against our object: before, the `vmul` and the `vdiv` were on their own columns (the `*` and the
`/`, e.g. 297:51/297:60 and 941:85/941:90); now both are on the macro's column, as in the original: `Update`'s
298:30 with the store at 298:28 (the original's 381:20 and 381:18), `UpdateSkip`'s 942:58 at the start of
`SetHeading`'s argument (1803:38), `ResetStuffUponResurrection`'s 116:42 (159:104).

## Learned

- A macro's operations all take the macro name's column, so a `vmul` and a `vdiv` (or any two operations of one
  expression) on one column, with the store two columns before it, are a function-like macro's expansion.
