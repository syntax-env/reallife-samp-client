# A bool local that is const 0 then const 1: `if (x) { b = true; }`, not `b = x;`

Family: 4.8

**Symptom:** a `bool b = false;` function with cases that end in the same test. `tools/dwcmp.py --loclists` shows `b`
as `=0 =1` in the original and `const=0` in ours, and on arm64 one arm ends `cmp; cset w0; ret` with no row of its own
where ours has `cset w8` and `mov w0, w8` on every path, so the tails and the blocks of `mov w8, wzr` come out
differently (same size, one block moved). The arm's `ret` has no row: the row after a `cset` is what's missing, not
the `cset`. armv7 can match either way. A `b = ... != NULL;` in each arm gives the same IR compare but not the same
tails, and edits of block order, phis and an explicit shared `false` block on our IR don't reach it.

**Try:** read the location list first and write what it says: `if (vehicle.pDriver) { b = true; }` in each arm.
`CCarEnterExit::IsCarSlowJackRequired` (#1895): the `=1` also explained the ifs being six lines apart (`case`, `if`,
`{`, `b = true;`, `}`, `break;`). Earlier passes had tried the 15/16 path's branch shape instead.
