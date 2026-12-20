# 2026-10-30: WeaponEffects helpers from the ARMv7 binary

Claimed upstream #198 after checking its release comment, current claims and open PRs with `gh`.
Work uses an isolated checkout based on upstream main, separate from the active #125 claim.

Added `wip/Code/Weapons/WeaponEffects.cpp`: constructor, destructor, Init, Shutdown, IsLockedOn,
MarkTarget, ClearCrossHair, ClearCrossHairs, ClearCrossHairImmediately and ClearAllCrosshairs.
The global crosshair array and texture pointers follow the original DWARF types. Logic, constants,
function order and store order come from the supplied v2.10 ARMv7 binary and its line table.
No re3/gta-reversed source, new FAKEMATCH or original-function fallback is used.

NDK r15c (Android clang 5.0.300080), with tools/cc.sh's flags, gives 14/14 matching emitted
function symbols (602/602 bytes in funcdiff, including constructor/destructor aliases and compiler-generated
startup/cleanup). The Init and Shutdown call targets and the helpers' GOT references were also checked
against the original annotated disassembly. The changed source passes tools/format.sh --check.

The unit stays in wip/: Render (3924 bytes) is not written. WeaponInfo.cpp already builds from src/.
Next: reconstruct Render from its DWARF locals, line table and disassembly, preserve its static data,
and verify the complete unit through the whole-file relink before moving it into src/.

The full `make` rebuild reports `build/libGTASA.so: identical to the original` using the supplied
APK libraries; this validates the existing src/ selection and original pieces, not a linked WeaponEffects
draft. The original target has SHA-256 798751ae5cc0f3b7a65f63b70e23879bc1d4c6c28af914f539fcb47ee553adb7.
Weapon headers pass 7/7 compilation/layout checks, including WeaponEffects.h's 14 assertions.
The local Nix-specific verify-pr.sh sandbox was not run: this checkout uses an isolated Ubuntu NDK
and Python environment instead of /nix/store. Game libraries, toolchain and build products stay untracked.

Draft regression comparison against upstream main's unchanged source/header objects passes:
7205 matching symbols, 14 gained, zero unchanged-draft regressions and zero changed-draft losses.
The baseline CSV excludes the new draft; all baseline sources and headers are byte-identical to upstream main.

`make report` passes. Broader `make diff` reports 521/522 source objects matching, with 75 existing
original-function fallbacks. The sole object failure is TaskCar.o: the deleting destructor and Clone of
CTaskComplexCarDriveMissionFleeScene, and CTaskSimpleCarDriveTimed::Clone. A fresh compile of TaskCar.cpp
and headers extracted from untouched upstream main reproduces the same three mismatches (116/16,
116/56 and 164/52 bytes respectively). No src/, headers, config or tools are changed by this PR.
These baseline per-object differences do not prevent the whole-file relink from being identical;
the broader diff check is recorded as failing, not reported as a pass.
