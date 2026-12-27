# Winterfall 0.7.0 — Universal Desktop Snow

Winterfall is a native Windows desktop snowfall overlay. It runs independently of other applications and does not modify game files, read application memory, inject DLLs, or use app-specific APIs.

## What's new

- Snow renders across the full virtual desktop, including browsers, chat apps, and games.
- Captures the visible desktop through the Windows desktop DC (GDI), independently for each connected monitor.
- A more conservative HUD detector prioritizes screen-docked panels and controls, rejecting short text strokes and unsupported scene geometry.
- Framed panels are accepted only when horizontal edges have matching vertical side support.
- Snow accumulation is preserved when detected surfaces move slightly.
- Animation is paced by the desktop compositor; duplicate software frame limiting has been removed.
- The system tray reports detected UI edges, measured FPS, and snowflake collisions.
- Left-click toggles pause; right-click opens the status menu; Exit closes Winterfall.

## Detection limits

Surface detection is visual and geometric, not semantic. It favors panels and controls docked to screen edges, plus clearly framed central panels. Some HUD elements can still be missed, especially when they have no long horizontal border or no visible side support. This conservative behavior is intentional: fewer false surfaces are preferable to snow sticking to arbitrary scenery or text.

Exclusive full-screen apps can cover external overlays; borderless windowed mode is recommended.

## Performance

Desktop capture and analysis are rate-limited to about one capture per second per monitor and run independently of the animation loop. Rendering is synchronized with the desktop compositor rather than forced to a separate software frame cap. Actual FPS depends on the display mode, driver, and available GPU/CPU time.

## Build

GitHub Actions builds the Windows x64 executable. No local compiler, CMake, or Python installation is required.
