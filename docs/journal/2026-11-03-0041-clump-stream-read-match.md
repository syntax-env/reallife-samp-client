# RpClumpStreamRead matches naturally (#1250)

`baclump.cpp` now matches 67/67 functions (7862/7862 bytes). The last function, `RpClumpStreamRead`,
matches all 1168 original bytes, and the object's last row is removed from `config/nonmatching.csv`.
No FAKEMATCH, helper, header change, volatile operation, assembly, or compiler-flag change is needed.

## Change and evidence

In `GeometryListStreamRead`'s geometry loop, put the read inside the positive valid-version arm:
`version >= rwLIBRARYBASEVERSION && version <= rwLIBRARYCURRENTVERSION`, with `return NULL` in
an explicit `else`. The previous source rejected an invalid version with an early return, then read
the geometry outside that branch. The behavior is equivalent, but its inlined copy allocated the list
addresses and loop counter differently throughout RpClumpStreamRead.

The original line table confirms the extra nesting at line 799: RpGeometryStreamRead is at column 49,
the assignment at 47, and the leading ! at 21. The early-return draft put these at 45, 43 and 17.
The positive arm reproduces all three columns without changing indentation conventions.

The CodeGenPrepare dumps retain different forms of the version range test: the draft has
`icmp ugt (version - 212992), 8195` and the matching source has
`icmp ult (version - 212992), 8196`, with opposite branch successors. The inlined helper's exit phi
also changes the ordering of the two null inputs from the version and geometry-read failure paths.
These differences exist before register allocation even though the emitted range check and other
instructions align. The positive source restores r8/r9/r10 and the helper loop counter's r10, including
the narrow/wide instruction encodings that previously compensated for each other.

Other probes of status assignments and the helper's success-return placement kept the mismatch.
Counting successful geometries through numGeoms changed the size and was discarded. None of those
probes is retained.

## Validation

- Original Windows NDK r15c compiler under Wine: 67/67 functions, 7862/7862 bytes.
- Assertions-enabled compiler: identical matching result.
- `dwcmp.py --types --scopes --frame --loclists --inlined`: clean for RpClumpStreamRead.
- Full relink: verified the unchanged matching source-object graph first, then grafted the new
  baclump.o without any original-function override. The result compares byte-for-byte identical to
  the original whole library.
- SHA-256: `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
- Formatting and `git diff --check` pass.
