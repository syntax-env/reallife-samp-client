# arm64: a small struct passed by value keeps stale upper bits across a loop

Family: 4.8

**Symptom:** a call that takes a 2-byte struct by value (bit-fields only) is a bare `ldrh w0, [x, #off]` in the arm64
original; ours builds the argument as `ldr x9, [sp, #slot]` (or a register carried around the loop), `and x9, x9,
#0xffffffffffff0000`, `orr x0, x9, x8`, `str x0, [sp, #slot]`. The AArch64 ABI passes the struct as an `i64`; when
the struct's LLVM type is `{ i8, i8 }` (bit-fields totalling 8 bits or fewer, padded to 2 bytes), clang goes through
an `i64` coercion temporary in the entry block, which SROA turns into a value carried around the enclosing loop.

**Try:** an unnamed bit-field filling the storage unit (`uint16 : 10;` after three `uint16 x : 2;`): the DWARF doesn't
list unnamed bit-fields, and with more than 8 bits of bit-fields the struct is `{ i16 }`, which clang's
`EnterStructPointerForCoercedAccess` enters and loads as one zero-extended `i16`. `CEntity::CreateEffects`' three
`C2dEffect::Roadsign_Get...FromFlags(CRoadsignAttrFlags)` calls (#1850); armv7 (a `[1 x i32]` coercion either way)
and the callees in 2dEffect.cpp don't change. The unnamed field's width is unconfirmed (any width from 3 to 10 gives
`{ i16 }`).
