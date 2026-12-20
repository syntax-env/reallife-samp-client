# 2026-11-03: HandObject.cpp's bone tags (#331)

**Done**

- `CHandObject`'s constructor picks its bone as `BONETAG_L_FOREARM` / `BONETAG_R_FOREARM`, from the DWARF's bone
  tag enum that #1446 added to `AnimManagerData.h`. Before, it was `33 : 23` with a comment saying the tags weren't in
  the DWARF.
- Checks: `make` is identical, and the format check passes.

**Learned**

- The old comment called 33 and 23 the hands. In the DWARF, the hands are 34 and 24 (`BONETAG_L_HAND` /
  `BONETAG_R_HAND`) and 33 and 23 are the forearms. The object hangs from the forearm bones.
