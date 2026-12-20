# 2026-11-03: RenderHeatHaze matches: RenderBegin's currRaster is declared late (#1206)

**Done:** an IR-first pass at `FxEmitterBP_c::RenderHeatHaze` (`src/Code/Effects/fxEmitter.cpp`), the method that
matched `CRope::Update`. It matches: the row is gone from `config/nonmatching.csv`, fxEmitter.o is 27/27, and `make`
is identical. The fix is in `RenderBegin`, not in the function: `void *currRaster;` is now declared right before
`RwRenderStateGet`, as the original's DWARF says (line 123; the stores are on lines 109-119, the call on 124).
`RenderBegin`'s own copy and the arm64 build of `RenderHeatHaze` (`GTASA_CLANG=linux tools/cc.sh --arch arm64`) come
out the same either way.

**Learned:**

- The optimised IR round trip (`-S -emit-llvm -Xclang -emit-llvm-uselists`, then `-x ir -Xclang -disable-llvm-passes`)
  gave our object exactly. For fast sweeps, a module that keeps only the function's definition (the other functions
  turned into declarations, the aliases and stale `uselistorder` lines dropped) gives the same code in ~0.1 s per
  compile, so thousands of IR edits run in a minute or two with 20 compiles at a time.
- Phi orders in every block (all permutations, up to 120 per block), random block orders and a block-order hill
  climb changed nothing below the baseline. Branch weights did: a hill climb over `!prof` weights reached the
  original's loop, and a fine sweep showed it's one branch. The raster test (`pRaster != pNewRaster`) gets exactly
  0.375 from the pointer heuristic, and any probability in [0.35, 0.375) gives the original's whole loop allocation
  (pRaster spilled at sp+0xc0 and loaded just before the switch, the i8* copy at sp+0xbc, the zero kept in r8, 1.0f
  in r9). So the allocation sits on a tie, and the original breaks it the other way.
- With the loop right, only the first inlined `RenderBegin`'s store and GOT-load order was left (g_pRaster first in
  the original). Sweeping the order of its six stores and of its `llvm.lifetime.start` fixed that: the marker after
  the stores. Moving only that marker, with no weight change, gives the whole function: the entry block's new
  schedule breaks the loop's tie too. Moving the loop copy's marker alone does nothing.
- The earlier passes looked at the function's own locals and lines. The difference was in an inlined callee whose
  out-of-line copy matches with the local declared anywhere. `tools/locals.py` on the callee shows it.
  `docs/symptoms/inlined-callee-local-declared-late-sets-caller-allocation.md` has the lesson.

**Next:** nothing on this function.
