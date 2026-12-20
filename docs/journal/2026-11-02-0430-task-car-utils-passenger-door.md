# TaskCarUtils (#171): GetNearestCarPassengerDoor matches (FAKEMATCH), 39/41

## Done

- `CCarEnterExit::GetNearestCarPassengerDoor` matches. It was 1092 bytes against 1008. It needed `else` branches
  on the tandem branch's second door (each re-stores `v2DToBackRight`'s 999.0 default) and that door's innermost
  test inverted. That shape is a FAKEMATCH, #1285. The draft is 39/41 and stays in `wip/`, because
  `GetPositionToOpenCarDoor` is still 4 bytes short (904/908). `ProcessPed` is unchanged (same size, three
  register/scheduling spots).
- `#1279` merged; this branch is on top of it.

## Learned

- **The `cmp`/`movne` normalisation of a bool comes from InstCombine's phi slicing**
  (`docs/decompiling.md` §4.8, the `bFreeDoor` row, extended). A `trunc` of an `i8` bool phi is put in each
  incoming block. With one user it is narrowed into the phi; with several it becomes `icmp ne`. The original's single
  normalising block means several failing paths had blocks of their own, tail-merged in codegen. Nested `if`s
  without `else` put the truncs in the test blocks: 84 bytes. An `&&` chain with one `else` gives a single-use
  trunc and no normalisation: 1012.
- With the `else`s in place, two things were left: `cbz r0` against `cmp r0, #1; bne` after
  `IsRoomForPedToLeaveCar`, which is block order (§4.2: the failing block has to come next in IR order, so the
  innermost test is inverted), and the float register colouring (member stores in the `else`s match, a `CVector2D`
  temporary doesn't). Adding the same `else`s to the first door or the front door changes nothing, so the source
  can't be told apart there.
- `GetPositionToOpenCarDoor`: with line 883 written AnimGroup first
  (`AnimGroup == 101 && (iDoor == CAR_DOOR_RR || iDoor == CAR_DOOR_LR)`) and the rear test spelt out at 898,
  `-mllvm -phi-node-folding-threshold=1` (diagnostic) keeps the front test a branch as in the original, and the
  iOffsetType part comes out the same. The original's front-test diamond therefore costs one instruction more than
  ours at the module-level SimplifyCFG. The source shape behind that wasn't found: the forms tried (`= 2` default,
  nested `else`, `!(...)` conditions, a ternary for the blend offset) all stay at 904.
- `ProcessPed`'s translate stores: lines 2721 and 2723, both at column 12 with 2-tab indentation. That means an
  8-character left-hand side before ` =`. No local in the DWARF fits, and `matNew.GetTranslate().x =` doesn't (its
  `=` lands at column 33 in our 4-space draft, as calibrated). Not decoded.

## Next

- #1285: the original text of the tandem doors (the test lines' last-branch columns 68/71/88 look like `&&` columns).
- `GetPositionToOpenCarDoor`: what makes the front-test diamond more expensive at the module-level SimplifyCFG
  (`-print-after-all`, pass 13); then line 951 and the r4/r5 swap.
- Once that is 908 bytes, move the unit to `src/` with `ProcessPed` (and `GetPositionToOpenCarDoor` if it's still
  different) in `config/nonmatching.csv`.
