# 2026-11-05: dwarf2h emits anonymous enums

**Done:** `tools/dwarf2h.py` dropped every anonymous enum: `walk` skipped nameless types at namespace scope, and
`record` skipped nameless nested types unless a member used them. Naming work then read the missing save error codes
(`NO_ERR_SUCCESS` ... `LOAD_NOT_SUCCESS_WRITE_ERR`, `PCSave.h:20`), slot states (`SLOT_FILLED` ...,
`GenericGameStorage.h:263`) and `CVehicleAnimGroup`'s `DOOR_TIME_*`/`ANIM_OFFSET_*` as "no names in the DWARF". They
are now emitted as `enum { ... };` under `// anonymous enum, <file>:<line>`, in the header of their `DW_AT_decl_file`
(nested in their class when they are): 284 of them. `--check`: the same 12 headers fail as before (now of 1,185, six
new headers holding only anonymous enums), the same layout and template instance results; `--check-src src` passes
(three more hand-written headers are checked: `commands.h`, `HierarchyIds.h` and `GameState.h` hold only
anonymous enums in the DWARF).

**Learned:** a compile unit that only uses the enumerators of `typedef enum { ... } tWheelState` (or of a member's
`enum { ... } m_x`) has the enum without the typedef, so emitting every anonymous enum redefined those enumerators
(49 more headers failed to compile). `drop_shadowed_enums` drops an anonymous enum with the same enumerators as a named,
typedef'd or member enum. Anonymous enums don't vote on a header's case spelling unless nothing else is in it: counted
like the rest, the one in `PCSave.h` flipped `Code/SaveLoad/pcsave.h` (the spelling `src/` uses) and `--check-src`
lost it.

**Next:** anonymous (and named) enums local to a function still aren't emitted.
