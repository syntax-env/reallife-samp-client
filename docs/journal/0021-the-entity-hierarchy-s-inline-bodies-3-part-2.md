# 2026-10-22: The entity hierarchy's inline bodies (#3, part 2)

**Done**

- Every inline function the #3 headers define now has a body (about 600 counting template instances; 117 headers,
  all passing `--check-src`, 25/25 vtables, the library still identical). Confirmed through ~40 reproduced users and
  the out-of-line copies of the in-class virtuals; table in [headers.md](headers.md#hand-written-headers).
- New tools: `tools/inline_code.py` (an inline's code inside its users, from the DWARF's inlined-subroutine
  ranges), `tools/refheader.py` (start a header from the reference), `tools/gotrefs.py` (the globals a function
  loads), `inline_users.py --code`.

**Learned**

- In-class virtuals have out-of-line copies: emitting the class's vtable in a probe (defining its key function)
  compares them all at once with `funcdiff.py`.
- An explicit `inline` keyword on an in-class definition raises clang's inlining threshold; the original relied on
  it (`CCamera::IsSphereVisible`).
- `CVector(const RwV3d &)` initialises its base; a file-static global is addressed PC-relative; a loop's bound
  being a parameter or a member changes the code; a switch's default through a variable differs from a return.
  Details in headers.md.

**Next**

- PR #210 for review; then #4 (core systems), and the `cleanup` issues.
