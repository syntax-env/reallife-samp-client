# 2026-10-21: Cleanup tracking, a playbook, RenderWare headers (#2)

**Done**

- Merged #201/#202 (maths headers and units), closed #1 and #143.
- With the user: workarounds that match but aren't likely the original's are tagged `// FAKEMATCH: <why>`, listed
  by `make fakematches`, and get a `cleanup` issue (#203-#207 for the six in `Code/Maths`); `docs/decompiling.md` is
  the playbook for a unit, and `.claude/skills/decompile-unit` follows it for agents (PR #208).
- **#2:** the 44 RenderWare headers the game uses, from the reference plus each file's API, all passing the layout
  checks; `RQVector`'s inlines written and partly confirmed; `Renderer/color.cpp` decompiled with them. Details in
  [headers.md](headers.md#hand-written-headers).

**Next**

- Header chunks #3 (entity hierarchy) and on; the `cleanup` issues.
