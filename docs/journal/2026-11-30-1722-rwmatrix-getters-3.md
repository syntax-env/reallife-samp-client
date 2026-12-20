# 2026-11-30: RenderWare row getters, part 3 (lights, Task, Vehicles)

**Done:** Follow-up to #2034, part 3 of 3: `RwMatrix` row accesses through `RwMatrixGetRight`/`Up`/`At`/`Pos`
in 12 units, by the rule of parts 1 and 2. Both builds identical, `cuenums --brief` gains nothing, format clean.

**Method.** Candidates came from the compiler, not a grep: `RwMatrixTag`'s four rows renamed in a scratch copy of
`bamatrix.h` and every unit compiled with `-fsyntax-only`, so each "no member named" error is one `RwMatrix` row access
(`CMatrix` never shows up). Game code had 442 such accesses on 373 lines (fxManager.cpp left to #2893, RenderWare's
own `src/RWMBR/` left alone: no getter evidence there). As the bytes are identical, each instruction's row in our
object pairs with the original's at the same offset; for every access the script compared the column shift of the
first row after the access with the shift before it (or the statement's tab indentation). A getter moves later
columns by +12 (`m->right.x` → `RwMatrixGetRight(m)->x`, and `*RwMatrixGetRight(m)` for a whole row), +10 for
`&m->right`, +14 for an `RwMatrix` value (`RwMatrixGetRight(&m)->x`). Two more tells: a row at the row's member token
(plain) against a row at the expression's start (the macro's tokens share one column), and whether the original's
column leaves room for the getter's text at all.

**Learned:**
- `lights.cpp` is the clearest case: all twelve row stores in `SetLightsWithTimeOfDayColour` and
  `AddAnExtraDirectionalLight` have their `=` exactly where `RwMatrixGetAt(&Matrix)->x = ` puts it at two tabs
  (149:29, 152:32 for `Right`: the 3-column difference between the names shows), where the plain text would need 14 more columns of indentation than its statement has.
- `CVehicle::AddReplacementUpgrade`'s `float xOffset = -2.0f * RwFrameGetMatrix(pParentFrame)->pos.x;` is two lines
  in the original: the `x` load at 8347:56 fits `float xOffset = RwFrameGetMatrix(pParentFrame)->pos.x;` (plain), and
  the multiply at 8348:27 fits `pMatrix->pos.x = -2.0f * xOffset;`. Same bytes; left for its intent issue.
- `CBike::FixHandsToBars`' `*(CVector *)&pMatrix->pos = ...` stores have their `=` where only the plain spelling fits
  (the getter's text is longer than the column allows); their right-hand `CVector(pMatrix->pos)` stays plain with them.

**Next:** the `*` sites (fit neither spelling) and the two statement shapes above, if an intent pass wants them.
