# 2026-10-31: InAirAndLand control guard

**Done:** continued the available #175 draft from upstream main `18e1f73` in
a separate checkout, after checking the full issue history and open PRs.
`CTaskComplexInAirAndLand::ControlSubTask` matches all 276 bytes with the
falling-to-death guard before the saved subtask pointer's null test. Both
the Linux and Windows NDK r15c compilers produce the match.

**Learned:** pointer-first source gave 280 bytes: the null edge used an
extra `movs r4, #0` block, and the successful replacement path branched
around it. Guard-first source returns the original loaded pointer through
the common epilogue. The original machine code still checks null first.
The original line table puts the line-989 guard at column 26 and
`GetTaskType` at 57, consistent with the first `&&` and call in
`\tif(!m_bIsFallingToDeath && pNewSubtask && pNewSubtask->GetTaskType() ... )`.
The pointer-first form's first `&&` is at column 18. All DWARF locals
remain: `pNewSubtask` (987), `pTaskInAir` (991), `nHeight` (994).
A symptom entry records this evidence and the unsuccessful alternatives.

**Verification:** the fresh main baseline and changed `make -j4 report`
comparison both report the whole library identical to the original.
TaskJumpFall improves from 195/206 to 196/206 compiled functions matching.
The tracked WIP match set improves from 6,864 to 6,865 with exactly this
function gained and zero lost, including in the changed draft.
`tools/wipcheck.py` and the format check pass. The report counts 15,020
matching project functions and 3,190,506 matching code bytes.
The target matches with Windows clang under Ubuntu Wine 6.0.3; this
environment does not have the repository's pinned Wine 11/Nix shell.
The header layout tool's generated absolute Unix include path failed
under Wine, so the header check was run with `GTASA_CLANG=linux`: all
115 assertions pass. No headers were changed. The Nix/bubblewrap
`tools/verify-pr.sh` wrapper was not run; the build/matching, format,
layout and WIP-regression checks are run directly.

**Decided:** leave the unit in `wip/`, submit this verified routine as
partial progress, and leave review and merge to the maintainer. No
workaround, binary, generated build output or header edit is added.
The independent #159 attempt was parked on the fork because upstream
already contains that routine and another contributor is working there.

**Next:** the draft's first comment lists the remaining functions. Start
from clean current main after this contribution, respecting current claims.
