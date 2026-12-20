# 2026-10-31: CWeaponEffects::Render matches (chunk #198 closed)

**Done:** `CWeaponEffects::Render` (3924 bytes) matches, so `Code/Weapons/WeaponEffects.cpp` moved from `wip/` to
`src/` (15/15 functions, `make` identical) and chunk #198 (Code/Weapons 3/3) has every unit building from `src/`.
The draft was 3900 bytes (idiff 0.78); four changes took it to 1.000, all from the binary, the line table or the
DWARF:

1. **The two `RwRenderStateSet(..., true)` calls after the lock-on sprites run even when `CalcScreenCoors` fails**
   (a logic slip in the draft: the original's `bne` after the call goes to them, at lines 376/377 with a shallower
   column). Moving them out of the `if` gave 3936 bytes, 0.889.
2. **The co-op arrow's screen position is `triPts[2]`, not `ScreenCoords`.** The original never stores it and keeps
   x/y in `s30`/`s19` across the first `RenderOneXLUSprite_Triangle`; the draft stored into `ScreenCoords` (escaped
   through `CalcScreenCoors`) and reloaded it. Columns 21 and 33 on lines 420/435 fit `triPts[2].x = triPts[2].x +`.
   3912 bytes, 0.921.
3. **`p2ndPed->GetWeapon()->GetWeaponAmmoTotal() != 0 && pLockOnTarget`** instead of `pLockOnTarget && ammo`. The
   original's null check, though it runs first, sits on column 55 (that `&&`), and the ammo load chain after it is
   if-converted (`itttt ne`). Found by IR surgery first: `!prof` weights of 1:4 on the null check's branch gave the
   whole function (1:2 and 1:9 didn't), i.e. ~80%, the 81% ISel gives one branch of an `and i1` SimplifyCFG built from
   the two tests. The 1.0/3.0/20.0 constants that previous passes chased (MachineLICM hoisting, the `vmov.f32 s22,
   #3.0` with no line row) were the register allocator following those block frequencies. Bytes and registers match
   with both compilers.
4. DWARF fidelity, no code change: `static` `TEST_EXTRA_TRI_SIZE`/`TARGET_AIM_RADIUS_MULT` (function-scope, no
   location), `float m_fSpread = 1.0f;` (line 385, a constant location over the non-lock-on branch, unused),
   `Int32 TimeAlreadyTriggered;` (line 284, no location, unused; its initialiser, if any, is unknown), and the sprite
   sizes as `SizeMult * CMaths::Min(28.0f, ScaleX) * faBorderMult[i]` (columns 46/74/95/103 on lines 311/363 fit
   that text, not `Min(ScaleX, 28.0f) * SizeMult`).

**Learned:**

- **Check where a failed call's `if` branches to.** The draft's misplaced closing brace was the largest single
  difference (0.78 to 0.89) and a real logic bug.
- **Register allocation drift across a whole float function can come from one branch probability.** The previous
  passes' notes (MachineLICM, 3.0 rematerialised, constants hoisted) were all downstream of the `&&` order; adding
  `!prof` weights per branch to the optimised IR (`-S -emit-llvm`, recompile with `-Xclang -disable-llvm-passes`) is a
  quick way to find which branch, as `docs/symptoms/and-operand-order-sets-branch-weights-for-regalloc.md` says.
- `tools/lines.py --obj` stops at our object's first mid-function literal pool (`$d`); `tools/anno.py --obj` lists all
  of it.

**Next:** nothing left in chunk #198.
