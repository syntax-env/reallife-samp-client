# A clamp written as a ternary is a one-line if/else

Family: 4.2

**Symptom:** the code around a `cond ? a : b` assignment differs, or only a strange spelling of a nearby test gives it (`curHeight - 1 == 0`), and the same statement's compare is at a column the ternary can't reach: the `cmp` a few columns into the line, the second operand far along it.

**Try:** count the columns for `if (x>2) x = x >> 1; else x = 1;` on one line. `ReadTextureDataRaster`'s halving has `>` at 543:16 and `>>` at 543:42, one line's `if (curHeight>2) curHeight = curHeight >> 1;`, and with the if/else the plain `curWidth == 1 && curHeight == 1` matches on both builds (with both as ternaries, 0.930 on arm64). The `csinc` looks the same either way, so only the columns and the code around it tell them apart.
