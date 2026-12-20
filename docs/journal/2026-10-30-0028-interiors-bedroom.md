# 2026-10-30: InteriorBedroom from source, chunk #140 done

**Done**
- `Code/Interiors/InteriorBedroom.cpp` matches (2 of 2 functions) and moved from `wip/` to `src/`; `make` stays
  identical. That was #140's last unit (Interior, FurnitureManager and InteriorBathroom were already from source).
- The fix was the declaration order of the switch locals: `int32 infoType, infoPosX, infoPosY, infoDir;` in both
  switches (the DWARF has all four on one line, so this isn't a FAKEMATCH). The previous draft declared
  `infoType, infoDir, infoPosX, infoPosY` and was 4 bytes long, with `infoDir` in `r6` and the cases' tails unmerged.

**Learned**
- Declaration order sets the order of the `phi`s that mem2reg puts after a switch, and that picks the registers
  the cases fill and whether branch folding can merge their tails. New symptom:
  `docs/symptoms/declaration-order-unmerges-switch-case-tails.md`.
- Checking it in the IR first: emit `-S -emit-llvm`, rename the function's numbered values to named ones
  (`%N` to `%vN`, `; <label>:N:` to `vN:`, name the argument and the entry block) so instructions can be moved,
  permute the `phi` lines and compile back with `tools/cc.sh --c`. Here 9 of the 720 orders of the first switch's
  `phi`s matched its region, which pointed at the declarations.
- One switch's declaration order changed the other's registers, so the two had to be searched together (24×24
  compiles, 6 matched; the one with the same order in both switches is kept).
