# Entity.cpp: three more matching draft functions (chunk #125)

The draft in `wip/Code/Core/Entity.cpp` now has six matching functions, 262 bytes in total, out of the original
`Entity.o`'s 16,264 code bytes. Added `CEntity::DoesNotCollideWithFlyers` (60 bytes),
`CEntity::SetupBigBuilding` (56 bytes), and `IsEntityPointerValid` (54 bytes). These were reconstructed from the
original armv7 disassembly, line information and DWARF inline calls, then compiled with NDK r15c and the
repository's exact flags. `anno.py --obj` confirmed the new GOT and pointer-validator call targets; `funcdiff.py`
reported 6/6 functions and 262/262 non-relocated bytes matching. No new FAKEMATCH or original-function fallback
was needed. The switch in `IsEntityPointerValid` accepts type value 6, as shown by its original jump table; its
name is not known from the current header.

The supplied original APK libraries are under `build/original-lib/` only. The generated linker command searches
that directory before the other external libraries, while retaining the documented patched OpenAL input. `make`
reported `build/libGTASA.so: identical to the original`; the complete rebuilt file and target each have SHA-256
`798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7`. This checks the current `src/`
selection and original pieces: `wip/Entity.cpp` is compiled and compared separately, but is not linked in this
build. `make diff` passed 486/486 source objects; its 58 existing original-function fallbacks were unchanged.
`make report` passed, and its draft-match CSV gained precisely the three new Entity functions with zero losses
among other drafts. Source-header layouts passed 549/549 and the changed file passed `tools/format.sh --check`.

The remaining Entity functions have not been reconstructed, so this unit stays in `wip/`. The full
`tools/verify-pr.sh` worktree/sandbox check cannot run from this source snapshot because it is not a Git clone.
Next, work through the other Entity functions in original source order; only move the unit into `src/` once the
complete linked library matches with Entity compiled from source.
