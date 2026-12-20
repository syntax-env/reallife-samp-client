# TouchInterface, second pass (#49)

## Done

- `wip/Code/FrontEnd/TouchInterface.cpp` is now fully drafted: 55 of its 58 functions match.
  - `CreateAll` (5,752 bytes) matches: ~170 widget constructions generated from the original's code by a throwaway
    extractor, plus the device-form choice for the colour picker, the school and video-poker fade rates and padding
    scales, the info frames' flag edits and the gang hold effect.
  - `DebugReload` matches now that the functions between it and `CreateAll` have their sizes.
  - `Clear` (1,712 bytes) is drafted at the original's size but doesn't match yet.
- Left (the draft's first comment says the same): `LoadFromFile` (1,280 against 1,340, block placement and a
  jump-threaded null-file check), `Clear` and `GetWidgetValue2` (both the original's size, register allocation). Once
  `LoadFromFile` matches, the unit can go to `src/` with the other two in `config/nonmatching.csv`.

## Learned

- `WidgetPosition()` temporaries passed by reference share one stack slot; the original fills it from a constant
  kept in `d8`/`d9` before each call, and needs the 16-byte aligned frame (`bfc sp`) that comes with it. A single
  named local reused for all the calls gives a different frame.
- Two identical statements in the arms of an `if`/`else if` are tail-merged into one call with a load per arm; a
  single `||` condition gives one load and a `cbz` instead of the original's `cmp #1`.
- In `Clear`'s first loop, setting `invalidDelta` with separate `if`s (state, cached position, `x == 0 && y == 0`)
  brought the function to the original's size; a single `||` expression didn't.

## Next

- `LoadFromFile`'s layout: find what keeps the original from duplicating `OpenFile` into the `bFullLoad` arms.
- `Clear`'s float delta stores and the word-sized flag test.
