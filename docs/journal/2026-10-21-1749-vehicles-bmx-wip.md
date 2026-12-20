# 2026-10-24: Code/Vehicles Bmx in wip (#186)

**Done**

- `wip/Code/Vehicles/Bmx.cpp`: 33 of the 36 functions written match (the constructor, destructor, `ProcessControl`,
  `LaunchBunnyHopCB`, `GetFrameOffset`, the header's inline virtuals). `ProcessBunnyHop` and `ProcessDrivingAnims`
  are 4 bytes longer (block layout), `PreRender` is the same size (two spill slots swapped), and `ProcessAI` isn't
  written yet; the file's first comment has the details.
- `Bmx.h` has the class's virtuals; `FindWheelWidth`, `SetUpWheelColModel`, `BurstTyre` and `BlowUpCar` are inline in
  it (their only copies are the out-of-line ones the vtable emits). `CAnimBlendAssociation` gets the inline
  `SetSpeed` and `GetBlendDelta`.

**Learned**

- Two new symptoms: `pointer-reloaded-from-member-before-call` and `clamp-three-conditional-moves`.
- `CMaths::Min`'s operands follow the order the original loads them: `PreRender`'s suspension ratios only matched as
  `Min(m_aWheelRatios[1], m_aWheelRatios[0])`.
- The bike's wheel-line choice (`nUseWheelLine`) only kept the original's branches (no `it` block) as an `if`/`else`
  for both wheels, with the front-wheel/fixed-rear particle flag set once after both (`if (i == 0 || ...)`).
- A dot product computed before calls and tested in a later `&&` chain stayed in the condition (as in the original)
  only with the tests in the order `Abs(lean)`, lean-forward, speed, drive-by; in the source order clang moves the
  speed test first.

**Next**

- Bmx's `ProcessAI`, then the three functions above.
