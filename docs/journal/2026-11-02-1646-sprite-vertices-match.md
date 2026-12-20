# 2026-11-02: Sprite2d vertex overload matches (#1224)

**Done:** checked current rules, full issue history, claims and open PRs; claimed
#1224 from clean upstream main da38ed21, independently of #1358. Rebased onto
d3c32b20 after the final fetch found main had advanced.
The SetVertices(int32, float*, CRGBA*) overload now matches all 120 bytes and
its original-function fallback is removed from nonmatching.csv.

**Learned:** the pointer-offset finding from HoldEffect transfers to this
overload: *(pVert + i * 2) and *(pVert + i * 2 + 1) reproduce the original
pointer preheader order. The two address expressions preserve the input reads,
vertex stores and loop. Types/scopes/frame/location lists agree with the DWARF;
no extra local, header change or new workaround is needed. Other overloads and
the HoldEffect code are untouched by this contribution.

**Verification:** Windows NDK r15c matches all 43/43 function symbols
(9,104/9,104 bytes), and the changed overload also matches under Linux NDK r15c.
The final formatted source passes the same function and DWARF checks. The whole
library is byte-identical, without draft compile failures. WIP exact-set and
regression checks pass against the fresh d3c32b20 base.
Formatting, diff checks and three header layout assertions pass. Project matching
gains one function and 120 bytes, from 15,625 to 15,626 matching functions.

Direct checks use Ubuntu Wine 6.0.3 and vendored Windows NDK r15c; header layouts
use Linux NDK. The Nix/pinned Wine 11 verification wrapper was not run.

**Next:** submit the issue-closing PR, leave it open for maintainer review and
manual merge, and post completion/release details without waiting.
