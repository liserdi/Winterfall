# Contributing to Winterfall

## Branches

- `main` is the stable release line. Release assets are published only from this branch.
- `develop` is the integration branch for fixes that still need runtime validation.
- `archive/*` preserves older experiments and is not part of the current release pipeline.

Do not merge a development change into `main` until its CI checks pass and any required on-device checks are complete.

## Source layout and build

The Windows workflows reconstruct the readable source from the checksum-verified base archive and ordered patch fragments in `.github/source/`.

- `source-validation.yml` reconstructs the source, builds it, runs native tests, and publishes the readable snapshot in `review-source/`.
- `windows-build.yml` builds the Windows x64 executable and runs the same native tests.
- Release publishing is restricted to pushes on `main`.

The `review-source/` directory is generated output. Do not use it as the canonical place to author changes; update the source patch stages and their checksum manifests instead. Each new stage must verify its fragment hashes and complete archive hash before compilation.

## Product constraints

Winterfall is an external desktop overlay. Contributions must not add DLL injection, process-memory inspection, game-file modification, game-specific APIs, or anti-cheat bypasses. Keep CPU/GPU/RAM use low and preserve multi-monitor behavior.
