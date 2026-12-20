# 2026-11-04: `build` runs each architecture in its own job

**Done:** `build.yml`'s arm64 report no longer waits for armv7: `build` (armv7) and `report-arm64` run side by side,
each fetching only its own libraries (user decision, as `verify.yml` does). `report-arm64` is `continue-on-error` at
job level: decompilati.onl only imports successful runs, so a failed arm64 job must not fail the run and lose armv7's
report, which the old `continue-on-error` steps guaranteed.

**Checked:** `make report-arm64` in `nix-shell nix/ci-shell.nix` from a clean clone with only `lib/arm64-v8a`: 105 s,
report written, build identical. **Unconfirmed:** the workflow itself, until it runs on `main`.
