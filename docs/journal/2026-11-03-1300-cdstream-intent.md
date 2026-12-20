# 2026-11-03: eecdstream_osw.cpp's stream positions and statuses explained (#1529)

**Done**

- Comments only. The unit already read naturally.
  - A stream position packs the image (the `CdStreamOpen` handle) into its top 8 bits and the start sector into the
    low 24. Positions and sizes count 2048-byte sectors.
  - `CdStreamGetStatus`'s values: 255 while reading, 250 while queued, the last error once (254 for a failed read),
    0 when idle.
  - The request queue is a ring buffer one slot larger than the channel count.
  - `CdStreamSync` waits on the channel's semaphore.
  - `CdStreamOpen` doesn't check for a full table: with 32 images open it writes past `gImgHandleArray`. This is
    marked `// original bug:` and kept.
- Checks: `make` is identical, and the format check passes.
