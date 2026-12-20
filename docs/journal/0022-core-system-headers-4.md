# 2026-10-22: Core system headers (#4)

**Done**

- #4's headers (`CPools`, `CTimer`, `CGeneral`, `CWorld`, `CStreaming`, the remaining model infos, sectors, pointer
  and entry info lists) with all their inline bodies; 130 headers, 30/30 vtables, library identical. Details and what
  confirmed them in [headers.md](headers.md#hand-written-headers).
- `Code/Core/PtrList.cpp` decompiled whole (8/8 functions): 14 units now build from source.

**Learned**

- Friends aren't in the DWARF; inlines that reach protected members need them.

**Next**

- PRs #210 (#3) and #4's for review; then #5/#6 (the remaining header chunks) and unit chunks.
