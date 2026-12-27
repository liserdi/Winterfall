# Stage 11 — Persistent UI surface tracking

## Goal

Stop UI snow accumulation from resetting when a detected border shifts by a few pixels or temporarily disappears from the desktop image.

## Changes

- Add a dedicated `HudSurfaceTracker` for each monitor.
- Assign stable, monitor-scoped IDs to detected edges.
- Require two consecutive detections before accepting a new automatic surface.
- Smooth small coordinate changes instead of replacing the edge geometry abruptly.
- Retain confirmed surfaces for eight successful capture cycles when the detector temporarily misses them.
- Reacquire a surface by overlap and bounded endpoint movement, preserving its ID.
- Make `SnowEngine` reuse accumulation by stable surface ID; geometry-based matching remains only for ID-less future manual surfaces.
- Add automated tests for confirmation, movement, dropout retention, reacquisition, independent IDs, and expiry.

## Expected behavior

An animated minimap or UI panel should keep the same snow profile while its internal pixels change. Small border shifts should move the existing profile rather than resetting it. A surface that truly disappears will be removed after the grace period.

## Limits

This stage does not make detection semantic. The detector still works from visible desktop pixels, so it may miss borderless panels or accept some false edges. Manual surface editing and improved snow-shape physics remain separate stages.

## Validation

Windows CI compiles the application and runs the detector/tracker tests. Actual overlay behavior still requires testing on the user's Windows desktop and GPU.
