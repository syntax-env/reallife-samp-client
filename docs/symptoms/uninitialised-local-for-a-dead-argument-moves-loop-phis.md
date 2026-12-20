# An uninitialised local for a dead argument moves a loop's phis

Family: 4.9

**Symptom:** two zeroing `movs` in a loop's preheader come out the other way round (`movs r0, #0; movs r5, #0`
against the original's `movs r5, #0; movs r0, #0`), far from anything the change touched, after a statement that
reassigned a local is rewritten so that local has a single store (here `t = ease(t); src.x = lerp(t) ...` became
`src = CVector(EASE(a.x, b.x, t), ...)` in `CCam::Process_DW_BirdyCam`). `tools/m2rorder.py` shows why: `t` now takes
mem2reg's quick path, which reorders the list it walks and so the loop's phis. `dwcmp` meanwhile lists
`extra:nearClip`, a `float nearClip;` the draft passes uninitialised to a parameter the callee never reads
(`Finalise_DW_CineyCams`), to give the call site "nothing" in that slot.

**Try:** drop the uninitialised local and pass a constant: dead argument elimination turns any side-effect-free
argument of an unused parameter into `undef` (decompiling.md §4.4), so the call site is unchanged, the DWARF loses the
local the original doesn't have, and the quick-path alloca it added goes too. `m2rorder.py --search` listed
`delete %59` (nearClip) among the changes giving the original's order, and the function matched again on both
builds. Check `extra:` locals in `dwcmp` before hunting for another source shape.
