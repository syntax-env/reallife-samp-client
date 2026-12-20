# 2026-11-06: FAKEMATCH #2032: `Source += 0.4f * Front;`, from a dead read 90 lines earlier

**Done:** `CCam::Process_1rstPersonPedOnPC` has the `operator+=` both DWARFs record, and no FAKEMATCH there. The fix
wasn't at the site: `CVector TempTorsoVec = TorsoPos - Source;` replaces `CVector TempTorsoVec;`, right after
`GetBonePosition`. `Vector.h` is unchanged.

**Learned:**

- The earlier journal's "all three stores after the third `fadd`" was one way of reaching the DAG the original has,
  not the cause. Of the 280 IR orders of the three loads, adds and stores that keep the loads in x, y, z order (the
  .ll's numbering refused the rest), 95 give the original, the plain "loads first, then add and store each" among
  them, and in all of them y's load comes before x's store. None is the order `+=` gives, and nothing in the
  pipeline reorders it.
- The real difference: with `+=`, y's and z's GEPs were in the same block as the site, so their addresses reach the
  DAG as `add (add this, 372), 4`. Moving those two GEPs (and only those) to an earlier block gives the original with
  the natural IR order: CodeGenPrepare then sinks them as `add this, 376`, and the combiner's chains end in a
  TokenFactor with x, y, z in order (z, y, x before), which the scheduler reverses. Checked in the DAG dumps
  (`-debug-only=isel,dagcombine`).
- The original's `TempTorsoVec` and `TorsoLength` (lines 5102, 5103, no location) are where the read fits: they sit
  right after `Source` is assigned, in a block that dominates the site. `docs/symptoms/dead-read-leaves-gep-for-later-stores.md`.
- Which read is **unconfirmed**: `TorsoPos - Source`, `Source - TorsoPos`, and either with `float TorsoLength =
  TempTorsoVec.Magnitude();` give the same code and the same `dwcmp --loclists --inlined --types --frame` and line
  rows (armv7 all, arm64 for `Source - TorsoPos` with `Magnitude`). `CVector TempTorsoVec = Source;` doesn't match:
  it's a `memcpy`, no field GEPs. A `Source` read with field GEPs is what's needed, nothing more.
- `dwcmp --scopes` and a diff of the location ranges show older differences in this function, the same before and
  after this change, on both architectures: the original puts every non-static local in a lexical block covering
  the body (from `+0x10`, first line 5017), which ours lacks; `AlphaStep`, `AlphaMultiplier`, `BetaStep` and
  `BetaMultiplier` change value at `+0x3a` (ours `+0x4c`); and three register ranges around `+0x30c..+0x404` end
  earlier in ours or are in one piece where the original's are in two. Not investigated: none changes the code.

**Decided:** the read in `TempTorsoVec`'s initialiser is marked FAKEMATCH and tracked in #2196 with the other
unconfirmed stand-ins (user decision, 2026-11-05): the DWARF lists the local and nothing contradicts a read there, but
its form is unconfirmed. `Source += 0.4f * Front;` itself is not a workaround, so #2032 closes.

**Next:** the lexical block and the location ranges above, if a DWARF match of this function matters.
