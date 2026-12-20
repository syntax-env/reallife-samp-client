# Frontend_PC's DrawControllerBound: the LSR difference is a use-list order (#57)

## Done

- `wip/Code/FrontEnd/Frontend_PC.cpp` (still 19/20): declared the locals the DWARF lists that the draft lacked
  (`ArraytoClear` in `CheckRedefineControlInput`, `ErrText` in `DrawContollerScreenExtraText`, `CenterOfScreen` in
  `CentreMousePointer`), so `tools/dwcmp.py` passes for every function. TopBox's test is written
  `ListSelection == OptionProcessing`, as the line table's columns have it. None of this changes the code.
- Narrowed `DrawControllerBound`'s last difference (LSR bases the row-Y IV on `StartingYPos` instead of
  `StartingYPos + 1`) to one IR property and wrote it in the draft's first comment.

## Learned

- The only IR difference that matters is the order of the loop counter's phi's use list. A `uselistorder` that puts
  the TopBox `mul` before the latch's `add 1` (IR surgery on our optimised IR, compiled with
  `-Xclang -disable-llvm-passes`) matches 1948/1948. Swapping `%41`'s or `%21`'s use list doesn't.
- To see how a use list evolves, compile the frontend IR (`-S -emit-llvm -Xclang -disable-llvm-passes
  -Xclang -emit-llvm-uselists`) again with `-mllvm -opt-bisect-limit=N` for each pass number that names the
  function (`-mllvm -opt-bisect-limit=100000` lists them). Then decode the `uselistorder` directive: the k-th use in
  reverse textual order gets key `Indexes[k]`, and the list is sorted by key. Here:
  - Reassociate always relinks the `mul`, because `canonicalizeOperands` swaps it and the tree rewrite swaps it back
    whenever its operands' ranks differ.
  - LoopRotate's SSAUpdater reverses the whole list.
  - SimplifyCFG removing the latch's merge phi relinks the `add`.

  None of the source shapes tried changes that sequence. The draft's comment lists them.
- `CheckRedefineControlInput`'s FAKEMATCH (#847) stays. Testing `JoyButtonJustClicked` first doesn't match. Line
  2301's single column (35) is the first `||`'s if the first operand is 24 characters long (5 tabs, condition from
  column 10). Neither `MouseButtonJustClicked` (22) nor `*pControlEdit != rsNULL` (23) fits, so that is still open.

## Next

- `DrawControllerBound`: find a source shape that leaves the `mul` newer than the `add`, for example one where
  something after SimplifyCFG (IndVarSimplify, a jump-threaded clone of the TopBox block) relinks the `mul`, or
  where LoopRotate doesn't reverse the list.
