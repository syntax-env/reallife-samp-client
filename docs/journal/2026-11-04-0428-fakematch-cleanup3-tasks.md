# 2026-11-04: FAKEMATCH cleanup round 3, TaskBasic / TaskCarUtils / TaskAttack

**Done:** worked six cleanup issues with the arm64 oracle and the IR method (`docs/decompiling.md` §5). Three are
closed as undecidable from both binaries: their FAKEMATCH tags become comments with the evidence. Three stay open
(FAKEMATCH kept, comments updated, `Released.` comments posted). `make` identical; no code changed, only comments.

- **#1021** (`CTaskSimpleIKChain::Clone`'s literal): the arm64 piece names the array destructor
  `__cxx_global_array_dtor.16` too, so there was one more numbered global on both; a dead literal leaves no code or
  data on either architecture. Which literal: undecidable.
- **#1122** (`CTaskComplexKillPedOnFootArmed::ControlSubTask`'s empty case): arm64 has no literal pool and matches
  with the empty case, without it and with any other label; armv7 needs it and accepts any label. Undecidable label.
- **#1277** (`CTaskUtilityLineUpPedWithCar::ProcessPed`'s bBlend* stores): arm64's copy doesn't match either way, and
  its difference from the original (28 normalised lines, an address computation and a branch target) is the same
  with and without the stores, so arm64 can't place them either.
- **#1000** (`CTaskComplexUseSequence::CreateFirstSubTask`): the p-first form matches arm64 (both orders do). Its
  optimised IR gives the original's armv7 bytes once the return phi's incoming value from the p test is `%p` instead
  of `null`: Value Propagation (CVP's `processPHI`, through LVI's edge value) folds `p == NULL` into that edge. So the
  original kept p first in two branches, and something kept CVP from proving the null on that edge; the FAKEMATCH's
  `&&` order works because the folded `and` hides the edge. Not mapped to source (tried: return inside the block,
  ternary, `== true`, `|| false`, passing `m_iProgress2` as the callee's unused reference).
- **#1008** (`CTaskComplexSunbathe::CreateFirstSubTask`): the FAKEMATCH form matches arm64 (536 bytes); a single
  `return NULL` fails on both (368/452 bytes), so the second return encodes something about the pre-inlining CFG on
  both architectures, not an armv7 tie.
- **#1285** (`CCarEnterExit::GetNearestCarPassengerDoor`): the FAKEMATCH form matches arm64 too and the `&&` chain
  doesn't (1348 bytes): an IR difference. The original's IR keeps one forwarding block per failing test (each with
  its own `icmp ne i8 bFreeDoor, 0`); the chain sends the three failures to one merge with the conversions hoisted.
  The inverted innermost test is only block order: the natural test with else branches is 1008 bytes and differs only
  in `cmp r0, #1; bne` against `cbz r0`, and matches arm64 (new symptom file).

**Learned:** for a FAKEMATCH that encodes a pre-inlining or SimplifyCFG shape, arm64 matching the workaround and
not the natural form is quick evidence that the difference is in the IR; for one about a literal pool or a dead
value, arm64 usually can't tell (no pools, same DWARF).

**Next:** #1000: find what stops CVP's edge fold with p first (an edge that isn't a plain `icmp p, null` branch when
CVP runs). #1285: find a source with one forwarding block per failed test and the fail block first without else
branches re-storing the default.
