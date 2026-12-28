# Muse Storyteller maintenance

## Protected-main workflow

- Start each change on a short-lived branch from an up-to-date `origin/main`.
  Preserve existing edits; do not reset someone else's work or reuse an archived branch.
- Submit every update through a pull request targeting `main`, including documentation
  and agent-generated changes. Never push directly to `main`, force-push it, or delete it.
- Before merging, keep the branch up to date with `main`, require the current PR head's
  `portable` check from the **Source checks** GitHub Actions workflow to pass, and resolve
  all review conversations. If the head changes, wait for its checks again.
- These protections apply to administrators too. Do not bypass checks with an admin
  merge, disable protection, or use a direct push as a workaround. The configured
  approving-review count is zero so the sole maintainer can merge their own passing PR;
  this does not waive the PR, CI, or conversation requirements.
- After an authorized merge, verify the merged commit and confirm GitHub automatically
  deleted the PR branch. If cleanup is blocked, inspect the cause rather than forcing it.
- Never delete unmerged or unique history on age alone. Review it and, when retiring it,
  create and verify an annotated `archive/...` tag at the exact tip before deleting the
  branch. Archive tags are historical snapshots, not releases; never move them to new work.
- Follow [CONTRIBUTING.md](CONTRIBUTING.md) for validation, merging and cleanup, and
  [docs/MAINTAINING.md](docs/MAINTAINING.md) for edition-specific maintenance.

## Versions, validation and publication

- Increment `MUSE_STORYTELLER_VERSION` in the edition header for every firmware update
  shipped to a device. Patch releases cover fixes; minor releases cover features.
- Keep the README and CHANGELOG aligned. Documentation-only changes and test-only
  rebuilds do not need a firmware version bump or a device flash.
- Preserve the separate upstream SDK/OTA build version.
- Follow docs/MAINTAINING.md and docs/VALIDATION.md. State exactly which source, compile
  and physical-device checks passed; do not turn a successful write into a boot claim.
- Never publish account state, credentials, recordings, pairing data or flash backups.
