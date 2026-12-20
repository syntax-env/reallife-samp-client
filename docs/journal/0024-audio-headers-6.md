# 2026-10-19: Audio headers (#6)

**Done**

- #6: `CAEAudioHardware`'s header (and what it includes) and the two partial headers of the `AEStreamingDecoder`
  unit completed; the rest of the audio set came with #3. 167 headers pass `--check-src`, the audio vtables and
  in-class virtuals match, the library is identical. Details in [headers.md](headers.md#hand-written-headers).
- Two `CAESoundManager` functions reproduced to confirm `CAESound`'s accessors; they match and wait in
  `wip/Code/Audio/AESoundManager.cpp`.

**Learned**

- A found-flag declared `bool` and one declared `Bool8` (`unsigned char`) give different loops: the original's
  `uxtb` before the final test gives the type away.

**Next**

- All six header chunks are in PRs (#210-#212 and #6's); the unit chunks next, smallest first or by directory.
