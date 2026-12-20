# 2026-10-31: dwcmp.py compares inlined calls and frames

## Done

- `tools/dwcmp.py` now also compares each function's inlined calls (`DW_TAG_inlined_subroutine`: callee and call
  line) with the original's, by default: `calls-missing:`, `calls-extra:` and `calls-moved:` notes by callee with
  counts, and one line per difference with the original's call line and ours, the other side's estimated from the
  matched calls around it (`--no-calls` leaves them out). Calls inside matched inlined calls are compared too
  (`in CVector::Magnitude`: a header's inline body).
- `--frame` compares the stack offsets in the locals' DWARF locations (`DW_OP_breg13 SP+N`): `frame-shift:N` when
  most locals sit N bytes from the original's, and one line for each local both sides have that sits elsewhere
  after that shift; `-v` lists every stack local.
- Documented in `docs/decompiling.md` §4.11 and `CLAUDE.md`'s tools table. Taken from a deep-dive session's scratch
  scripts (`inl.py`, `spoffs.py`).

## Learned

- An inline function leaves an inlined-call record wherever its code survives, and a macro never does, so an extra
  `CMaths::Min`/`Max`/`Abs` in ours is a `MIN`/`MAX`/`ABS` macro in the original. `wip/Code/Vehicles/Bike.cpp`
  has dozens (`ProcessControl`, `ProcessRiderAnims`, `DamageKnockOffRider`, `DoBurstAndSoftGroundRatios`,
  `ProcessBuoyancy`). `DoBurstAndSoftGroundRatios` matches either way, and its report is clean once both are macros.
- Missing helpers are calls the original made where the draft spells out the code: `CBike::SetRemoveAnimFlags`
  tests `GetType()` where the original calls `GetIsTypePed()`; `ProcessEntityCollision` has `GetIsTypeObject` where
  the original has `GetIsTypeVehicle`; several `CBike` functions call `GetModelIndex()` where the original reads
  the member.
- `src/`'s `CVector::Magnitude` (`Maths/Vector.h`) computes `x * x + y * y + z * z`; the original's calls
  `MagnitudeSqr()` (over 100 functions of matching units show it, inside `CVector::Magnitude`). Same code, other
  source; **unconfirmed** that changing the header leaves every unit matching (change it, run `make`).
- Aligning the calls needs a longest common subsequence: `difflib`'s longest-block-first matching aligned
  `CHID::CHID`'s 109 `m_MappingPairs.Add(MappingPair(...))` calls off by one pair after a statement clang-format
  split over two lines (which swaps the two calls on it).
- Over every `src/` object (all matching), about one function in ten (877 of ~8,900) shows call differences, as
  matching units show renamed locals: same code, other source. Frame differences are rare there (`frame-shift`
  only in two `config/nonmatching.csv` functions, `CWidgetMissionTimers::Draw` +8 as its note says, and
  `CMonsterTruck::ProcessEntityCollision` +4); `CBike::ProcessControl`'s -8 is the 8 bytes its draft comment
  describes.

## Next

- Turn Bike.cpp's `CMaths::Min`/`Max`/`Abs` calls the report lists into macros and re-check its near-misses.
- Sweep the other `wip/` drafts with `dwcmp.py` for macro and helper differences.
