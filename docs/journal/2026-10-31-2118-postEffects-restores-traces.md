# 2026-10-31: PostEffects Render's re-stores and SpeedFX tail under the debug compiler's traces

**Done**

- `CPostEffects::Render` (#73, `wip/Code/Renderer/PostEffects.cpp`): still 3608 of 3656 bytes (idiff 0.920),
  `MobileRender` 3268 of 3292; 35/45. No byte change; the session traced why the two known gaps resist.
- The fFwdSpeed clamp now has the DWARF's shape: `fFwdSpeed = fFwdSpeed * 2.0f * (GetGasPedal() + 1.0f); if
  (fFwdSpeed > 1.0f) fFwdSpeed = 1.0f; SpeedFXManualSpeedForThisFrame(fFwdSpeed);`, and the header's
  `SpeedFXManualSpeedForThisFrame` clamps at 0 itself (PostEffects.h:428 in the original: `fSpeed < 0.0f ? 0.0f :
  fSpeed`, the `<` at column 19). Evidence: fFwdSpeed's location list in the original has a `const 1.0f` range at the
  `vmin` (an if-clamp's then-value), the `vmax` is attributed to PostEffects.h:428, and the DWARF has no
  `CMaths::Min`/`Max` inlined at 2800 (`tools/dwcmp.py` flagged ours). Ours now has the same location list; same bytes.

**Learned**

- Re-stores (2711-2716): traced with `-print-after-all -filter-print-funcs` plus `-debug-only=dse,early-cse` on the
  whole file and on a 40-line reproduction (the clamps with `peid()`, `CRGBA` with an out-of-line constructor, a
  `ColourFilter`-like call), which compiles in a second and gives the same clamp code: every right-hand side that
  InstCombine can reduce to the field's own load dies as a no-op store (`X = load P; store X -> P` within 6
  instructions, `InstCombineLoadStoreAlloca.cpp:1347`) before GVN (the first EarlyCSE already removes plain
  self-assignment as a writeback). One InstCombine can't reduce (`(UInt8)MIN((float)col.red, 255.0f)`) reaches GVN,
  which forwards the clamped values (the stores then use the clamps' registers, as in the original), and DSE keeps the
  clamps' stores of col.red..col2.green because the clamps are still branches at DSE time (DSE is block-local), but
  deletes col2.blue's (same block as 2716's) and the `vmin` code stays. So the original's right-hand sides became the
  clamped value only after GVN, lost their code after DSE, and something (a block boundary or a read) separated 2696
  from 2716 at DSE time. `docs/symptoms/re-store-of-a-just-stored-value-dies-before-gvn.md`. Both groups (2688-2696
  and 2711-2716) are at two tabs by their columns, and in MobileRender only a blank line separates them, so the
  separation comes from the expressions, not from code between.
- SpeedFX: BranchFolder gives a merged instruction the common location only when every copy had the same line and
  column (`getMergedLocation` in this tree), else line 0. The original's shared `vmov r0, s0` keeps 2830:4 and only
  the `blx` is line 0, so the fFwdSpeed path runs the 2830 statement's own code and has no SpeedFX call of its own;
  ours has one, and its shared `vmov`/`blx` are line 0. SimplifyCFG in r300080 never sinks a void call
  (`canSinkInstructions` requires one use), so this sharing is machine-level only.
  `docs/symptoms/shared-call-tail-location-tells-merge-from-same-statement.md`. How the source sends the fFwdSpeed
  path into the else's statement without a float test on the new speed (the original has none) is open: a second
  `if (m_fSpeedFXManualSpeedCurrentFrame != 0.0f)` would leave a compare on that path.
- `bUseSpeedFX` is `const 1` in both DWARFs: dbg.values of its `= false` assignments vanish with the blocks
  SimplifyCFG empties, so that doesn't say the assignments aren't there.

**Next**

- Render/MobileRender re-stores: look for a natural right-hand side whose code only folds after DSE (a branch that
  SimplifyCFG can't if-convert before GVN, whose arms GVN empties); IR surgery on the reproduction (a store of a
  GVN-forwarded load in its own block after a branch on an opaque condition) would confirm the DSE story first.
- SpeedFX: find a structure where the fFwdSpeed path reaches line 2830's statement.
