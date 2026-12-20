# 2026-11-04: arm64, Collision, Entity and ControllerConfig (wave 8)

**Done:** seven more functions match arm64, armv7 stays at every function matching in each unit, and `make` and `make
ARCH=arm64` are identical. Collision.cpp (#1807) goes from 52/61 to 56/61, Entity.cpp (#1850) from 57/60 to 58/60.
ColModel.cpp (#1808, 27/28) and ControllerConfig.cpp (#1848, 56/58) are unchanged. No unit links yet.

- `CEntity::ModifyMatrixForTreeInWind`: the `Wind < 0.2f` choice is an `if`/`else` with the whole `Sin(...) * k` in
  each arm (line 1876 is `if (CWeather::Wind < 0.2f)` at depth 3: condition at column 8, `<` at 23; the arm at 1877).
  SimplifyCFG hoists the common prefix, so the compare comes before `sinf` and the select of the constant after it
  (`docs/symptoms/arm64-compare-before-call-select-after-means-if-else-arms.md`). The `else` arm: `TabelEntry65536` is
  `((GetTimeInMilliseconds() << 3) + RandomSeed) & 0xFFFF` (1884: `+` at 68, `RandomSeed` at 70; the time is loaded
  first) and `WindValue = 1.0f + (1.0f - Inter) * WindTabel[a] + Inter * WindTabel[b]` (1888: the columns' spacing,
  `+` 28, `-` 35, loads at 45 and 79, second `+` 69, fit only this order).
- `CCollision::SphereCastVsCaches`: `pVertices` (8149:27), `pPlanes` (8150:25), then `pTriangles`: the load order
  decides which of the three stays in a register. `CColCacheEntry::AddNew*` (Collision.h:39-42, one line each) store
  the id or entity before the type (columns 39/43, then 52/60).
- `CCollisionData::GetColModelSection` (ColModel.h:122) is pointer arithmetic, `*(p - (i + 1))`: the original's `mvn x`
  on the 64-bit counter (`docs/symptoms/arm64-mvn-index-is-pointer-minus-count.md`). It fixed `SphereVsEntity` and
  brought `SphereCastVsEntity` and `ProcessColModels` to the original's size; Shadows.cpp and PC_PlantsMgr.cpp, its
  other users, keep their counts on both builds.
- `SphereCastVsEntity`: the six `AddNewEnt(bCollided ? NULL : pEntity)` are `if (bCollided) ...AddNewEnt(NULL); else
  ...AddNewEnt(pEntity);` (7877:8 and 7922:13 are an `if (`'s condition columns;
  `docs/symptoms/arm64-ternary-argument-vs-if-else-calls.md`).
- `ProcessColModels`: the two disk blocks subtract `y` before `x` (6426:23 `y`, 6427:23 `x`; 6481/6482 the same).

**Found, not fixed (leads):**
- `CEntity::GetIsBoundingBoxOnScreen`: the IR method pins it. GVN's PRE puts `this + 8` (`&m_transform`, the `else`
  arm's `Invert` argument, used by the loop's inlined `TransformIntoWorldSpace`) at the end of the `then` arm, after the
  `CMatrix` destructor; moving that `getelementptr` to between `matInv`'s constructor stores and the `Invert` call (and
  nowhere else: before `TransformVectors` or the destructor doesn't) gives the original byte for byte. The source that
  puts a `&m_transform` there is not found (the DWARF has no inlined `GetMatrix` in that block).
- `CEntity::CreateEffects` (1504 bytes, ours 1548): most of the size is the roadsign case. Ours passes each
  `pEffect->attr.rs.rsFlags` (a 2-byte struct, coerced to `i64`) through a coercion temporary whose upper 48 bits are
  carried from the previous loop iteration (`ldr x9, [sp, #0x48]; and; orr; str`), the original just `ldrh w0`. The
  struct and the union match the DWARF; the source difference is not found.
- `CCollision::TestLineTriangle`, `ProcessLineTriangle`, `ProcessVerticalLineTriangle`,
  `IsStoredPolyStillValidVerticalLine`: register rotation of the vertex phis. Ruled out by IR experiments on
  `TestLineTriangle`: all 1440 orders of the eight floats' allocas within their two declaration lines (frontend IR,
  allocas' uses permuted, full pipeline), and the join's eight phis permuted in the optimised IR (part of the 40320
  orders before a 15-minute timeout). The original's DWARF lists the vertices 1A 1B 3A 3B 2A 2B (ours 1A 1B 2A 2B 3A
  3B: the first case block's assignment order) and has a lexical block from `vecDelta` on (an `else { }` or `if (<=
  0) { }` around the rest changes nothing).
- `CCollision::TestLineBox_DW`: `e`'s `p[6]` and `p[9]` terms are combined by `extr` in the original, `bfxil` in ours
  (the OR's operand order after Reassociate, so the ranks: the original loads `line.m_vecStart.z` before
  `m_vecEnd.x/y` and computes `d[0].z` before `d[2].x`). Lines 2213/2214 have the same columns except that term.
- `CColModel::AllocateData`: the original's chain `((sel + lead) + box) + vert) + tri` can't be one Reassociate tree
  (the select on the last argument has the highest rank, so it would go last, as ours does); it looks like each `+=`
  was its own tree at Reassociate time (an intermediate `sext(trunc())` InstCombine removed later). Not found.
- `CControllerConfigManager::LoadSettings`: the second `sxtw` means the loops weren't dominated by the `ReadBytes`
  block when GVN ran, i.e. the `FileHandle == 0` path to the `>= 8` test was still there: the first JumpThreading
  threads it (it PREs the `SettingsVersionNumber` load, which needs its block to have two or more predecessors and
  the load to be the first instruction that may touch memory). Restructuring the `if`s as the line table suggests
  (`Seek`/`ReadEndian` inside `if (strncmp(...) != 0)`, the test after the `FileHandle` block) still threads early.

**Next:** the IR leads above; `GetIsBoundingBoxOnScreen` needs only the source for a `getelementptr` position.
