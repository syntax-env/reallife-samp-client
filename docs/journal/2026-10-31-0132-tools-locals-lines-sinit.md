# 2026-10-31: locals.py's order, lines.py from the line table, renamed static initializers

**Done:** fixed three tool gaps that sessions reported.

- `tools/locals.py` printed a scope with no abstract DIE (a function nobody inlined, the usual case) in the DWARF's
  child order, which lists a scope's inlined calls after its lexical blocks. So `CVehicle::DoSunGlare`'s inlined
  `GetVehicleAppearance` (call line 5566, `+0x44..+0x5a`) came out at the very end, after the closing `}` of the
  block that holds the rest of the function (`+0x5a..`), where a session missed it. It now prints blocks and inlined
  calls in address order, as it already did for scopes with an abstract DIE.
- `tools/lines.py` read the default (`file:line`) view from `llvm-objdump -l`, which prints no marker for line-0
  rows: their instructions were shown under the line before, and instructions before the first marker were dropped
  (the prologue of our objects' `_GLOBAL__sub_I_*`, whose first row is line 0: 4 of `_GLOBAL__sub_I_Pad.cpp`'s
  114 instructions). Both views now come from the line table (`--cols` already did): every row, line-0 rows as
  `file:0` runs. `armdis.line_map` (`anno.py -l`, `switchcases.py -l`) uses the same reading.
- `tools/funcdiff.py` and `tools/idiff.py`: a static initializer that isn't in the original (a scratch copy compiled
  as `Pad_v2.cpp` emits `_GLOBAL__sub_I_Pad_v2.cpp`) is compared with the static initializer of the original object
  that holds the object's other functions (`elfmodel.Model.static_initializer`, from `config/units.csv`'s code
  ranges). The build's own objects are named as the original's, so `--list` and `--matching` don't change.

**Learned:**

- `locals.py` already listed every `DW_TAG_inlined_subroutine`: checked over all 653 game compile units (18,085
  functions), the inlined calls printed equal the DWARF's, before and after. The reordering changes 61 of 1,531
  functions in a sample of 60 units, and no line's content.
- In the original, `objdump -l` and the line table give the same instructions (150 random functions); only our
  objects' static initializers lost instructions. Line-0 rows are common in both (11 runs in `DoSunGlare`).

**Next:** nothing pending from these.
