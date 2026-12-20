# Struct copy kept whole by an empty swap

Family: 4.9

**Symptom:** a small struct copied from a buffer with `memcpy` is one wide load in the original (arm64 `ldr x27, [x8], #8`, later fields taken from it with shifts), and the local has no DWARF location; ours has one load per field, because the first SROA splits the copy. Line 0 rows, location lists and lexical blocks say nothing about what kept it whole.

**Try:** a call taking the local's address right after the copy, inlined later and leaving nothing: `memcpy(&tag, pBuffer, sizeof(ColTag)); SwapEndianness(&tag);` with an empty body. The call escapes the first SROA, the module-level InstCombine turns the builtin `memcpy` into an i64 load and store, and the SROA after inlining keeps that load and takes the fields from it (`-print-after-all`). `CFileLoader::LoadCollisionFile` and `LoadCollisionFileFirstTime` (#2025): the file-reading sibling uses `CFileMgr::ReadEndian` on the same record, which is why a swap is the likely call, but an inlined-away call leaves no trace, so its name and signature stay a FAKEMATCH. Look for the same shape in other buffer readers before reaching for a library-call spelling such as `(*memcpy)`.
