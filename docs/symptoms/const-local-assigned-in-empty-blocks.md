# A const local the code clearly assigns

Family: 4.11

**Symptom:** `tools/locals.py` shows a local as `= const 0` (`DW_AT_const_value`), but the bytes need it to change, and
`dwcmp --loclists` gives ours `=0 =1`. The flag's phi has no location of its own in this compiler, only the `dbg.value`s
of the constant assignments count.

**Try:** a const means one `dbg.value`, at the scope's start: initialise at the declaration, and move the later
assignments to blocks that hold nothing else, which SimplifyCFG folds with their `dbg.value`. Nothing may reset the flag
at the top of a loop, where it shares a block with code. In `CWeaponInfo::LoadWeaponData`, `bool bAssocWeaponModel =
false;` with `if (...) { true } else { false }` and the reset as the loop's last statement, in place of a reset at the
top. The `else` matters: `if (a && b) x = true;` alone can't fold (`b`'s branch reaches the merge with both values), so
SimplifyCFG hoists the `dbg.value`.

The same goes for a local assigned from another variable, which never keeps a location here: `CRenderer::ScanSectorList`'s
`bPriorityEntity` is `const=0` with `if (!occluded) bPriorityEntity = bPrioritySector;`, where `if (a && b) x = true;`
gives the same `and` but `=0 =1`. And the position in the block counts: `ProcessLodRenderLists`' `bAction` has no location
with `bAction = true` after the block's stores, `const=1` with it before them (why is **unconfirmed**).
