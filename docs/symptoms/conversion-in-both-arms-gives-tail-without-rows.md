# A join block with no rows: the same statement in both arms

Family: 4.11

**Symptom:** the bytes match, or nearly, but the block after an `if`/`else` has no rows of its own: its first
instructions sit under a `file:0` row and its stores under a line of the `else` arm, and no line after the `else` has
a row. Ours, with the statement after the `if`, has rows there.

**Try:** the statement in both arms. InstCombine runs before the inliner: it moves the arms' stores into the join
and folds `phi(a / PI, b / PI)` into one instruction with a merged location, null when the two differ, even for an arm
whose value only later turns out constant. `BoneNode_c::QuatToEuler`: `euler->z = (atan2(sz, cz) * 180.0f) / PI` in
both arms, with `sz = 0.0f` and `cz = 1.0f` in the `else`, leaves an `fdiv` of zero in the join. A multiplication
left in the `then` arm at its `}` is the same fold, `FoldOpIntoPhi` once the other side is a constant.
