# 2026-10-21: Code/FrontEnd WidgetVitalStats and WidgetWager (#57, 2 of 3)

**Done**

- `WidgetVitalStats` (23/23, first compile) and `WidgetWager` (25/25) build from `src/`; `make` is identical from a
  clean build.
- `CStats::StatReactionValue[59]` added to `Stats.h`.

**Learned**

- `CWidgetWager::Draw` came out the right size with two variables' registers swapped; moving where `fBottom` is
  updated (`fBottom -= fCellHeight * 2.5f;` at the end of the roulette block) fixed it.

**Next**

- #57: `Frontend_PC.cpp` (14 KB).
