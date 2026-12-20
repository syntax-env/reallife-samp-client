# 2026-11-05: arm64 Audio, Clothes and Effects, wave 9 (#1763, #1766, #1838, #1871)

**Done** (armv7 `make` identical; `make ARCH=arm64` identical with the two rows dropped)
- `ClothesBuilder.cpp` links on arm64 (#1871's last unit). `ConstructGeometryAndSkinArrays`' skin loop:
  `BoneIndices *pSrc = (BoneIndices *)RpSkinGetVertexBoneIndices(pSrcSkin);` and `pSrc[j].b0` ... `pSrc[j].b3`, not
  a pointer to the element. The line table said so: the call has its own row on the declaration line (1859:38, the
  call's column) and the `+ j * 4` add has the uses' line (1868:41). With it LSR builds the two offsets in the
  original's registers (`docs/symptoms/indexing-a-pointer-local-sets-the-iv-phi-order.md`). No FAKEMATCH.
- `fxManager.cpp` links on arm64 (#1838's last unit), through a FAKEMATCH (#2034). `TestMatrix`: editing our IR
  showed what the original's must be: in the `up` and `at` blocks, x stored as an `i32 0` and the stores in the order
  x, z, y. arm64 then merges y with z, because a `float` store doesn't take an integer store as a merge candidate
  (`docs/symptoms/arm64-integer-store-left-out-of-a-float-store-merge.md`); every order of three `float` stores
  merges x with y. armv7 needs z before y (which constant lands in r1/r2). The spelling is `*(RwUInt32 *)&...x = 0;`
  then z, then y; the line table says x, y, z on three lines, so it's a FAKEMATCH. Ruled out (none gives that IR):
  chained assignments in every combination, a comma expression, `RwV3d` locals or statics copied in, x copied from a
  static's x. The columns don't fit the plain spelling either (the range test's 37/34/35-column stride per
  component says a macro of the component, 11 characters, `CHECK_RANGE`-like; the stores' `=` sits 10 columns
  further than `pTempMatrix->up.x = ` with two tabs): another spelling of the matrix access, **unconfirmed**.
- `AEVehicleAudioEntity.cpp` (#1766), `GetFreqForPlayerEngineSound`, still 111/112 on arm64, but one of its two
  differences is gone: the `fmin` (ours `fminnm`) is `MIN(1.0, x)` with a `double` `1.0` in both `MIN`s of the
  function (4562 and the bike block's, which CSE merges into the first). InstCombine narrows the double compare to
  a `float` one without fast-math flags, the merge intersects the two compares' flags, and `1.0 < x ? 1.0 : x`
  returns the NaN operand, which `FMINNAN` needs (`docs/symptoms/arm64-fmin-is-a-compare-without-nnan.md`, updated).
  Either change alone doesn't do it. Also from `tools/dwcmp.py --loclists`: `PitchWithHeightAdj` and `BikePitchAdj`
  start at `= 0.0f` (the original's lists begin with a constant 0), the bike's `fabs` is `0.12f * ABS(...)` (the
  `*` at 4567:56, `ABS` at :58; no inlined `CMaths::Abs`), and the REV case and the AC single-gear arm are one
  statement each (`Freq = AE_PLAYER_REV_BASE_FREQ + (0.2f + ...)`, the REV rows 4579:36/4580:30/4581:23 are one
  statement over three lines): with them `Freq`'s location list equals the original's. None of these changes bytes.

**Left**
- `GetFreqForPlayerEngineSound`: `s4`/`s5` swapped in the `AE_SOUND_PLAYER_CRZ` case (`m_CrzCount` and the `1.0`
  of `AE_PLAYER_CRZ_SINGLE_GEAR_FREQ`). Not the select's form (`if`/`else`, default then `if`, `!m_bSingleGear`,
  ternary: the ternary breaks armv7), not the `m_CrzCount * INC + Freq` operand order (five forms) nor the wheel
  spin term's (four). The IR round trip doesn't reproduce this function on arm64 (225 instructions against 214, a
  constant load hoisted), even with `contract` on every `fmul`/`fadd`/`fsub`/`fdiv`: the IR method needs that fixed
  first.
- `CAEPedlessSpeechAudioEntity::Initialise` (#1763): not changed. The natural order compiled again: arm64 matches,
  armv7 puts the bools' byte store first and their word store last (the original: word, byte, `m_bFemale`,
  `m_PedType`, `b_Initialised`), as the earlier journals say.

**Learned**
- For a merge that won't follow any order, try each store's type in the IR before searching orders: the DAG's
  candidate rules depend on the stored type, not on IR order.
- When the same macro (`MIN`) is computed twice and only one has rows, the two are one value after CSE, and the
  flags and form of the second one count too.
