# 2026-10-30: Door threshold reads without volatile casts

Claimed cleanup #649 after checking its full upstream issue and open PRs with `gh`. Started from upstream main
(`dbaddee`) in a separate checkout. Neither the #166 functions nor the #650 fix is included in this branch.

Removed the volatile-pointer FAKEMATCH in CDoor::Process. The acceleration update and damping now occupy two
successive m_nDirn & 0x40 stages. The first stage's else performs the ordinary two-part absolute-value threshold
test and angular-velocity update; the second selects the hanging/boat/model-specific damping. All 1,104 bytes
match, including the original's conditional member load and shared-block reload. All 15 door.o functions still
match (2,922/2,922 bytes), with no new workaround or header change.

The original line table places the acceleration branch's camera test at 118, the threshold at 123, fRate at
130 and boat damping at 138. Putting acceleration and damping in the same flag branch reordered those source
regions. Separating the two stages reproduces the original machine code naturally; no alternative Abs body is
needed. The general finding is in docs/symptoms/conditional-member-read-separate-stages.md. The earlier journal's
blanket statement about separate stages has a correction pointing here.

Validation: full make relink is byte-identical; unchanged drafts retain all 7,205 baseline matching symbols;
door.h compilation and all 27 DWARF layout assertions pass; changed-source formatting and git diff --check pass.
The Nix-specific verify-pr.sh sandbox was not run in this Ubuntu environment. Libraries and build products stay
untracked. The independent #650 workaround is intentionally unchanged here and is addressed in PR #744.

The cleanup is complete; its PR closes #649 and is left open for the maintainer to review and merge.
