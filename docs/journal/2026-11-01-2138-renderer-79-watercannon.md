# 2026-11-01: Code/Renderer (15/16), watercannon.cpp and VolumetricShadowMgr.cpp (#79)

Both remaining units of the chunk build from `src/`, and `make` is identical. With `sprite2d.cpp` (already in `src/`,
one function in `config/nonmatching.csv`) that closes #79.

## Done

- `VolumetricShadowMgr.cpp`: no code or data survives, only debug info (the `std` namespaces of libc++'s headers).
  It's the usual one-line source, like `lightning.cpp`.
- `watercannon.cpp`, 12/12 (from 10/12), moved to `src/`:
  - `CWaterCannon::Render`: the loop is `while (i < 31 && !bFinished)` with `i++;` in the body (line 311, the `++`'s
    column), not a `bFinished` set from the counter. Testing the counter in the condition lets IndVarSimplify widen
    the `Int16` counter (plain `mul` for `i * i`, the exit compares the old counter with 30). The original's bound is
    an 18-character expression (`!bFinished` at column 35), probably a named constant: unconfirmed.
    Symptom: `docs/symptoms/int16-loop-counter-tested-in-the-loop-condition-is-widened.md`.
  - `CAutomobile::FireTruckControl`, from five findings in the DWARF and line table:
    - `CVector vecOffset = GetPosition();` at line 554 is unused (no location): its `this + 4` is what the original
      computes at the entry. The position the function builds is `XFormed` (its stack slot is the one passed to
      `UpdateOne`), declared `CVector Offset, XFormed, Speed;` (that order gives the original's slots).
    - The fire branch is `else { if (GetStatus() == STATUS_PHYSICS && pFire) ... }`: the body is a level deeper by
      its columns, and the status test comes first (`==` at column 19, the condition at 7). SimplifyCFG merges the
      two tests and CodeGenPrepare splits them back, which gives `bic`/`uxtb` and the original's block placement.
      Symptom: `docs/symptoms/byte-and-with-uxtb-means-a-merged-and.md`.
    - `fMin`/`fMax` are initialised to -20/20 degrees and overridden for model 601 (their location lists start
      with those constants), not set in an if/else.
    - `if (GetModelIndex() == 601) XFormed += 2.0f * Speed; else XFormed += 1.2f * Speed;` (an `operator*(float,
      CVector)` on lines 695 and 697) and `XFormed += Offset * CTimer::GetTimeStep();` (`operator*(CVector, float)`).
      Symptom: `docs/symptoms/vector-scale-select-from-an-if-else.md`.
  - DWARF-only fixes in matching functions: `Update_OncePerFrame`'s first two loops use `i` and the last `Point`
    (swapped); `Init` declares `indexOff` before `vertexOff`; `PushPeds` uses `MIN`/`MAX` (no inlined
    `CMaths::Min`/`Max` in the original).

## Left

- `tools/dwcmp.py` still reports: `PushPeds`' `vel2` has no inlined `operator-` in the original (line 410), and the
  float locals' DWARF order differs; `__cxx_global_array_dtor` inlines `~CWaterCannon` in ours only; `Render`'s
  `operator-` inlines a `CVector` constructor in ours (a header detail). None changes code.
