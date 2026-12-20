# RWMBR/SDK/src intent: closing pass for 3/5 and 2/5, and where full struct types come from

## Done
- #2344 closes #1491 (p2define's read, with original-bug notes) and #1490 (DWARF local names and the locals the original declares, batextur's local constants, a full read). It does #1492's simpler dwcmp items; its Released comment lists what's left.

## Learned
- **Why a compile unit has a struct in full (and its member enums).** Under clang's default limited debug info, a struct is emitted in full only where the code requires it to be complete. That includes a struct defined in the unit that holds it **by value**, even when nothing uses that outer struct. baim3d and nodeOpenGLSubmitNoLight only reach `RxRenderStateVector` through a pointer. The original has it in full because bapipe.h's `RxPipelineGlobals` holds one by value; for `RwMatrix`, baframe.h's `RwFrame` does. Including those headers made both units' type lists equal the original's, which cleared cuenums' "only in the original" render-state enums.
- **How to apply it:** when cuenums lists enums that are only member types, diff the unit's full and declaration-only structs against the original's (a short script over `llvm-dwarfdump --debug-info=<CU DIE offset> --show-children`). Then look for a header with a struct that holds the missing type by value.
- **cuenums' "the original's unit at 0x…" is the CU header's offset.** `llvm-dwarfdump --debug-info=` needs the unit DIE's offset, 11 bytes on.
- **A `const` local with a constant value in the original but none in ours** (batextur's `trunc`) can come from a macro that computes the constant (`n - 1`) and uses it, where ours stored a runtime value in it. Rewriting the macro that way left the bytes unchanged.

## Next
- #1492: see its Released comment (bastream, baresour, batkreg and bamatrix locals; a full read). #1489 (1/5) hasn't had its closing pass.
