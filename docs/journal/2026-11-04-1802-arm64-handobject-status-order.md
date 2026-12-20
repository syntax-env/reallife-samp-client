# 2026-11-04: HandObject constructor statement order on ARM64 (#1869)

**Done:** moved SetStatus(STATUS_SIMPLE) and SetUsesCollision(false) before the two direct
entity-flag assignments in CHandObject's constructor. No header, type, ABI conditional or workaround
was added. The constructor now matches ARM64's original 400 bytes; ARMv7 remains matched.

**Evidence:** original ARM64 constructor inline call sites put SetStatus on HandObject.cpp line 59
and SetUsesCollision on line 60, followed by merged flag stores attributed to line 62. The original
loads the status byte at+0x104 and the entity flags at+0x108; the old source reversed those loads.
The corrected order gives both. PreRender already matched and its declarations/layouts were checked;
no loop or layout change is warranted. This is another application of the existing statement/store
order findings, not a new compiler workaround.

**Unit verification:** Windows NDK r15c, all 8 emitted function symbols on both targets match
(1572/1572 bytes including constructor aliases on ARM64;1186/1186 on ARMv7). There is one newly
matched unique constructor, not two gains from its C1/C2 aliases. Constructor dwcmp checks with
loclists/types/scopes/frame report no discrepancies on either architecture. The stock ARM64
arm64link.py check passes 1/1 for HandObject and removes only its fallback row. BreakObject remains
on issue #1869, so this is Part of #1869.

**Full integration:** rebased onto main `318ec457`. The full ARMv7 build/report passed:
15,682/15,682 functions and 3,979,688/3,979,688 counted bytes matched and linked, with zero
nonmatching bytes. The full ARM64 `make -j2 ARCH=arm64 compare` also passed byte-for-byte,
with 484 units linked from source (one more than this base). Direct cmp passed for both outputs.
ARM64 still uses the project's remaining fallback pieces; this is not a claim of ARM64 source
completion. Formatting and git diff --check pass. The Nix/bubblewrap verify-pr wrapper was not
run because this VPS lacks Nix/direnv; verification used Windows NDK r15c through Wine 6.0.3.
An initial parallel ARMv7 invocation stopped at Trailer.o with compiler exit1 and no diagnostic;
a serial retry completed identically, without changing Trailer or other unrelated source.

**Environment:** the VPS previously had only the ARMv7 platform/runtime portion of NDK r15c.
Installed the missing ARM64 API 24 CRT/shared-library stubs and the pinned aarch64 ld.bfd from the
official r15c archive using range requests (9.6 MB rather than the entire archive). No toolchain
files were committed. Sparse extraction checked ZIP entry CRCs; it did not verify the whole archive
SHA256. Game originals remain untouched.
