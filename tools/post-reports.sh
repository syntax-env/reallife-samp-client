#!/usr/bin/env bash
# Post decompilati.onl progress reports for main's commits that no CI run reported, from a local worktree (the
# fallback while GitHub Actions can't run; docs/progress-tracking.md). Each commit gets `make report` in the worktree
# and its report.json is sent to the API as version armv7, with the commit's hash, subject and date. Then, best effort,
# `make report-arm64`'s build/arm64/report.json is sent the same way as version arm64: a commit from before that
# target existed, or a failure there, only skips arm64 (the commit still counts as posted).
#
#   tools/post-reports.sh [-n]      -n: only list the commits that would be posted
#
# The API key is read from ~/.config/gtadecomp-key (KEY_FILE); posted commits are recorded in
# ~/.config/gtadecomp-posted (POSTED_FILE) so they aren't sent twice. The worktree (WORKTREE, default
# ../gtasa-report next to this repository) shares lib/ and a copy of build/.cache with this tree, and builds into its
# own build/, so it can run while this tree builds. Commits from before the third-party files were committed under
# thirdparty/ read them from build/thirdparty: the worktree's points at this tree's thirdparty/ (the same layout).
set -euo pipefail

repo=$(git rev-parse --show-toplevel)
wt=${WORKTREE:-$(dirname "$repo")/gtasa-report}
key_file=${KEY_FILE:-$HOME/.config/gtadecomp-key}
posted_file=${POSTED_FILE:-$HOME/.config/gtadecomp-posted}
api=https://decompilati.onl/api/v1/progress
gh_repo=Almamu/gtasa-android-matching
dry=0
[[ ${1:-} == -n ]] && dry=1

touch "$posted_file"
git -C "$repo" fetch -q origin main

# main's commits newer than the last one a CI run reported, oldest first, minus the ones posted already
reported=$(gh run list -R "$gh_repo" --workflow ci.yml --branch main --status success -L 100 --json headSha \
    --jq '.[].headSha')
pending=()
for sha in $(git -C "$repo" rev-list --first-parent origin/main); do
    grep -qx "$sha" <<<"$reported" && break
    grep -qx "$sha" "$posted_file" || pending=("$sha" "${pending[@]}")
done

if ((${#pending[@]} == 0)); then
    echo "nothing to post"
    exit 0
fi
for sha in "${pending[@]}"; do git -C "$repo" log -1 --format='%h %s' "$sha"; done
((dry)) && exit 0

if [[ ! -d $wt ]]; then
    git -C "$repo" worktree add -q --detach "$wt" "${pending[0]}"
    mkdir -p "$wt/build"
    ln -s "$repo/lib" "$wt/lib"
    [[ -d $repo/build/.cache ]] && cp -a "$repo/build/.cache" "$wt/build/.cache"
fi
[[ -d $wt/build/thirdparty && ! -L $wt/build/thirdparty ]] || ln -sfn "$repo/thirdparty" "$wt/build/thirdparty"

for sha in "${pending[@]}"; do
    subject=$(git -C "$repo" log -1 --format=%s "$sha")
    date=$(git -C "$repo" log -1 --format=%cI "$sha")
    echo "== ${sha:0:7} $subject"
    git -C "$wt" checkout -q --detach "$sha"
    rm -f "$wt/build/report.json"
    # the shell comes from this repository's .envrc; the build runs in the worktree. graft.py only creates
    # build/obj's directories since this script was added, so mirror the pieces' tree first for older commits
    (cd "$wt" && direnv exec "$repo" make split 2>&1 | grep -v -E 'devenv|direnv' | tail -3 &&
        (cd build/split/obj && find . -type d) | (cd build && mkdir -p obj && cd obj && xargs mkdir -p) &&
        direnv exec "$repo" make report 2>&1 | grep -v -E 'devenv|direnv' | tail -3)
    [[ -s $wt/build/report.json ]]
    query="version=armv7&commit=$sha&timestamp=$(jq -rn --arg v "$date" '$v|@uri')"
    query+="&message=$(jq -rn --arg v "$subject" '$v|@uri')"
    status=$(curl -sS -o "$wt/build/post-response.txt" -w '%{http_code}' -X POST "$api?$query" \
        -H "Authorization: Bearer $(cat "$key_file")" -H 'Content-Type: application/json' \
        --data-binary @"$wt/build/report.json")
    echo "HTTP $status: $(head -c 300 "$wt/build/post-response.txt")"
    [[ $status == 2* ]] || exit 1
    echo "$sha" >>"$posted_file"

    # arm64 (version arm64), never stopping armv7's posting
    rm -f "$wt/build/arm64/report.json"
    (cd "$wt" && direnv exec "$repo" make report-arm64 2>&1 | grep -v -E 'devenv|direnv' | tail -3) || true
    if [[ -s $wt/build/arm64/report.json ]]; then
        query=${query/version=armv7/version=arm64}
        status=$(curl -sS -o "$wt/build/post-response.txt" -w '%{http_code}' -X POST "$api?$query" \
            -H "Authorization: Bearer $(cat "$key_file")" -H 'Content-Type: application/json' \
            --data-binary @"$wt/build/arm64/report.json") || status=000
        echo "arm64: HTTP $status: $(head -c 300 "$wt/build/post-response.txt" 2>/dev/null)"
    else
        echo "arm64: no report for ${sha:0:7}"
    fi
done
