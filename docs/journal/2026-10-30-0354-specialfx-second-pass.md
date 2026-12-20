# 2026-10-30: specialfx.cpp, third pass (#76)

## Done

- `wip/Code/Renderer/specialfx.cpp` goes from 67 to 72 of its 76 functions. Five now match:
  `CMirrors::BeforeMainRender`, `CCheckpoints::Update`, `CMirrors::CreateBuffer`, `C3dMarkers::DirectionArrowSet` and
  `C3dMarkers::DirectionArrowsDraw`. Two others got closer: `CBrightLights::Render` (ratio 0.65 to 0.73) and
  `CBulletTraces::AddTrace` (the store order now matches). The unit stays in `wip/`: two of the four left differ in
  size. `make` is identical. No FAKEMATCH.
- `CMirrors::RenderMirrorBuffer` had a wrong constant: the second mirror's vertices 1 and 2 are at z = 1006, not 1004.

## Learned

- `BeforeMainRender`: the original returns with `pop {.., pc}` and ours with `pop.w {.., lr}; bx lr` because the
  original has a second early exit, `if (!RsCameraBeginUpdate(Scene.camera)) return;`, not a body nested in an `if`.
  Symptom: `docs/symptoms/pop-lr-bx-lr-nested-if-body.md`.
- `CCheckpoints::Update`: the "switch" that tests 8, 7, 6 is three plain `if (m_nType == 6/7/8)` statements. Type 7
  sets `m_nType = 8`, so type 8's block runs next (SimplifyCFG builds the switch; jump threading does the
  fallthrough). With a real `switch`, GVN's load PRE splits the switch-to-case-8 edge. The new block goes right after
  the switch block, and the lowering keeps the case whose block comes next for last. Symptom:
  `docs/symptoms/switch-case-order-from-state-ifs.md`. The same function wants `ABS(x)`, not `CMaths::Abs(x)`: no
  inlined `Abs` is in its DWARF, and with `fabsf` the `vabs` before squaring is folded away (`|x|*|x|` becomes
  `x*x`). Symptom: `docs/symptoms/abs-before-square-kept.md`.
- `CMirrors::CreateBuffer`: the GOT reload and the missing `r6` come from a shared tail. The "no reflections" branch
  also sets `reflBuffer[1] = NULL`, and branch folding merges that store with `reflBuffer[1] = RwRasterCreate(..)`.
  The line table also has the whole test on one line (5377):
  `if (needReflBuffer && (reflBuffer[0] == NULL || RwRasterGetHeight(reflBuffer[0]) != needReflBuffer)) .. else if
  (!needReflBuffer && reflBuffer[0])`.
- `DirectionArrowSet` matched with `pos.z += 3.0f; ms_directionArrows[n].pos = pos;`. `DirectionArrowsDraw`'s
  `norm` is declared on line 397, but the line table puts its copy on 398, so it is copied field by field after the
  declaration (`ldm`/`stm`, frame 0x180).
- `RenderMirrorBuffer`'s 12-byte index copy (`for (C = 0; C < 6; C++) TempBufferRenderIndexList[C] = MirrorIndex[C];`)
  becomes a `memcpy` through loop idiom. ARM always lowers a memcpy of 8 bytes or more with a `d` register
  (`getOptimalMemOpType` takes f64 whenever NEON allows misaligned accesses), so the original's three word copies
  can't come from a memcpy. Replacing the three memcpys in our final IR with six halfword load/store pairs gives the
  original exactly (`-S -emit-llvm`, edit, `tools/cc.sh --c f.ll f.o -Xclang -disable-llvm-passes`). But without the
  memcpy at full-unroll time (the copy written out, or `-fno-builtin-memcpy`), the two-iteration `Screen` loop isn't
  unrolled any more, and the original's is. Still open: a source shape that is cheap for the unroller and isn't a
  memcpy afterwards.
- `CBrightLights::Render`: moving `CurrentType = ...` after the `GetRandomNumber` line removes a second load (the
  original loads the type once, after the call). The remaining difference is register allocation. The original
  keeps Green and Blue loop-carried in `r11`/`r4` and doesn't hoist `0xfd9` and the bit-test `1`. Ours spills all
  three colours. None of the 144 declaration orders of the locals changes it.
- `AddTrace`: the line table gives the field stores in the order TimeCreated (1240), Opaqueness, Size, LifeTime. The
  `strd` pair takes the first one's line and the last one's place. The dot products' operand order doesn't follow
  `DotProduct`'s argument order: all 64 combinations compile to the same code.

## Next

- `PlaceMarker` (28 bytes long): the original's block layout puts the new-marker branch's lines 3519-3559 between
  the existing-marker branch's 3359 and 3362, and shares tails between the two size/alpha copies. Try restructuring
  so that the copies merge.
- `RenderMirrorBuffer` and `AddTrace` are same-size and could go in `config/nonmatching.csv` once `BrightLights` and
  `PlaceMarker` match.
