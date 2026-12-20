# 2026-11-03: GenericGameStorage's stat index named (#335, part)

Session: ai_2.

**Done**

- `CGenericGameStorage::DoGameSpecificStuffBeforeSave` increments stat 136, the DWARF's `TIMES_SAVED`. `make` stays
  identical.

**Learned**

- `C_PcSave::SetErrorCode` takes a plain `int` in the DWARF (no enum), so the error codes (5, 6, 11) have no DWARF
  names.

**Next**

- #335: the error codes (invented names, marked unconfirmed, if anyone wants them).
