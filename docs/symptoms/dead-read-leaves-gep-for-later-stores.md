# A dead read earlier in the function decides a later run of member stores

Family: 4.3

**Symptom:** armv7 only. A run of `x += ...; y += ...; z += ...` on a member (an inlined `operator+=`) has every
instruction but in another order: the original's three `fadd`s and loads come out y, z, x where ours are x, y, z, the
stores come out the same, and the line table says the stores are `operator+=`'s, so a temporary assigned back (which
matches the bytes) is wrong. Moving the stores after the third `fadd` in the IR, or the loads before the first store,
matches too, but no source does that.

**Try:** move the `.y`/`.z` GEPs in the optimised IR (§5) to a block that dominates the site. If that matches, the
original had an earlier read of those fields that left no code: the dead read's GEP survives EarlyCSE, the later GEPs
fold into it, and CodeGenPrepare then sinks them as `add this, 376` rather than `add (add this, 372), 4`. The DAG
combiner's `isAlias` only sees a base and offset in the flat form, so which load and store chains it frees, and when,
changes, and with them the final TokenFactor's order, which the scheduler emits in reverse. Look for a local the DWARF
lists with no location and no assignment in the draft. `CCam::Process_1rstPersonPedOnPC` (#2032): `CVector TempTorsoVec
= TorsoPos - Source;` about 90 lines before `Source += 0.4f * Front;`. `CVector TempTorsoVec = Source;` isn't enough:
a whole-struct copy is a `memcpy`, with no field GEPs.
