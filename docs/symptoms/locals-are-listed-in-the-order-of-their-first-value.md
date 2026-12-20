# Locals are listed in the order of their first value, not their declarations

Family: 4.11

**Symptom:** `tools/dwcmp.py` reports `order:` for locals declared on one line (`RwLLLink *end, *cur;`,
`float RightDist, LeftDist;`), and swapping the declarations doesn't clear it, or clears it in one function and
breaks it in the next. `tools/locals.py`'s `#N` (the DWARF's listing) disagrees with the declaration order even
though both sides declare the same names on the same line.

**Try:** order the *first assignments*, not the declarations. A local with a location is listed where its first
`DBG_VALUE` falls in the code: swapping `cur = rwLinkListGetFirstLLLink(...)` and `end = rwLinkListGetTerminator(...)`
in `RwTexDictionaryFindHashNamedTexture` (`handy.cpp`) fixed its `order:`. Locals that start as constants come out the
other way round from their statements: `float a = 1000.0f, b = 1000.0f;` is listed `b, a`, while the chained
`a = b = 1000.0f;` (which assigns `b` first) is listed `a, b`, so `RightDist = LeftDist = 1000.0f;` in
`FlyAIHeliInCertainDirection` (`carctrl.cpp`) and `posX = posY = posZ = 0.0f;` in `FileLoader_overlay.cpp` keep the
original's order where one initialiser each reverses it. A local with only a `DW_AT_const_value` (one constant, no
location list) is listed in declaration order. Where the original has the locals on one line, declare them on one line
too (`float ForwardX, ForwardY, Length;` in `FireFixedMachineGuns`, `float Speed, Result;` in
`PedCreationDistMultiplier`). A probe confirms all of this for this compiler, and it holds for locals on separate
lines as well: `int *a;` and `int *b;` on two lines, assigned `b` first, are listed `b, a`. Declaration lines only
decide when each local gets its first value at its declaration.

Check the bytes after every swap. Moving an address-taken local's declaration (`BankID`/`SoundID`) or a loop counter's
can move stack slots or registers, and swapping `CText::Load`'s `bReadKeyChunk, bReadTextChunk` changed three
functions. Some `order:` lines survive every spelling (`CQuaternion::Slerp`'s `fAlpha, fBeta`, the collision triangle
tests). Leave those.

Sources: `docs/journal/2026-11-29-2157-dwarf-peds-weapon-audio.md`, `2026-11-29-2202-dwarf-rwstuff.md`,
`2026-11-29-2210-dwarf-event-objects.md`, `2026-11-29-2210-dwarf-text-skeleton-small-units.md`,
`2026-11-29-2202-dwarf-maths.md`, `2026-11-29-2202-dwarf-collision.md`, `2026-11-30-0024-dwarf-core-frontend-1.md`.
This refines §4.9's "the DWARF lists variables declared on one line in reverse" (`CBirds::Render`), which is the
constant-initialiser case.
