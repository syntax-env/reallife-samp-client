# A dead statement that only the other architecture's DWARF records

Family: 4.11

**Symptom:** a loop's phis or registers need an "extra temporary" nothing explains (armv7), and `tools/locals.py` lists
a local with no location that no statement uses. `tools/locals.py` on the other architecture lists an inlined call
this one doesn't, on a line with no code here. A dead statement leaves nothing where its results die, but its loads
survive if the next statement reloads the same floats: arm64 passes a `CVector` by value in `s0`-`s2`, so the dead
`operator-`'s loads are CSE'd with the argument's and keep `vector.h:114`, while armv7's `ldm` copy of the same bytes
leaves no trace.

**Try:** run `tools/locals.py` and `tools/lines.py --cols` on both libraries, and write the statement on that line.
`CPed::PositionAnyPedOutOfCollision` (#1319): `vecDiff = vecPosition - vecOldPosition;` at 1392, where a copy in
`SetPosition` had been the FAKEMATCH, gave the alloca the phi order needed. Then test every row, not only the bytes:
a location at another column (`1381:34` for `vecOldPosition.y - 3.5f`'s 35) means another expression, and a `file:0`
row one instruction off means a DBG_VALUE is elsewhere (an unknown-location instruction gets a line-0 row only after
a label, and DBG_VALUEs request labels), so the source still has a wrong statement though the bytes match. The DIE
order of locals is another witness (`tools/dwcmp.py` doesn't check it: diff `llvm-dwarfdump --name=F -c` of both):
constants' DBG_VALUEs come out in reverse order, so `fBestDistance*` listed before `nSteps` meant they're assigned
after the declarations, not initialised in them.
