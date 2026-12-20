# One row and column for a whole compare chain is a macro

Family: 4.11

**Symptom:** same bytes, but the original's line table puts a test's load, mask, first compare and branch on one row
at one column, then the other compares on `0:` that column; ours splits them: the load at its macro's column and the
compares at the `switch` keyword's (a `switch` on the value) or the `||`'s (an `if` chain written out, which
SimplifyCFG turns into a switch).

**Try:** the whole test as one expression macro, `if (RASTERHASALPHA(raster))`: clang gives every instruction of a
macro expansion the expansion's location (`SortPolygons` in bameshop, #2445: `(RwRasterGetFormat(r) & MASK) == 1555
|| ... == 4444 || ... == 8888`, whose format load and compares the original has at 261:21). `WaveFunc`'s
`DEGTORAD(tBig)` is the same on a smaller scale: its `* PI` and `/ 180.0f` on one column.
