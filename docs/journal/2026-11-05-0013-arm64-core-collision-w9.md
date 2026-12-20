# 2026-11-05: arm64, Core and Collision (wave 9)

**Done:** `Fire.o` (#1851) and `Init_overlay.o` (#1863) link from source on arm64 (their rows left
`config/nonmatching-arm64.csv`; `FileLoader.o`'s had already gone on main). `Entity.cpp` (#1850) goes from 58/60 to
59/60 on arm64. armv7 stays at every function matching in each unit, and `make` and `make ARCH=arm64` are identical.
Collision.cpp (#1807), ColModel.cpp (#1808) and ControllerConfig.cpp (#1848) are unchanged (not claimed).

- **`CFire::ProcessFire`** (the light's `m_vLocation.z` load at 1028:15): a dead copy into the function's unused
  `ShadowCoors` (the DWARF lists it with no location), `ShadowCoors = m_vLocation; ShadowCoors.z += 0.5f;` after
  `Brightness`. Column 15 is the `=` of that assignment at depth 2; GVN keeps the copy's `z` load for the `AddLight`
  argument and the rest is dead. Any constant gives the same code (value unconfirmed); without the `+=` the load stays
  at the call. `docs/symptoms/arm64-lone-component-load-is-a-dead-copy-into-an-unused-local.md`.
- **`CPopulation::LoadCarGroups`**: `int32 cargrp, i, carsingroup;` (was `carsingroup, i`). By `tools/m2rorder.py`'s
  model the first SROA then hands mem2reg `start, end, carsingroup, i, cargrp`, so the loop header's phis come out
  `i, carsingroup, start` and the preheader zeroes `carsingroup` before `i`, as the original does. The DWARF doesn't
  record the order within a line (`dwcmp --loclists` is clean either way). The previous pass's "two more quick-path
  allocas" lead isn't needed.
- **`CEntity::GetIsBoundingBoxOnScreen`**: `Invert(GetMatrix(), matInv)` in the `then` arm. The inlined getter's
  `if (!m_pMat)` body uses `&m_transform` until the test folds, so that address is in the arm before `Invert`, where
  the IR experiment of wave 8 put it; the getter leaves no code and so no inlined-subroutine entry.
  `docs/symptoms/arm64-pre-placed-address-shows-an-inlined-getter-that-left-no-code.md`.

**Looked at, not fixed:**
- `CEntity::CreateEffects`: the roadsign case's three calls take `CRoadsignAttrFlags` (2 bytes) coerced to `i64`
  through clang's coercion temporaries (entry-block `i64` allocas, a 2-byte memcpy, an `i64` load). The first SROA
  widens each into `(old & ~0xffff) | zext(flags)`, and `old` is a phi carried around the effects loop (the original's
  upper bits are undef: a bare `ldrh w0`). Whatever the original did kept those temporaries from being loop-carried;
  the argument spelling alone can't (an lvalue, a copy or a by-value getter all go through the same temporaries).
- `CColModel::AllocateData`: by Reassociate's ranks (arguments 3..9, the select's rank at least 10) the original's
  `((sel + lead) + box) + vert) + tri` can't come from one tree; it is source order, so the `+=` steps weren't one
  tree when Reassociate ran (multi-use partial sums or an `i32` chain InstCombine hadn't widened). Not found.
- `CControllerConfigManager::GetControllerSettingTextKeyBoard`: the entry's address must be in the block before
  LoopIdiom's memset (which goes at the preheader's end), i.e. computed in the source before the clearing loop or
  hoisted out of it; nothing in the DWARF shows how. Not found.
- `CCollision::TestLineBox_DW`: line 2214's first term has its `>>` at column 17, where line 2213 has the `&`
  (2213's `&`s are 5 columns before their `>>`s throughout): line 2214's first term may be spelt differently from
  2213's (the original selects `lsr #31` + `extr` for it; **unconfirmed**, the `lsr` may only have inherited the
  merged `and`'s location). Not tried further.

**Next:** CreateEffects' coercion temporaries (look for what makes the first SROA see undef upper bytes: a lifetime
marker, the calls in a block the loop doesn't reach again), and the leads above.
