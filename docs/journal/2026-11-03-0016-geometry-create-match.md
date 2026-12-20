# RpGeometryCreate matches naturally (#1251)

`bageomet.cpp` now matches 29/29 functions (4106/4106 bytes), including all 456 bytes of
`RpGeometryCreate`. Its last `config/nonmatching.csv` row is removed. No FAKEMATCH, extra helper,
volatile operation, assembly, header change, or build-flag change is needed.

## Source corrections

The local `flags` contains normalized public geometry flags. Add `format & rpGEOMETRYNATIVEFLAGSMASK`
at the final flags setter, rather than including native bits in the early assignment. The first
InstCombine folds the public and native format masks together in the initialization block. The texture
selector remains before allocation, but the combined mask/OR is local to initialization instead of being
an exported value that MachineSink moves to the start of the block. This recovers the original mask
schedule and the short `flags` location in r0.

Restore the initializer order: morphTarget before numMorphTargets; repEntry immediately after object
initialization; mesh before texture-coordinate setup; vertexBuffer after numTriangles; numVertices
after the flags setter. Use memset for the texture-pointer array, without the draft's extra loop scope.

The original ARM64 line table disambiguates the ARMv7 merged stores. It identifies the morphTarget/
repEntry pair at original line 2079, mesh at 2097, the counter pair at 2082, vertexBuffer at 2109,
and the flags store at 2112. Its merged numTriangles/numVertices store uses line 2107, so that row
alone does not mean numVertices preceded the flags setter. Both architecture listings support the
resulting source order.

## Why the initialization order matters

ARMPreAllocLoadStoreOpt considers the four contiguous word stores at offsets 16, 20, 24 and 28.
`RescheduleOps` moves them only when `LastLoc - FirstLoc <= NumMove * 4`, ignoring debug values.
The corrected machine block places these stores at instruction positions 17, 19, 2 and 10: their span
is 17, exceeding the four-store limit of 16. The pass leaves them apart; later scheduling and pairing
produce the original separate morph-count and texture-count stores. The draft's shorter span let the
pass sort all four stores together, after which the later pass formed the unwanted strd at offset 24.

This explains why many statement-order probes appeared inert: they remained on the same side of that
window. The flag-expression correction and the source-order correction are both required.
See [the symptom](../symptoms/initializer-stores-cross-the-prera-rescheduling-window.md).

## Validation

- Original Windows NDK r15c compiler under Wine: 29/29 functions, 4106/4106 bytes.
- Assertions-enabled compiler: the same match; pass traces confirm the 17-instruction span.
- `dwcmp.py --types --scopes --frame --loclists --inlined`: clean for RpGeometryCreate.
- Full relink: first verified the unchanged matching source-object graph, then grafted the new object
  without any original-function override. Both relinks compare identical to the original whole file.
- SHA-256: `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
- Formatting and `git diff --check` pass.
