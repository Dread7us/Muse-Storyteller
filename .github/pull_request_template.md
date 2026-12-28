## Summary

<!-- Describe the concrete problem and resulting behavior. Link related issues if useful. -->

## Testing

<!-- List exact commands and results, plus limitations or checks not run.
For conditional items below, explain N/A here before checking the box.
Documentation-only changes do not need a firmware build, version bump or flash. -->

- [ ] Reviewed the diff; `git diff --check` and `python tools/check_public_tree.py` pass.
- [ ] Ran relevant regression tests, or explained why none apply.
- [ ] For firmware/runtime changes, recorded the appropriate build and scoped device validation, or explained N/A. Source tests, builds, flashing and real hardware checks are reported separately.
- [ ] Updated related documentation and, for shipped firmware, the edition version and changelog, or explained N/A.

## Screenshots

<!-- For visual changes, attach relevant before/after screenshots with synthetic content.
Include the affected states (for example: idle, loading, error and active playback).
If screenshots are unnecessary or unavailable, explain why. -->

- [ ] Added relevant screenshots, or explained why they are not needed or available.

## Privacy and publication

- [ ] Reviewed the complete diff and attachments for secrets and personal data; removed or redacted them. No credentials, security codes, account/session state, private chats, recordings, transcripts, pairing data, Wi-Fi details or device backups are included.
- [ ] Kept generated SDK/build output, model downloads and unrelated local files out of the PR.

## Before merge

<!-- Leave these unchecked until verified on the latest PR head. Recheck after new commits. -->

- [ ] The branch is up to date with `main`; the latest head's required `portable` check in **Source checks** passes.
- [ ] Review conversations are resolved, and the final diff matches the reviewed work.

Follow the [contributor workflow](https://github.com/Dread7us/Muse-Storyteller/blob/main/CONTRIBUTING.md).
Merge through the PR without bypassing protection. After merging, verify the resulting
commit on `main` and GitHub's automatic deletion of the completed PR branch.
