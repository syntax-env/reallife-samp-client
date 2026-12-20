# 2026-11-05: arm64, Entity and ColModel link (wave 10)

**Done:** `Entity.o` (#1850) and `ColModel.o` (#1808) link from source on arm64 (their rows left
`config/nonmatching-arm64.csv`); `make` and `make ARCH=arm64` are identical. Collision.cpp (#1807) and
ControllerConfig.cpp (#1848) were claimed by the maintainer while this session ran, so the fix found for
`TestLineBox_DW` below is written here and not applied.

- **`CEntity::CreateEffects`** (the roadsign case's three `C2dEffect::Roadsign_Get...FromFlags` calls): the
  original's bare `ldrh w0` means clang loaded the argument as a zero-extended `i16`, which it does only when the
  struct's LLVM type is `{ i16 }` (`EnterStructPointerForCoercedAccess` in `CGCall.cpp` enters a first element as
  large as the struct, then `CoerceIntOrPtrToIntOrPtr` zero-extends). Three 2-bit fields give `{ i8, i8 }` and the
  `i64` coercion temporary that SROA carries around the effects loop. `CRoadsignAttrFlags` (2DEffect.h) gets an
  unnamed `uint16 : 10;` after its three fields: unnamed bit-fields aren't in the DWARF, the size stays 2, and with 9
  or more bits the storage is an `i16`. Width **unconfirmed** (3 to 10 all give `{ i16 }`). 2dEffect.cpp, the only
  other user, keeps 34/34 on arm64 and armv7's `make` is identical.
  `docs/symptoms/arm64-by-value-struct-argument-keeps-stale-upper-bits.md`.
- **`CColModel::AllocateData`**: `size = align4bytes(size);` after the vertex term. Line 573 of the original has no
  rows between 572 (vertices) and 574 (triangles); every term is a multiple of 4, so the rounding folds away and
  leaves no code and no inlined-subroutine entry, but until InstCombine folds it the `i64` sum isn't one tree, and
  Reassociate keeps the source order `((sel + lead) + box) + vert) + tri` (ours widened the whole chain to one `i64`
  tree and sorted it by rank). `offset` is rounded the same way after the vertices (607/608).
  `docs/symptoms/arm64-unreassociated-sum-shows-a-folded-align.md`.

**Found, not applied (#1807, held by the maintainer):**
- **`CCollision::TestLineBox_DW`** matches arm64 (672/672 bytes; armv7 keeps 61/61 by `funcdiff.py`, not checked in
  `make`) with every term of `s` and `e` written as a shift pair:

  ```cpp
  int32 s = ((p[0] >> 31) << 1) | ((p[1] >> 31) << 3) | ((p[2] >> 31) << 5) | (p[3] >> 31) | ((p[4] >> 31) << 2) |
            ((p[5] >> 31) << 4);
  int32 e = ((p[6] >> 31) << 1) | ((p[7] >> 31) << 3) | ((p[8] >> 31) << 5) | (p[9] >> 31) |
            ((p[10] >> 31) << 2) | ((p[11] >> 31) << 4);
  ```

  The original's columns put each term's `and` before its `lsr` (2213: `and` 17, `lsr` 22; 36/41; 55/60...): the IR
  keeps `shl (lshr x, 31), k`, and instruction selection makes it `lsr; and` at the two operators' columns, except
  `e`'s first term, which meets `p[9] >> 31` and becomes `extr` (with `& mask` terms it's `bfxil`). Changing only
  `e`'s first term matches too (`<< 1`, `* 2`, or without the inner parentheses), but the columns say every term had
  this form; `<< 1` against `* 2` is not settled by them (the spacing of the original's text isn't recovered).
  `docs/symptoms/arm64-extr-shows-a-shift-pair.md`.

**Not looked at further:** the four triangle functions (#1807) and ControllerConfig's two functions (#1848), held by
the maintainer. For `GetControllerSettingTextKeyBoard`, the DWARF declares `int i` on its own line (3944) three lines
before the clearing loop (3947), unlike our `for (int i = 0; ...)`; `int i;` there and `for (i = 0; ...)` changes
nothing on arm64 (ruled out).

**Next:** apply the `TestLineBox_DW` change in #1807's pull request (run `make` for armv7 too).
