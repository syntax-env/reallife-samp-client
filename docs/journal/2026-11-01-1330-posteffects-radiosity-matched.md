# 2026-11-01: PostEffects Radiosity matches; MobileRender's blocks from their columns

**Done**

- `CPostEffects::Radiosity` (#73, `wip/Code/Renderer/PostEffects.cpp`) matches (1748 → 1844 bytes, idiff 0.637 →
  1.0); the unit is at 36/45. Three source-shape fixes, each from the line table or the DWARF:
  - The first vertex pair (5323-5365) is set up in both arms of `if (!m_bRadiosityStripCopyMode) ... else ...`:
    v0's U, V, X, Y, Z, 1/z then v1's U, V, X, Y, Z, 1/z, only v1's X/Y differing. The common prefix is hoisted and
    the common suffix sunk by SimplifyCFG, so in the original those stores have no line of their own (they sit in the
    rows of line 5323, `TempBufferVerticesStored = 0`, and 5324:7, the flag's load) and the merged tail is line 0.
    Their scheduled order (`v, u, y, x, index, z, v1.u, v1.v, 1/z`) comes out of the plain U, V, X, Y, Z, 1/z order;
    the previous draft wrote them in the scheduled order instead.
  - The non-strip loop's colours are `if (m_bRadiosityDebug) { 255s } else { 0, 0, 0, intensity }` (sunk stores, no
    line), not per-channel ternaries.
  - The strip-mode block is `if (renderPasses > 0 && m_bRadiosityStripCopyMode)` after the `renderPasses` block, not
    inside it: its compare is at column 23, the `&&` of a one-tab line whose first operand is 16 characters. That is
    what keeps the original's second strip test after the non-strip loop
    (`docs/symptoms/test-after-a-loop-kept-by-an-and-with-a-repeated-guard.md`): the first JumpThreading can't thread
    a branch on an `and` through the partially redundant load, so GVN sees the second test from both sides. It needs
    the enclosing test to be another `icmp` (`renderPasses >= 1`; with `> 0` twice, SimplifyCFG threads the join on the
    same condition first). The strip loop reads `RsGlobal.screenWidth/Height` itself, the other loop `quadSizeX/Y`:
    the original's quadSizeX/Y have no DWARF location, which is what InstCombine sinking their loads into the only
    reader's arm leaves (`docs/symptoms/local-read-in-one-arm-has-no-location.md`).
- `MobileRender`: the colour-normalise, camera-flash and pause blocks now follow the columns and the DWARF (`tools/dwcmp.py`
  now reports nothing for it): `red.x *= (colNorm.x + 1.5f) * 0.4f` (3238-3240: `*=` at 9/11/10, `+` and `*` after),
  `camFlash = camFlash / 1.9f + -0.06f; if (camFlash < 0.0f) camFlash = 0.0f;` then `red.w += MIN(camFlash, 1.0f)`
  per channel (the vmax at 3363's condition column, the vmin at 3364:12; no `flash` local in the DWARF), `RQMin` for
  pauseAmt (inlined at 3370), `static float pauseAmt` declared before the brightness block (3330). Same bytes.
  `RQVector::normalizeXYZ`'s local is `iW` (the DWARF's name).

**Learned**

- The DWARF of a local that's assigned but `[no location]` can mean its load was sunk into a successor, not that it
  was unused.
- `DILocation::getMergedLocation` in this tree keeps the location when the two copies have the same line, column,
  discriminator and file, whatever their scope or inlined-at: a merged instruction with a real line came from copies
  of one statement (Render's SpeedFX `vmov` at 2830:4 still says the fFwdSpeed path runs that statement; how is open).

**Next**

- Render: the re-stores (2711-2716) and the SpeedFX tail (2830), as in the draft's first comment; nothing new tried
  on the re-stores this session beyond re-clamping with prefsMultiplier (`PE_CLAMP(prefsMultiplier * x, ...)` and
  variants fold away like the earlier spellings; `CMaths::Min` leaves code).
- MobileRender: the re-stores, and red/green/blue's stack slots (0x1c and 0x3c swapped).
- The seven tail-call functions follow once Render, MobileRender (and so NightVision etc.) have their sizes.
