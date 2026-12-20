# 2026-11-01: streaming's AddEntity and RequestFile; RequestModelStream's allocation narrowed (#65)

**Done**
- `wip/Code/Renderer/streaming.cpp`: 109/127 to 110/127 (funcdiff), plus RequestFile, which now differs only in its
  tail call to RequestModel (resolved once the unit builds from `src/`):
  - `AddEntity` skips vehicles as well as peds (`(type & 6) == 2` in the original; the `||` at column 29 fits
    `GetIsTypePed() || GetIsTypeVehicle()` in that order). A logic fix, not just bytes.
  - `RequestFile`: `posn |= image << 24;` is its own statement (the `orr` sits on line 5101 at column 7, the `|=`),
    and the test is nested: `if (GetCdPosnAndSize(oldPosn, oldSize))`, then `if (oldPosn == posn && oldSize == size)`
    on line 5105.
- `RequestModelStream` (still 1108 bytes against 1116) and `CompareRequest` are narrowed down, not solved (the draft's
  first comment lists what's ruled out).

**Learned**
- The original's `totalSize + size` at the top of RequestModelStream's store block, above the stores of earlier
  lines, comes from the post-RA scheduler (enabled for Thumb2 in r300080), which hoists it because the add got its
  own register; ours overwrites totalSize, which the bufferOffset store still reads
  (`docs/symptoms/instruction-above-earlier-lines-from-the-post-ra-scheduler.md`). It's a consequence of the
  allocation, not a source order.
- In RequestModelStream the allocation already differs in the first loop (index in r6 in the original, r4 in ours):
  in our greedy trace the four hinted global intervals are dequeued ch, startPosn, totalSize, index, and index then
  evicts ch from r4. IR surgery on our optimised IR rules out a lot: every single block move (1369 orders: block
  order barely matters), operand swaps of every commutative instruction (42), strong branch weights on each branch
  in turn (52), the add's place in its block; dead code using `bCopyToHardDrive`/`aIndex`/`numIndex` in the line
  gaps changes nothing.
- CompareRequest's test order comes from Reassociate: SimplifyCFG merges `b > end || b < sorted || a > end` into
  one `or` in source order, and Reassociate re-sorts it by rank, where `b > end` and `a > end` tie. No term order (24),
  cast (81 combinations) or nesting tried gives the original's order.
- ProcessLoadingChannel's error branch: with `status = STATUS_ERROR` first (the line table's order), the GEP of
  `ms_channel[ch].status` starts both arms of `if (status == 0)` and SimplifyCFG's HoistThenElseCodeToIf hoists it
  above the branch, which the original doesn't do.

**Next**
- RequestModelStream: find what makes the original dequeue index before totalSize (or otherwise leave r6 to index):
  the intervals' sizes differ by about 43 instructions' worth in ours.
- The other same-size functions: CompareRequest, ProcessLoadingChannel, RequestSpecialModel,
  RemoveCurrentZonesModels.
