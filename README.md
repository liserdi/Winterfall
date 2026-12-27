# Winterfall 0.4.0 — Universal Desktop Snow

Winterfall is a native Windows desktop snowfall overlay. It runs independently of other applications and does not modify game files, read application memory, or use DLL injection.

## What's new

- Snow renders across the entire virtual desktop, not just the foreground window.
- Desktop capture runs independently for every connected monitor.
- Horizontal UI edges are detected from visible desktop pixels; no application-specific integration is used.
- Snow accumulation is preserved when detected surfaces move slightly between captures.
- Snowflakes collide using their lower edge, making contact with detected surfaces more reliable.
- 60 FPS target with 1 ms Windows timer resolution and frame pacing.
- System tray reports detected surface count and measured FPS.
- Left-click toggles pause; right-click opens the menu; Exit closes the process.

## Limitations

Surface detection is visual and geometric. It finds horizontal contrast edges, not semantic controls. Some scenery lines or separators can be interpreted as surfaces, and subtle/low-contrast UI edges can be missed. Desktop Duplication may be unavailable for protected content or some remote/virtual display drivers. Exclusive full-screen apps may cover external overlays; borderless windowed mode is recommended.

## Performance

The renderer targets 60 FPS. Desktop analysis is capped at four captures per second per monitor and runs separately from the snow animation. Capture uses non-blocking DXGI Desktop Duplication; a frame timeout does not stall rendering.

## Build

GitHub Actions builds the Windows x64 executable. No local compiler, CMake, or Python installation is required.
