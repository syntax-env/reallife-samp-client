# 2026-10-30: TaskBasic water and mobile-phone functions

Claimed #166 after checking the complete upstream issue discussion, current claims and open PRs with `gh`.
Continued its released draft on a separate checkout from upstream main (`dbaddee`).

Reconstructed both missing CTaskComplexInWater subtask functions and all four missing
CTaskComplexUseMobilePhone functions from the supplied ARMv7 binary, DWARF locals and line table.
All six match (1,640/1,640 bytes), using NDK r15c and the existing compile flags. No new headers,
FAKEMATCH workarounds or original-function fallbacks are needed. TaskBasic remains in `wip/`:
its other missing and non-matching functions are listed in its first comment.

The water-to-climb transition needs the DWARF's uint8 nHeight local before the allocation;
putting the height expression directly in the constructor arguments changes scheduling across
operator new. The phone case order follows the line table: PHONE_IN, PHONE_TALK, PHONE_OUT,
PAUSE. Changing that order only moved literal-pool entries while idiff still aligned every
instruction. PhoneOut is shared by CreateNextSubTask and ControlSubTask, so adding both users
also reproduces its placement in .rodata rather than an inline string. Ordinary assignments
to bDontAcceptIKLookAts and bUsingMobilePhone reproduce the original's four-word clearing mask.

Validation: the full `make report` build relinks byte-identically; all six new functions match;
TaskBasic.h compiles and passes 295 DWARF layout assertions; changed-source formatting and
`git diff --check` pass. The draft regression check uses the upstream source tree and a fresh
compile of upstream TaskBasic.cpp as its baseline. TaskBasic gains six matching symbols
(599 to 605), with no losses; unchanged drafts retain their matches. Generated reports were
regenerated sequentially after an overlapping-check write conflict. The Nix-specific
verify-pr.sh sandbox was not run in this Ubuntu environment.

Next: continue the TODO functions or existing near-misses in TaskBasic.cpp. This contribution
is Part of #166; the maintainer reviews and merges its PR. Per the contributor's updated
workflow, park the claim with the PR/branch and remaining-work details without waiting for merge.
