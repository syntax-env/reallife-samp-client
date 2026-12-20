# 2026-10-30: Bouncing-panel damping without the timestep workaround

Claimed the released cleanup #650 after checking its full issue discussion and open PRs using `gh`.
Started from upstream main (`dbaddee`) in a separate checkout; the preceding #166 contribution is not included.

Removed ProcessPanel's extra timeStep local and its FAKEMATCH annotation. Damping now follows the return-force
update inside each of the supplied-factor, hanging and spring branches. The angle integration reads
CTimer::GetTimeStep() directly. NDK r15c merges the damping paths into the original shared powf call; ProcessPanel
matches all 856 bytes, and all 15 functions of door.o still match (2,922/2,922 bytes).

The original DWARF records the Pow and operator*= inline calls at line 538, immediately after the hanging-return
update at 537; the spring update is at 542 and integration at 546. That pointed to per-branch damping rather
than a shared source statement after the branches. Merely deleting timeStep from the old shape reproduces the
reported one-multiply difference at +0x2bc. Restoring the branch structure fixes it without a replacement local,
barrier, cast or reordered vector operator. The general finding is recorded in
docs/symptoms/commuted-multiply-branch-damping.md.

Validation: full make relink is byte-identical; door.h compiles and passes all 27 DWARF layout assertions;
changed-source formatting and git diff --check pass. The draft regression baseline is current upstream main,
with its original TaskBasic draft, not PR #743. No draft loses a matching function. The Nix-specific verify-pr.sh
sandbox was not run in this Ubuntu environment. Libraries and generated files remain untracked.

The cleanup is complete; its PR closes #650 and is left for the maintainer to review and merge.
