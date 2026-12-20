# 2026-11-05: arm64 wave 9, Renderer and Objects (#1870, #1799; #1797, #1802 looked at)

PR #2022 (wave 8) was merged before this pass started, so nothing is stacked. `BreakObject.cpp` is in #1869
(zyqvolt's claim), not touched.

**Done** (armv7 `make` identical, `make ARCH=arm64` identical)
- `Object.cpp` links from source on arm64 (row dropped from `config/nonmatching-arm64.csv`; #1870's last unit).
  `CObject::ProcessControl`: the exploded-object block sets `bIgnoresExplosions = true`, `bIsVisible = false`,
  `bUsesCollision = false`, `SetMoveSpeed(0, 0, 0)`, `bDoGravity = false`, in that order. The original's line table
  puts the flags word's load on the first statement (698:47) and the merged `and 0xff7ffffd` + `orr 0x800000` on the
  last (702:39); ours had the `and` on the first line, which only numbered one virtual register earlier (a register
  tie). Columns 47, 31, 35, 39 with the statements at column 5 fit these four member paths exactly with a 6-character
  prefix such as `this->` (unconfirmed, and it changes nothing in the bytes)
  (`docs/symptoms/arm64-bitfield-merge-lands-on-the-later-statement.md`).
- `CPostEffects::UnderWaterRipple` matches on arm64 (PostEffects 43 -> 44/45). From the columns:
  `xofs = xoffset * CMaths::Sin(CTimer::GetTimeInMilliseconds() * speed + y * freq);` in the loop (7897: `*` at 18,
  `* speed` at 64, `+` at 72, `y` at 74) and `xofs = CMaths::Sin(CTimer::GetTimeInMilliseconds() * speed + y * freq);`
  after it (7928: 53, 61). With the time read first in both, the load ends up in the loop header and the code after
  the loop reuses it (`docs/symptoms/arm64-loop-and-exit-share-a-hoisted-first-load.md`). The rest was statement order:
  `u` (7902) before `v` (7903), then the U/V setters (7905, their `stp` merged) before ScreenX/ScreenY (7907, 7908),
  in the loop and after it. The loop is `for (y = 0; y < RwRasterGetHeight(...); y += yoffset)`: the increment's
  conversion is on the condition's line (7895:58); a `while` gives the same bytes.
- `CPostEffects::HeatHazeFX` (still differs): the clamp is two statements before `HeatHazeFXInit()` (the original's
  4357:6 `fmaxnm` and 4358:6 `fminnm`, with 4358:17 at the `>`: `if (fIntensity < 0.0f) fIntensity = 0.0f;` and
  `if (fIntensity > 1.0f) fIntensity = 1.0f;` on one line each), and `intensity = m_HeatHazeFXIntensity * fIntensity`
  (4711: the load at 36 before the `*` at 58). First difference moves from +0x217 to +0x248; mnemonics only in one side
  53/47 -> 48/42. armv7 unchanged.

**Left**
- `HeatHazeFX`: register allocation of `pRasterFrontBuffer`'s GOT address. Before the loop the original reloads it at
  each use (4589, 4728, 4883) where ours keeps it in `x21`; in the particle loop it is the other way round (the original
  keeps it in `x28`, ours reloads it at each use). Probably one IR difference that changes register pressure; the
  loop's statement order already agrees with the line table (u, v, U, V, X, Y, Z, RHW for each vertex, then RGBA,
  the index list, the counters, the `hpY` update). Not found.
- `font` (#1797, not claimed): `GetStringWidth`. IR permutations of the five instructions before the address `select`
  (the `proportional` compare, `edge`'s conversion, `Character`'s zext and the two GEPs, 60 orders) and the compare
  written `ne` with the select swapped: the `NonProportionalWidth` GEP first gives the original's `madd`/`and` order
  (+0x40c -> +0x414), but the `cmp w9, #0` stays after the two `add`s in every order, so it is the machine scheduler's
  choice, not the IR order. The debug clang (`tools/build-debug-clang.sh`) has no AArch64 target, so
  `-debug-only=machine-scheduler` can't be traced on arm64. The original's lines (673 `if`, 675 x-version, 679
  `NonProportionalWidth`, and 662/666/670 for the subfont `if`/`else`) show Allman braces on every `if`/`else`;
  braces don't change the IR.
- `specialfx` (#1802, not claimed): `PlaceMarker`. The original is written compactly here: `for (int32 i=0; i<32;
  i++)` (the `<` at 3254:18), `(vecPosition.x-vecTempPlayerPos.x)` (3240:33/34); line 3256's columns equal ours minus
  7, so that line is the same text. The comparison at 3247:27 starts 21 characters into a 1-tab `if` condition
  (`(pMarker == NULL) && ` would fit; not tried). `!prof` weights on the `nType > 6` branch (1:2000 to 2000:1) and
  swapping its successors in the IR don't give the original's layout, so the difference isn't that branch alone.

**Learned**
- A compare's column is its left operand's start, an arithmetic operator's is the operator, a bitfield store's is
  the `=`, a member load's is the member name: calibrate on one statement of the same function, then the difference
  between our columns and the original's (minus the indentation) shows which tokens differ.
- `tools/idiff.py`'s ratio on a scratch object compiled from an `irfunc.py` cut or a `-x ir` round trip can be lower
  than on the source compile with identical code (relocations): compare `llvm-objdump -d` text, or edit the full
  module and use `funcdiff.py`.
