# 2026-11-06: CAutomobile::ProcessControlInputs's rear steer (#811)

**Done**
- The rear-steer statement rewritten from its columns: `HB_REARSTEER_TURN_FRAC` is 0.9f (not -1.0f), and the then arm
  is `TURN * Get2ndSteerAngle() - (1.0f - TURN) * GetSteerAngle()`, the else arm `RETURN * Get2ndSteerAngle()`, with
  no braces. Written on one line with the original's tabs, it gives the original's columns on both architectures:
  armv7 8544:6, 8545:63 and :94, arm64 also 8545:43 and 8547:45.
- `IsPlayerAllowedToGoInThisDirection`'s argument is `GetForward() * -1.0f` (the DWARF has `operator*(CVector, float)`
  inlined), and the local `fSteerAngle` is declared at the end, where the DWARF has it. Both change no code.
- The FAKEMATCH stays, narrowed to the two getters.

**Learned**
- Cols 43, 45, 63 and 94 are a name's length apart. Line 8545's `*`s at 43 and 94 and its operator at 63 fit
  `\t\t\tSet2ndSteerAngle(` plus the 22-character `HB_REARSTEER_TURN_FRAC`, `*Get2ndSteerAngle() `, and
  `(1.0f-HB_REARSTEER_TURN_FRAC)*`; line 8547's `*` at 45 fits the 24-character `HB_REARSTEER_RETURN_FRAC`.
- The add was the tell: the old form and `(TURN-1.0f)*x` give the add the `*`'s column, through Reassociate
  (`docs/symptoms/add-of-a-negative-product-takes-the-mul-column.md`). Only a subtraction gives 63.
- `HB_*` are statics by DIE attribute order (name, type, file, line); `fSteerAngle` is a local (name, file, line,
  type) with no location. The function ends about 80 lines after its last code at 8633 (the next starts at 8721), so
  whatever used `fSteerAngle` left no code.
- The arm64 16-byte difference in earlier notes is gone: all spellings match there.

**Decided**
- The getters stay tagged: nothing in the binary spells them. All four direct/getter combinations have the same arm64
  code and the same rows; on armv7 only both getters give `it mi; vmovmi`. In the pass dumps the select must form in
  the SimplifyCFG after inlining: the first instcombine inverts a direct bitfield test, and a direct `m_fSteerAngle`
  load isn't forwarded from `SetSteerAngle()`'s store in time, so the arm can't be speculated. `GetIsHandbrakeOn()` is
  inlined elsewhere in this file and `CVehicle::GetSteerAngle()` in `CPlane::ProcessControlInputs`, so both are real
  methods; that's support, **unconfirmed** at this site.

**Next**
- #811 keeps the one tag; it can only go on a maintainer's ruling that the mechanism is enough evidence. `CMaths::
  Clamp`'s `val` is `const float` in the original (`dwcmp.py --types`), `float` in ours, a header matter not touched.
