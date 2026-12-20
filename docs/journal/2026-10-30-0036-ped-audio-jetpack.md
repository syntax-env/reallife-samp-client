# 2026-10-30: AEPedAudioEntity from source (#35)

## Done

- `CAEPedAudioEntity::UpdateJetPack` matches, so `AEPedAudioEntity.cpp` moved from `wip/` to `src/` (19/19
  functions, nothing taken from the original). This closes chunk #35 (Code/Audio 3/10). `make` is identical.
- No FAKEMATCH: the fix follows the DWARF. The file now declares the original's jetpack tuning values as non-const
  file-scope `static float`s (`AE_JETPACK_ROAR_MAX_FREQ`, `AE_ROAR_FREQ_INC`, ...). `TurnOnJetPack` uses them too.
  `AE_JETPACK_THRUST_FREQ_RANGE` is `AE_JETPACK_THRUST_MIN_FREQ - AE_JETPACK_THRUST_MAX_FREQ`, which gives the odd
  `-0.069999993f`.

## Learned

- The difference came from the IR, not the register allocator. Both roar-frequency clamps (the stores that
  SimplifyCFG sinks into a four-entry phi, so they aren't `vmin`/`vmax`) kept the empty block for the sum. The
  original kept the empty block for the constant. Editing the IR to swap that (`-S -emit-llvm`, then
  `tools/cc.sh --c`) matched, and no source form of the clamp could give it. A literal arm of `?:` is empty from the
  start, so the first SimplifyCFG always removes it.
- The compile unit's DWARF lists about 40 file-scope variables with `_ZL` linkage names and type `float` (not
  `const float`). A constant folded by the front end gets no linkage name, so these were real globals that the code
  loaded. GlobalOpt makes them constant only after the first SimplifyCFG and EarlyCSE, so both `?:` arms are empty
  at the second SimplifyCFG, which removes the first arm (the sum's). `static const float` behaves like a literal.
  Symptom: `docs/symptoms/non-const-file-scope-constants.md`.
- The order of those DIEs looks like first-use order, which hints at expression structure (here MIN_FREQ, RANGE,
  MAX_FREQ). **Unconfirmed**; check it against a unit whose source order is known.

## Next

- The other file-scope constants (shirt flap, wind rush, `AE_MAX_PED_SPEED`, ...) are still literals in
  `AEPedAudioEntity.cpp`. Those functions match, so converting them is optional cleanup. Their values aren't in the
  DWARF, so they would have to be read off the code.
- Other units with clamps that match in size but not in registers may have the same cause. Check their compile
  units for `_ZL` float variables.
