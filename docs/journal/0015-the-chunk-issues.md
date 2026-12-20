# 2026-10-20: The chunk issues

**Done**

- With the user: size-capped chunks (up to ~20 KB of code, by directory, in link order; bigger units alone) and
  header chunks first. `tools/chunks.py` builds the plan (`config/chunks.csv`) and created the **200 issues**: #1–#6
  headers (maths, RenderWare types, entity hierarchy, core systems, tasks and events, audio), #7–#200 units, labelled
  `decomp` and by area, the 10 smallest `good first issue`.
- `docs/workflow.md`: claiming a chunk, branches, checking with `make`, pull requests, what done means.

**Learned**

- The counted code is about 4.0 MB in 638 units; 53 units are over 20 KB (`Core/Camera.cpp` is 148 KB).

**Next**

- The header chunks, then units.
