# 2026-11-05: `cmake` and `ninja` in the devenv shell

**Done:** `devenv.nix` lists `cmake` and `ninja`. `tools/build-debug-clang.sh` said the dev shell had them, but neither
was there: `cmake` only came from the user's own profile, and with no `ninja` the first build failed at cmake's
configure step.

**Checked:** from no `build/clang-r15c-build`, the script gets through configure in the shell with nothing added to
`PATH` and starts building (stopped after 100 s, no full build). `nix/ci-shell.nix` doesn't need them: CI never builds this compiler.
