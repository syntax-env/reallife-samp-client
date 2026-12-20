# 2026-11-05: ScanForCollisionEvents: what likely stopped the fHitSpeed sink (#1126)

**Done:** found a likely cause and replaced the `__builtin_assume` in the player's fHitSpeed chain with an unused inline call,
`pVehicle->m_vecMoveSpeed.MagnitudeSqr();`, still marked FAKEMATCH. `make` and `make ARCH=arm64` are identical.

**Learned:** EarlyCSE removes only the last instruction of a dead chain, so an unused inline call leaves dead
instructions at the end of its block until InstCombine. There they stop the first SimplifyCFG after inlining from
sinking the arms' z term (`docs/symptoms/dead-inline-call-stops-simplifycfg-sinking.md`). Pass dumps show the arm
ending in a dead `fmul` after EarlyCSE and SimplifyCFG, and clean after InstCombine.

The chain's DWARF and line rows, ranges included, are the same with this form as with the assume, and those already
agreed with the original. Measured with the dead code in place, each on both targets:

- Matches: a dead `MagnitudeSqr()` test in arm 1, 2 or 3, or in arms 2 and 3; an empty body or `nForceStep = 1;` as
  the body, with `nForceStep` staying const 0 as in the original; the bare call in arm 3.
- Doesn't match (the sink stays): `fHitSpeed > k`, `CMaths::Abs(fHitSpeed) > k`, `GetVehicleType() == ...`, and an
  `if`/`else` assigning `nForceStep`.
- Doesn't match (other code): `ped.IsPlayer()`, which keeps real code, and `else if (theta2 <= 0.0f)`, which keeps a
  branch because `ole` isn't the inverse of `ogt`.

**Unconfirmed:** the statement itself, and so that this was the blocker at all: it fits every check, and the binary keeps nothing to prove it. The arm and expression are a stand-in. The free
lines (3346-3350 and 3354-3358, between the two side arms' DotProducts and what follows) suggest one test in each side
arm, possibly assigning `nForceStep`, but nothing confirms that.

**Next:** other "no statement fits" sinks and hoists may be the same thing: look for an inline call with an unused
result before reaching for IR edits.
