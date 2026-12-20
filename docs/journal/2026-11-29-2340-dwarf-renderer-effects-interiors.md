# 2026-11-30: DWARF pass over seven Renderer, Effects and Interiors units

**Done.** I fixed locals, scopes, location lists and inlined calls against the original's DWARF in `weather`,
`watercannon`, `sprite2d`, `fxManager`, `fx`, `InteriorGroup` and `InteriorShop`. The bytes are unchanged on both
architectures.

**Learned.**
- When the original has a register-only range (`r5`) and ours has `=N r5`, the local is set in an `if`/`else`, not
  initialised at its declaration and then overwritten. Examples: `dir2` in `Shop_PlaceEdgeUnits` and
  `numPedsToCreate` in `UpdateOfficePeds`.
- A lexical block that starts at a call whose result is tested is an `if` with a declaration in it:
  `if (char *pszTitle = strrchr(...))` in `CSprite2d::SetTexture`.
- `ReferenceAnims` and `DereferenceAnims` wrap their body in `if (!m_animsReferenced) { ... }` rather than returning
  early, which gives `blockIndex` its block.
- Writing `MIN`/`MAX` in `InteriorGroup_c::ArePathsLoaded` changes the bytes, because the macros evaluate their
  arguments twice. So does writing `bPlayerInAir` in `CWeather::Update` as `false` plus an `if`. Both are left as
  they were.
