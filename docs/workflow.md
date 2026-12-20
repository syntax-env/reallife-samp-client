# Workflow

The decompilation is split into chunks, one GitHub issue each, for people and agents alike.

## Chunks

`tools/chunks.py` builds the plan from `config/units.csv` into `config/chunks.csv`, with each chunk's issue number:

- **Header chunks** (`H1`…, label `headers`) come first: the shared classes most units need (maths, RenderWare
  types, the entity hierarchy, core systems, tasks and events, audio). They let unit pull requests add to headers
  instead of all writing the same ones.
- **Unit chunks** (label `decomp`, plus the area): units of one directory, in link order, up to about 20 KB of code
  each, so one fits a pull request. A unit bigger than that is a chunk of its own. Chunks under 2 KB are labelled
  `good first issue`.

Third-party code with upstream source isn't in the plan, and neither are the NDK's objects ([third-party.md](third-party.md)).

```sh
python tools/chunks.py             # rewrite config/chunks.csv from units.csv (keeps recorded issue numbers)
python tools/chunks.py --show 12   # an issue's title and body
python tools/chunks.py --create    # create the missing issues with gh (asks nothing: check the plan first)
```

## Taking a chunk

1. **Claim it** with a comment on its issue, so nobody else starts it. If you stop, say so there ([Claims](#claims)).
2. **Branch** from `main` (`chunk-<issue>-<short-name>`).
3. **Decompile** each unit (step by step in [decompiling.md](decompiling.md); agents can use the `decompile-unit`
   skill) into `src/<its source path>` (`config/units.csv`, e.g. `src/Code/Core/General.cpp`), with
   hand-written headers at the original paths. The generated headers (`tools/dwarf2h.py`, [headers.md](headers.md))
   are the reference, not the source.
4. **Check** with `make`: it builds the library with your units from source and compares it with the original.
   `make diff` lists each decompiled unit's functions that differ, and `tools/funcdiff.py -v` shows them side by side.
5. **Open a pull request** that references the issue (`Closes #N` once the whole chunk is done, `Part of #N`
   otherwise). Draft PRs are welcome for work in progress. **Start the title with the issue number**
   (`#142: Code/Interiors InteriorOffice and InteriorInit_overlay from source`) so the PR list shows which issue each
   change belongs to (user decision, 2026-10-20).
6. **Merge it**: a maintainer merges once the two CI checks, `armv7` and `arm64`, pass (or, while GitHub Actions
   can't run, once `make`, `make ARCH=arm64` and `tools/format.sh --check` pass on the branch). The maintainer's own
   agents merge their own PRs (user decision, 2026-10-20); outside contributors open the PR (from a fork: CI runs on
   it like any other, [CI](#ci)) and leave the merge to a maintainer.
   The repository only allows squash merges (since 2026-10-20). A squash leaves PRs stacked on the merged branch with
   commits that are already on `main`: rebase each one onto `main` (`git rebase --onto origin/main <old base>`),
   check `make` again, force-push and retarget it before merging it. Merge a stack bottom-up.

## Claims

- **A claim** is a comment on the chunk's issue ("Claimed.", with the branch if there is one). It says someone is
  working on the chunk's units and will open a pull request; nobody else starts them meanwhile. Claim one chunk at a
  time per person or agent.
- **It stays valid while there's activity**: a pull request (a draft counts), a push to its branch or a comment on
  the issue. **After 7 days with none of these** (user decision, 2026-10-27), anyone may take the
  chunk: ask on the issue first ("Still working on this? I'll take it on <date> otherwise"), wait 2 days for an
  answer, then claim it. Work already pushed is the new claimer's starting point.
- **Parking (releasing) a claim**: whenever you stop working on a chunk that still has work left (out of turns, a
  snag you're not going to solve now, the end of the session, moving on to another chunk), release it on the issue
  right after its last pull request merges: `tools/release.py N --note "<the snag, or what you'd try next>" --post`.
  It posts a "Released." comment saying where each unit stands (built from `src/`, a draft in `wip/` with its first
  comment and matching count, or not started). A released chunk is free at once: anyone may claim it, with no
  waiting. Don't hold a claim you aren't working on, and don't leave unpushed work behind: a draft that compiles goes
  into `wip/` through a pull request, where it counts toward progress and the next person can pick it up. The stale
  rule above is only the backstop for claims nobody released.
- **Partly done chunks**: a chunk whose pull requests said `Part of #N` stays open, with its remaining units in
  `wip/` (or not started). To continue one, claim the issue again and start from each `wip/` file's first comment,
  which says what's left and what's been tried. Name the units in the pull request's title
  (`#29: RWMBR/SDK/world bameshop to src/`), say `Part of #N` until every unit is in `src/`, and `Closes #N` with the
  last one.
- **Cleanup issues** (label `cleanup`, FAKEMATCH workarounds) are claimed the same way.
- **Nonmatching issues** (label `nonmatching`, titled `Nonmatching: <source>`): one per object with functions in
  `config/nonmatching.csv`, listing them with their notes (user decision, 2026-11-02). Their unit builds from `src/`
  and its chunk is usually closed, so this is what keeps those functions visible. They're claimed, parked
  (`tools/release.py` lists the object's rows left) and listed by `tools/claims.py` like chunks; a pull request that
  makes one match removes its row and says `Part of #N`, or `Closes #N` when it removes the object's last row.
- **arm64 issues** (label `arm64`, titled `Match on arm64: <chunk>`): one per chunk with a unit in
  `config/nonmatching-arm64.csv`, and one per third-party library with one (`Match on arm64: third-party <library>`),
  opened by `tools/chunks.py --arm64 --create` (user decision, 2026-11-04). They're claimed, parked and listed like chunks. A pull request removes the rows of the units that now link
  (`tools/arm64link.py --write`), says `Part of #N`, or `Closes #N` when the issue's last unit links, and has to keep
  both `make` and `make ARCH=arm64` identical.
- **Keeping them current**: the maintainer runs `tools/claims.py` now and then. It lists the claimed chunk issues
  with their claimant and last activity (comments, and pull requests titled `#N: ...`), and flags the stale ones;
  `--stale` shows only those, to ask on. `--available` lists the open chunks and nonmatching issues nobody holds,
  parked ones first (their last comment says where each unit stands): the place to pick work from.
  `tools/nonmatching.py` checks that every object in `config/nonmatching.csv` has an open nonmatching issue and that
  no open one has run out of rows (`--create` opens the missing ones).

New contributors working with agents: start with [contributing-with-agents.md](contributing-with-agents.md).

## Done

- A unit goes under `src/` only once it matches: with it, `make` must still report `build/libGTASA.so` identical
  to the original. Work in progress stays in a draft PR, in `wip/` (same layout as `src/`, not linked; its matching
  functions count in the progress report, so it has to compile): copy a file
  to `src/` to test it, and say in its PR which functions are left.
- **A unit with one or two stubborn functions can go in anyway**: list each in `config/nonmatching.csv` (object,
  mangled name, why). The build takes that function's bytes, relocations, mapping symbols and unwind entry from the
  original (`tools/graft.py --from-piece`); the source keeps the best attempt, which must compile to the original's
  size. `make diff` reports these functions as taken from the original, and they don't count as decompiled. Each
  object with rows has a `nonmatching` issue ([Claims](#claims)): after the pull request that adds an object's first
  row merges, run `tools/nonmatching.py --create` (agents may run it without asking, like opening a `cleanup` issue;
  the maintainer does if you can't create issues).
- **Workarounds are marked**: code that matches but probably isn't what the original said (an order found with
  `tools/permuter.py`, an empty `__asm__` barrier, an odd copy) gets a `// FAKEMATCH: <why>` comment, and an issue
  labelled `cleanup` to find the natural form. `make fakematches` lists them. They're fine to merge: the unit counts
  as matching, the issue keeps the debt visible.
- Headers stay partial but right: member layouts and virtual function order as in the original, inline functions in
  the shape that matches.
- The docs that a finding belongs to are updated ([CLAUDE.md](../CLAUDE.md#keeping-the-docs-current)).

## Naming

Matching code can keep magic numbers: an enum value, a flag, an index or a struct member spelled as a literal
compiles the same as its name. Naming them is separate work, tracked like the chunks: every unit chunk gets a
**naming issue** ("Name constants in ...", label `naming`) once one of its units builds from `src/`, created with
`tools/chunks.py --naming --create` (its number goes in `config/chunks.csv`'s `naming_issue` column; run it again
after decompiling the first unit of a chunk).

- Names come from the DWARF first (the generated headers, `llvm-dwarfdump --name=...`): `HIDMapping`,
  `CTouchInterface::WidgetIDs`, `VehicleType`, `eWeaponType` and other enums the code already has types for.
- **Compare the unit's enum list with the original's** first: `tools/cuenums.py lib/armeabi-v7a/libGTASA.so
  build/cc/<obj>` lists the enum types and named constants (`DW_AT_const_value`: file- and class-scope constants,
  function-scope `const` locals such as tweak floats) in the original's compile unit for the unit and in our object's
  DWARF. **Only in the original**: the original's source used that name in an expression or declared entity where
  ours writes a number (the tool prints every enumerator's value, so find the number in the unit), or ours spells
  it differently (`differ` pairs enums by shared enumerators). **Only in ours**: a name the original didn't write in
  this unit; make it a `#define` of the same name (macros leave no DWARF) or go back to the number with a comment.
  `case` labels don't put an enum into the DWARF (the switch folds them), only expressions (`x == B`, arguments,
  assignments) and entities declared with its type do, so an enum the unit lacks rules out expression uses, not
  case labels: name those only with other evidence. Tweak floats and other constants appear only in the units (and
  functions) that use them. After turning a header's defines into the original's enum, rerun it (`--brief`) over every
  object that uses them: none may gain an `only in ours`.
- The DWARF has no names for some (stat indices, menu screen IDs, font styles) and leaves some types empty
  (`sMenuScreen`): those get names we choose from how they're used, marked
  `// name ours, not the original's (unconfirmed)` where they're defined (user decision).
- **Model IDs** use `src/Code/Core/ModelIds.h`'s `MODEL_<NAME>` `#define`s (`MODEL_MOLOTOV` for `344`), generated from
  the game's IDE files by `tools/model-ids.py` (don't edit it by hand; `--check` says whether it's current). They're
  macros, so they add no DWARF. A literal is a model ID only where the code uses it as one (a `GetModelIndex()` or
  `m_nModelIndex` comparison, a model-info, streaming or spawn call's argument, a table of models). The `MI_*`
  variables (`ModelIndices.h`) stay: they're the original's, resolved by name at load time.
- Enums and defines go in the header that owns the type or the function taking them.
- Names don't change code: `make` stays identical.

## Intent

Matching code can also read like a translation of the assembly: a union member tested where its other member is
meant, raw offsets or casts where the class has members and accessors, an `int` holding a flag. Cleaning that up is
tracked the same way: every unit chunk with a decompiled unit gets an **intent issue** ("Clean up for intent: ...",
label `intent`), created with `tools/chunks.py --intent --create` (its number in `config/chunks.csv`'s
`intent_issue` column; run it again after decompiling the first unit of a chunk). User decision, 2026-11-03: one per
chunk.

- The code must say what it means: e.g. `CCutsceneObject`'s union holds a bone index when `m_pObj` is set and an
  `RwFrame *` when it isn't, so each use names the member its branch means.
- Bytes and DWARF don't change: `make` stays identical and the DWARF's local names and types stay. Where two
  spellings compile the same on armv7, the arm64 build (`lib/arm64-v8a/libGTASA.so`) often tells them apart (an
  `int32` and a pointer have different widths there).
- A shape the line table or DWARF backs stays even if another reads better; FAKEMATCH code belongs to its `cleanup`
  issue, magic numbers to the `naming` issue. Bugs in the original stay, marked `// original bug: ...`.

## CI

The build needs no game files (2026-11-30): the original's debug info and symbols are committed under `orig/`, with
stub libraries for the link and the originals' SHA-256s ([source-layout.md](source-layout.md#the-build)). So CI has
no secrets, and a pull request, from a fork too, builds exactly as `main` does.

**One workflow, `.github/workflows/ci.yml`**, on `pull_request`, on pushes to `main` and by hand
(`workflow_dispatch`). Two jobs side by side on GitHub's `ubuntu-24.04` runners, each a clean build of the checkout
in the pinned Nix shell (`nix/ci-shell.nix`, installed with `cachix/install-nix-action`):

- **`armv7`**: `tools/format.sh --check` ([Formatting](#formatting); the files to format are listed in the run's
  summary), then `make report`, which compiles every unit, links, checks the hash (`identical to the original`)
  and writes the progress report;
- **`arm64`**: `make ARCH=arm64`, the same for arm64; on `main`, `make report-arm64`.

Each job's own check run is the result: a pull request shows two checks, **`armv7`** and **`arm64`**, and those are
what it needs to merge. On pushes to `main` the jobs upload the reports as the `armv7_report` and `arm64_report`
artifacts, which decompilati.onl's GitHub App imports ([progress-tracking.md](progress-tracking.md)).

The workflow has `permissions: contents: read` (artifact uploads need no more), the checkout keeps no credentials,
and runs are grouped per ref (a newer push to a pull request cancels the older run).

**No fork guard.** The old `verify.yml` ran on `pull_request_target`, so that `main`'s copy of the workflow fetched
the APK with secrets, and it skipped forks' pull requests, which would otherwise have been handed those secrets. On
plain `pull_request` with no secrets there's nothing to hand over: a fork's run gets a read-only token, and GitHub
asks the maintainer to approve the runs of first-time contributors. What runs is the pull request's own workflow and
tools, on a throwaway runner.

**What that means for review.** CI checks the pull request's own `Makefile`, tools, `orig/` and workflow. A pull
request that changed `orig/originals.txt`, the check in `tools/orig.py` or `ci.yml` could make its own checks pass,
so changes outside `src/` (and `docs/`) are the maintainer's to review: `.github/CODEOWNERS` makes the maintainer the
owner of everything but `src/`, `docs/` and `config/nonmatching.csv`. `orig/` only changes through `make orig-data`
from the original (the maintainer's).

**Locally** the same checks are `make`, `make ARCH=arm64` and `tools/format.sh --check` in a checkout of the pull
request's branch (`gh pr checkout N`), with or without `lib/`.

**Speed.** CI's Nix shell unpacks only the NDK parts the build uses (577 MB of 3 GB; `components` in
`nix/android-ndk-r15c.nix`), and the workflow sets `NIX_BUILD_SHELL=bash` so `nix-shell` doesn't fetch a nixpkgs
channel for its shell: about a minute of setup, then `make`. devenv keeps the whole NDK. (Caching the Nix store with
`nix-community/cache-nix-action` was tried and didn't save anything: the NDK was rebuilt anyway.)

**Repository settings that go with it** (by hand on GitHub, branch protection for `main`): the checks `armv7` and
`arm64` as required (in place of the `verify / match`, `verify / match arm64` and `verify / format` statuses), and
"Require review from Code Owners".

## Formatting

The decompiled sources (`src/`, `wip/`) follow `.clang-format`: 4-space indents, braces on their own lines, 120
columns, `case` labels at the `switch`'s level, includes in the order written. Run **`tools/format.sh`** before
committing. It formats every C/C++ file under `src/` and `wip/` in place, or only the files given. `--check` lists
the files that aren't formatted.

- clang-format comes from the devenv shell, or `nix-shell nix/format-shell.nix` (what CI uses). Both use the same
  nixpkgs pin, so they agree on the result (clang-format 21).
- Formatting only changes whitespace and splits long macros with line continuations: it doesn't sort includes,
  reflow comments or split string literals. The build doesn't change (the DWARF comes from the original, so moved
  lines don't matter). A table whose layout carries meaning can be kept with `// clang-format off` / `on`.
- CI checks it in the `armv7` job ([CI](#ci)).

