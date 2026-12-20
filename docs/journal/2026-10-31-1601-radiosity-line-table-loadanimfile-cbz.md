# 2026-10-31: Radiosity rebuilt from the line table; LoadAnimFile's cmp/bne traced to a constant dbg.value

**Done**

- `CPostEffects::Radiosity` (#73, `wip/Code/Renderer/PostEffects.cpp`) redrafted from the original's line table:
  1708 → 1748 bytes against 1844, idiff 0.364 → 0.637. Statement order now follows the lines (U/V before the screen
  coordinates in every vertex, 1/z before the colours), the filter state is an if/else (5436-5441), the strip mode
  is two separate ifs (5453, 5494), the filter and strip loops add 2 to `TempBufferVerticesStored` per pass (so they
  count down as in the original), and the last `RwIm2DRenderPrimitive_BUGFIX` is outside `if (renderPasses > 0)`
  (5527): the earlier draft skipped it when `renderPasses <= 0`, a logic bug. Still 35/45 in the unit.
- `CAnimManager::LoadAnimFile` (#119): the 4-byte gap (case 4's `cmp r0, #0; bne` where ours has `cbnz`) is only in
  the first-node copy of the ANP3 switch. IR surgery: a constant `dbg.value` inserted just before case 4's `br` in
  that copy gives the original's `cmp`/`bne` and nothing else. Source shape not found (see Next).

**Learned**

- A constant or argument `dbg.value` that is the last thing before a block's terminator gets the branch's SDNode
  order, so `EmitSchedule` emits its `DBG_VALUE` after the compare and before the branch, which blocks `cbz`
  (`docs/symptoms/cbz-blocked-by-a-trailing-constant-dbg-value.md`). Moving a `dbg.value` of an *instruction* has no
  effect: CodeGenPrepare's `placeDbgValues` moves those next to their definitions before ISel (so an IR-surgery test
  of such a value tells nothing). The codegen pipeline also re-runs SimplifyCFG, LSR and CodeGenPrepare on
  `-disable-llvm-passes` input; CGP sinks compares into their users' blocks.
- The original's inlined `SetCompressed` at AnimManager.cpp:1153 has `compressed` as `DW_OP_constu 0` although the
  store writes `iType - 1 > 1`: two calls (false/true) on an if/else whose stores were merged. Line 1152 holds the
  condition (iType at column 11, the merged compare at 30).
- Radiosity's vertex stores carry different columns per field (x at +2, y at +0, z at +3 from the indentation), so
  the original probably didn't use the `RwIm2DVertexSet*` macros (they'd all share the macro's column); unconfirmed.
- `tools/permuter.py` on Radiosity's first block found only orders that move `TempBufferVerticesStored = 0` after
  its uses (a behaviour change); not used.

**Next**

- Radiosity: the original keeps the second strip-mode test after the non-strip loop (only the strip edge is
  threaded past it), so each loop has its own `TempBufferVerticesStored` store; ours threads both edges into a
  shared tail whatever the loop form (if/else, the update in the loop, after it, `== true`). Find what stops
  JumpThreading/LVI there. Then the first block's store order and the frame (original spills intensityLimit,
  intensity and filterPasses * 2).
- LoadAnimFile: find the if/else spelling of the SetCompressed(false)/SetCompressed(true) pair that leaves the
  `true` call's constant `dbg.value`s at the end of the peeled case 4 (line 1152's columns, the 26 code-less lines
  1154-1182). The register/spill differences stay after that.
- RpAnimBlendClump's GetMain(Partial)Association and BlendAnimation: not worked on beyond rereading (the previous
  notes stand).
