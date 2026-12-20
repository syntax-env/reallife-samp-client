# 2026-11-01: dmamacros.cpp from src/; Coronas.cpp's ProcessLightsForEntity rewritten from its line table (#69)

**Done**

- `Code/Renderer/dmamacros.cpp` (#69) builds from `src/`: the unit has no code, only `RwInt16 _numOfQuadWords;`
  (`.bss`, its line 10) and its debug info. `make` is identical.
- `wip/Code/Renderer/Coronas.cpp`, `CEntity::ProcessLightsForEntity`: from 3408 bytes (3388 in the original) to 3368.
  Still 14/16. The light-flag chain and the flashiness `switch` now match the original's code. Every local's location
  list matches except `LightFade`'s and `ColourMult`'s, which differ only in the order of their ranges (layout).
  What the line table and the DWARF showed:
  - `ApplyOnVersion`, `ApplyOffVersion`, `ApplyLight`, `UpdateCoors` and `LightFade` all start (`=0`/`=1.0`) right
    after `TransformIntoWorldSpace`, before the flag chain. So they're initialised there, and the chain's first
    branch only sets `ApplyLight = true` (lines 2376 to 2380 leave room for one statement).
  - The chain's later tests reuse the first `if`'s `& 0x20`/`& 0x40` (GVN, the first `if`'s columns). They are
    written flag first: `else if ((f & 0x20) != 0 && TimeFade < 1.0f)`
    (`docs/symptoms/else-if-chain-flag-test-first-from-a-reused-and.md`).
  - Nothing sits between `if(ApplyLight)` (2401) and the `switch` (2403). Each case sets `ApplyOnVersion = true`
    itself, and the flash tests have no `== 0`: `if ((t + C * 128) & 512) { on } else { update }` (columns:
    the `+` at 45). The alarm and rain cases nest an `if` that sets it `true`. The cycle case sets it before
    `switch (Zone)`. There's no outer `default:`. This fixed the `ApplyOnVersion` and `UpdateCoors` location lists
    (`docs/symptoms/flag-default-before-a-switch-or-set-in-each-case.md`).
  - The riot test is `switch (LocalRandomSeed & 3)` with cases 0 and 1 (2612 at the `switch`'s column, the inner `if`
    two levels deeper). That took it from 3404 to 3392 bytes.
  - `LocalRandomSeed = RandomSeed;` (2356) then `^= RandomSeedRandomiser[C & 7];` (2357, the `^=` at column 19).
  - Line 2629: the original's `m_flags` load for the directional test carries this line (column 25 = `if
    (pEffect->...`), and `WindowIndex` is `const 0`. That's a dead statement on that line reading the flags,
    confirmed by putting one there: our load then takes its line. Its test bit and body are unknown (commented in the
    draft). No code change.

**Learned**

- What's left in `ProcessLightsForEntity` is register allocation and layout. The original keeps `this` in r9 and
  rematerialises `sp+0xe0` (`OutVec`/`Dir`) where it's used. Ours keeps `sp+0xe0` in r10 across the loop (pre-RA
  MachineLICM hoists every frame address, the allocator then keeps this one), so `this`/`this+4` move to r5/r9.
  The fog and coordinate-update paths then get extra copy blocks (`movs r4, #1; ldr r5, [sp, #0xbc]`), and block
  placement picks the on-version corona block as the update's successor. In the original it's left until after the
  latch, so the loop is rotated with it at the top.
- `tools/cc-debug.sh ... -mllvm -debug-only=block-placement` shows the loop's chain. The `machine-licm` debug type is
  `machine-licm` (with the dash).

**Next**

- `ProcessLightsForEntity`: find what keeps `sp+0xe0` live in a register in ours (`-debug-only=regalloc` on the
  vreg of `t2ADDri <fi#...>` for the `Dir`/`OutVec` slot). Maybe a use the original doesn't have, e.g. the
  `TransformIntoWorldSpace` result temporary or the sunglare's `Normalise` calls.
- `CCoronas::RenderSunReflection`: the same size, two loop counter increments in the other order.
