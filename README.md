# Winterfall 0.9.0 — Universal Desktop Snow

Winterfall is a native Windows snowfall overlay for the desktop. It runs independently of other applications and does not modify game files, read application memory, inject DLLs, or use app-specific APIs.

## Features

- Snow renders across the virtual desktop, including browsers, chat apps, and games.
- Desktop pixels are captured through the Windows desktop DC (GDI), independently for each connected monitor.
- The visual detector favours long, continuous UI panel edges and filters short text strokes and isolated scene contours.
- Confirmed UI surfaces receive stable per-monitor IDs. Their snow profiles survive brief capture gaps and small geometry changes.
- Rendering is paced by the desktop compositor.
- The tray menu provides pause, overlay visibility, status, and exit controls.
- Keyboard shortcuts: `Ctrl + Shift + Pause` pauses/resumes snowfall, `Ctrl + Shift + F10` hides/shows the overlay, and `Ctrl + Shift + End` exits.

## Detection limits

Surface detection is visual and geometric, not semantic. Winterfall cannot know with certainty whether a detected line is a UI element. Some unusual or borderless HUD elements may be missed, and some long scene edges may be detected incorrectly. The detector deliberately prefers fewer false positives over sticking snow to arbitrary scenery or text.

Exclusive full-screen applications can cover external overlays; borderless windowed mode is recommended.

## Performance

Desktop capture and analysis are rate-limited to about once per second per monitor and run independently of the animation loop. Actual rendering performance depends on the display mode, driver, and available GPU/CPU time.

## Build

GitHub Actions builds the Windows x64 executable. See the [latest stable release](https://github.com/liserdi/Winterfall/releases/tag/build-22). No local compiler, CMake, or Python installation is required.

The `main` branch is the stable baseline. Ongoing fixes are developed separately and are not considered stable until they have passed CI and runtime testing.
