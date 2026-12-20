# 2026-11-30: #2815 shared constants: the names defined twice

**Done** (the follow-up round of #2815): `git grep -hoE '^#define [A-Z][A-Z0-9_]+ ' -- src | sort | uniq -c` no longer
lists a name defined twice outside the `GL_*` ones.

- `SCALE_WIDE_FACTOR` and the eight `SCALE_*` button sizes were defined, identically, in both AdjustableHUD.cpp and
  TouchInterface.cpp. They are now in `FrontEnd/Widget.h`, next to the `IsWideAspect()` they use, which both units
  already include. Names ours, now marked as such.
- `PAD_WALK_STICK_THRESHOLD` was TaskAttack.cpp's `50` and TaskPlayer.cpp's `50.0f`. It's one `50` in `Core/Pad.h`,
  which both include. TaskPlayer compares `int16` stick values with it, and the build stays identical with the
  integer. TaskAttack's fourth comparison, a bare `-50`, now uses it too.
- TxdLoad.cpp's `CONVERT_SCREEN_WIDTH`/`HEIGHT` (640.0f, 448.0f, the same scale from the 640 by 448 layout to the
  screen) are Frontend.h's `DEFAULT_SCREEN_WIDTH`/`HEIGHT`. TxdLoad.cpp includes Frontend.h now, and its
  `tools/cuenums.py` lists don't change.
- Two pairs were the same name for different values, not duplicates. Each was renamed in the unit with the narrower
  meaning:
  - skeleton.cpp's `DEFAULT_SCREEN_WIDTH`/`HEIGHT` (640, 480, RsGlobal's size before a video mode is chosen) are
    now `RS_DEFAULT_SCREEN_WIDTH`/`HEIGHT`.
  - AEMP3Decoder.h's `STREAM_BUFFER_SIZE` (0x4000, the decoder's buffer) is now `MP3_DECODER_BUFFER_SIZE`.
    AEStreamingChannel.h's (0x24000, the OpenAL buffers) keeps the name.

**Checks:** `make` and `make ARCH=arm64` identical. `tools/cuenums.py --brief` over AEMP3Decoder, AdjustableHUD,
TouchInterface, TxdLoad, TaskAttack, TaskPlayer and skeleton shows no "only in ours". `tools/format.sh --check` is
clean.
