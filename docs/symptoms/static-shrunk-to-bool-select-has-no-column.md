# A bool-looking static's `?:` has no column of its own

Family: 4.8

**Symptom:** every byte matches, with a 1-byte static tested as `static_var ? A : B`, but the line table has the
load, the `cmp` and the conditional move on the statement's operator column, and the constant's `mov` on line 0.
Ours has rows for the ternary's own column, on both architectures. `tools/lines.py --cols` shows the extra rows.

**Try:** the static is a plain int holding two values, not a flag: GlobalOpt's shrink to `i1` turns each load into a
`select` of those two values at the load's location. The DWARF's type (`int`, 1-byte symbol, `[no location]`) gives
it away. `CMenuManager::DrawBackground`'s `static int dir;` with `anim_x -= dir ? 1 : -1;` and `dir = true/false` is
really `static int dir = -1;`, `anim_x -= dir;`, `dir = 1;`, `dir = -1;`. `anim_x += dir` with the opposite signs
gives an `add` and doesn't match; the `sub` picked the form (#1106).
