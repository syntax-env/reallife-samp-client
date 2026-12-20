# 2026-10-20: Functions taken from the original

**Done**

- `config/nonmatching.csv` + `graft.py --from-piece`: a decompiled unit can go under `src/` with a same-size function
  that doesn't match yet; the build takes that function from the piece (bytes, relocations, mapping symbols, unwind
  entry). `make diff` reports such functions separately. Validated with `Code/Maths/Matrix.cpp` (47/48 from source,
  `CCompressedMatrixNotAligned::DecompressIntoFullMatrix` from the original): the library is identical. All six
  `Code/Maths` units now build from `src/`.

**Learned**

- Function order in an object is LLVM's creation order (first reference or definition), so definitions must follow
  the original's source order (DWARF line numbers) for the layout to match; `funcdiff.py` can't see layout.

- Digging into `DecompressIntoFullMatrix` (headers.md, the open item): the instruction-selection scheduler places
  the up vector's copy after `Reorthogonalise`'s loads; IR order and debug intrinsics don't matter; volatile loads
  land where the original's are. A way to look at a function's machine code after every pass: compile its IR with
  `-Xclang -disable-llvm-passes -mllvm -print-after-all -mllvm -filter-print-funcs=NAME`.

- **`DecompressIntoFullMatrix` matches** with an empty memory barrier after reading the cross product's components
  (a stand-in for whatever the original had there; it emits no code). All 48 functions of `Matrix.cpp` and all six
  `Code/Maths` units now match from source; `config/nonmatching.csv` is empty again.

**Next**

- Merge #201 and #202, close #1 and #143; header chunk #2 (RenderWare types).
