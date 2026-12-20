# 2026-10-20: Code/SaveLoad (2/2), GenericGameStorage and PCSave (#153)

**Done**

- `Code/SaveLoad/GenericGameStorage.cpp` (14 functions), `GenericGameStorage_overlap.cpp` (18: the save and load
  loops, the work buffer, the checksum), `PCSave.cpp` (5) and the no-code `MemoryCardFileMgr.cpp` build from source;
  the library is identical with 99 units from source.
- Decompiled from the code and the DWARF only (user decision: not from gta-reversed, which nothing checks against the
  binary). `docs/decompiling.md` and CLAUDE.md say so.
- `tools/split.py` writes 8-aligned string literal pieces as mergeable `.rodata.str1.8` (20 pieces); the plain relink
  stays identical. Without it, this unit's `.rodata.str1.8` was padded 4 bytes longer in the relink.
- Headers:
  - New hand-written: `SaveLoad/GenericGameStorage.h` (the class, `CDate`, `CSimpleVariablesSaveStructure`, the
    `SaveDataToWorkBuffer`/`LoadDataFromWorkBuffer` templates) and `SaveLoad/pcsave.h` (inline error-code accessors).
  - New partial: `Control/garages.h`, `restart.h`, `setpieces.h`, `shopping.h`, `stuntjump.h`, `tag.h`,
    `gangwars.h`, `pickups.h`, `FrontEnd/Radar.h`, `CloudSaves.h`, `MobileMenu.h`, `Renderer/PostEffects.h`,
    `Peds/PopCycle.h`, `Core/ropes.h`.
  - `Save`/`Load` declarations in about a dozen existing headers.
  - `EndianBuffer()` is inline (no out-of-line copy, no static initialiser for `ms_WorkBuffer`).

**Learned**

- Five symptom rows:
  - declarations placed after a statement reorder the stack guard's store;
  - an unused local holding a call result;
  - a backward constant-count loop;
  - promoted strings resolved by `adr` (the original swaps the save and sync error messages);
  - `.rodata.str1.8` padding.
- funcdiff ignores call targets: `__aeabi_memcpy` against `__aeabi_memcpy4` only showed in `make`. The template's
  copy needed `(void *)` casts.
- Inline functions defined in a `.cpp` after their caller (`OpenFileForWriting`, `CloseFile`) are still inlined
  there; their out-of-line copies are ordinary globals. The DWARF marks them inline because they were inlined.
- Bool results and parameters compared with 1 (`cmp r0, #1`) are written `== true` / `!= true` throughout this
  code; `!x` gives `cmp r0, #0`.

**Next**

- The next unclaimed chunks, smallest first (#145 Objects, #142 Interiors, #77 Renderer).
