# `x |= F()` against `if (F()) x = true;`: same bytes, other location lists

Family: 4.8

**Symptom:** a flag initialised to `false` and updated from calls or tests has the same code either way, but
`tools/dwcmp.py --loclists` shows the original's `=0 =1` where ours, written `bCollided |= F(...)`, is `const=0` or
`const=1` (or the other way round).

**Try:** read the location list, and the columns if the bytes allow both:
- `=0 =1` is `bool x = false;` at the declaration and `if (F()) x = true;` for each update: the camera-collision
  tests in `Collision.cpp` (`if (CheckCameraCollisionBuildings(...)) bCollided = true;`), `CAnimBlendHierarchy::
  MoveMemory`'s `bMoved`, `bPartOfPlayerTrain` in `train.cpp`, `bStopExactly` in the task units.
- `const=1` is the `|=` form: `CheckCameraCollisionObjects`' flag, and `bGlassHit |= Test(...)` in
  `CGlass::BreakGlassPhysically`. That one's original `=0 =1` needs `bool bGlassHit = false;` at the declaration with
  the reset before each object's loop kept. The `if` form alone also lost the in-loop `= false`'s constant.
- `const=0` against `=0 =1` can also be a `false` written on each path that needs it, where the original has one
  `bool x = false;` at the declaration (`CreateRoadBlockBetween2Points`' `bStartFire`).

Columns decide when the lists don't. In `MoveMemory` the original's `orrs` and its call are 20 columns apart, the
length of `GetAnimSequence(i)->`, which fits `if (GetAnimSequence(i)->MoveMemory()) bMoved = true;` and not `bMoved
|= ...`. The task units have both forms (`playRadioAnim` is a `|=`), so check each flag.

**Why** (**unconfirmed**): `x |= F()` describes the flag by the `or`'s result, which has no register of its own once it
folds into the phi, so one constant is left. The `if` form gives each arm its own `dbg.value(true)`, which survives
as the `=1` range (see
`docs/symptoms/bool-local-const-0-then-1-means-if-sets-true.md` for `b = x;` against the `if`, and
`flag-set-in-an-arm-with-an-else-return-loses-its-value.md` for an arm that loses its `=1`).

Sources: `docs/journal/2026-11-29-2202-dwarf-collision.md`,
`2026-11-29-2217-dwarf-renderer-font-glass-realtimeshadow-plates.md`, `2026-11-29-2326-dwarf-renderer-animation-1.md`,
`2026-11-29-2336-dwarf-vehicles-core.md`, `2026-11-29-2342-dwarf-task-k1.md`,
`2026-11-29-2358-dwarf-control-tag-record-cheat-gangwars-roadblocks-lights.md`.
