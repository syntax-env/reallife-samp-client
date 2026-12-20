# 2026-10-30: batexdb.cpp from source, batexdb_runtime DeleteTextures closer

**Done** (chunk #25):
- `RWMBR/SDK/src/texdb/batexdb.cpp` builds from `src/` (24/24, was 21/24 in `wip/`):
  - `TextureListing::GetMipCount` (and `GetTotalSize`, which inlines it): `(curWidth >> 1) > 1 ? (curWidth >> 1) : 1`
    instead of `curWidth / 2 ...` (symptom file `halving-compare-folded-with-a-divide.md`).
  - `TextureListing::GetRQFormat`: the case order `tools/permuter.py --cases` found (with a `default:` group of its
    own next to `case GL_UNSIGNED_BYTE:`). The line table doesn't record the order (every case is on line 245), so
    the comment above the function says where it comes from.
- `batexdb_runtime.cpp` (still 35/43): `TextureDatabaseEntry::Delete` now declares the `ext` local the DWARF lists
  (`_rwGlRasterExt *`, line 321); `DeleteTextures` adds `deletedAmt` before the `S_Inactive` store, as lines 974/975
  say, which keeps the two status stores in separate blocks as in the original (180 bytes against 188; the loop's
  entry block and header duplication still differ, see the draft's first comment).

- `TextureListingContainer::CreateRaster` matches (`batexdb_runtime.cpp` 36/43). The DWARF's `curWidth`/`curHeight`
  locals (lines 199/200) are set from the listing and used in the `F_RUNTIME` block. The `alpha` store comes before
  `cube` (lines 179/180, by their columns). The mip loop is a `do`/`while (++curMip < numMips)`: the original has no
  zero-trip guard, and its compare is on line 217, column 2, a `while` on its own line.

**Learned:**
- An out-of-line copy of an inline helper (here `TextureDatabaseEntry::Delete`) carries its abstract DIE's locals
  (`ext`), which `tools/locals.py` on the callers doesn't show; `llvm-dwarfdump --debug-info=<abstract DIE>`.

**Next:** `DeleteTextures`'s loop shape (then `UpdateStreaming` and the destructors should follow), `SortEntries`,
`LoadFullTexture`, `Load`.
