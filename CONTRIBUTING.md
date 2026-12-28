# Contributing to Muse Storyteller

Use a focused branch and a pull request for each change. Between completed updates,
`main` is the only ongoing branch; temporary branches represent work still in progress.
This workflow applies to maintainers, contributors and coding agents.

## 1. Start from current main

Keep existing local work safe, fetch the current repository state, and create a new
branch from `origin/main`. Use a descriptive name such as `fix/reader-wrap`,
`feat/local-notes`, or `docs/setup-guide`. Do not resume development from an old
merged branch or an archive tag.

```sh
git fetch origin
git switch -c docs/describe-the-change origin/main
```

Keep unrelated changes in separate PRs. For firmware or runtime work, follow the
[maintainer procedure](docs/MAINTAINING.md) and the pinned upstream/overlay rules.

## 2. Validate the change

Review the diff and check publication hygiene before committing:

```sh
git diff --check
python tools/check_public_tree.py
```

Check documentation links and examples when editing guides. For code changes, run
the relevant regression tests locally. To run the portable source suite, use Python
3.12, a C/C++ compiler, and the dependency pinned in the CI workflow:

```sh
python -m pip install numpy==2.3.4
python -m unittest discover -s tests -v
```

The authoritative required check is `portable`, supplied by GitHub Actions in
[Source checks](.github/workflows/checks.yml). It runs publication hygiene and the
portable source suite. It must pass on documentation-only PRs as well as code PRs.
Local checks do not replace this required GitHub check.

Firmware changes also need the appropriate source build. Hardware-dependent changes
need scoped device validation with backups and authorization for the device actions.
Report separately what was source-tested, built, flashed and physically verified;
see the [validation scope](docs/VALIDATION.md).

Documentation-only changes do not require a firmware version bump, build or flash.
For shipped firmware changes, follow the [edition version rules](docs/MAINTAINING.md#edition-versions).

Never commit credentials, account state, recordings, pairing data, device backups,
model downloads or generated SDK/build output. Follow the
[publication rules](docs/MAINTAINING.md#publication-hygiene).

## 3. Open and complete a pull request

Push the working branch and open a PR targeting `main`. Describe the problem, the
resulting behavior, validation performed and any remaining limitations. Use a draft
PR when the work is not ready to merge. Documentation changes use this same process.

GitHub pre-fills the [PR template](.github/pull_request_template.md). Complete its testing,
screenshot and privacy sections with evidence; explain any not-applicable items. Leave
the final merge checks unchecked until they are verified on the latest PR head, and
recheck them after new commits.

`main` is protected with these requirements:

| Rule | Requirement |
|---|---|
| Pull request | Required for every update |
| Source check | `portable` must pass, supplied by GitHub Actions |
| Base freshness | The PR branch must be up to date with `main` |
| Review conversations | All must be resolved before merging |
| Administrator enforcement | The same protections apply to administrators |
| Force pushes and deletion | Blocked on `main` |
| Approving-review count | Zero; the sole maintainer may merge their own passing PR |

Address failures and feedback on the working branch. If `main` advances, update the
branch and wait for checks on the updated head. Immediately before merging, verify
that the PR still contains the reviewed commit and that its required checks passed.
Do not rely on a successful check from an older head or another branch.

Merge through GitHub's PR interface or a normal PR merge command, within the task's
authorization. Do not use an admin bypass, push directly to `main`, disable protection,
or weaken required checks to work around an error. Diagnose the blocker on the PR
instead. Zero required approvals does not remove the PR or check requirements.

## 4. Confirm merge and branch cleanup

Verify that the PR is merged and its resulting commit is present on `main`.
**Automatically delete head branches** is enabled: GitHub removes the repository's
completed PR branch after merging. Confirm that the remote branch disappeared before
calling the update complete. For fork contributions, the fork's deletion setting
and permissions determine automatic cleanup there.

If a merged branch remains, inspect whether it is protected, referenced by another
open PR, or has acquired additional work. Do not force-delete it without checking.
For squash or rebase merges, commit ancestry alone may not prove that all work was
included; review the merged PR and any later commits before manual cleanup.

Once local edits are safe and the remote PR branch is deleted, switch away from it,
prune stale remote-tracking refs with `git fetch --prune origin`, and use
`git branch -d <branch-name>` for a safely merged local branch. If Git refuses, inspect
the remaining history instead of using forced deletion. Pruning tracking refs does
not delete your local working branch or uncommitted files.

## Preserve unique history before retiring a branch

Keep active work on a branch or draft PR. For obsolete work with unique commits,
review it against current `main`, preserve its exact tip with an **annotated archive
tag** under `archive/...`, and verify the remote tag and reachable history before
deleting the branch. Keep a verified backup during cleanup. Reject the deletion if
the branch tip changed after review; reassess and preserve the new work first.

Archive tags preserve development history and are not supported software releases.
Do not overwrite or move them, and do not merge obsolete code merely to make a branch
look merged. Use a new branch from current `main` for subsequent updates.
