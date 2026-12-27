# Winterfall — Development branch

This branch contains the next set of changes after the stable `main` baseline. It is intended for testing and review; it is not a stable release.

## Changes under development

- **Stage 12 — graphics recovery:** paced recovery after Direct3D device loss, without a busy loop.
- **Stage 13 — snow and surface tracking:** smooth, continuous snow accumulation instead of visible square cells; detected surface identities reset when the foreground window changes, preventing a surface from being carried between unrelated windows.
- Existing external-overlay restrictions remain unchanged: no DLL injection, process-memory access, game-file modification, or game-specific APIs.

## Verification status

The Windows x64 build and all three native regression tests passed in GitHub Actions for the current development snapshot. Visual/runtime testing on the target laptop is still pending.

Do not treat this branch as a stable release until that runtime check is complete.

## Repository layout

- `review-source/` — readable source reconstructed from the verified source fragments and patch stages.
- `.github/source/` — versioned, checksum-verified source and patch fragments used by the Windows build workflows.
- `.github/workflows/` — source restoration, compilation, and test automation.
