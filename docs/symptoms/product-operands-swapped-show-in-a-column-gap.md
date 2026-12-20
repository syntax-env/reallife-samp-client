# A float difference's sides or a product's operands: the columns, not the register allocation

Family: 4.6

**Symptom:** a function of the original's size where a block's registers are rotated around a join (phis, `mov
v`) and several experiments on declaration or phi order change nothing. Read the block after the join: it also has
two `fsub`s or `fsub`/`fmul`s in another order, with the same four destination registers, which a pure register tie
wouldn't do. `tools/lines.py --cols` gives each operator a column: the original's `-`s sit at other offsets from ours,
and `(a - b) * (c - d)` with the two factors written the other way round moves them by whole operands. The `*`'s
operand order in the code doesn't show it: Reassociate sorts it, so `fmul` looks the same either way.

**Try:** count the line from the columns (`docs/symptoms/columns-spell-the-statement.md`) and write the factors in that
order. An offset of one, repeated on every line, is an extra pair of parentheses around the whole left side, not a
longer name: `if (((a - b) * (c - d) - (e - f) * (g - h)) < 0.0f)`. The scheduler breaks its ties by the original
instruction order, so the reordered `fsub`s move slot indexes the allocator ranks intervals by (**unconfirmed**, not traced). The four triangle
functions of Collision.cpp (#1807): `(fVertex3A - fVertex1A) * (fInterB - fVertex1B)` for `(fInterB - fVertex1B) *
(fVertex3A - fVertex1A)`, and the same in the second product; two matched at once and the other two needed the DWARF's
declaration order as well. Armv7 matched either way, so it couldn't tell.
