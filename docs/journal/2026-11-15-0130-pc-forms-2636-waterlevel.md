# PC forms: #2636, CWaterLevel::AddWaterLevelTriangle

## Done

- `CWaterLevel::AddWaterLevelTriangle`'s three branches now store all three indices in each inner arm, `ThirdIndex`
  last, with nothing between the outer and the inner test, as #2636 proposed (the PC form, gtasa-pc-matching#2550).
  Same bytes on armv7 and arm64 (58/58 in the object, both whole builds identical).

## Learned

- The original's rows: outer test at 957, inner test at 959 (only the `{` between them), and each inner then-arm's
  merged select at the `}` five lines after its `if` (959 -> 964:3, 974 -> 979:3, 990 -> 995:3): three statements per
  arm. Ours now has the same spacing (445 -> 447 -> 452:9). Before, a `ThirdIndex = ...;` sat between the two tests
  and the select was four lines after the inner `if`.
- `dwcmp -a --types --inlined --scopes --loclists`: the function goes from `order:Vtx1,Vtx2,Vtx3,FirstIndex,
  SecondIndex,ThirdIndex` to OK.
- Not explained: the original's third branch has its inner test at 990, one line further from the `else` than this
  layout gives (a blank or comment line there, unconfirmed). Line spacing outside the rows doesn't change the bytes or
  the DWARF.

## Next

- Nothing left on #2636.
