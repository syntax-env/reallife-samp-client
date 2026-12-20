# Traffic-light cycle timing names

Part of #320, clean main fc278841. Named the timer divisor and 16384-tick cycle, car phase boundaries, pedestrian warning duration and 1024ms riot blink interval in the owning class. All names ours/unconfirmed, marked explicitly. Cycle phases use the divided timer rather than milliseconds; original arithmetic, comparisons and mask are preserved.

Windows NDK r15c:14/14 emitted functions match both ABIs (5788 ARMv7 bytes;6064 ARM64 bytes). All allocated sections match before/after:9 ARMv7,7 ARM64. Formatting21 and whitespace checks pass. Complete library/header regression CI pending; regular PR for maintainer review.
