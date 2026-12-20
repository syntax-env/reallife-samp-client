# 2026-10-31: Fire control and scripted attractors

**Done:** claimed available issue #166 after checking its full comments
and open PRs, and started a separate checkout from upstream main `18e1f73`.
Three missing routines and a repaired helper now match exactly:

| Function | Matching bytes |
|---|---:|
| CTaskComplexOnFire::ControlSubTask | 352 |
| CTaskComplexUsePairedAttractor::CreateNextSubTask | 436 |
| CTaskComplexUsePairedAttractor::CreateSubTask | 256 |
| CTaskComplexUseClosestFreeScriptedAttractor::ComputeClosestFreeScriptedEffect | 440 |

TaskBasic improves from 631 to 635 matching compiled functions (635/685
after this change). All tracked WIP matches improve from 6,864 to 6,868;
exact set comparison shows only these four gained, and no matches lost,
including in the changed draft.

**Learned:**

- The paired-attractor helper has separate leader/follower constructions,
  a pSubTask result local, and two unused partner-task locals. The original
  DWARF records distinct constructor call lines 4509/4517 and 4524/4532.
  Folding each pair into a single return was 60 bytes short. Restoring the
  recorded branches and locals matches the helper and its new caller.
- In CreateNextSubTask the partnership is cleared after both mode 0 and
  mode 1, as well as an unknown mode. The original calls CreateSubTask
  at line 4297 and then enters ClearPartnership at 4304; the result survives
  across that cleanup. Clearing only for an unknown mode was incorrect.
- The nearest-effect search retains the original's otherwise unused
  identity CMatrix (DWARF line 5886), including SetScale(1.0f) and its
  destructor. vDiff is declared separately and filled with FromSubtract,
  as recorded on lines 5881-5882.
- NPC fire control attributes a death to WEAPONTYPE_MOLOTOV, while its
  damage calculator uses WEAPONTYPE_FLAMETHROWER. Both values come from
  the original instructions.

**Verification:** Windows NDK r15c under Ubuntu Wine 6.0.3 matches all
four functions, 1,484/1,484 bytes. make -j4 report reports the whole
library identical to the original, with no draft compile failures.
Formatting and tools/wipcheck.py pass. TaskBasic.h passes 295 layout
assertions with GTASA_CLANG=linux; no headers changed. The Nix/pinned
Wine 11/bubblewrap tools/verify-pr.sh wrapper was not run; checks were
run directly. The report counts 15,023 matching project functions and
3,191,714 matching code bytes.

**Parked:** PlayerOnFire::ProcessPed compiles to 436 bytes but differs
in its final speech/return block. It is separate from this PR, on
zyqvolt:chunk-166-player-fire-parked, with its own journal and remaining
work. The archive is based on fork main 831624b: pushing a branch with
newer upstream workflows was rejected because the token lacks workflow
scope. Only the code/journal patch was rebased onto the fork for storage.

**Next:** leave this PR open for maintainer review and merge; park the
remaining chunk work on the issue without waiting for merge. A future
contributor should start from clean current main, inspect pending PRs,
and use the draft's first comment and the fork's player-fire notes.
