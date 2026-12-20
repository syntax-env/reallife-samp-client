# 2026-11-06: RwIm3DSetTransformPipeline without its local (#484)

**Done:** `RwIm3DSetTransformPipeline` no longer has the `globals` local the DWARF lacks. It's now an if/else through
`RWIM3DGLOBAL`, the NULL arm first, with one dead read at that arm's head, still marked FAKEMATCH: both binaries match
it, but neither can show which statement stood there.

**Learned:**
- The earlier rounds' "both arms start with the address" is right, but it doesn't take an address-first assignment:
  the other arm just has to start like `X = pipeline`, `load pipeline, E, offset, address`.
  `(void)(pipeline != X)` does, which only one arm needs.
- The store isn't merged by SimplifyCFG or MergedLoadStoreMotion but by InstCombine's `SimplifyStoreAtEndOfBlock`,
  once EarlyCSE has given both stores one pointer, which settles the arm order: `if (pipeline == NULL)` with the
  platform arm first. With the arms swapped (identical IR before InstCombine) the platform load has already become an
  `i32`. That's the only part of the form the binary fixes on its own; the 1001 to 1007 line gap fits it with a
  comment or a few lines before the assignment.
- `pipeline` isn't assigned in the original: its location range ends right after the load that overwrites its register
  (armv7 `[+0, +0x22)`, arm64 `[+0, +0x24)`). `pipeline = X = P` matched every instruction with a longer range. Ours
  now has the original's ranges on both architectures.
- Why a dead read in the `pipeline` arm (the parked experiment) failed: nothing in the entry block survives. InstCombine
  sinks the hoisted address into the one arm left using it. Details in
  `docs/symptoms/two-stores-merged-by-instcombine-depend-on-arm-order.md`.

**Unconfirmed:** the dead read's form. `(void)(pipeline != X)`, `pipeline == X`, an empty `if` and `__builtin_assume`
give the same code and location lists (all but `__builtin_assume` the same rows too); `X != pipeline` doesn't. To find the real statement, look for what would
compare the parameter with the current pipeline at the head of the NULL arm.

**Next:** the FAKEMATCH stays open for the dead read.
