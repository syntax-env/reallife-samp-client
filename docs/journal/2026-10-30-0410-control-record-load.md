# Code/Control record: Load matches (chunk #94)

## Done

- `wip/Code/Control/record.cpp`: 27 of 29 functions match (was 26). `CVehicleRecording::Load` matches: its inlined
  `SmoothRecording` now starts its index at `sizeof(CVehicleStateEachFrame)` and compares it directly
  (`IndexInArray < RecordingDataSize - sizeof`), with the old, current and new records at `-sizeof`, `+0`,
  `+sizeof` and the increment after the averaging; the out-of-line `SmoothRecording` still matches. `Load`'s record
  pointer is `&((CVehicleStateEachFrame *)pRecordingData)[IndexInFile / sizeof(CVehicleStateEachFrame)]`.
- Still left (the file's first comment): `RestoreInfoForCar` (12 bytes short, the flags' high word store) and
  `InterpolateInfoForCar` (same size, scheduling).

## Learned

- The inlined copy's DWARF told the loop's shape where the out-of-line copy couldn't: `IndexInArray` is
  `DW_OP_constu 0x20` at the inlined loop's entry, the locals are declared on lines 1373-1375 with no increment
  between them, and the `while`'s columns (the `<` at 22, `RecordingDataSize` at 46, `-` at 64) leave room only for
  `IndexInArray <` (`docs/symptoms/inlined-loop-iv-from-a-const-start-index.md`).
- Clang emits `a[i]`'s index before its base: with `i / sizeof(T)` the loop body's first instruction is no longer the
  base pointer's load, which stops SimplifyCFG from hoisting it out of both of the loop header's successors
  (`docs/symptoms/subscript-index-emitted-before-base-blocks-hoist.md`). Found by an IR experiment first (the
  inlined loop with one induction variable matched once `pNew`'s offset was `%iv + 32`).
- `RestoreInfoForCar`: ours drops the store of m_nVehicleFlags' unchanged high word after the handbrake select; the
  original stores both words (`str.w` lo, `str.w` hi). Moving the flags load above the brake store in the IR (backend
  only) changed nothing; turning the select into an IR branch (with `-mllvm -arm-atomic-cfg-tidy=false`, since ARM's
  late SimplifyCFG folds it back) stores both words but as an `strd` with a diamond (`ite ne`). One-line ternary,
  `= HandBrake`, `!= 0`, inverted `if`, handbrake before brake, `= false` then `if`: none.
- `InterpolateInfoForCar`: the DWARF's inlined `CMatrix::Scale(float)` has a lexical block with a local `i`
  (matrix.h:207-209 scale component x, y, z of vector `i`), i.e. a loop; written as a loop in our `matrix.h` it
  compiles to the same code as `Scale(s, s, s)` (five spellings), so the header was left alone.

## Next

- `RestoreInfoForCar`: find what keeps the original's high-word store (something between the flags load and store
  that the DAG can't see past, or a value it can't tell is the loaded one).
- `InterpolateInfoForCar`: the original scales `TempMatr2` one load-multiply-store at a time (each element waits on
  the previous store), ours batches some loads; worth comparing the MachineMemOperands.
