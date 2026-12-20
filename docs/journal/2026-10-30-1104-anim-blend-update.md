# 2026-10-30: AnimBlendUpdate from source, chunk #118 done

## Done

- `Code/Animation/AnimBlendUpdate.cpp` decompiled from scratch and built from `src/`: 12 functions (the
  association's `UpdateTimeStep`/`UpdateTime`/`UpdateBlend`, `RpAnimBlendClumpUpdateAnimations`, the six frame
  callbacks with five velocity-extraction helpers inlined into them, `RpAnimBlendClumpGetFirstAssociation`, and the
  inline `CDefaultAnimCallback::DefaultAnimCB`). 11 match; `CAnimBlendAssociation::UpdateBlend` is in
  `config/nonmatching.csv` (same size only through a FAKEMATCH `__builtin_expect`). `make` stays identical. It was
  #118's last unit.
- Headers: `UpdateTimeStep`, `UpdateTime`, `UpdateBlend` in `AnimBlendAssociation.h`; two friends in
  `AnimBlendClumpData.h`; `RpAnimBlendClumpUpdateAnimations` in `RpAnimBlend.h`; `DefaultAnimCB` gets its empty
  in-class body in `TaskAnims.h` (the DWARF's definition has no `decl_line` of its own, so line 95, in the class).
  The Task units now emit a COMDAT copy too; this unit comes first in link order, so its copy is the one kept, as
  in the original.
- FAKEMATCHes: the declaration orders in the non-skinned callbacks and their inlined velocity functions (stack slots
  and, in the 2D one, float registers), and `UpdateBlend`'s `__builtin_expect`. Two cleanup issues are written up
  (the agent couldn't open them; texts in the pull request).

## Learned

- The skinned callbacks loop `do { ... } while (*++ppAnimBlendNode)` (no null check of the first node), the
  non-skinned ones with guarded `for` loops; the 3D velocity functions and the compressed non-skinned one are
  do-whiles again. Read each from the binary.
- `partial` (a `bool` in every velocity function) has `DW_AT_const_value 0`: it's `= false` and unused, the `if`
  tests `includePartial`. `syncBlendSum` has no location at all and `blendSum`'s list only shows 0: `blendSum` is
  the accumulator, `syncBlendSum` is unused (`docs/symptoms/const-false-local-is-not-the-test.md`).
- Stack slots shared between a callback and the helper inlined into it follow fixed rules in clang 5 (callee
  allocas first, size-sorted stack colouring keeps the earlier slot, index 0 at the top of the frame), so the
  original's offsets give the alloca order it had; here it contradicts the DWARF's declaration lines
  (`docs/symptoms/stack-slots-shared-with-inlined-callee.md`).
- `UpdateBlend`'s last 4 bytes are an IR block-order question: compiling our optimised IR with the clamp store's
  block moved away from the return block gives the original exactly, but only with
  `-Xclang -disable-llvm-optzns` (otherwise `tools/cc.sh --c` optimises the IR again and changes the `&&`)
  (`docs/symptoms/if-converted-store-needs-ir-block-order.md`).
- Columns in the line table: assignments and calls sit one column right of the operator or name (depth + 1), so
  `UpdateBlend`'s `if (m_fBlendAmount > 1.0f)` is a separate `if` at depth 1, not an `else if`.

## Next

- The two cleanup issues (to open): `UpdateBlend`'s block order, and the non-skinned callbacks' declaration orders.
