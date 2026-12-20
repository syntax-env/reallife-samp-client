# An unused local the DWARF lists with no location is just declared

Family: 4.11

**Symptom:** `tools/dwcmp.py` reports `missing:` locals that the original lists with no location at all (`[no
location]` in `tools/locals.py`, `original -` in `--loclists`), and nothing in the code seems to need them: no
register or stack slot is unaccounted for.

**Try:** declare them on their DWARF line and leave them unused. A local whose value is never used gets no location,
so an uninitialised declaration gives the original's DIE, and so does one initialised from a constant string that the
optimiser drops. Examples: `StringLength` and `TestString[800]` in ten `CMessages::Add*` functions,
`zDiffInv`, `retVal` and `__dbFunctionName` in the RenderWare MBR units, `RQ_Command_rqVertexStateCreate`'s
`state`/`vBuffer`/`iBuffer`/`desc`, `emu_glEndInternal`'s `totalStride`, `VisibilityPlugins.cpp`'s `pGeom`,
`newAlphaTest` and `alphaValue`, `TaskTypes.cpp`'s `bReturnValue`, and RenderWare's shutdown flags
(`texDictsExistOnShutdown`, `effectDictsExistOnShutdown`, only set in debug builds). A function that returns through
a local can have it with no location too (`fxUtils`' `OpenFile` and `CloseFile`: `void *id`, `int32
fileCloseResult`). Such a local can need a header the unit doesn't include yet: `texcreate`'s `compressedFormat` is a
`GLenum`, and the original's line table lists `stubbedgl.h`.

Rule out the other readings first:
- With a low `#N` and at function scope, it's a folded `static`
  (`docs/symptoms/a-function-scope-local-with-no-location-is-a-folded-static.md`).
- Next to a second inlined call of the same helper, it's a value computed and left unused:
  `FindObjectsKindaCollidingSectorList`'s `float Temp = pEntity11->GetBoundRadius();`, whose loads GVN merges.
- A pointer with no location whose twin cast holds the register was assigned later in the original: `pPed = (CPed
  *)pEntity;` inside `CallOffChaseForAreaSectorListPeds`' scan block, with the scan reading `pEntity`.
- With a constant (`const=N`, `=K`), the declaration had an initialiser
  (`a-constant-the-code-never-uses-is-a-dead-initialiser.md`).

Declaring can still cost rows: `CVehicle::IsUpsideDown`'s `vCarUp`/`vCarRight` have no location in the original, but
reading `GetMatrix().GetUp()` directly with the locals declared and unused made the rows worse, so they stayed.

Sources: `docs/journal/2026-11-29-2004-dwarf-population-pedgroup-messages.md`, `2026-11-29-2240-dwarf-rwmbr-i-1.md`,
`2026-11-29-2218-dwarf-oswrapper-rw-locals.md`, `2026-11-29-2202-dwarf-rwstuff.md`,
`2026-11-29-2251-dwarf-task-cover-manager-jump.md`, `2026-11-30-0052-dwarf-rw-rest-2.md`,
`2026-11-29-2354-dwarf-animation-effects-misc.md`, `2026-11-30-0038-dwarf-rw-rest-1.md`,
`2026-11-30-0024-dwarf-core-frontend-1.md`, `2026-11-29-2202-dwarf-damagemgr.md`.
