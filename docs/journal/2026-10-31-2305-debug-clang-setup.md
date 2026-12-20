# 2026-10-31: the debug compiler as an optional setup step

## Done

- `tools/build-debug-clang.sh` needs no clones any more: it downloads the two pinned commits as gitiles tarballs
  (`https://android.googlesource.com/platform/external/{llvm,clang}/+archive/<commit>.tar.gz`, ~50 MB) and checks
  each extracted tree against the commit's git tree hash (llvm `85a4e2a1…`, clang `bf71c15c…`). Clones still work as
  arguments.
- Made it an optional setup step (`docs/contributing-with-agents.md`), and added the user's exception to the rule
  against running downloaded build scripts (CLAUDE.md's Gotchas) for these two verified commits.

## Learned

- Gitiles' tarballs aren't byte-stable (two downloads of one commit: 16,099,624 and 16,097,427 bytes), so a sha256
  can't pin them; the git tree hash of the extracted files (`git add -A -f` into a scratch index, `git write-tree`)
  equals the commit's tree hash, covering every file's content and mode, in ~2 s for clang.
- Since the debug build went live (~19:00), trace passes closed or unblocked several chunks (#188, #186, #106, and #152
  and #96 through #973's ControlSubTask fix) and matched about 30 functions written off as register allocation or
  layout; they also corrected four earlier explanations. Units whose gaps the traces explained but didn't fix:
  Stats, TaskCarUtils, Ropes, ClothesBuilder, PostEffects (their journals list the leads).
