# 2026-11-05: FAKEMATCH cleanup, wave 13 (#1961, #2066 closed)

**Done** (`make` and `make ARCH=arm64` identical; FAKEMATCH lines 39 → 36)

- `PointLights.cpp`, `CPointLights::RenderFogEffect` (#1961): `Strength` and `Size` are declared in the DWARF's order
  again. The draft's one-block temporaries (`DiffX`...`PerpSq`, `Dist`, `CamDist`) are declared at function scope
  before them, as the DWARF declares the original's (`RelX`, `Dot`, `LengthRelSqr`...: lines 367-371, before
  `OurFoggyness` at 372 and `EFFECTSIZERADIUS` at 378). Both builds match. The names and the remaining scope
  differences (`Light`, the loops' counters, `CamFade`) are left to the naming/intent issues.
- `Automobile.cpp`, `CAutomobile::ProcessControl` (#2066): `FakeRefUse` is gone. The original computes
  `fDriveForce = pHandling->Transmission.CalculateDriveAcceleration(...);` then `fDriveForce /= m_fMassMultiplier;`:
  the call at 5573:42, the `vdiv` at 5574:16 (`/=`) and the mass's load at 19 fit them at three tabs. The static
  `fThrust` is only declared. The DWARF lists it first, with the other three statics, and with no location.
- Released with notes (not solved): #2034 (columns: the body is probably nested in `if(NULL != pTempMatrix)`, the
  range tests look like a macro per element; five store spellings ruled out) and #662 (`else { Num = N; }` exits ruled
  out, 3216 bytes). Not worked: #1962 (only the column reading revisited), #2009, #2023, #2025 (undecidable notes from
  wave 12 stand), and the files open pull requests change (#1127, #1285, #1319).

**Learned**

- **mem2reg's quick-path swap reaches far.** For `RenderFogEffect`, `tools/m2rorder.py --search` found no single
  change that gives `Strength`'s phi first in the DWARF's declaration order, but moving a dozen temporaries from inner
  scopes to function scope does it. Quick-path allocas declared late pull the earliest-declared ones forward in
  declaration order. Declared early, they leave the middle of the list in reverse order
  (`docs/symptoms/inner-scope-temporaries-reorder-earlier-declared-phis.md`).
- **Static locals are the first children of a subprogram in the DWARF**, before the parameters' and locals' DIEs.
  Optimised-out locals come last. So `[no location]` at `#1` is a static, and whether the code writes it matters:
  `fThrust = Calc(); fDriveForce = fThrust / m;` keeps a store to the global through the early per-function passes
  (it's gone after the module's first GlobalOpt). That changed arm64's wheel-loop registers in `ProcessControl`
  (`docs/symptoms/static-local-listed-first-in-the-dwarf.md`). A plain local `float fThrust;` also matched both
  builds, but the DWARF rules it out (it moves out of the first four children and gets a `d0` location).
- The issue's phi-order reading of #2066 was a red herring: the ShakePad phis are in the same order after every IR pass
  in the matching and the non-matching forms (arm64 `-print-after-all`). The difference was further down.

**Next**

- #2034: if the original's `TestMatrix` used macros for the range test (one per element, about 11 characters of
  name), the zero tests and stores may be macros too. Try spellings whose expansion stores `x` through an integer or a
  copy.
- #1962: the `sxth` at 1099:27 still needs a construct that sets the location to the `(` before
  `m_pPhysicalAudioChannels`; clang's `ScalarExprEmitter::Visit` applies each expression's own location.
