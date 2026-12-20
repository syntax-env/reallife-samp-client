# 2026-11-01: TaskGangs builds from source (chunk #173)

**Done:** checked current workflow docs, full issue history, active claims and
open PRs; claimed released #173 in a separate checkout. The final clean upstream
base is `0300c0d`. `TaskGangs.cpp` now builds from `src/` in a byte-identical library.

`CTaskComplexProstituteSolicit::IsTaskValid` improves from 304 to the original
308 bytes. The guard order is `bInVehicle`, vehicle pointer, arrested flag; the
last two are one `!m_pMyVehicle || bIsBeingArrested` condition. This also fixes
`CreateFirstSubTask`'s 150-byte tail branch: two newly matching functions, 458 bytes.
The original's 4746:16/29 rows support the pointer before the arrested test in
source, even though instruction scheduling tests the arrested flag first.

**Layout:** matching the functions alone exposed old source-order problems.
The DWARF puts GangLeader::ControlSubTask at line 179 before ScanForStuff (399),
and GoToPointFine::MakeAbortable (1630) before Finish (1640). Restoring that order
also restores the helper functions' creation/placement order. The follower and
solicitor constant definitions belong before their respective class routines,
after the preceding anonymous initializers; defining them all at the top put the
constants 32 bytes early. The complete library now agrees in code, data, unwind,
debug and symbol sections. These use the recovered source order; no new
FAKEMATCH, header changes or nonmatching.csv entries are needed.

**Verification:** Windows NDK r15c gives 229/230 matching compiled copies. The
one differing weak XYOffset seek-entity Serialize copy is discarded in favour of
savegame_overlay.o's earlier original copy. The whole-file compare confirms this
selection and all code/data kept from TaskGangs. The two new matches also pass
with Linux NDK r15c. `dwcmp.py --frame --loclists` agrees for IsTaskValid;
TaskGangs.h passes 112 layout assertions. Formatting and git diff --check pass.

Fresh main and the final branch pass make -j4 report with no draft compile
failures. tools/wipcheck.py passes. A full matching-set comparison confirms every
other draft is unchanged; the unit's former 227 WIP matches are now built from
src/. Project matching functions increase from 15,426 to 15,428 and bytes from
3,651,848 to 3,652,306.

Direct checks used Ubuntu Wine 6.0.3 with the vendored Windows NDK r15c, and
GTASA_CLANG=linux for header layouts. The Nix/pinned Wine 11/bubblewrap
verify-pr.sh wrapper was not run.

**Next:** open the issue-closing PR and leave review/merge to the maintainer;
post completion details and release the claim without waiting, per the
contributor's updated instructions. The unit has no remaining kept-code work.
