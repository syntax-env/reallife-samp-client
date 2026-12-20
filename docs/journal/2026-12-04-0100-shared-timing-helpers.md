# 2026-12-04: frame timing through the shared helpers (#2909)

**Done:** the third shared-helper part adds the timing section to `Core/dma.h`, the same as PC's:
- EVERY_N_FRAMES(n), `((CTimer::m_FrameCounter % (n)) == 0)`, replaces 21 `(m_FrameCounter & 2^k-1) == 0`,
  `!(m_FrameCounter & 2^k-1)` and `% n == 0` tests.
- FLASH_EVERY_N_FRAME(n), the frame counter's bit worth n, replaces the flashing tests in Frontend.cpp, Radar.cpp and
  darkel.cpp.
- SHOULD_FLASH(on, off), `GetTimeInMilliseconds() % (on + off) > off`, replaces the mobile HUD's `% 350 > 150` (and
  `<= 150` as `!SHOULD_FLASH(200, 150)`) in WidgetPlayerInfo.cpp and hud.cpp (7 sites).

Both builds are identical.

**Left written out:**
- Named masks, `% n` batch numbers and `(m_FrameCounter & 15) == k` phases.
- `& 1` work splitting, which isn't a flash.
- Flash forms that don't fit SHOULD_FLASH's "off, then on" order: Coronas' `(t & 511) < 60`, Bike's `% 16384 < 12288`
  and the `> 800` ones.
