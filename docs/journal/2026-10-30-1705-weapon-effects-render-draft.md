# 2026-10-30: WeaponEffects Render reconstructed as a compiling draft

Continued the active #198 claim after PR #740 merged, on a fresh branch from upstream main.
The remaining CWeaponEffects::Render now has a full compiling source draft in wip/. It covers the
flight lock-on sprites, aiming triangles and offscreen co-op markers, timed clearing/pulsing,
the second player's vehicle-aim overlay, target acquisition and player crosshair rendering.
Logic and constants come from the ARMv7 binary, its annotated calls/GOT references, DWARF locals
and line table; no external reversed source was used.

The DWARF location list for SizeMult confirms 1.8f in the first flight-sprite group and 0.8f
in the second. increFlag's original data is two true bytes. The original boundary comparison
loads and line columns support testing the screen dimension before zero for each coordinate;
that source form reproduces the original basic-block order. The line table puts the scale
Min and Max on separate lines, with the field as the second argument.

Render is not yet matching: NDK r15c builds 3900 bytes, versus the original 3924. Instruction
alignment is approximately 78%, which is only a diagnostic, not a correctness result.
The flight-sprite radius and black-border region still schedules differently, including a cosf
hoist before the clamp and different float-constant register lifetimes; these propagate into
register allocation elsewhere. Reversing the radius multiply operands, alternative lock-on flag
spellings, macro versus if radius clamps, and sharing the two border loops' index/array did not
resolve the mismatch. A <= radius clamp was worse (3928 bytes). Source-shape probes stay outside
the repository. No workaround annotation or original-function fallback is introduced.

All 14 earlier emitted symbols still match, including aliases and compiler-generated startup/cleanup
(602/602 bytes in funcdiff). Render stays in wip/; a source-based complete WeaponEffects relink
has not been established. Next: compare that flight-sprite region, use the DWARF declaration and
line order to identify the remaining shape difference, then verify the full unit before promotion.

Validation: full make relink remains byte-identical, changed-file formatting passes, and the
draft-regression comparison against the upstream-main baseline passes with 7205 matching symbols,
zero gained/lost and zero regressions. All sources/headers/config/tools outside this draft are unchanged.
The local Nix-specific verify-pr sandbox was not run in the Ubuntu tool environment.
