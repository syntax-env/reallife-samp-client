# Code/Core/EntryInfoList.cpp first pass (chunk #125)

## Done

- Confirmed link order 430, `ARM-Android-NVIDIA/OSWFinalRelease/EntryInfoList.o`, and the original code range
  `0x3eee68`–`0x3eef64` (252 bytes). The unit belongs to chunk 119, mapped to issue #125 in `config/chunks.csv`.
  The fork has no issue #125 and the upstream issue was inaccessible, so its claim status was not confirmed.
- Reconstructed `CEntryInfoNode::operator new`, `CEntryInfoNode::operator delete`, and `CEntryInfoList::Flush` from
  `tools/anno.py -l`, `tools/lines.py`, and `tools/locals.py`. The source uses the existing `EntryInfoNode.h`,
  `EntryInfoList.h`, `Pools.h`, and `Pool.h` inline bodies. No code from gta-reversed was used.
- Put the draft in `wip/Code/Core/EntryInfoList.cpp`. NDK r15c's `tools/cc.sh` compiles it; `funcdiff.py` reports
  3/3 functions and 252/252 non-relocated bytes matching (100, 48, and 104 bytes respectively). There are no
  FAKEMATCH annotations or original-function fallbacks for this unit.
- Temporarily selected the draft under `src/` and linked the whole library. The linked output was byte-for-byte
  identical to the pre-change rebuild (`cmp` exit 0; both SHA-256
  `4d918af751110a29827af3dbeaaa1bd791554b55fe4e531617c1dc86c6e00652`). Returned the file to `wip/`.
- `make compile` passed, `tools/format.sh --check wip/Code/Core/EntryInfoList.cpp` passed with clang-format 21.1.8,
  and `tools/dwarf2h.py ... --check-src src` passed (549/549 headers).

## Baseline limitation

- The attached armv7 `libGTASA.so` has the documented SHA-256
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`. All 1,266 restored source,
  build, and reference files were checked against the specified base commit's Git blobs. The exact r15c compiler,
  Windows `libgcc.a`, and pinned zlib/jpeg sources are installed locally.
- `libSCAnd.so` from `zyqvolt/gta-reversed-android` has Git blob
  `984b09f16f3c18577e4557cdae6ea69991f6ab6e`, but it is about 2 MB rather than the 7–9 MB library recorded
  for the original APK. The all-original-pieces relink has 0/35 sections identical, and its link map pulls 34
  `libandroid_support.a` members where the repository documents 16. This is not a verified byte-identical baseline.
- Independently, the unchanged source build reports 481/482 objects matching. `script13.o` differs in
  `_ZN14CDecisionMakerC2Ev` (334 compiled bytes versus 358 original bytes). The linked result differs from the
  original even before this draft is selected. No whole-library match is claimed here.

## Next

- Obtain `libSCAnd.so` from the same original 2.10 APK, resolve the existing `script13.o` regression, and rerun
  `make` until the complete library is identical. Confirm upstream #125's claim status before opening a PR.
- Only then move the unit from `wip/` to `src/`, run the full verification including draft regressions, and
  report it as a genuine matched unit.
