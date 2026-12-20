# 2026-11-30: RxLockedPipeUnlock's block sizes as macros, and `FALSE ==` (#1298)

**Done:** a row pass on `RxLockedPipeUnlock` (`src/RWMBR/SDK/src/pipe/p2/p2define.cpp`). Bytes and DWARF are
unchanged on both targets. The FAKEMATCH stand-in at the function's start stays, so #1298 stays open.

- topSortBlockSize's right-hand side is a macro (name ours) summing two products,
  `maxNodes * (node + outputs) + maxNodes * sizeof(RxPipelineNodeTopSortData)`. The original has every instruction of
  it at 1761:32 (the load, both products, the sum). InstCombine folds the two products into the `* 180` at the sum's
  location. The later `depChaseBlockSize = maxNodes * sizeof(RxPipelineNodeTopSortData)` is CSE'd into the second
  product, which is why the original's `* 12` is at 1761:32 too.
- depChaseBlockSize's second sum (the rxReq and two cluster terms) is a second macro on one line: the original has
  its products at 1767:34, the right-hand side's start. As three separate terms it matches; factored (the cluster
  terms as one product, or `numNodes * (...)`) it doesn't. Its rows and those of the compacted and persistent
  additions now line up with the original's, column for column, on armv7 and arm64.
- Both `!ReallocAndFixupSuperBlock(...)` tests are `FALSE == ReallocAndFixupSuperBlock(...)`. The original's call rows
  are 9 columns past the test's (1783:30/21, 1873:26/17), and `FALSE == ` gives exactly that.

**Learned:**
- Three products sharing a right-hand side's first column are a macro, and a product whose value another statement
  also computes takes the first copy's row once it's CSE'd.
- A compare's row in an `if` is the condition's first token here, not its operator. `FALSE == f()` puts the compare
  at `FALSE` and the call 9 columns on.

**Next:** RxPipelineLock's `ReallocAndFixupSuperBlock` test is also 2069:30/21 (`FALSE ==`). The unit has other
column differences, in the stand-in's rows and the inlined helpers. #1298's stand-in is unchanged.
