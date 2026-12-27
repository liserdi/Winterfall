# Stage 13 — Smooth accumulation and foreground-window isolation

## Problems addressed

- Snow accumulation looked like adjacent square tiles because every 5-pixel cell
  was rendered as an independent rounded rectangle.
- A tracked desktop edge could survive a foreground-window switch and be reused
  by a different window with similar geometry.

## Changes

- Snowfall is distributed between neighbouring height samples instead of being
  deposited into one hard-edged cell.
- A stronger, mass-conserving repose pass reduces sharp height steps.
- The accumulated profile is rendered as a cached, antialiased Bézier surface,
  not as a row of separate rectangles.
- When the foreground top-level window changes, detected surfaces and their
  tracker identities are cleared immediately. The new window must be detected
  independently; the monitor's physical bottom edge remains available.
- Tracker IDs remain monotonic across resets to prevent stale snow profiles from
  binding to a newly detected surface.

## Validation

The Windows workflow compiles the updated renderer and runs the existing native
regression tests, including a reset/reacquisition identity check. Runtime visual
validation is still required on the target laptop.
