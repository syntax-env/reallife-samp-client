# 2026-11-03: AtomicModelInfo upgrade prefix names (#396)

**Done**

- `CAtomicModelInfo::SetupVehicleUpgradeFlags`: name the 13 upgrade-position IDs with
  `VehicleUpgradePosn` enumerators and the eight replacement component IDs with `CAR_*` frame IDs.
- Reuse `VehicleModelInfo.h` and `HierarchyIds.h`; no header definitions, table ordering, field types,
  prefix strings, terminator IDs or behavior change.

**Verified**

- All 21 names and values are present in the original armv7 library's DWARF. The existing header enums
  agree with them; no names are invented or taken from another reconstruction.
- With the Windows NDK r15c compiler, all 26 function symbols in the object match (1,734 bytes).
- Compared with an unmodified source copy from parent `038a7d29`, all 32 allocated ELF sections and
  their resolved relocation records are unchanged, including the two tables.
- Full `make -j1 report` links a library byte-identical to the original. The parent and this branch have
  no `wip/` drafts; the regression check reports zero losses.
- Formatting and whitespace checks pass. This used the local Ubuntu/Wine 6 environment;
  the Nix/bubblewrap `verify-pr.sh` wrapper was not run.

**Next**

- #396 remains open for the other ModelInfo units and other unnamed constants. This is a deliberately
  small naming pass that does not increase the decompilation matching count.
