# 2026-11-01: Matching conditional form for the gang voice test (#533)

**Done:** checked the issue's full history and current claims/open PRs, then
claimed #533 on a clean branch from upstream main c8db811, separate from #1141.
Replaced the three Boolean voice/type pairs with conditional dispatch while
retaining the FAKEMATCH marker. This is partial progress; the original operator
and ordering remain unconfirmed and the cleanup issue stays open.

The conditional tests voice 26, then 37, then 32; each successful voice arm tests
type 3. Linux and Windows NDK r15c reproduce all 628 bytes, retaining the loop.
Orders 26/32/37 and 26/37/32 match under Linux; the other four do not. Grouped
voice tests, nested ifs and a switch give 1036 bytes, while type-first conditional
dispatch gives 1040. Separate GANG2/voice ifs give 1012 or 1104 bytes. Early exit
or a flag in the loop bound gives 656 bytes. None establishes the original form.

**Decided:** preserve the uncertainty explicitly. The original voice test is
recorded on line 1292, with subsequent compares at line 0. Conditional dispatch
provides another matching candidate for investigating that record; it does not
prove the original used a conditional operator. No original-function fallback
or other task's implementation is changed.

**Validation:** the full library is byte-identical. Formatting and
exact comparison of all 2,758 WIP matching functions pass with zero changes or
regressions against c8db811. Windows confirms the final function's 628 bytes. Checks use Ubuntu Wine 6.0.3 and the vendored
Windows NDK r15c; the Nix/pinned Wine 11 wrapper is not used.

**Next:** submit as Part of #533, leave the PR open for maintainer review, and
release the remaining recovery work with the candidate and its limitations.
