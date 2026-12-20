# 2026-11-02: HoldEffect SetVertices matches (#1209)

**Done:** checked updated workflow/skill instructions, full issue history,
claims and open PRs; claimed #1209 from clean upstream main da38ed21.
SetVertices now matches all 132 bytes and its nonmatching.csv fallback is removed.

**Learned:** explicit pointer-offset reads, *(pVert + i * 2) and
*(pVert + i * 2 + 1), and the corresponding pTc reads reproduce the original
pointer setup order. They preserve the input reads, vertex stores and loop.
Array indexing, shifts, commuted multiplies, preincrement and vertex-address
variants do not. Updating the input pointers directly gives 124/128 bytes.
The loop counter is int32 in the original DWARF; correcting the typedef makes
the type/scope/frame/location-list comparison agree. The compiler pass behind
the equivalent-address-expression difference remains unconfirmed; tracing the
IR and scheduling passes would establish it. The symptom has its own file.

**Verification:** Windows NDK r15c matches all 8/8 function symbols
(1,228/1,228 bytes), including Draw's inlined copy. SetVertices also matches
with Linux NDK r15c. The final library is whole-file byte-identical, with no
draft compile failures. WIP regression and exact set comparisons retain every
baseline match. The project gains one matching function and 132 bytes
(15,624 -> 15,625; 3,882,518 -> 3,882,650 bytes). Formatting, diff checks,
11 header layout assertions and DWARF type/scope/frame/location checks pass.
No header changes or new workaround are needed.

Checks ran directly on Ubuntu with Wine 6.0.3 and vendored Windows NDK r15c;
Linux NDK was used for the header check. The Nix/pinned Wine 11 verification
wrapper was not run.

**Next:** open an issue-closing PR, leave review/merge to the maintainer, and
post completion/release details without waiting, per the contributor workflow.
