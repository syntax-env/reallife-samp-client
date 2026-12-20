# arm64: specialfx.o links from source (#1802)

**Done** (armv7 `make` identical, `make ARCH=arm64` identical)
- `specialfx.o` links on arm64, 75 -> 76/76; its row is gone from `config/nonmatching-arm64.csv`. armv7 stays 76/76.
- `C3dMarkers::PlaceMarker`, the sine block: an `if`/`else` (`docs/symptoms/arm64-compare-before-a-readnone-call-is-an-if-else-sunk-into-the-join.md`),
  no IR work needed. The columns gave it: the source of this function has no spaces around `-` and `<`
  (`(vecPosition.x-vecTempPlayerPos.x)`: 3240:33/34, `fCamRange<25.0f`: 3356:8/18), so 3343:9/18/31 is
  `if (pMarker->m_roofHeight<65535.0f)` at four tabs, and 3344 the first arm's `Sin` (3515:19/27/41 is
  `vecPosition.z += 0.3f * CMaths::Sin(m_angleDiamond`, also in the new-marker arm, which changes the same way).
- The body is inside `if (nType == 0 || ... || nType == 6) { ... } return pMarker;`: the null at the end, as the last
  session's `if (nType <= 6)` found. 3247:27 is the second `==` of a chain at two tabs (SimplifyCFG makes the range test);
  which values the text names beyond covering 0-6 is **unconfirmed**, and `nType <= 6` wasn't retried with the `if`/`else`.
- `CSpecialFX::Init`: `RwTextureRead("finishFlag\0", NULL)`, for `.rodata`
  (`docs/symptoms/arm64-string-with-an-embedded-nul-is-in-plain-rodata.md`): the original's 12 bytes after the jump table
  and before `traceIndices`, no symbol, no local in the DWARF. The literal's spelling is **unconfirmed**; it's the one
  form that gives those bytes with no copy, and armv7 is unchanged. Not a FAKEMATCH: nothing in the DWARF contradicts it.

**Learned**
- **Unconfirmed** (from memory of LLVM, not traced): `sinf` here is `readnone`, a chainless `FSIN` in the DAG until legalisation, so with the source-order scheduler the
  order on arm64 is the IR's, while armv7 puts the compare before the call either way. armv7 didn't tell the two
  apart, arm64 does.
- A compare's location is its condition's start, a load's the member's name, a constant's its user's: with the source's
  no-space style that rebuilds a line.

**What's left:** nothing in this unit.
