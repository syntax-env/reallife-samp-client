# 2026-10-21: Code/FrontEnd widgets from SwipeRadio to ThumbCircle (#55, 6 of 9)

**Done**

- `WidgetRegionSwipeRadio`, `WidgetReplay`, `WidgetRouletteSpin`, `WidgetSaveNotification`, `WidgetTapMeter` and
  `WidgetThumbCircle` build from `src/`; `make` is identical.
- New and extended headers:
  - New: `ReplayScreen.h`, whose screen-recording inlines read and write `isRecording` (defined in
    `WidgetReplay.cpp`).
  - `WidgetReplay.h` is complete.
  - `WidgetPosition`'s default constructor (0, 0, 10, 10) and its destructor are inline in `Widget.h`.

**Learned**

- `CWidgetTapMeter::Update`'s pool holds 0.20000001: the source writes `0.3f - 0.1f`.
- `CWidgetThumbCircle::Update` assigns its member rects from constructed `CRect`s; copies plus field writes give
  other store orders.
- Undefined globals only show up in `.dynsym`/`.symtab`: every object matched while `isRecording` was only declared.
- `CWidgetReplay::OnReleasedTouch` calls `OS_TimeMS()` and drops the result (line 78); the call is kept as is.

**Next**

- #55: `WidgetSlider`, `WidgetRegionTouchLayoutSelection` and `WidgetRegionSteeringSelection`.
