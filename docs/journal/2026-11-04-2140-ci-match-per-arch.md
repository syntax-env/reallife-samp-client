# 2026-11-04: `verify` matches each architecture in its own job

**Done:** `verify.yml`'s `match` is a matrix of two jobs that run side by side, armv7 and arm64, each with its own
commit status: `verify / match` and the new `verify / match arm64` (user decision, instead of background processes in
one step). Each compiles, fetches and links only its architecture, so the job takes its own log and result, and
`fail-fast: false` keeps one failing from cancelling the other. The `wip/` drafts check and the progress summary stay
on armv7.

**Checked:** both jobs' commands at once in `nix-shell nix/ci-shell.nix`, each from a clean clone with only its own
architecture's original: both identical. armv7 took 138 s, arm64 84 s, of which compiling 58 s each, on a 24-core
machine. **Unconfirmed:** the workflow itself, until it runs on `main`: `pull_request_target` uses main's copy.

**Learned:** with the checkout under a long path (about 150 characters, Claude's scratch directory), `make -j` fails
under wine in every unit that reaches `<asm/types.h>`, while one `clang.exe` alone works. The same compile from a short
path is clean. Why isn't known; it doesn't touch CI's short workspace paths. **Corrected:** that's `clang.exe`'s
`MAX_PATH` limit on input paths, `docs/toolchain.md#the-windows-host`.
