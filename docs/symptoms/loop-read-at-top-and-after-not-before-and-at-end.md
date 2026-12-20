# A loop's read at the top and after it, not before it and at the end of the body

Family: 4.5

**Symptom:** the loop is 8 bytes short with its phis the other way round, and in the original the loads of a value the
loop reads sit under line 0 rows. Moving a local's declaration fixes the size but swaps a float operand further on.

**Try:** read the value at the top of the body and again after the loop, not before the loop and at the end of the
body. The body and the exit then start with the same loads, which appear to be hoisted into the old loop header
(inferred from the result; SimplifyCFG wasn't traced), and that keeps a `+ 1` GEP alive with two users, which changes
the header's phis and Reassociate's ranks. `ImageResampleGetSpan`: `RwRGBARealFromRwRGBA(&rrAdd, rpSpan);` first in
the `while` and after it, with `rpSpan++` before the loop. Several earlier passes had looked for an IR or GEP shape
instead; it was a statement in the wrong place.
