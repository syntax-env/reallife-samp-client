# A flag's `=1` missing from its location list: the arm that sets it ended in `else return;`

Family: 4.8

**Symptom:** a `bool b = false;` set to `true` in one arm only, after a test whose other branch returns
(`if (weaponType == A || ...) { b = true; x = 0.0f; } else { return; }`). Same bytes, but `tools/dwcmp.py --loclists`
shows `b` as `=0 =1` in the original (the `=1` from the arm's first instruction to the end) and `const=0` in ours. The
arm's block holds only `dbg.value`s once the stores are promoted, and the first SimplifyCFG after InstCombine removes
it as empty, dropping `b`'s `dbg.value(i8 1)` (the join's phi is `i1` by then, so its own `dbg.value` is `undef`;
`tools/cc-debug.sh ... -mllvm -print-after-all` shows the `i8 1` gone after that pass).

**Try:** the test as an early return, the assignments after it (`if (weaponType != A && ...) return; b = true;
x = 0.0f;`): same code, and the `dbg.value` survives. `CPlane::VehicleDamage` (#2514), where it also fixed
`fAffectHealthMult` (an initialiser, `0.333f`, the location list's first constant from the function's start) and
`bDamageDone` (`= false`, the original's `DW_AT_const_value 0`).
