# Contributing with agents

Most of the decompilation so far was done by Claude Code agents, one chunk at a time, with a person reviewing and
merging. This page is the short path for a new contributor working the same way. The rules are in
[workflow.md](workflow.md) (chunks, claims, pull requests, CI) and [decompiling.md](decompiling.md) (how to make a
unit match); this page only puts them in order.

## 1. Set up

The repository is public: fork it and open pull requests from your fork. CI runs on a fork's pull request like on
any other (since 2026-11-30 the build needs no game files and CI has no secrets): its two checks, `armv7` and
`arm64`, are what a pull request needs to merge ([CI](workflow.md#ci)). A first-time contributor's runs wait for the
maintainer's approval.

1. Follow the README's [Getting started](../README.md#getting-started): the devenv shell (through direnv), and your
   optionally your own copy of the game with its native libraries extracted into `lib/` (they never go into the
   repository). `make` doesn't need it: the original's debug info and symbols are under `orig/`, and an identical
   build is the original, so the inspection tools work on `build/libGTASA.so` too.
2. Nothing to download besides the game: zlib, libjpeg, NVIDIA's helpers, the Windows NDK's `libgcc.a` the relink
   needs and its `clang.exe`, the compiler `tools/cc.sh` runs under wine (the shell has wine;
   [toolchain.md](toolchain.md#the-windows-host)), are committed under `thirdparty/`
   ([third-party.md](third-party.md#vendored-copies)). Wine needs Unix sockets, which Claude Code's Bash sandbox
   blocks: let the agent run builds outside it.
3. `direnv exec . make` must print `build/libGTASA.so: identical to the original`. The first build splits the original
   into its objects (a few minutes); later ones only rebuild what changed.
4. Read [CLAUDE.md](../CLAUDE.md): it's what the agent reads first too (environment, tools, gotchas, decisions).
5. Optional, for near-misses (same size, registers or block order off): `tools/build-debug-clang.sh` downloads the
   original compiler's exact sources (~50 MB, verified by git tree hash) and builds an assertions-enabled copy in
   about 5 minutes. `tools/cc-debug.sh` then compiles with it and prints LLVM's `-debug-only` traces: why a register,
   a spill, a threading or a block order came out as it did. Its code equals `clang.exe`'s on every unit
   ([toolchain.md](toolchain.md#a-debug-build-of-the-compiler)). Tell the agent to read LLVM source from
   `build/clang-r15c-src`, not the 5.0 release.

## 2. Pick something and claim it

Comment on the issue before starting ([claims](workflow.md#claims)). Good first tasks, smallest first:

- **A FAKEMATCH cleanup** (label `cleanup`): a function that matches only through a workaround (a reordered
  statement, an extra local, a cast) that's probably not what the original said. The job is to find the natural
  form; `make` must stay identical. They come in families, so one finding often closes several. Open ones as of
  2026-10-27 (`gh issue list -R Almamu/gtasa-android-matching --label cleanup --state open`):
  - **Signedness and narrow loads** (a cast to get `ldrb`/`ldrh`): #465. The rest were `switch`es that are
    `if`/`else if` chains in the original, and `bool` tests written `!= true`
    ([symptoms/int8-switch-loaded-with-ldrb.md](symptoms/int8-switch-loaded-with-ldrb.md),
    [symptoms/bool-member-not-equal-true-tests-cmp-1.md](symptoms/bool-member-not-equal-true-tests-cmp-1.md));
    [decompiling.md §4.7](decompiling.md#47-signedness-narrow-loads-and-integer-shapes) has the related rows.
  - **Statement and store order** (an order the line table contradicts; see
    [symptoms/store-order-from-unchained-stores.md](symptoms/store-order-from-unchained-stores.md) and
    `tools/storeruns.py`): #442, #530, #576.
  - **Case order** (a `case` moved for the literal pool): #233, #242, #460, #564, #568.
  - **Declaration order** (locals against the DWARF's lines; usually mem2reg's processing order, see
    [symptoms/mem2reg-phi-order.md](symptoms/mem2reg-phi-order.md) and `tools/m2rorder.py`): #706, #802, #804, #809.
  - **Extra locals or reads** (a value read early into a local the DWARF doesn't have; check an inlined function's
    `[abstract only]` locals and the line table's columns first, see
    [symptoms/inlined-function-locals-are-abstract-only.md](symptoms/inlined-function-locals-are-abstract-only.md)):
    #275, #484, #537.
  - **Duplicated or reshaped code** (a body repeated, a branch split; line 0 on the shared code means the original
    had two copies, see [symptoms/check-repeated-in-both-branches-has-no-line.md](symptoms/check-repeated-in-both-branches-has-no-line.md)):
    #239, #501, #533, #609, #690, #697, #724, #732, #733.
  - **Others**: #206, #238, #254, #362, #372, #423, #440, #454, #728, #731, #807, #819 (findings on each issue: the line table and DWARF often say what the shape is not).
- **A function in `config/nonmatching.csv`**: each object with rows there has an open issue labelled `nonmatching`
  (`Nonmatching: <source>`), listing its functions with what differs and what was tried. They're the original's size
  already, so the work is codegen: register allocation, scheduling, block order. Claim the issue like a chunk.
- **A parked or unclaimed chunk**: `tools/claims.py --available` lists the open chunks nobody holds, parked ones
  first; a parked chunk's last comment (from `tools/release.py`) says where each unit stands and what's left.
  Unclaimed ones are open `decomp` issues with no claim comment. Chunks under 2 KB are labelled
  `good first issue`. RenderWare's chunks are all claimed, so the game code (`Code/...`) is where the rest is.

## 3. Run the agent

- Ask Claude Code to work on the issue: the [`decompile-unit` skill](../.claude/skills/decompile-unit/SKILL.md)
  takes it from there (claim, headers, source, iterate, FAKEMATCH, `wip/`, PR). Point it at the issue number and,
  for a `Part of` chunk, at the `wip/` file to continue.
- **One agent per chunk**, and one at a time per checkout: agents build in the tree, so two in one checkout
  overwrite each other's build. Use a separate worktree per agent if you run more (see below).
- **Several agents in parallel** (one `git worktree` each, with `lib/` symlinked if you have it): the worktrees share the main checkout's `.git`, so
  - create branches with `git switch --no-track -c ...` and push with `git push origin HEAD:refs/heads/<branch>`:
    tracking writes the shared `.git/config`, and with several agents at it `could not lock config file` comes up
    often (one `git push -u` even left the remote branch at the wrong commit);
  - a sandboxed git command can leave an empty, read-only `.git/config.lock` behind that blocks every worktree;
    only remove it after confirming no active Git process owns it, and that it is empty and stale;
  - don't use `git stash` (it's shared), and never let an agent run a branch-switching command in another checkout:
    tell each one its worktree's path and to `cd` there first. Helper agents an agent spawns should work on scratch
    copies, not in a worktree.
- **Budget the turns.** An agent has a fixed number of turns (about 200): tell it to keep the tree building as it
  goes, and to stop drafting new functions about 30 turns before the end so it can wrap up (the `wip/` comment, the
  journal entry, the checks). If it's cut off, a new session resumes from the `wip/` file. A large unit usually
  takes two or three sessions: merge what each one delivers.
- **Park what you stop.** When you won't continue a chunk now (a snag, out of turns, moving on), release it after
  its pull request merges: `tools/release.py N --note "..." --post` ([claims](workflow.md#claims)).
- **Check what it reports.** Agents sometimes claim the issue wasn't claimed or the branch is wrong when it is
  right, and under-report workarounds: anything that matches only against the DWARF or the line table should carry
  `// FAKEMATCH: <why>` with a `cleanup` issue. They should keep scratch files outside the repository.

## 4. Verify and open the pull request

- `direnv exec . make`, `direnv exec . make ARCH=arm64` and `tools/format.sh --check` run what CI runs
  ([workflow.md#ci](workflow.md#ci)): both builds should end with `identical to the original`.
- **Two pull requests can each pass and still break `main` together.** A header declaration added by one and a local
  declaration added by another collided this way (#799: `gbLARiots` declared `extern "C"` in a draft and C++ in
  `gamelogic.h`), and two branches adding the same inline bodies to a class in different places gave duplicate
  members. After a burst of merges, run `make` and `make ARCH=arm64` on `main`.
- Commit, push, and open the pull request: the title starts with the issue number (`#142: ...`), the body says
  `Part of #N` while units remain in `wip/` and `Closes #N` when the chunk is done. CI runs the same checks; a
  maintainer merges.
