# 2026-10-21: naming issues

**Done**

- `tools/chunks.py --naming` creates a naming issue ("Name constants in ...", label `naming`) for each unit chunk
  with a decompiled unit, recorded in `config/chunks.csv`'s new `naming_issue` column (`docs/workflow.md#naming`).

**Decided**

- The user wants the magic numbers named, tracked as issues like the decompilation chunks. Names come from the DWARF
  where it has them; otherwise we choose them from how the values are used and mark them as ours (unconfirmed).

**Next**

- Rerun `tools/chunks.py --naming --create` when a chunk gets its first decompiled unit.
