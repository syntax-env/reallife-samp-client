# 2026-11-01: AddSayEvent matches, completing ped speech (chunk #36)

**Done:** checked current workflow, full issue history, claims and open PRs, then
claimed released #36. Started from upstream main 0cb9eb9 in a separate checkout;
incorporated c8db811 before the final baseline. AddSayEvent now matches all
1,464 bytes and its entry is removed from config/nonmatching.csv. Both units
listed in #36 now build from src/ with no original-function fallback.

**Learned:** the active-speech test wants a conditional classification:

```cpp
IsGlobalContextPain(ctx) ? ctx != 358 : IsGlobalContextImportantForInterupting(ctx)
```

The pain and interrupt sets are disjoint, preserving the draft's behavior.
This keeps the pain/range dispatch and places the shared failure return after
GameState, as in the original. The line table records pain and the 358 comparison
on 252, followed by the interrupt test on 253. An inverted nested if also matches
the bytes, but moves the 358 test later in source; the conditional expression
fits the recorded order. The positive nested if gives 1,460 bytes, and compound
Boolean or equality-test variants keep the old 1,464-byte mismatch.

The draft also had an unrecorded CPed *pPed local near the vehicle-volume test.
Direct casts/member accesses preserve the match and make dwcmp --frame --loclists
agree. No new FAKEMATCH is introduced; existing cleanup markers are retained.

**Verification:** vendored Windows NDK r15c matches all 73 compiled function
symbols in the unit (15,670/15,670 bytes). AddSayEvent also matches with the Linux
compiler. The final formatted
source passes the same function and DWARF checks. make -j4 report produces a
whole-file byte-identical library, with no draft compile failures. All 2,758
WIP matches are retained exactly; tools/wipcheck.py reports zero regressions.
Matching project functions increase 15,437 -> 15,438 and matching bytes
3,673,042 -> 3,674,506. Formatting, git diff --check and 36 header layout
assertions pass. The general finding is in
symptoms/ternary-classification-keeps-the-return-block.md.

Checks ran directly on Ubuntu with Wine 6.0.3 and Windows NDK r15c; header layouts
used GTASA_CLANG=linux. The Nix/pinned Wine 11/bubblewrap verify-pr.sh wrapper was
not run.

**Next:** open an issue-closing PR, leave review and merge to the maintainer,
and post completion/release details without waiting for review or merge, per
the contributor's updated instructions.
