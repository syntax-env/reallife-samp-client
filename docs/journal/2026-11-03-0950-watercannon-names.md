# 2026-11-03: watercannon.cpp constants from the DWARF (#389)

**Done**

- `watercannon.cpp`: car node 20 is `CAR_MISC_A` (three uses), camera mode 18 is `CCam::MODE_CAM_ON_A_STRING`.

**Learned**

- Left as literals: model 601 (vehicle models have no `MI_` names), the 32-point ring and 3-cannon array sizes,
  the index/vertex arithmetic. sprite2d.cpp (also in #389) wasn't checked.

**Next**

- #389: sprite2d.cpp, and VolumetricShadowMgr.cpp once it's decompiled.
