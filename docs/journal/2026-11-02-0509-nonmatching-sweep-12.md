# 2026-11-02: nonmatching sweep 12 (Ped, TaskGoTo, TaskJumpFall, Bike, boat, Ropes)

**Done:** triaged the six rows of #1215, #1230, #1231, #1234, #1237 and #1203 (`tools/idiff.py -m -l`,
`tools/dwcmp.py --loclists --scopes`) and went deeper on the three closest ones: `CBike::SetupSuspensionLines`,
`CBoat::BlowUpCar` and `CTaskComplexWanderStandard::LookForChatPartners`. None matches yet; their notes in
`config/nonmatching.csv` now say what was tried and why it fails. `CPed::PositionAnyPedOutOfCollision` (the 0/1
constants in r9/r11 the other way round), `CRope::Update` (0.926) and `CTaskSimpleClimb::ScanToGrabSectorList`
(0.83) were only triaged.

**Learned:**

- `LookForChatPartners`: in our MIR (`-print-after-all`, around Machine Common Subexpression Elimination) every early
  return materialises its own 0 (a `t2MOVi` in its block, then a `COPY` to the return phi's GPR class). MachineCSE's
  heuristic 2 won't CSE a cheap def whose only uses are copies, so IsVeryBusy's and LaRiotsActiveHere's zeros stay
  apart. The preheader's hoisted line-of-sight zero (real `t2STRi12` uses) is CSEd into LaRiotsActiveHere's, since
  heuristic 1 allows a def in the same block or the block just before. IsVeryBusy's zero, used only by its copy,
  then sinks onto its split edge. In the original the 0 sits in IsVeryBusy's block, so LaRiotsActiveHere's zero was
  CSEd into it, and for that it needed a non-copy use (or a use shared with IsVeryBusy's zero) by then. No source
  shape for that found yet.
- `BlowUpCar`: `vecTemp += CVector(GetMatrix().GetUp())` gets rid of the chain from the store of `vecTemp.x` to the
  load of `up.y`, because the up vector is loaded into a temporary first. The original's instruction order and line
  table come out exactly (a trivial copy leaves no inlined-subroutine record). But x and z then swap s0/s2: greedy
  allocation gives s0 to the longest live range, and with the z add (which reuses `up.z` from the test) first
  before regalloc that is z. Not fixed by the merge block's phi order (all six, edited in the IR), by 400 of the
  if-block's IR instruction orders, or by copying in the test too. So the original probably had x first before
  regalloc and no chain, and the post-RA scheduler hoisted z. A `GetUp()` returning by value would also leave no
  DWARF record (**unconfirmed**; it would change every unit that uses it). Left as it was (0.992).
- `SetupSuspensionLines`: all 24 case orders, with the default first or last, give the same 1236 bytes and none
  sends case 0 into case 1's block. Neither do the negation spellings or `case 0: case 1:` with a ternary or an `if`
  (both larger). Our late SimplifyCFG (after LICM) sinks all four cases into one block with four-way phis. The
  original's IR must have had case 0's block branching to case 1's (the ±0.25 phi), which none of these give.
- Tooling: to permute an IR block's instructions or phis, name every value in the function first (args, the entry
  block and the `; <label>:N` blocks get explicit `vN` names), or the `.ll` stops parsing as soon as numbered values
  are out of order. Then compile the `.ll` with `tools/cc.sh --c`.

**Next:** for LookForChatPartners, look for a shape that gives LaRiotsActiveHere's zero a non-copy use. For
BlowUpCar, look at `GetUp()` by value, or at what makes the x add come first with no chain. Ped and Ropes are
register allocation only and not started this sweep.
