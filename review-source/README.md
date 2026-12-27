# Winterfall — Readable development source

This directory is a readable source snapshot reconstructed by the source-validation workflow from the checksum-verified base archive and ordered patch stages. The canonical build inputs remain in `.github/source/`; the Windows workflows verify them before compiling.

## Included changes

- Stage 09: universal desktop overlay and visual UI-edge detection.
- Stage 10: stability, tray integration, and diagnostics.
- Stage 11: persistent per-monitor surface identities and regression tests.
- Stage 12: paced graphics-device recovery.
- Stage 13: smooth snow accumulation and foreground-window surface isolation.

## Constraints

Winterfall remains an external overlay. It does not inject DLLs, inspect another process's memory, modify game files, or call game-specific APIs. Surface detection is visual/geometric rather than semantic and can still produce false positives or miss unusual UI elements.

## Validation

The current development snapshot compiled for Windows x64 and passed all three native CI tests. Runtime appearance and foreground-window switching still require testing on the target laptop.
