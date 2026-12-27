# Winterfall — brief for an independent code audit

## Target

Review the readable source tree in `review-source/` on branch `claude-audit-source`.

This is a restored, reviewable snapshot of the source used by the current `main` branch build workflow. It is reconstructed from the Stage 09 base archive and the Stage 10 and Stage 11 patches, with SHA-256 checks verified in GitHub Actions. Do not review the separate `winterfall-stage20` branch as the current project: that branch contains an older 0.1.19 build experiment.

## Version note

The root README and `.github/source/READY` have differing version labels (README says 0.7.0; READY describes Stage 11 / 0.9.0). Do not guess which display version is canonical. Inspect the source, build workflow, marker files and recent commit history, then report the inconsistency as a release/documentation issue.

## Product constraints

- Native Windows desktop snowfall overlay.
- It must remain external to other apps: no DLL injection, game-memory reads, process manipulation, modification of game files, or app-specific APIs.
- Low CPU/GPU/RAM overhead is important, especially on older laptops.
- Snowfall should look natural; accumulated snow should remain stable on detected UI surfaces and should not stick to random scenery/text.
- Detection is visual/geometric, not semantic. False positives and missed HUD surfaces are known trade-offs.
- The app should behave sensibly across multiple monitors and desktop/display modes.

## Current verification

The audit-source preparation workflow is intended to restore the exact main-branch source, build Windows x64 using the same Visual Studio generator as the main workflow, and run native tests before publishing `review-source/`.

Check the actual Actions result before assuming the audit snapshot is valid.

## Requested output

Produce an audit report only. Do not edit files, make commits, create branches, or open pull requests.

For each finding include:
1. Severity / priority.
2. Exact file and function or code region.
3. What is wrong or risky, with evidence from the code.
4. User-visible or performance impact.
5. A realistic fix and its risk.
6. Whether it is confirmed or only a hypothesis needing profiling/testing.

Cover correctness, Windows API/resource lifetime, concurrency, capture/overlay behavior, rendering, surface detection/tracking, snow physics/accumulation, performance, memory, error handling, logging/diagnostics, and build/test quality.

Separate:
- confirmed bugs,
- likely bugs,
- safe optimizations,
- speculative optimizations that need measurements,
- architectural improvements that would be larger changes.

Do not recommend injection, process-memory access, hooks into the game, or risky anti-cheat workarounds. Avoid broad rewrites. Preserve the current product constraints and existing features.

End with a prioritized implementation plan in small, independently testable stages. Do not implement that plan until the owner explicitly asks.
