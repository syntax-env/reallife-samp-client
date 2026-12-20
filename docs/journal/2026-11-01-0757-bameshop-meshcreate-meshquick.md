# 2026-11-01: bameshop's _rpTriStripMeshCreate, RpTriStripMeshQuick and RpBuildMeshGenerateTriStrip match (#29)

## Done

- `wip/RWMBR/SDK/world/bameshop.cpp` (chunk #29, stacked on #1043): 18 of 31 matching (was 15).
  - `_rpTriStripMeshCreate` (632 -> 640, matches): the degenerate test is one IR branch,
    `(v0 != v1) & (v1 != v2) & (v2 != v0)`. Found from the regalloc trace (testEdge evicted `vertices` from r6
    because its spill weight was lower than `i`'s) and a branch-weight sweep over the optimised IR (`!prof` on each
    branch in turn, compiled with `-disable-llvm-passes`): only one of the test's two IR branches strongly biased,
    the other at 50%, matches, i.e. a 50% body probability where the `&&` chain gave 25%. One branch at isel, split
    by SelectionDAG into the same three compares (last operand first: hence the v0/v1, v1/v2, v2/v0 order), and the
    line table's single column for the test (2971:13, the rest line 0) fits it. Symptom
    `bitwise-and-condition-is-one-branch-for-probabilities.md`.
  - `RpBuildMeshGenerateTriStrip` matches now that `_rpTriStripMeshCreate` has its size.
  - `RpTriStripMeshQuick` (1182 -> 1172, matches): `if (!testFrame)` instead of `if (testFrame == 0)` (the select
    ties the constant, which MachineCSE shares with `length`'s 1: `moveq r11, r9` and the `mov r9, #1` hoisted
    between the j loop's two tests, which then stay two branches; symptom `not-variable-gives-a-register-select.md`),
    and the backward strip walk with the roles swapped, `next = curr; curr = prev; prev = curr ? Follow(curr, next)
    : NULL;` with no `next = prev;` and `*prev, *curr, *next` declared (IR surgery: swapping the forward walk's two
    rotated phis matched; every declaration order that did that broke the second loop, whose phis come from the same
    allocas; symptom `rotated-loop-phi-order-from-the-walk-variables-roles.md`). DWARF locals unchanged.

## Learned

- Branch-weight sweeps on the optimised IR localise "same code, other registers" gaps that come from block
  frequencies: write `!prof !{"branch_weights", a, b}` on one conditional branch at a time, compile with
  `cc-debug.sh --c f.ll f.o -Xclang -disable-llvm-passes`, compare. A narrow window that only works with one branch
  biased means the original had fewer IR branches on that path. (Script idea: a loop over the function's `br i1`
  lines with a few weight pairs, eight compiles at a time; ~40 s for 80 variants.)
- ARM adds a SimplifyCFG pass to the codegen IR pipeline (`ARMPassConfig::addIRPasses`), so IR surgery that turns a
  select back into a branch gets re-speculated before isel; test register-operand selects with an opaque value
  instead.
- `!x` and `x == 0` aren't the same IR to clang: `!x` is `icmp ne` with swapped successors, which decides which
  select operand is tied.

## Next

- `TriStripFollow` (590/596), `RpBuildMeshGenerateTrivialTriStrip` (register swap; increment order and indexed
  stores don't change it): unchanged.
- The rough drafts (`TriStripMeshGenerate` idiff 0.45, `BuildMeshGenerateExhaustiveTriStrip` 0.44,
  `_rpTriStripMeshCreateOutput` 0.38) need rework from the binary block by block; the first two share the
  output-mesh code whose DWARF locals (`numAllocatedOutMeshes`, `bytes`, `indexSize`) the drafts lack.
