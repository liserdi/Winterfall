# Winterfall 0.6.0 — Universal Desktop Snow

Winterfall is a native Windows desktop snowfall overlay. It runs independently of other applications and does not modify game files, read application memory, inject DLLs, or use app-specific APIs.

## What's new

- Snow renders across the full virtual desktop, including browsers, chat apps, and games.
- Captures the visible desktop through the Windows desktop DC (GDI), independently for each connected monitor.
- Detects horizontal visual edges from captured pixels; no foreground-window dependency.
- Snow accumulates on detected horizontal edges and preserves the snow profile when edges move slightly.
- Animation is paced by the desktop compositor; duplicate software frame limiting has been removed.
- The system tray reports detected UI edges, measured FPS, and snowflake collisions.
- Left-click toggles pause; right-click opens the status menu; Exit closes Winterfall.

## Limitations

Surface detection is visual and geometric: it searches for horizontal contrast edges, not semantic controls. It can miss low-contrast or unusual UI borders and may occasionally interpret lines in app content as surfaces. Exclusive full-screen apps can cover external overlays; borderless windowed mode is recommended.

## Performance

Desktop capture and analysis are rate-limited to about 1.7 captures per second per monitor and are performed independently of the animation loop. Rendering is synchronized with the desktop compositor rather than forced to a separate software frame cap.

## Build

GitHub Actions builds the Windows x64 executable. No local compiler, CMake, or Python installation is required.
