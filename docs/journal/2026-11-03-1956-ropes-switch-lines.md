# 2026-11-03: CRope::Update, statements inside the pickup switch (still nonmatching, #1203)

**Done.** A third pass at `CRope::Update`'s pickup switch (785). The original's switch spans about five more source
lines than ours (785 to ~819, from the flags' and VehPool's declaration lines) and leaves no line-table rows, so the
pass enumerated code-less statements inside it, on arm64 (cut-down loop: `GTASA_CLANG=linux tools/cc.sh --arch
arm64`, about 1 s, compared with `lib/arm64-v8a` by mnemonics), with the DWARF's case order 1, 2, 4, 5, 6, 3, 7.

**Learned.**
- Code-less shapes inside the switch can't change the IR: explicit `= false` stores in cases or `default:`,
  `default: break;` at all eight positions, case 5 merged with `default`, braced cases, the order of the stores in
  cases 3, 4 and 6, flags set from `bPickUpRCTiger` or `bPickUpRCTiger = (RopeType == 3)` all give the identical
  arm64 object (5544 bytes, 6 fdiv). After mem2reg they're the same phis, so the original's extra lines are probably
  blank lines or comments.
- With the aSpeeds dead statement as a probe, enumerating every set of cases holding it (with or without a copy after
  the switch, 254 variants) gives five objects. Any copy after the switch dominates (the earlier 0.990 object). In
  case 1's body (without a copy after the switch), arm64 is the original's size (5588) and keeps the two pickup tails
  apart (8 fdiv), but the reloads go and it scores 0.984; armv7 is 5484 bytes, `idiff` 0.778 full / 0.924 `-m`. In
  every case but 5 (SimplifyCFG sinks it into a block for those six cases), arm64 scores 0.994 at 5620 and armv7 is
  5464, 0.716/0.933. Neither is real code, so both would be FAKEMATCHes, and neither is closer on armv7 than the dead
  statement after the switch (5476, 0.730/0.937).

**Decided.** The source stays as it was (case order 3, 1, 2, 4..7, same size, `make` identical); only the comment and
the row's note record what this pass tried.

**Next.** Something in the IR feeds the join block after the switch at the first JumpThreading. It's real code with no
rows, maybe in an inlined callee, not code-less source inside the switch.
