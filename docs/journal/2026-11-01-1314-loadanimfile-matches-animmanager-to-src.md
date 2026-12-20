# 2026-11-01: LoadAnimFile matches; AnimManager.cpp to src/ (#119)

**Done**

- `Code/Animation/AnimManager.cpp` (#119, the chunk's last unit) builds from `src/` (`make` identical), 43/44:
  `CAnimManager::LoadAnimFile(RwStream *, bool, const char (*)[32])` matches (3380 → 3384 bytes), with one FAKEMATCH
  (cleanup #1085). `BlendAnimation(RpClump *, AssocGroupId, AnimationId, float)` is in `config/nonmatching.csv` (same
  size, only the facial test's polarity; the earlier draft's notes are in its row).
- What fixed `LoadAnimFile`, in order of effect:
  - The `pLoadUncompressed` walk is `int32 i = 0;` (line 1313, `i` is const 0 in the DWARF) and
    `while (pLoadUncompressed[i][0] != '\0') { ...; i++; }` (the condition at column 10, `while(` at depth 3):
    the original's separate preheader with the `ldrd` reload of both arguments, the arguments' spill slots
    (`sp+0x28/0x2c`) and every register swap of the ANPK path came with it, and the function reached its size.
  - In the RT key's compressed branch the quaternion clamps come before the translation clamps (lines 1503-1508 are
    empty: the clamps on the scalarised `q` became selects with `CompressNormalFloat`'s line), which fixed the
    `vabs`/`vneg` schedule.
  - `bFirstNode = false;` after case 4's `RwStreamRead` (FAKEMATCH): its constant `dbg.value` gives the first-node
    copy's `cmp r0, #0; bne`.
- DWARF-only (no code change): `size` and `animSize` accumulate the reads (`size += RwStreamRead(...)`,
  `animSize += ...`, from the calls' columns), with `size = 0` before the first and `animSize = 0` per animation:
  the locals' order now matches the original's (`size` after `blockData`, `animSize` after
  `bLoadThisAnimCompressed`). The node loop's body after the frame-count test is a block under
  `if (pIFFAnimData->NFrames)` (the compare at the expression's column, the code after it at depth 4, and the
  original's lexical block for the two flags) rather than a `continue`.

**Learned**

- A loop's form shows in the condition's column: `while(` puts it at tabs+7, `for (int32 i = 0; ` much further right;
  a `for` here kept the guard's reloads as the loop's registers
  (`docs/symptoms/while-loop-counter-declared-above-reloads-in-the-preheader.md`).
- Calls whose column sits a fixed distance right of the statement start are `x += f(...)` with an unused `x` (the
  DWARF's `DW_AT_const_value 0` locals) (`docs/symptoms/unused-accumulator-shown-by-call-columns.md`).
- Assignments to a scalarised local leave no line rows; empty line ranges tell where they were
  (`docs/symptoms/clamps-on-a-scalarised-local-leave-no-lines.md`).
- The original's `GVN`-looking traits in the ANP3 cases (the `m_pKeyFrames` loads and the then-blocks' `iNumKeys`
  reloads have no line and no `dbg.value`; ours have both) don't change the code: the function matches with them.
  Unexplained; possibly a pass creating those loads (GVN's load PRE gives loads with neither). Unconfirmed.
- A constant `dbg.value` at the end of both copies of a peeled loop's case only blocks `cbz` in one of them: in the
  other the spill reload of the tested value comes after the `DBG_VALUE`.

**Next**

- #1085: the original's statement behind the case-4 `cmp`/`bne`, and the ANP3 `pAnim` spill at `sp+0x44` that our
  DWARF lacks (`tools/dwcmp.py --frame`).
- `BlendAnimation`'s facial test (`config/nonmatching.csv`).
