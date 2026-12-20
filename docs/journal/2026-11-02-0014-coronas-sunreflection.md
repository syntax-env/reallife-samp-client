# 2026-11-02: Coronas.cpp's RenderSunReflection matches; ProcessLightsForEntity's register allocation (#69)

**Done**

- `wip/Code/Renderer/Coronas.cpp` (#69, stacked on #1169): 14/16 to 15/16. `CCoronas::RenderSunReflection` matches:
  `SideDistance = 30 + 970 * Segment / 20;`, the constant first. With `Segment * 970` the 970 and 900 IV increments
  were scheduled the other way round: LSR expands its IVs in the use-list order of the counter's phi, and InstCombine's
  commute of a constant-first multiply re-adds that use at the head of the list
  (`docs/symptoms/constant-first-multiply-orders-lsr-iv-increments.md`; confirmed by permuting the phi's
  `uselistorder`, half the orders match).
- Shapes from the DWARF and the line table, none of them moving bytes:
  - `RenderSunReflection`: `ABS(...)` for the strength (no inlined `CMaths::Abs` in the original); line 1775 is
    `SideDistance += 10.0f * CMaths::Sin(((CTimer::GetTimeInMilliseconds() + Segment * 900) & 2047) * ...)` (the
    `*` at column 27 and the `&` one column later than `m_snTimeInMilliseconds` gives). Line 1774's add is at column 32
    with the expression at 20: its first operand is 11 characters long, a macro for 30 maybe (comment in the draft).
  - `GetDayNightBalance`: `float fBDN = 0.0f; const float minutes = ...;` and an if/else-if chain assigning `fBDN`,
    one `return fBDN;` (its locals were missing from `ProcessLightsForEntity`'s inlined copy).
  - `ProcessLightsForEntity`: `float TimeFade = GetDayNightBalance();` (the inline's call line is the declaration's);
    `CBaseModelInfo *pBaseModel;` declared on its own line, assigned two lines later; the early returns are two
    one-line ifs, `!GetIsTypeVehicle() && m_pMat && ...` then `GetIsTypeVehicle() && scorched` (both tests on line
    2335, the scorched one on 2336 at the second `if`'s condition column); no braces around the cycle cases (the
    DWARF's block holding `TimeInCycle`, `Zone` and `ValueWithinZone` also holds the other cases' inlines: it's the
    `switch`'s).
  - `CRegisteredCorona::Update`, `CCoronas::Update`, `Render`, `RenderReflections`: `MIN`/`MAX` macros where the
    original has no inlined `CMaths::Min`/`Max` (the first `FadedIntensity` clamp in `CRegisteredCorona::Update` grows the
    function as a macro and keeps `CMaths::Max`: unexplained). `CCoronas::Init`: `UInt16 CoronaNum, C;` (the DWARF's locals; `CoronaNum`
    counts the textures, its value comes first).

**Learned**

- `ProcessLightsForEntity` (3368 against 3388) is register allocation only. The greedy allocator's region split puts
  the hoisted `sp+0xe0` address (the slot `TransformIntoWorldSpace`'s `operator*` temporary, `OutVec` and `Dir`
  share) in r10 because r10 is free across the loop in ours: our `this+4` (`m_placement`, `TransformPoint`'s
  argument) is in r9 and `this` in r5, where the original has `this` in r9 and `this+4` in r10, and rematerialises
  the address (`add r0, sp, #0xe0`; in the sunglare case once into r4, kept across `Normalise`). The 20 bytes are
  `.w` encodings and copies; with the other registers, branch folding also tail-merges our `AddLight(0, ...)` and
  `AddLight(3, ...)` calls (the original keeps four calls; the IR has four in both). None of the shapes above, nor
  `&&` orders checked by the columns, move it.

**Next**

- `ProcessLightsForEntity`: the decision is the region split of `this` (`-debug-only=regalloc`, `selectOrSplit
  rGPR:%vreg83`: r9 5.49, r11 5.56, r10 5.80 in ours). What would change those costs is a block frequency or an
  interval the original has and ours doesn't; look for remaining line-table disagreements in the loop body.
