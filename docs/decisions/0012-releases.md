# 0012: Releases track the game's versions

Date: 2026-12-04 · Status: accepted (Adam)

(Numbered 0012 because two open PRs both use 0010 and one of them will move to 0011.)

## Decision
- **What a release is:** a version tag on `main` plus a GitHub release with both ROMs attached (`snowberry-vX.gba`, the gift ROM, and `snowberry_dev-vX.gba`, the dev ROM) and notes on what changed. It's how Adam and Charly keep track of updates and grab a build for the Miyoo without building it.
- **Version numbers:** `v0.1`, `v0.2`, ... until the gift. `v1.0` is the version that goes on the family's devices. Fixes after that are `v1.1`, `v1.2`, ...
- **When:** only when Adam or Charly asks for one ("make a release"). An agent may *suggest* a release after a batch of merges, but never tags on its own.
- **Who builds it:** GitHub. Pushing the tag runs `.github/workflows/release.yml`, which builds both ROMs in the same devkitPro container as the CI check and publishes the release. `v0.x` releases are marked as pre-releases. So a release is the same whichever brother's agent tags it, on Mac or Windows.

## How an agent makes a release
1. `git fetch origin`, and check that `main` builds (the latest CI run on `main` is green).
2. Pick the next number: `gh release list` (or `git tag --list 'v*'`), then add 1 to the last `v0.N`.
3. Tag the latest `origin/main` and push only the tag, from any branch or worktree:
   `git tag -a v0.N origin/main -m "v0.N: <one line>"` then `git push origin v0.N`.
4. Wait for the Release workflow (`gh run watch`), then put a short plain-language summary on top of the generated notes:
   `gh release edit v0.N --notes-file <file>` (keep the generated PR list under it). Say what's new to play, and what's known to be broken.
5. Tell your human the release link.

Never move or delete a published tag. If a release is bad, make the next number.

## Not covered
The old `overnight-preview-2026-11-23` pre-release stays as it is. It's not a version.
