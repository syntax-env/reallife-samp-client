# 2026-10-30: OSWrapperInt.cpp second pass (419 to 428 of 455)

Chunk #32, the OS wrapper's unity build (`wip/Code/Android/OSWrapperInt.cpp`): its "codegen left" functions. One
session with three helper agents on scratch copies of the tree. The empty NVIDIA helper files weren't touched
(another pull request brings them in from upstream), so the functions blocked behind them stay blocked.

## Done

- **Now matching (9):**
  - `OS_FileOpen`
  - `OS_FileSetPosition`
  - `AND_FileUpdate`, and with it `NVEventAppMain`, which no longer inlines it
  - `ZIPFile::Initialize`
  - `ButtonContainer<100>::Update`
  - `OS_GamepadTouchpad`
  - `findDataMatch`
  - `NVEventGetNextEvent`
- **Closer, still not matching:**
  - `OS_ConvertUTF16toUTF8`: similarity 0.59 to 0.85. Its 2-byte lead byte's shape is now the one the columns give.
  - `nvGetSystemCapabilities`: the config-line test is one `&&`, as its columns say. The code is unchanged.
- **Still left:** `NvFOpen` (where the `ReadApkAsZip` load sits) and the two above. Each function's comment says what
  was tried.

## Learned

- **AND_FileUpdate was inlined into NVEventAppMain because of the inline budget.**
  - With the first file's `UpdateRead` called once before a `while ((curFile = curFile->nextAsyncFile))` loop, its
    inline cost is 225, exactly the threshold, so the inliner declines it. The `do`/`while` cost 170.
  - LLVM 5's late SimplifyCFG merges the two calls into one, which is why the original's call has line 0.
  - Measure the cost with `-Rpass=inline -Rpass-missed=inline` while lowering `-mllvm -inline-threshold`
    (`docs/symptoms/inline-cost-at-the-threshold-from-a-merged-call.md`).
- **A DBG_VALUE between a compare and its branch blocks `cbz`.** Two more cases, added to the existing symptom file:
  - `ZIPFile::Initialize`'s header loop, rebuilt from the line table.
  - `NVEventGetNextEvent`'s inlined `retVal`, declared where the DWARF puts it.
- **OS_GamepadTouchpad: the columns give the source order of the `&&`.**
  - The columns are 131:6, then 131:48 for the `&&`. That puts `lastGamepadType[padId] == OSGT_XperiaPlay` first,
    though the code tests `touchId < 2` first.
  - Written that way, with `return (*x != 0 && *y != 0);`, it matches.
- **OS_ConvertUTF16toUTF8: pairwise store sinking.**
  - The original merges the arms' stores pairwise. That needs `charWidth = N;` before each arm's array stores: the
    first SimplifyCFG runs before SROA and stops at a local's store
    (`docs/symptoms/local-assignment-last-in-a-branch-stops-early-sinking.md`).
  - The 2-byte lead byte's columns (16:23 `|`, 16:51 `>>`) fit `0xC0 | ((utf16[src] & 0x1F << 6) >> 6)` exactly.
  - What's left: the original narrows the 3-byte middle byte to 8 bits (`bfi` of `0x3FFFFFE`, i.e. `0xFFFFFF80`)
    and puts its operations at the right-hand side's column. An `(unsigned char)` cast does that (0.948), but the
    columns rule it out, so it's not used.
- **OS_FileOpen and OS_FileSetPosition:** both from shared calls and column evidence.
  - `OS_FileOpen` calls `strlen(BasePath)` once for both uses and tests `filename[0] == '/'` first.
  - `SetPositionAsync` makes its own `NvFSeek` call for the `subLength` case, with `subOffset + position`.
- **ButtonContainer<100>::Update:** its pending-changes loop was wrongly in an `else`. The line table and the branch
  targets put it after the clear block. The behaviour doesn't change.
- **findDataMatch:** has a `if (!*str) return d;` that can never fire. The line table has it, and the original tests
  it after a mismatch.
- **NvFOpen, unconfirmed:**
  - The original loads `ReadApkAsZip` before the appPrefix `sprintf`, and two line-0 column-5 instructions there look
    hoisted from both arms of `if(!appPrefix)`. So some shape reads it before the branch.
  - No shape for it was found.
- **nvGetSystemCapabilities:**
  - Removing the `hasArchTegra`/`hasTegra` bool locals fixes the counters' register swap.
  - The DWARF lists both bools, so they stay.

## Decided

- No FAKEMATCH. The cast that brings `OS_ConvertUTF16toUTF8` to 0.948 contradicts its columns, so the draft keeps
  the column-consistent shape.
- `OSWrapperInt.cpp`'s first comment: only its "codegen left" line changed, so this merges cleanly with the NVIDIA
  helpers' pull request.

## Next

- `NvFOpen`: find the shape that reads `ReadApkAsZip` before the branch.
- `OS_ConvertUTF16toUTF8`: find what narrows the middle byte without a cast at column 18. Look at IR from
  `-emit-llvm` with `-disable-llvm-passes` and edit it.
- `nvGetSystemCapabilities`: the bools' debug values decide its register allocation.
- Once the NVIDIA helpers are in from upstream, recount the ~20 functions blocked behind them.
