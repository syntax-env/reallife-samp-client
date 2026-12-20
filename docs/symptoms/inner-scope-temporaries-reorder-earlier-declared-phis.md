# Inner-scope temporaries reorder the phis of earlier-declared locals

Family: 4.9

**Symptom:** two locals assigned in both arms of an `if`/`else` (or carried by a loop) come out with their phis, and
so their selects or registers, in the other order. That happens on arm64 only in `CPointLights::RenderFogEffect`
(`Strength`'s and `Size`'s `fcsel`s swapped). Declaring them in the order the DWARF contradicts fixes it, and
`tools/m2rorder.py --search` finds no single change to the population that does it in the DWARF's order.

**Try:** declare the function's scalar temporaries where the DWARF declares them. mem2reg takes SROA's allocas in
reverse declaration order, and each quick-path alloca (one store, or used in one block) it removes is replaced by the
list's last entry, the earliest-declared one. With a dozen one-block temporaries declared in the inner scopes (late),
the early locals are pulled forward in declaration order, so `Strength` (declared first) is processed first and its
phi goes last. The original declared its temporaries at function scope (`RelX`, `Dot`, `LengthRelSqr`...: lines
367-371, before `OurFoggyness` 372 and `EFFECTSIZERADIUS` 378). Declared there, they sit at the end of the list, the
pull stops before the two, and they're processed in list order: `Size` first, so `Strength`'s phi comes first. That
matched both builds in the DWARF's order (#1961). Several declarations moved at once, so a search for single changes
can't find it. Compare the DWARF's declaration lines (`tools/locals.py`) with the draft's scopes before trying a
by-reference stand-in.
