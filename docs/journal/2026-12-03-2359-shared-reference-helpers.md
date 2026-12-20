# 2026-12-03: shared helpers in Core/dma.h, starting with TIDYREF and REGREF (#2909)

**Done:** a community member suggested named helpers for forms written out at many sites, with names of their own:
TIDYREF and REGREF for entity references, then screen/HUD scaling, frame timing and the PC HUD's layout. They're a
"Shared helpers" section at the end of `Core/dma.h`. Almamu/gtasa-pc-matching has the same section, word for word.
This first part converts the references: TIDYREF (`if (ent) { (ent)->CleanUpOldReference(ref); }`) replaces
CLEAR_REFERENCE (6 sites, removed from Entity.h) and every `if (p) p->CleanUpOldReference(...)` whose block holds
only that call (183). REGREF replaces the RegisterReference statements (414). Both builds are identical.

**Decided:** the helpers sit in dma.h, not a header of their own, and TIDYREF isn't wrapped in `do { } while (0)`.
Both are because of PC's cl 13. A newly included file is one more symbol in its symbol serial, and so is every
literal, such as that `0`. Either moved PC's count-fragile functions, and the helpers must read the same in both
projects. Cleanups inside a bigger block (`p = NULL` after, other statements) stay written out (175), as do the three
RegisterReference calls on `this`.

**Note:** libGTASA's line table shows some of these calls at the statement's column, as a macro would give, and others
at the method's. The helpers cover both kinds, since they're the report's names, not the original's. The DWARF is
grafted from the pieces, so it doesn't change.
