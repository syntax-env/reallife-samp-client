# 2026-11-02: dwcmp --inlined compares inlined calls' location lists

**Done:** `tools/dwcmp.py --inlined` compares the location-list shapes of every inlined call's parameters and locals
(nested calls too) with the original's copy of that call, the way `--loclists` compares the function's own:
`inlined-loclists:CALLEE.NAME` in the summary, then `inl!  CALLEE@LINE: NAME` with both shapes (`Outer > Inner@91>94`
for a nested call; one difference in several copies of an inline body is one line with every copy's call line).
Calls are paired by callee and offset from the function's start first (where the code matches, that's the same call
whatever the lines say), then by callee in source order as `calls-*` does, then leftovers to one callee in order.
It's a separate flag so `--loclists`' output doesn't grow: inline bodies repeat in every user.

Two fixes to the shapes `--loclists` prints, found on the way:

- `DW_OP_consts +N` was `expr` (the `+` didn't parse), so the original's signed constants folded into the
  register run after them (`WidgetVitalStats::Draw`'s `nItemsToDraw`, `consts +5stack_value/r10/r5`). They're now
  `=+N`/`=-N`, compared by value and kept apart from unsigned ones.
- `DW_OP_reg10 R10` (any numbered register) was `expr` too and only `DW_OP_regx` was `reg`, so `r5` against `d2`
  was flagged (`FurnitureSubGroup_c::AddFurniture`); both are `reg` now.

On 20 matching `src/` units (435 functions) the default output is unchanged and `--loclists --frame --scopes`
changes in three functions, all from those two fixes. `--inlined` flags 7 of the 435, mostly a callee's `this` in a
register on one side only. Over `config/nonmatching.csv` (83 rows) it flags 25 functions; the PR lists the leads.

**Learned:**

- LLVM 5 emits `DW_OP_consts` only for a local whose type is a `DIBasicType` with signed encoding
  (`emitDebugLocValue` in `DwarfDebug.cpp`); a typedef isn't one, so `Int32 i` gives `DW_OP_constu` and `int i`
  `DW_OP_consts`. The location list tells the declared type's spelling.
- An inlined callee's parameter that is `DW_AT_const_value` keeps the argument after its code folded away:
  `ComputeChatPartnerResponse`'s guessed `GetRandomNumberInRange(2, 5)` is (3, 7) in the original's DWARF, and
  `CGroupEventHandler::ComputeResponseLeaderExitedCar`'s `(250, 750)` is `(-250, 250)`. A constant in `v1` on one
  side and `v2` on the other is `CMaths::Min`/`Max`'s arguments the other way round (`CCam::Process_FollowCar_SA`,
  `CRope::Update`, `CAnimManager::BlendAnimation`, `CBike::SetupSuspensionLines`).

**Next:** the leads in the PR's table, for the next nonmatching sweeps. New symptom file
`signed-constant-location-shows-int-not-typedef.md`.
