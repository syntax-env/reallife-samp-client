# 2026-10-19: COMDAT groups

**Done**

- Pushed the Makefile and the first unit.
- The pieces now put every weak symbol's section (2,191 inline functions, 121 vtables, 5 data objects) in a COMDAT
  group signed with its name, with its unwind section; text and `.bss` are cut at them. The relink stays
  byte-identical.
- Second unit, `src/Code/Audio/AEStreamingDecoder.cpp`: its vtable makes it emit the inline `GetHeader()`, which ld
  now discards in favour of the earlier piece's copy, as in the original. Library identical.
- `graft.py` keeps group sections ahead of their members.

**Learned**

- clang (this version) signs a group with the symbol's own name, and puts the function's `.ARM.exidx` section in it.
  Constructor calls of inline classes go to C2 directly, so there are no C1/C2 alias pairs among the weak symbols.
- Source shape again: `GetHeader()` is `m_pStream ? m_pStream->GetHeader() : NULL`, and the destructor clears
  `m_pStream` only inside its `if`.

**Next**

- More units; `make` naming the units that differ; then GitHub issues per chunk (ask first).
