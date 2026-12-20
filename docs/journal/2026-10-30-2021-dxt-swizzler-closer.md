# DXT swizzler closer pass (#10)

## Done

- `wip/RWMBR/SDK/driver/mbr/DXTTextureSwizzler.cpp`: 10 → 11 of 15. `wrapped_glCompressedTexImage2D(GLenum, ...)`
  matches: the RGBA `glTexImage2D` call is the then-branch (line 1086 right after the test on 1085), so the test is
  `newFormat != GL_UNSIGNED_SHORT_5_6_5`. With the RGB call first, two argument stores were scheduled the other way
  round.
- The RQTexture overload's UNC format choice is now a switch: line 984's row is at the statement's column, not
  at a condition's. It makes no difference to the code: ours folds the two cases into `(internalformat | 1) == DXT5`
  with a select, the original keeps two compares and branches. Splitting the cases, reordering them, listing the
  DXT1 formats or dropping the default's break all give the same code.
- `texcreate.cpp` and `xboxtex.cpp` unchanged (their near-misses are size differences from register allocation and
  address forms, see their first comments).

## Learned

- When the then- and else-branches of an `if` make the same call with different constants, the branch order can
  still decide the argument stores' schedule. The line table says which call is the then-branch.

## Next

- The RQTexture overload: what keeps the original's two compares (maybe the PVR case falling through into the UNC
  case changes how the blocks are laid out).
