# 2026-11-02: CompareRequest matches (FAKEMATCH) (#1225)

**Done**

- `CompareRequest` (streaming.cpp) matches with bitwise `|` for its last three range tests, marked FAKEMATCH with
  cleanup issue #1381. `ProcessLoadingChannel` is the only row left for `streaming.o`.
- New symptom: `docs/symptoms/or-chain-tie-broken-by-merge-order.md`.

**Learned**

- The row's tie (b > end and a > end rank the same) is broken by Reassociate's leaf order, which lists the root's
  direct leaf first, so it comes from SimplifyCFG's merge shape, not the term order: the `||` chain merges
  top-down to `or(or(t2, t3), t4)`; the original's result needs `or(t2, or(t3, t4))`.
- The tie is the same under the Windows `clang.exe` and the Linux `ndk-clang`, so it isn't a host sort.

**Next**

- #1381: a natural spelling that builds the same tree. #1225: ProcessLoadingChannel (untouched).
