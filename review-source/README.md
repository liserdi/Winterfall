# Winterfall 0.9.0 — Persistent Surface Tracking

Winterfall is a native Windows desktop snowfall overlay. It runs independently of other applications and does not modify game files, read application memory, inject DLLs, or use app-specific APIs.

## Persistent surface tracking

- Automatic UI edges receive stable IDs per monitor.
- New edges require repeated detection; confirmed edges survive short detector dropouts.
- Small geometry changes are smoothed, and snow profiles are bound to surface IDs rather than guessed from coordinates.
- This is still visual/geometric detection, not semantic UI recognition.

## Stability and desktop integration

- The notification-area icon now uses a dedicated hidden host window and the modern notification callback protocol.
- Right-click opens a working context menu with pause, snow visibility, status, and exit controls.
- `Ctrl + Shift + F10` temporarily hides or restores the snow overlay. `Ctrl + Shift + Pause` pauses the snowfall; `Ctrl + Shift + End` exits the application.
- The overlay is moved directly behind Task Manager, Windows Snipping Tool, ScreenClippingHost, ShareX, Greenshot, and OBS when one of them is the foreground window. It returns above normal apps when focus leaves those tools.
- The overlay no longer applies `WDA_EXCLUDEFROMCAPTURE`, so Windows screenshot and recording tools can include the snow.
- Internal GDI capture no longer uses `CAPTUREBLT`, keeping layered overlay content out of the detector image.
- Device-loss events and unhandled exceptions are written to `%LOCALAPPDATA%\Winterfall\Logs\winterfall.log`.

## Existing snowfall features

- Snow renders across the full virtual desktop, including browsers, chat apps, and games.
- Desktop capture uses the Windows desktop DC (GDI), independently for each connected monitor.
- Surface detection favours continuous panel borders attached to screen edges and clearly framed rectangular panels.
- Short text strokes, number glyphs, and isolated scene contours are filtered out.
- Desktop analysis runs once per second, independently of animation.
- Snow accumulation is preserved when detected surfaces move slightly.

## Limitations

Surface detection is visual and geometric, not semantic. It cannot know with certainty whether a line is a UI element. Very unusual, borderless, or centrally placed controls may be missed; some HUD bars near screen edges can still be treated as surfaces. Exclusive full-screen apps can cover external overlays; borderless windowed mode is recommended.

The stability update has been compiled by Windows CI but still needs runtime validation on the user's device, especially when opening Task Manager and using screen capture tools.

## Build

GitHub Actions builds the Windows x64 executable. No local compiler, CMake, or Python installation is required.
