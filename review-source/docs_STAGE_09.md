# Stage 09 — UI surface filtering

## Purpose

The previous detector accepted almost any continuous horizontal contrast line. This caused snow to stick to scene geometry, decorative trim, text rows, and number counters.

## Changes

- Increased the minimum continuous horizontal run to 76 px.
- Reduced the gap tolerance to 6 px so separated glyph strokes are not joined into long candidates.
- Increased contrast and added a run-density requirement.
- Removed generic parallel-line pairing as a sufficient reason to accept an edge.
- Accepts long UI ledges docked to the left, right, or bottom screen regions.
- For central panels, requires both vertical frame edges, preventing curved floor rings and similar scenery from being mistaken for panels.
- Excludes the topmost 4% text/counter band except for a true screen-edge border.
- Caps the accepted candidate set at 64 per monitor.
- Reduced full desktop analysis to once per second; rendering stays separate.

## Verification

The portable detector regression test draws a side panel, a central dialog, a bottom toolbar, small top glyph strokes, and concentric scene rings. It must retain the three UI regions, reject the ring contours, and ignore top glyphs.

A capture of the user's AION 2 screen was also used locally as a regression sample (not included in the repository). The accepted candidate count fell substantially and the central floor rings and top resource-number strokes were no longer returned. This local result is a detector-only comparison; it does not claim the rendered overlay was run against the user's game session.

## Known limitation

No generic pixel-only detector can perfectly infer UI semantics. Edge-docked HUD bars may still qualify as surfaces, and a central dialog without a visible rectangular frame may be missed. No game process inspection or injection is used.
