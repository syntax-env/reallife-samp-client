# 2026-11-01: Player fight attack selection (chunk #165)

**Done:** resumed the existing #165 claim after checking the full issue history,
current claims, open PRs and the updated contribution/toolchain rules. Moved the
isolated work onto current upstream main, then incorporated two new main commits
before final verification; the final baseline is `33c45fb`.

`CTaskSimpleFight::ChooseAttackPlayer` now matches all 716 bytes in the TaskAttack
WIP draft. Corrected `CHAIN_COUNT_LIMIT` from an unsigned declaration to `int`,
as recorded in the original DWARF. The unit improves from 367 to 368/388 matching
compiled functions. The unit remains in `wip/`; its first comment lists the work left.

**Learned:** the original compares the move state against `PEDMOVE_JOG`, caches
whether the initial target exists, and skips heading selection after finding a
ground target in the initial-attack path. The attack-chain comparison uses the
signed global. Nearby heading selection scans the entity scanner's 16 entries
within two metres and retains the smallest absolute normalized heading difference.
The named `PLAYER_MELEE_SNAP_HEADING` local is present in the DWARF, but its
optimized-away initializer is **unconfirmed**; recovering it needs more source-line
or compiler evidence, so the draft does not invent a value.

**Workarounds:** two source-form discrepancies are explicitly marked `FAKEMATCH`
and tracked in cleanup [#1072](https://github.com/Almamu/gtasa-android-matching/issues/1072):

- The original DWARF reports `bLookForTarget` as constant true. The matching draft
  clears it for an initial target and for the ground-target path; its own DWARF
  has true/false ranges. The original early-return/flag form is **unconfirmed**.
- The nearby-ped array is bound to r5 with a read-only empty asm input in the loop.
  The natural draft has the same 716-byte size and 226 instructions but exchanges the
  array/index registers in six encodings. The binding emits no instruction;
  it is artificial register placement, not recovered natural source.

**Verification:** direct Windows NDK r15c builds under Ubuntu Wine 6.0.3 match the
new function. `make -j4 report` reports the library identical with no draft compile
failures. Against fresh main `33c45fb`, all tracked WIP matches improve from
3,752 to 3,753. `tools/wipcheck.py` passes and a full set
comparison confirms this routine is the only gain, with zero losses including in
the changed draft. The final unit has 55,712/67,682 bytes matching. Formatting and
`git diff --check` pass. TaskAttack.h passes 257 layout assertions with
`GTASA_CLANG=linux`; no headers changed. Nix, pinned Wine 11 and the bubblewrap
`tools/verify-pr.sh` wrapper were not run; these checks were run directly.

**Next:** leave the PR open for maintainer review and merge, and release #165
without waiting, per the contributor's current instructions. Future contributors
should start from clean current main, inspect the pending PR, and use the WIP
file's first comment. Cleanup #1072 records how to reproduce the natural-source
miss and the register/flag investigations already attempted.
