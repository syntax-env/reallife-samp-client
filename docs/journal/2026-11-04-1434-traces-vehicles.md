# 2026-11-04: FAKEMATCH cleanup by compiler traces: Automobile, Vehicle, roadblocks

**Done**
- #811, VehicleDamage's pEnt compare: natural form found, FAKEMATCH removed. The original tests `this->pDriver` alone
  and `pEnt` in the inner if (`if (pEnt && pEnt->GetIsTypeVehicle())`; the same test on line 3186 as a second `if`
  gives the same code and line table). Bytes match on armv7 (clang.exe) and the arm64 code is unchanged.
- #735, GetPlaneWeaponFiringStatus and #662, CreateRoadBlockBetween2Points: not solved; their FAKEMATCH comments now
  name the deciding LLVM function.

**Learned**
- #811's thread is decided by `JumpThreadingPass::ComputeValueKnownInPredecessors`, not by the cost
  (`getJumpThreadDuplicationCost` counts everything but PHIs, debug intrinsics and pointer bitcasts; a call is 4). In
  `pEnt && pDriver` the false edge into line 3215's block is pEnt's own `icmp ne` branch, which EarlyCSE shares with
  3215's `and`. With `if (this->pDriver) { if (pEnt && ...) }`, the first SimplifyCFG folds both tests into one
  `and` branch before JumpThreading runs, so that edge knows nothing about pEnt. The columns fit only this: the
  merged branch keeps the outer `if`'s location (col 9, the condition's start), the load is at `pDriver` (col 15,
  after `this->`), and the second compare from ISel's split of the `and` has no location (`visitSwitchCase` runs
  with no current instruction). Symptom file `merged-and-branch-hides-a-null-test-from-jump-threading.md`.
- #735: the compare's constant is decided in `SelectionDAGBuilder::visitSwitchCase`, which inverts a CaseBlock when
  its true block is the next block, and the inverted `ule 1500` becomes `ult 1501`. In the positive form the success
  block follows the compare from clang's first IR on, and no pass moves it. As an IR edit, putting any other block
  there gives the original's compare (an unrelated block moved there shifts the first difference to +0x268), and
  the fail block there gives the whole function. A source therefore needs clang to emit another block between them,
  or JumpThreading's `ThreadEdge`/`MergeBasicBlockIntoOnlyPred` to place one there.
- #662: the fold is `InstCombiner::FoldPHIArgBinOpIntoPHI`. It refuses when an incoming value isn't the same
  opcode, an incoming fsub has a second use, or both operands differ. A separate `if (!aCarsFacingPlayer[Num])` for
  the second arm (both arms with `else break;`) still folds early (3264 bytes).
- With `if (` at N tabs, a lone if's branch is at the condition's start (N+5). An `&&`'s left-hand branch is at the
  operator. A leaf's load or compare is at the leaf's own `getExprLoc` (a member after `this->`: the member's
  column).

**Next**
- #735: a source shape that makes clang emit a block between the compare and the success block, or that leaves a
  single non-empty threaded fail edge.
- #662: find which of the three refusals held in the original until the full unroll.
- #811's last two FAKEMATCHes (ProcessControlInputs's getters, MakeTyresMuddySectorList's copies) weren't worked.
