# EntryInfoList.o from source: whole-library match (chunk #125)

## Baseline and link input

- With `lib/armeabi-v7a/libSCAnd.so` from `zyqvolt/gta-reversed-android`, even an all-original-pieces relink failed
  (0/35 sections identical). The uploaded `2.10.zip` contains `libGTASA.so` for armv7 and arm64 but no matching
  `libSCAnd.so`. This was a link-input failure before any EntryInfoList source was selected.
- For a **local verification only**, generated a symbol-only `libSCAnd.so` under `build/stub/` from the supplied
  `libSCAnd.so`'s defined dynamic symbols and the target `libGTASA.so`'s unversioned undefined symbol names/types.
  It exports the 42 common unversioned names, `__aeabi_ldivmod`, and 2,939 other supplied-library exports whose
  names are absent from the target's dynamic symbol table (2,982 exports total). It has no undefined symbols.
  Built it as an ARM shared object with the NDK r15c tools and SONAME `libSCAnd.so`, then added its directory ahead
  of the APK library directory in a **local copy of the generated** `build/split/link.sh`. Neither the proxy,
  original game bytes, nor the generated link-script edit are committed. This proxy is a linker test input, not a
  usable runtime Social Club library. The repository's normal link method and flags were otherwise unchanged.
- `tools/split.py ... --diff` on an all-original-pieces relink then reported 35/35 sections identical and the files
  identical. `cmp` and SHA-256 agreed: `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
  With the previously pushed `CDecisionMaker` header correction and EntryInfoList still in `wip/`, `make` also
  printed `build/libGTASA.so: identical to the original`. This established the source baseline before promotion.

## Source and verification

- Moved `EntryInfoList.cpp` from `wip/` to `src/Code/Core/` and removed its draft-status comment. The three bodies
  remain those reconstructed from the original instructions, DWARF locals, and line table in the earlier journal.
  `make` with this source selected prints `build/libGTASA.so: identical to the original`, with the same complete
  62,578,488-byte SHA-256 above. This full-file comparison includes call relocations, GOT entries, symbol tables,
  and DWARF; `funcdiff.py` independently reports 3/3 functions (252/252 non-relocated bytes).
- `make diff`: 483/483 objects match, with 58 existing functions taken from the original through
  `config/nonmatching.csv` elsewhere. `make report` passes; `dwarf2h.py --check-src src` passes 549/549 layouts.
  Clang-format 21.1.8 passes the changed `src/` header, `EntryInfoList.cpp`, and the remaining `Entity.cpp` draft.
  `wipcheck.py` reports no losses in unchanged drafts after moving EntryInfoList into `src/`; Entity remains in
  `wip/` with 3/3 functions matching. There is no new FAKEMATCH or original-function fallback for EntryInfoList.
- The checkout is a verified source snapshot rather than a Git clone, and the full `verify-pr.sh` worktree/sandbox
  path was not available. The equivalent local compile, linked comparison, format, header-layout, report, and
  unchanged-draft regression checks above were run directly. The original APK's link dependency was unavailable;
  the full match here was proved with the isolated symbol-only link input, so this detail must remain visible to
  reviewers. The upstream #125 claim status was inaccessible from this account.

## Updated main

- The fork's `main` advanced from `1475af642a3d36173eaa08f6a8b0ca8479d090c9` to
  `e1561a63bfc851f8010b6bc209041f6ef787ff10` while this branch was in progress. Integrated its three new
  source units (AEPedAudioEntity, InteriorBedroom, InteriorKitchen) and retired their old drafts in the local
  snapshot. With this branch's source on that newer base, `make` again printed the complete library as identical
  (SHA-256 `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`), and `make diff` reported
  486/486 objects matching, with 58 pre-existing original-function fallbacks.
