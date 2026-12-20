# 2026-11-03: FireProjectile matches after correcting the camera-mode table (#1265)

**Done**

- Remove `CCam::MODE_CAMERA` from `FireProjectile`'s rocket-launcher camera-mode allowlist. The original
  rejects this mode (46); the other eight accepted modes are unchanged. This makes the entire 2,012-byte
  function match naturally, including the `pTargetEnt` reloads. No hints, register bindings or new workaround.
- Remove Weapon.o's last row from `config/nonmatching.csv` and its obsolete nonmatching comment.
- The Windows r15c build of the complete unit matches all 60 function symbols, 32,014 bytes. DWARF types,
  lexical scopes, stack offsets, location lists and inlined locations agree for the changed function.
- The normal Windows arm64 compiler matches the full 1,976-byte function too. In the complete arm64 unit,
  the matching set grows from 50/60 to 51/60 functions, with no losses; Weapon.o remains an existing
  whole-unit fallback in `config/nonmatching-arm64.csv`, which this change does not alter.
- Full armv7 `make -j2 report` links a library byte-identical to the original. No headers change.
  Local tools use Ubuntu/Wine 6.0.3, not the Nix/bubblewrap `verify-pr.sh` wrapper.

**Learned**

- The apparent spill-only difference also hid a wrong jump-table entry. The original's camera dispatch
  subtracts 7 and uses `tbh` at function offset 0x84, with its table at 0x88. Mode 46 is entry 39, at 0xd6:
  its value 0x321 targets the failure return at 0x6ca. The old source accepted it, targeting 0xe4 instead.
  The enum's name and value (MODE_CAMERA = 46) are confirmed in the original DWARF.
- A diagnostic branch-frequency probe reproduced every byte except that one table entry. Correcting the
  actual case list then reproduced the whole function under the normal compiler flags. The spill-placement
  near-tie was real, but the incorrect upstream case list changed the frequencies feeding it.
- `idiff`'s 594/596 aligned instructions made the jump-table discrepancy easy to miss: an instruction
  alignment is not a verification of the table's destinations. Decode the data too before treating the
  remaining instructions as pure register-allocation differences.
- The isolated debug-compiler probe was checked byte-for-byte against the Windows baseline before use;
  compiling optimized IR with `-Xclang -disable-llvm-passes` also preserves its bytes, whereas optimizing the
  IR again reverses three commutative floating-add operands.

**Next**

- #1265 has no nonmatching rows left on this branch. Leave the PR for maintainer review and manual merge.
