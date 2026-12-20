# 2026-10-31: RenderWare src 2/5 (#22) from source: baimage, baresamp, batextur

**Done:** the last three units of chunk #22 build from `src/` (`make` identical with clang.exe):
`RWMBR/SDK/src/baresamp.cpp` (RwImageResample), `batextur.cpp` (TextureRasterDefaultBuildMipmaps) and
`baimage.cpp` (RwImageCopy, ImagePathForAllFullNames). Every fix came from the line table or the DWARF.

**Learned:**
- These RenderWare files are indented with **4 spaces**, not tabs: `pipeline->embeddedPacketState =` at column 35,
  `nPos += 0x10000;` at 18 three levels in, `if (` conditions at the statement's column + 4. Count columns that way
  here.
- `ImageResampleGetAvgPixel`: the pre-loop `ImageResampleGetSpan` call has the in-loop call's row (176:13): the body
  starts with the call and the code after the loop repeats it; SimplifyCFG hoists both into the loop header and
  rotation copies it before the first test. The remaining `vadd` operand order was then `RwRGBARealAdd(_rrpCol,
  &rrAdd, _rrpCol)` in the body (symptom `call-before-loop-test-hoisted-from-body-and-exit.md`).
- `TextureRasterDefaultBuildMipmaps`: the null-source path comes first, and each create is followed by an
  `if (mipArray[0])` block holding the allocation test and the copy (cond columns 13/17/21); the join's
  `if (!mipArray[0]) return NULL;` then gets the original's phi. Width, height and depth go through the
  `RwRasterGetWidth`/`RwImageGetDepth` macros (their loads have the macro's column); `if (RwImageAllocatePixels(...)
  == NULL)` because the call and its test share column 17 (`null-check-join-from-nested-if-blocks.md`).
- `RwImageCopy`: the original zeroes `destImage`'s register in ImageConvertDepth's error path and then writes
  through it: the source sets `destImage = NULL` when the conversion fails and still updates the flags (a real
  bug in the original, kept). ImageConvertDepth's `result` is DWARF `const 0`: `RwBool result = FALSE;`, returned
  in the error case, `return TRUE` at the end; its locals follow the DWARF's lines, and each loop advances `cpSrc`
  before `cpDst` (lines 2288/2289, 2310/2311) (`zeroed-pointer-register-in-an-error-path.md`).
- `ImagePathForAllFullNames`: the absolute-path case comes before the search loop (its ImageGetScratchMem is inlined
  at line 1494, the loop's at 1533), with an early `if (!fullname) return NULL;` (rwstrcpy at depth 2).

**Next:** chunk #22 is done; #23 (p2altmdl, p2define, p2dep) has its own pull request.
