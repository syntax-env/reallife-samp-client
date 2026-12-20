# 2026-10-31: CRope::Update follows the DWARF, still in wip (#134)

**Done:** `wip/Code/Core/Ropes.cpp`'s `CRope::Update` (the chunk's last function) rewritten where the DWARF or the
line table say something; still 19 of 20, 5432 bytes against 5468 (was 5428). `tools/idiff.py` ratio 0.848 -> 0.798,
but only because `this` and the pickup code's pointers moved to other registers: with registers ignored the
instruction sequences agree 0.916 (was 0.908). The changes:

- case 3 also sets `bPickUpObjects5..7`: the original's DWARF has location lists for them, identical to
  `bPickUpObjects4`'s and `bPickUpRCTiger`'s, and `const 0` for `bPickUpObjects1/2`; ours now gives exactly that
  (`docs/symptoms/flag-location-lists-show-assignments-folded-away.md`). This is the only change that moves code;
- the static locals `RelHookWeightHook = 0.06f` and `RelHookWeightCar = 0.13f / 1200.0f` (lines 653-654, no
  location) in `RelHookWeight = CMaths::Min(0.5f, RelHookWeightHook + LoadMass * RelHookWeightCar)`: one `Min` at
  line 663, its `+` at column 57 and `*` at 68 fit that text at four tabs; `LoadMass = 750.0f` for model 428 folds
  to the original's 0.14125 select; `m_pWinchCarriedObject->m_nNoOfStaticFrames = 0` (664:48 is that `=`);
- the winch clamp as `Max` then `Min` statements (lines 649/650);
- the vehicle loop computes `RoofCoors`, not `CarriedObjectCoors` (837:21 is the `=` after a nine-letter name, 837:45
  the `*`), so the ped path's `CarriedObjectCoors` really is never set;
- the three pool loops as nested positive ifs (`pVehicle &&` at 829:20, `pObject &&` at 912:19; the vehicle pickup
  code is eleven tabs deep) and `else { if (m_WinchDisabled) ...; else { ... } }` (768:9, 770:21).

**Learned:**

- The ped test's and case 7's reload of `m_pWinchCarriedObject` is a symptom, not the cause: adding both loads to
  our final IR (`-Xclang -disable-llvm-passes`) changes nothing else. What differs is register allocation in the
  pickup code: the original hoists the vehicle loop's address constants (0xfffff5fa from the switch on, 0xfffffe9c,
  ~0x172) and places the vehicle pickup block after the vehicle loop; ours rematerialises them and puts the block at
  the end.
- No single branch decides it: `!prof` weights 1:2000 both ways on each of the function's 124 conditional branches
  (on the old draft and on this one) move either ratio by at most 0.006.
- `-mllvm -jump-threading-threshold=2` only stops the first jump threading from threading case 7 through the `||`
  chain block (three `or`s); case 2 is threaded to the ped test either way, so the ped reload doesn't come from
  there. On this draft thresholds 0-4 don't help.
- For a register-heavy function, a register-blind similarity (idiff's keys with every register replaced) tells
  structural changes from renamings; idiff's own ratio dropped 0.05 here for a change that made the code closer.

**Next:** the register allocation in the pickup code. Unexplored: the switch's case-list order (`tools/emptycases.py`
needs a match to check against), the 649:49 column (the `m_fWinchHeight` argument sits 16 columns further right than
`Max(m_fWinchHeight, 0.01f)` puts it: maybe a named constant first), 831's columns (14 and 32) for the RCTiger test's
exact text.
