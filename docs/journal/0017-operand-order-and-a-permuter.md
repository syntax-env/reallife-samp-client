# 2026-10-20: Operand order, and a permuter

**Done**

- `Quaternion.cpp` matches (9/9) and builds from source; `Matrix.cpp` is at 47/48 in `wip/` (left:
  `CCompressedMatrixNotAligned::DecompressIntoFullMatrix`). Five of the six `Code/Maths` units now build the identical
  library.
- `tools/permuter.py`: hill-climbs the order of a block of statements against the original.

**Learned**

- The order of a commutative operation's operands comes from Reassociate's ranks, i.e. from where loads and calls
  are in the function: that's what the earlier brute force over operand orders couldn't move. Details in
  [headers.md](headers.md#hand-written-headers).
- `-(a * b)` vs `-a * b`; the 12-byte copy alignment question is open (headers.md).

**Next**

- `DecompressIntoFullMatrix`, then close #143; header chunk #2 (RenderWare types).
