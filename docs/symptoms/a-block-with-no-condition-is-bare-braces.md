# A lexical block with no condition around it is a bare `{ }`

Family: 4.11

**Symptom:** `tools/dwcmp.py --scopes` reports `block missing` (and `scope!` for its locals): the original has a
`DW_TAG_lexical_block` holding a few locals, but the line table shows no test, loop or `else` where it opens. Its code
runs straight on from the statements before it. Ours has the locals at the enclosing scope.

**Try:** open the block with bare braces, from the first statement it covers to its last:
`CTaskSimpleHoldEntity`'s two constructors (`{ int32 blockIndex = m_pAnimBlock - CAnimManager::ms_aAnimBlocks;
CAnimManager::AddAnimBlockRef(blockIndex); }`, `TaskSecondary.cpp`), RenderWare's `RWAPIFUNCTION` bodies and
`NVEventTouchEvent` in the OS wrapper, `TxdLoad.cpp`'s texture-dictionary readers (their locals in a bare block after
the chunk test, RenderWare's version check with the check gone), `CCamera::Process_1rstPersonPedOnPC`,
`KeepAreaAroundPlayerClear` and `CAEMP3TrackLoader::GetDataStream`, where the columns put `header = new tTrackHeader`
one tab deeper than the stream code before it. A block's indentation shows in the columns (one tab per level), so
the depth of a run of rows can show where the braces went.

What isn't a bare block:
- A block whose only local is in an `if`'s condition is `if (T *p = ...)`
  (`an-if-condition-declaration-has-its-own-block.md`).
- In a destructor, a local at function scope already lands in the body's own block, which the DWARF shows as one
  block over the whole body. An explicit `{ }` there is a second block.
- A block over everything but the final `return` can be a bare block too, and that one changes code (§4.11,
  `CAnimBlendAssociation::UpdateBlend`).

**Not always free:** a bare block changed the bytes in `CCollision::SphereVsEntity`, and the extra indentation makes
clang-format wrap lines the original kept on one, which moves rows (`// clang-format off` around those statements, as
in `Process_1rstPersonPedOnPC`). Where nothing says what opened the block (`CPostEffects::Fog` and `InfraredVision`,
a macro or a folded `if`), mark it **unconfirmed**.

Sources: `docs/journal/2026-11-29-2045-dwarf-task-secondary-basic.md`, `2026-11-29-2218-dwarf-oswrapper-rw-locals.md`,
`2026-11-29-2202-dwarf-rwstuff.md`, `2026-11-29-2220-dwarf-camera-hid-radar-physical-pools.md`,
`2026-11-29-2210-dwarf-text-skeleton-small-units.md`, `2026-11-29-2218-dwarf-audio-loaders.md`,
`2026-11-30-0052-dwarf-rw-rest-2.md`, `2026-11-29-2202-dwarf-collision.md`,
`2026-11-29-2326-dwarf-renderer-animation-1.md`.
