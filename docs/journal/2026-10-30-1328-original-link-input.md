# EntryInfoList: verified with the original APK link libraries

The newly supplied `lib.zip` contains the armv7 libraries from the same package as the target. Its
`libGTASA.so` is 62,578,488 bytes and has SHA-256
`798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`, identical to the target already
in `lib/`. Its `libSCAnd.so` is 6,767,436 bytes (SHA-256
`a77a46e12bdc82762bdcc69f2b2ad36edbaf404c087bc12707930063dd7fae97`); the earlier library from the
separate reversed project was only 2,057,944 bytes and caused the all-original-pieces relink to fail.

Extracted the four armv7 libraries into `build/original-lib/`, leaving the user's existing `lib/` files alone.
For this verification, the generated original linker command was used with only the search path for that extracted
directory inserted before the existing `lib/armeabi-v7a` path. The repository's documented patched OpenAL link
input in `build/split/libs/` retained its original precedence. The temporary symbol-only input documented in the
preceding journal was **not** used for the checks below.

- Relinking **all original object pieces**: 35/35 sections identical, `cmp` exit 0, whole-file SHA-256
  `798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`.
- Building the current fork `main` source selection, including `src/Code/Core/EntryInfoList.cpp` and the earlier
  `CDecisionMaker` header correction: `make` reports `build/libGTASA.so: identical to the original`; the output
  has the same complete-file SHA-256. The linker map loads `libSCAnd.so` and `libImmEmulatorJ.so` from the extracted
  APK directory and the documented patched `libOpenAL32.so` from `build/split/libs/`.
- `make diff`: 486/486 source objects match; 58 pre-existing functions elsewhere are taken from the original by
  `config/nonmatching.csv`. `make report` passes. EntryInfoList's three functions total 252 bytes and require no
  new FAKEMATCH annotation or original-function fallback. The partial `Entity.cpp` stays in `wip/`.
- Changed-source formatting, 549/549 source-header layouts, and unchanged-draft regression checks passed in the
  preceding verification. Full `tools/verify-pr.sh` could not be run in this source snapshot without a Git clone.

No game libraries, generated link scripts, or diagnostic binaries are committed. This authentic-input test
supersedes the preceding journal's symbol-only proxy as evidence of the whole-library match.
