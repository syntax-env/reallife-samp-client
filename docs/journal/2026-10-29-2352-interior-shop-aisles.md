# 2026-10-29: InteriorShop's Shop_FurnishAisles (#142)

## Done

- Set up a new contributor machine (openSUSE Tumbleweed with the distro's Nix, not NixOS): `make` is identical to
  the original there.
- Took chunk #142 (Code/Interiors 3/3), whose only unit left is `InteriorShop.cpp` with one function,
  `Shop_FurnishAisles`. Its last two `AddGotoPt` calls now take `left + i` (`i` is declared outside its loop, line
  492, because it's used after it): that gives the original's `mov.w sb, #3` and its `m_width - 3` in the exit
  block, and takes the function from 572 to 576 bytes (the original 600), from 0.72 to 0.83 of its instructions
  aligned (`tools/idiff.py`). Still 9 of 10; the unit stays in `wip/`.

## Learned

- The one difference left is case 0's test: the original folds `height <= 0` (a flag hoisted out of the i loop)
  into `i == width - 1` with `orrs`. In ours SimplifyCFG merges case 0's test with its j loop's rotated guard
  before GVN, InstCombine inverts the guard (one use) into the early return's own compare (`m_depth <u 8`), and GVN
  folds it to false. Our optimised IR with that test written as `or (i == width - 1), (xor G, true)`, G being the
  guard cases 1 and 2 share, compiles to 600 bytes with the original's structure. So the original negates a
  compare that has other uses, or merges after GVN; no source shape tried gets there (the draft's first comment
  lists them).
- Compiling hand-edited IR (`tools/cc.sh --c f.ll f.o`) tests what the original's IR must have been; it reruns
  `-O2`, so the edit must survive the pipeline (`docs/decompiling.md`, under the symptom table).
- Symptom: `docs/symptoms/loop-index-used-after-the-loop.md`.

## Next

- Find a source for case 0 that keeps the flag: something that delays SimplifyCFG's merge of case 0's test past
  GVN (the guard's exit block is empty at pass 41) or gives the negated guard a second use. Then the unit moves to
  `src/` and #142 closes.
