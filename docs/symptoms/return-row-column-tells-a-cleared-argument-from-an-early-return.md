# The return row's column tells a cleared argument from an early return

Family: 4.11

**Symptom:** a function that returns its argument or NULL (`if (!ok) { return NULL; } return arg;`) matches byte for
byte, both forms fold into the same `it eq; moveq r4, r0` select, but the original's last row (the `mov r0, r4` before
the epilogue) carries a `return` statement's line and column (`:165:5`), where ours carries the closing brace's
(`:56:1`).

**Try:** one `return`: `if (!ok) { arg = NULL; } return arg;`. With two `return`s clang makes a shared return block on
the closing brace; with one, the `ret` keeps the statement's location. `AnimOpen` (rtanim.cpp),
`RwEngineGetSubSystemInfo` and `RwEngineGetVideoModeInfo` (badevice.cpp), #2407; the PC 1.0 build needs the same form
for its branch.
