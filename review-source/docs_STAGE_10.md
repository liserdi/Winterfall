# Stage 10 — Stability and Windows desktop integration

## Goals

Repair the app controls and remove avoidable conflicts with Task Manager and screen capture utilities before changing the snow physics or surface-tracking model.

## Changes

### Tray and controls
- Move the notification icon callback to a dedicated top-level host window rather than the no-activate transparent overlay.
- Opt into `NOTIFYICON_VERSION_4` and decode the packed notification event and icon ID.
- Open the context menu from the foreground host window, as required for a notification-area shortcut menu.
- Add Pause/Resume, Hide/Show Snow, status rows, and Exit.
- Add `Ctrl+Shift+F10` as a global overlay visibility toggle.

### Screenshot and recording support
- Remove `WDA_EXCLUDEFROMCAPTURE` from the overlay window so ordinary capture tools can include the snow.
- Remove `CAPTUREBLT` from internal GDI capture so layered overlay content is not fed back into the detector.
- When Task Manager, Snipping Tool, ScreenClippingHost, ShareX, Greenshot, or OBS is foreground, move the overlay immediately behind that window instead of repeatedly forcing it above every window.
- Restore topmost placement when focus returns to an ordinary app.

### Diagnostics and resilience
- Add a UTF-8 log at `%LOCALAPPDATA%\Winterfall\Logs\winterfall.log`.
- Record startup/shutdown, D3D device-loss HRESULTs, and unhandled exception codes/addresses.
- Add a top-level C++ exception boundary and a Windows unhandled-exception filter.

## Runtime verification required

The build pipeline can prove that the source compiles, but cannot verify behavior on the user's GPU/Windows session. The next run must specifically test: right-click tray menu, Win+Shift+S and Print Screen, Task Manager open/close, hide/show hotkey, and ordinary app overlay restoration.

This stage intentionally does not alter particle accumulation or surface detection. Those are separate upcoming stages so regressions can be isolated.
