# 2026-10-30: notes from a day of parallel agent sessions

## Done

- One coordinating session ran four agents at a time (one git worktree each) for most of 2026-10-30. About 75 pull
  requests: new units drafted from scratch (Entity, TaskBasic, TaskCar, TaskGoTo, TaskAttack, AEVehicleAudioEntity,
  Vehicle, Automobile, MobileMenu, OSWrapperInt, carctrl, script, script9, Camera, savegame_overlay,
  TaskEmergencyServices), then "closer" passes on parked near-miss chunks, and the tooling PR #795. Each session's
  findings are in its own journal entry.
- Wrote down what running agents in parallel needs: `docs/contributing-with-agents.md` (worktree git hygiene;
  verify-pr against a moving `main`; pull requests that pass alone but break `main` together) and a note in
  `docs/headers.md` on which unit emits a class's weak copies.

## Learned

- With merges landing every few minutes, `tools/verify-pr.sh`'s regressions check gives false "lost" reports (it
  compares with the latest `main`); merging `main` into the branch and re-running clears them.
- Two merged PRs broke `main`'s compile of a draft together (#799); textual merges can't see that.
- The auto-mode permission classifier refused about half the agents' `gh issue create` calls for FAKEMATCH cleanup
  issues (the authorisation came through the coordinator's brief); an allow rule for `gh issue create` settles it.

## Next

- The parked chunks' near-misses that resisted two passes are listed in their release comments.
