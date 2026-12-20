# A block that branch folding removes later decides two callee-saved registers

Family: 4.9

**Symptom:** arm64: a function differs in two or three registers only (`x9`/`x20`, `x25`/`x19` in `batexdb.cpp`'s
`LoadDataFile`), the location lists agree, and no instruction order or phi order of the IR changes it. Moving a
block of an inlined loop in the -O2 IR (compiled with `-Xclang -disable-llvm-passes`) does give the bytes.

**Why:** the greedy allocator queues global live ranges longest first, and ties go to the lower vreg number. Sizes
count slot indexes, and those include every instruction and block start that exists at register allocation, even
ones the coalescer, branch folding or tail merging remove afterwards. Two ranges of exactly the same size (1168 in
`LoadDataFile`: the container pointer across the first inlined `GetRLESegSize` switch, and inlined RLEDecompress's
`end`) flip with one slot more or less. Block moves only changed some ranges' sizes. The real difference was a
block the final code doesn't show: our `GetRLESegSize` had two case groups returning 16 (DXT3/5, PVRTC 4bpp), so
the switch had two `16` blocks that branch folding merged after allocation. The original has one group of four
labels.

**Try:** `-debug-only=regalloc` (the AArch64 debug clang) on ours and on the matching IR variant. Pair the
`selectOrSplit` records by outcome (vreg numbers and slots differ) and find the first vreg queued in a different
place. Compare its interval size with those of its neighbours in the queue, then look in the MIR listing before
allocation for removable blocks or copies inside those ranges: identical `return C` case groups, phi copies, empty
blocks. Then change the source that makes them (here, one case group for the four 16-byte formats: `LoadDataFile`
24/24, armv7 unchanged).
