# Stage 12 — Graphics device recovery

## Problem

A failed device re-creation left the main loop spinning without any wait, and the snow never returned.

## Changes

- `OverlayWindow` keeps an explicit device-lost state (`device_recovery.h`).
- Re-creation attempts are at least 1.5 seconds apart. The first one after a healthy period is immediate.
- Any iteration without a presented frame waits with `MsgWaitForMultipleObjectsEx`, so hotkeys and the tray stay responsive.
- Snow brushes are recreated before the next draw. A failure there schedules another recovery instead of showing a dialog and exiting.

## Manual Windows check

1. Run `dxcap -forcetdr` from an elevated prompt (Windows optional feature "Graphics Tools"). Snow should return within a few seconds.
2. Update or restart the display driver. Check CPU load, hotkeys, tray menu and Exit during and after.
3. Check `%LOCALAPPDATA%\\Winterfall\\Logs\\winterfall.log` for one "lost" and one "recreated" line per event.
