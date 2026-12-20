# One expression spelled oddly gives both builds: it's protecting another

Family: 4.5

**Symptom:** a loop's array indices match on one build only when they're spelled unalike, against columns that say they're alike. The odd spelling shares a subexpression (`x * 3`) with an index that has no rows, because LSR folded it. `_rwOpenGLRasterUnlock` needed `y * nextWidth * 3 + x * 3` for one store and `(y * nextWidth + x) * 3` for the others.

**Try:** diff the IR before LSR (`-mllvm -print-after-all`) between the good and the bad spelling and look for what else changed. A second use of `x * 3` stops Reassociate rewriting `srcPixel`, so the real difference was in `srcPixel`: `((y * 2) * lastWidth + x * 2) * 3`, not `(y * lastWidth * 3 + x * 3) * 2`. An index with no rows has no columns to contradict it, so write it the way the sibling branch does and try the factor orders.
