# 2026-11-02: RwResourcesAllocateResEntry matches (FAKEMATCH, #1246)

**Done.** `RwResourcesAllocateResEntry` (baresour.cpp, 480 bytes, the object's only row in
`config/nonmatching.csv`) matches, so the row is gone and baresour.cpp is 9/9. It matches with a FAKEMATCH: an extra
`{ }` scope with an unused local around the arena test and the allocation. Cleanup issue #1304.

**Learned.**
- The difference was in how the loop's globals were reached: ours carried the test's `engine + offset` across the
  latch as one phi, while the original recomputes it at the body's top from the engine pointer and the offset, kept
  separately (r4, r6). The cause is the IR before LoopRotate. In the original, the body's loads of `RwEngineInstance`
  and `resourcesModule.globalsOffset` weren't merged with the test's by either EarlyCSE run; GVN merged them into
  two phis after the rotation, so the body kept its own `gep`.
- Found by editing the front end's IR: a lone `llvm.lifetime.start` on an escaping alloca at the start of the
  free-list code reproduces the original's loop exactly, and every location list matches, including the parameters'
  (ours had stack-slot entries for `owner`, `ownerRef` and `destroyNotify` that the original lacks: a consequence of
  the register allocation, not a separate difference). Blocking only the first EarlyCSE (a call to an empty internal
  function) isn't enough: the second, after inlining, merges them too.
- Neither EarlyCSE (LLVM 5, no MemorySSA) nor GVN distinguishes `inbounds`: EarlyCSE compares with
  `isIdenticalToWhenDefined`. A non-`inbounds` `gep` therefore doesn't keep two address computations apart.
- In source, a scope with any local (even a promotable one) around the test and the returning code gives the
  multi-predecessor block: the returns and the scope's normal exit meet in a cleanup dispatch that survives until
  the JumpThreading after the second EarlyCSE. Structural changes alone (`break`, `for (;;)`, `do ... while`, an
  `else` around the free-list code, an `if (entry)` NOMEM check, `end`/`cur` at function scope) give identical code.
  Symptom file: `docs/symptoms/loop-base-carried-as-one-sum.md`.

**Next.** #1304: find what RenderWare's source had there that leaves no DWARF local (a macro form of
`RWRETURN`/`RWERROR` that opens a scope, a C++ temporary with a cleanup).
