# Code/ModelInfo VehicleModelInfo.cpp from source (#117)

## Done

- `VehicleModelInfo.cpp` moves from `wip/` to `src/`: 88 of 89 functions match; `PreprocessHierarchy` is the same
  size and taken from the original (`config/nonmatching.csv`).
- Fixed on the way: `GetNumRemaps`/`AddRemap` (element test before the bound), `SetVehicleComponentFlags` (the
  front-light tests sit in the `else` of the `0x80` test, the door tests are an `if` of their own after the roof test,
  and both `||` tests put the handling flag first), `PreprocessHierarchy`'s parent walk (`pFrame = parent; if (pFrame)
  while (RwFrameGetParent(pFrame)) ...`, from the line table), and `wheelIds` is a file-scope static.

## Learned

- `tools/lines.py` settles statement structure the disassembly leaves open: the roof and door tests looked like one
  `if`/`else if` chain, but the line table showed the door tests as a separate `if`, and the parent walk's `if` and
  `while` on their own lines.
- `PreprocessHierarchy` is left with a frame 8 bytes smaller than the original's: the slot `nameAssoc` and `pAtomics`
  share sits at `sp+0x60` in the original (so it's 8-aligned or 12 bytes), at `sp+0x5c` in ours. No vector temporary
  or declaration placement tried moved it.
- `DOUBLE_WHEEL_POS_MULT` is listed at function scope with a location list although it's declared deep inside the
  loop: the DWARF's scope for a local isn't always its block.
- New symptoms: `search-loop-unrolled-test-element-first`, `or-operand-order-load-width`,
  `file-static-vs-function-static`.

## Next

- The other `wip/` units (record, text, messages, and the rest of `wip/`), then the next chunks.
