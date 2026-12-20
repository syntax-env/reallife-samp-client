# Unexplained missing sink: a dead inline call's leftovers at the end of an arm

Family: 4.4

**Symptom:** the arms of an `if` chain keep their common tail in the original, where ours sinks it into the join (a
term like `load; fmul; fadd`), and `-mllvm -simplifycfg-sink-common=false` gives the original's bytes. The line table
and DWARF agree with the arms as written, with a gap of unexplained lines around them. An operand swap stops the sink
but moves other code. A trace shows no instruction in the original's final IR that could have stopped it.

**Try:** an unused inline call after the arm's last real statement, or an empty `if` on one: `if
(v.MagnitudeSqr() > k) { }`. It leaves no code and no DWARF, but it stays a call until the inliner because its
`readnone` isn't known before then. The inlined body is then a chain of dead instructions, and EarlyCSE, one forward
walk, erases only those already unused when it reaches them: the last of the chain, not what fed it. So the arm still
ends in a dead `fmul` at the first SimplifyCFG after inlining, which `canSinkInstructions` refuses (no single use), and
InstCombine then deletes it. The next SimplifyCFG can't sink either, as InstCombine has changed the arms.
`CCollisionEventScanner::ScanForCollisionEvents` (#1126) matched on armv7 and arm64 with it in any one of the three
arms. It needs an inline call: a plain compare on the same arm is gone by EarlyCSE, and `CMaths::Abs` (one instruction
left) and `GetVehicleType()` tests didn't stop the sink. Which statement it was can't be read back, so it stays a
FAKEMATCH.
