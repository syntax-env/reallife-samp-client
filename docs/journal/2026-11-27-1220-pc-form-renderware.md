# 2026-11-27: PC forms where mobile can't tell, RenderWare, renderer, maths (#2713, #2720, #2736, #2737)

## Done

- #2713 (Matrix.cpp, `CMatrix::SetUnity`): the twelve stores written out, three a line on four lines as the
  issue gives them (in `// clang-format off`), in place of `ResetOrientation()` and three stores. Our rows now have
  libGTASA's shape: line 1 of the body at :8 (one strd) and :30, and so on for four lines, `bx lr` on the brace
  (the original's :5 and :27, with a tab where we indent four spaces). dwcmp's `calls-extra: CMatrix::ResetOrientation`
  for SetUnity is gone (OK now).
- #2720 (Sprite.cpp, both `CSprite::Set4Vertices2D`): `pv = &maVertices[n];` in place of each `pv++;`.
- #2736 (rpmatfx.cpp, `MatFXMaterialStreamRead`): `if (texture != NULL)` at the four tests the issue names (the
  issue's lines 541, 547, 592, 613; the other `if (texture)` tests in the file are other functions').
- #2737 (p2dep.cpp, `_PropagateDependenciesAndKillDeadPaths`): the duplicate-cluster RWERROR names
  `cluster2->name`.

`make` and `make ARCH=arm64` both identical. Each changed unit compiled from main's text and from the new one: the
same funcdiff counts, `dwcmp -a --loclists --inlined --types --scopes --frame` the same but for line shifts and
SetUnity's gain, `lines.py --obj --cols` the same rows (line numbers aside) for the Sprite and matfx functions, and
p2dep's object the same code and line table (the RWERROR leaves nothing in this build).

Nothing left out; none of the sites carried a FAKEMATCH marker.
