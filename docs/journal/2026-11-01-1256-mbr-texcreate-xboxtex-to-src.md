# texcreate.cpp and xboxtex.cpp build from src/

Chunk #10 (RWMBR/SDK/driver/mbr), a second deep-dive session after #1076, with the assertions build of the compiler.

## Done

- `src/RWMBR/SDK/driver/mbr/texcreate.cpp`: 10 of 10 (was 9 in `wip/`). `GetDataAsMips` (706 against 720) matched
  once the lastImage offsets group the column term, `lastImage + ((y * 2 + 1) * lastWidth + (x * 2 + 1)) * 4`.
  `-debug-only=loop-reduce` showed LSR narrowing a too-complex search space by keeping `lastImage` as the shared
  register; with the column grouped (or written first, or the terms scaled separately: all three match, the line
  table can't tell them apart) it picks the original's per-row bases and `{0,+,8}`. The second loop is now
  `while (true)` with the halving in an if/else-break (line 135's `||` is at two tabs, like line 111's) and the next
  level starts at `lastImage + curWidth * curHeight * 4` (line 191's columns); neither changes the code.
- `src/RWMBR/SDK/driver/mbr/xboxtex.cpp`: 4 of 4 (was 3 in `wip/`). `DecodeDXTColorBlock` (932 against 874): the
  OR section's addresses were GVN scalar PRE. A conditional block around the 3-colour arm's alpha stores (always
  true, `if (doColorCompare)`) gives the OR section a third predecessor without them and PRE gives up; the shared
  section then indexes `pixels[pitch * k + x]` like the alpha stores (the original's `(pitch << 3) | 4` for the odd
  column is InstCombine's `or`). Code and fullAlpha's lexical block ranges match exactly. The guard is a FAKEMATCH
  (#1081): its condition left no code and the columns put the alpha stores at the else's depth. The alpha
  selects are written `(dxtBlock[k] & m) == m ? 0 : fullAlpha` (the load's column is one after the condition's).
- `wip/RWMBR/SDK/driver/mbr/DXTTextureSwizzler.cpp` unchanged at 13 of 15; its first comment has what was tried.
  Both units moved with `make` identical on the first build (no data, COMDAT set unchanged).

## Learned

- Symptom staged: `lsr-formulae-from-index-grouping.md` (4.5); `hoisted-field-address-from-gvn-pre.md`'s xboxtex
  paragraph is now resolved (a conditional block defeats scalar PRE; `else if` folds too early to).
- Texture16's DXT1 loop in the original is peeled by GVN load PRE (the first call takes the newFormat value just
  stored, later ones reload at the bottom); ours reloads every iteration. That, not the Max/pitch statements, is
  likely the thread to pull for its register allocation (unconfirmed).
- The RQTexture overload's UNC switch: a `goto` into the outer default turns our select into a branch, but the
  compare stays `(x >> 1) == 0x41f9`; the original's two `cmp`/`cmpne` look like two separate equality branches
  if-converted late (unconfirmed what source keeps them apart until then).

## Next

- #10: DXTTextureSwizzler's `CreateUncompressedTexture16` (1260 against 1216) and `wrapped_glCompressedTexImage2D`
  (same size, a `config/nonmatching.csv` candidate once 16 matches); then the unit can move to `src/`.
- #1081: a guard shape for xboxtex's alpha stores that the columns support.
