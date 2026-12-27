#include "overlay.h"
#include "snow_engine.h"
#include "screen_capture.h"
#include "hud_detector.h"
#include "surface_tracker.h"
#include "tray_icon.h"
#include "diagnostics.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>
#include <cwchar>
#include <exception>

namespace {
constexpr int kTogglePauseHotkey = 1;
constexpr int kExitHotkey = 2;
constexpr int kToggleOverlayHotkey = 3;
constexpr auto kCaptureInterval = std::chrono::milliseconds(1000);
constexpr auto kCaptureRetryInterval = std::chrono::seconds(2);
constexpr auto kMonitorRefreshInterval = std::chrono::seconds(5);

using Clock = std::chrono::steady_clock;

struct MonitorInfo {
    HMONITOR handle = nullptr;
    RECT bounds{};
};

struct MonitorState {
    HMONITOR handle = nullptr;
    RECT bounds{};
    std::unique_ptr<ScreenCapture> capture;
    std::vector<SnowSurface> surfaces;
    HudSurfaceTracker tracker;
    std::uint64_t fallbackSurfaceId = 0;
    Clock::time_point lastInitAttempt{};
};

BOOL CALLBACK CollectMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM userData) {
    auto* monitors = reinterpret_cast<std::vector<MonitorInfo>*>(userData);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        monitors->push_back({monitor, info.rcMonitor});
    }
    return TRUE;
}

std::vector<MonitorInfo> EnumerateMonitors() {
    std::vector<MonitorInfo> monitors;
    EnumDisplayMonitors(nullptr, nullptr, CollectMonitor, reinterpret_cast<LPARAM>(&monitors));
    return monitors;
}

bool SameMonitors(const std::vector<MonitorState>& current,
                  const std::vector<MonitorInfo>& latest) noexcept {
    if (current.size() != latest.size()) return false;
    for (const auto& monitor : latest) {
        const auto found = std::find_if(current.begin(), current.end(), [&](const MonitorState& item) {
            return item.handle == monitor.handle &&
                   item.bounds.left == monitor.bounds.left && item.bounds.top == monitor.bounds.top &&
                   item.bounds.right == monitor.bounds.right && item.bounds.bottom == monitor.bounds.bottom;
        });
        if (found == current.end()) return false;
    }
    return true;
}

std::vector<MonitorState> MakeMonitorStates(const std::vector<MonitorInfo>& monitors) {
    std::vector<MonitorState> states;
    states.reserve(monitors.size());
    const auto now = Clock::now();
    static std::uint32_t topologyGeneration = 0;
    ++topologyGeneration;
    std::size_t monitorIndex = 0;
    for (const auto& monitor : monitors) {
        MonitorState state;
        state.handle = monitor.handle;
        state.bounds = monitor.bounds;
        state.capture = std::make_unique<ScreenCapture>();
        const std::uint64_t prefix =
            ((static_cast<std::uint64_t>(topologyGeneration) << 8) |
             static_cast<std::uint64_t>(monitorIndex + 1)) << 32;
        state.tracker = HudSurfaceTracker(prefix);
        state.fallbackSurfaceId = 0xF000000000000000ull | prefix;
        state.lastInitAttempt = now - kCaptureRetryInterval;
        ++monitorIndex;
        states.push_back(std::move(state));
    }
    return states;
}

std::size_t CountDetectedEdges(const std::vector<MonitorState>& monitors) noexcept {
    std::size_t count = 0;
    for (const auto& monitor : monitors) count += monitor.surfaces.size();
    return count;
}

std::vector<SnowSurface> CollectAllSurfaces(const std::vector<MonitorState>& monitors,
                                             const RECT& virtualScreen) {
    std::vector<SnowSurface> surfaces;
    surfaces.reserve(monitors.size() * 64);

    for (const auto& monitor : monitors) {
        // A natural resting edge at the bottom of each physical display keeps
        // accumulation working even when a particular app has no obvious HUD lines.
        surfaces.push_back({
            static_cast<float>(monitor.bounds.left - virtualScreen.left),
            static_cast<float>(monitor.bounds.right - virtualScreen.left),
            static_cast<float>(monitor.bounds.bottom - virtualScreen.top - 1),
            monitor.fallbackSurfaceId
        });
        surfaces.insert(surfaces.end(), monitor.surfaces.begin(), monitor.surfaces.end());
    }
    return surfaces;
}

void ShowStartupError(const wchar_t* message) {
    WinterfallLog(message);
    MessageBoxW(nullptr, message, L"Winterfall", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
}

HWND GetForegroundUtilityWindow() noexcept {
    const HWND foreground = GetForegroundWindow();
    if (!foreground) return nullptr;
    DWORD processId = 0;
    GetWindowThreadProcessId(foreground, &processId);
    if (processId == 0 || processId == GetCurrentProcessId()) return nullptr;

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return nullptr;
    std::array<wchar_t, 1024> imagePath{};
    DWORD pathLength = static_cast<DWORD>(imagePath.size());
    const BOOL ok = QueryFullProcessImageNameW(process, 0, imagePath.data(), &pathLength);
    CloseHandle(process);
    if (!ok || pathLength == 0) return nullptr;

    const wchar_t* filename = imagePath.data();
    for (const wchar_t* p = imagePath.data(); *p; ++p) {
        if (*p == L'\\' || *p == L'/') filename = p + 1;
    }
    constexpr const wchar_t* kFriendlyWindowsTools[] = {
        L"Taskmgr.exe",
        L"SnippingTool.exe",
        L"ScreenClippingHost.exe",
        L"ShareX.exe",
        L"Greenshot.exe",
        L"obs64.exe",
        L"obs32.exe"
    };
    for (const auto* name : kFriendlyWindowsTools) {
        if (_wcsicmp(filename, name) == 0) return foreground;
    }
    return nullptr;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetUnhandledExceptionFilter(WinterfallUnhandledExceptionFilter);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    try {
    WinterfallLog(L"Winterfall 0.9.0 startup");
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\Winterfall_Universal_Mutex");
    if (!mutex) {
        ShowStartupError(L"Не вдалося створити системний mutex.");
        return 1;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(mutex);
        return 0;
    }

    timeBeginPeriod(1);
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comInitialized = SUCCEEDED(comResult);

    int exitCode = 0;
    OverlayWindow overlay;
    TrayIcon tray;
    if (!overlay.Initialize(instance)) {
        ShowStartupError(L"Не вдалося створити графічний оверлей. Перевірте драйвер відеокарти та сумісність Windows.");
        exitCode = 2;
    } else {
        const RECT initialScreen = overlay.ScreenBounds();
        SnowEngine snow;
        if (!snow.Initialize(overlay.Context(),
                             initialScreen.right - initialScreen.left,
                             initialScreen.bottom - initialScreen.top)) {
            ShowStartupError(L"Не вдалося ініціалізувати сніговий рушій.");
            exitCode = 3;
        } else if (!tray.Initialize(instance, overlay.Hwnd())) {
            ShowStartupError(L"Не вдалося створити іконку Winterfall у системному треї.");
            exitCode = 4;
        } else {
            const bool pauseHotkeyRegistered = RegisterHotKey(
                overlay.Hwnd(), kTogglePauseHotkey,
                MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_PAUSE) != FALSE;
            const bool exitHotkeyRegistered = RegisterHotKey(
                overlay.Hwnd(), kExitHotkey,
                MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_END) != FALSE;
            const bool overlayHotkeyRegistered = RegisterHotKey(
                overlay.Hwnd(), kToggleOverlayHotkey,
                MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, VK_F10) != FALSE;
            bool userOverlayVisible = true;
            HWND currentUtilityWindow = nullptr;
            HWND currentSurfaceWindow = nullptr;
            auto lastUtilityWindowCheck = Clock::now() - std::chrono::seconds(1);

            std::vector<MonitorState> monitors = MakeMonitorStates(EnumerateMonitors());
            HudSurfaceDetector detector;
            std::vector<std::uint8_t> capturedPixels;
            UINT capturedWidth = 0;
            UINT capturedHeight = 0;
            UINT capturedStride = 0;

            uint32_t deviceGeneration = overlay.DeviceGeneration();
            // True when both the device and the snow brushes are ready to draw.
            const auto synchronizeRenderResources = [&]() -> bool {
                if (!overlay.TryRecoverDevice()) return false;
                if (overlay.DeviceGeneration() == deviceGeneration) return true;
                if (!snow.RecreateRenderResources(overlay.Context())) {
                    overlay.MarkDeviceLost();
                    return false;
                }
                deviceGeneration = overlay.DeviceGeneration();
                return true;
            };

            MSG message{};
            bool running = true;
            auto lastFrame = Clock::now();
            auto lastCaptureSweep = lastFrame - kCaptureInterval;
            auto lastMonitorRefresh = lastFrame;
            auto fpsWindowStart = lastFrame;
            unsigned framesInWindow = 0;
            int currentFps = 0;
            auto lastTrayUpdate = lastFrame - std::chrono::seconds(1);

            while (running) {
                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
                    if (message.message == WM_QUIT) {
                        running = false;
                        break;
                    }
                    if (message.message == TrayIcon::ActionMessage) {
                        const auto action = static_cast<TrayAction>(message.wParam);
                        if (action == TrayAction::TogglePause) snow.SetPaused(!snow.IsPaused());
                        if (action == TrayAction::ToggleOverlay) userOverlayVisible = !userOverlayVisible;
                        if (action == TrayAction::Exit) running = false;
                    } else if (message.message == WM_HOTKEY) {
                        if (message.wParam == kTogglePauseHotkey) {
                            snow.SetPaused(!snow.IsPaused());
                        } else if (message.wParam == kExitHotkey) {
                            running = false;
                        } else if (message.wParam == kToggleOverlayHotkey) {
                            userOverlayVisible = !userOverlayVisible;
                        }
                    }
                    if (running) {
                        TranslateMessage(&message);
                        DispatchMessageW(&message);
                    }
                }
                if (!running) break;

                auto now = Clock::now();
                if (now - lastUtilityWindowCheck >= std::chrono::milliseconds(250)) {
                    lastUtilityWindowCheck = now;
                    HWND foreground = GetForegroundWindow();
                    HWND surfaceWindow = nullptr;
                    if (foreground && foreground != overlay.Hwnd()) {
                        surfaceWindow = GetAncestor(foreground, GA_ROOT);
                        if (!surfaceWindow) surfaceWindow = foreground;
                    }
                    if (surfaceWindow != currentSurfaceWindow) {
                        currentSurfaceWindow = surfaceWindow;
                        // A detected ledge belongs to the window that produced it.
                        // Do not let browser/toolbars at the same screen coordinates
                        // become "surfaces" in an unrelated foreground window.
                        for (auto& monitor : monitors) {
                            monitor.tracker.Reset();
                            monitor.surfaces.clear();
                        }
                        snow.SetSurfaces(CollectAllSurfaces(monitors, overlay.ScreenBounds()));
                    }
                    const HWND utilityWindow = GetForegroundUtilityWindow();
                    if (utilityWindow != currentUtilityWindow) {
                        currentUtilityWindow = utilityWindow;
                        if (currentUtilityWindow) {
                            overlay.SetBelowWindow(currentUtilityWindow);
                        } else {
                            overlay.EnsureTopmost();
                        }
                    }
                }
                overlay.SetVisible(userOverlayVisible);

                if (snow.IsPaused()) {
                    currentFps = 0;
                    if (Clock::now() - lastTrayUpdate >= std::chrono::milliseconds(500)) {
                        tray.UpdateStatus(true, overlay.IsVisible(), CountDetectedEdges(monitors),
                                          currentFps, snow.CollisionCount());
                        lastTrayUpdate = Clock::now();
                    }
                    MsgWaitForMultipleObjectsEx(0, nullptr, 120, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                    lastFrame = Clock::now();
                    continue;
                }

                float dt = std::chrono::duration<float>(now - lastFrame).count();
                lastFrame = now;
                dt = std::clamp(dt, 0.001f, 0.033f);

                if (now - lastMonitorRefresh >= kMonitorRefreshInterval) {
                    lastMonitorRefresh = now;
                    const auto latest = EnumerateMonitors();
                    if (!SameMonitors(monitors, latest)) {
                        monitors = MakeMonitorStates(latest);
                        snow.SetSurfaces(CollectAllSurfaces(monitors, overlay.ScreenBounds()));
                    }
                }

                if (now - lastCaptureSweep >= kCaptureInterval) {
                    lastCaptureSweep = now;
                    bool surfacesChanged = false;
                    for (auto& monitor : monitors) {
                        if (!monitor.capture->IsInitialized() &&
                            now - monitor.lastInitAttempt >= kCaptureRetryInterval) {
                            monitor.lastInitAttempt = now;
                            monitor.capture->InitializeForMonitor(monitor.handle);
                        }

                        if (!monitor.capture->IsInitialized()) continue;
                        if (!monitor.capture->TryCapture(
                                capturedPixels, capturedWidth, capturedHeight, capturedStride)) {
                            continue;
                        }

                        const auto detected = detector.Detect(
                            capturedPixels.data(), capturedWidth, capturedHeight, capturedStride,
                            0, 0, static_cast<int>(capturedWidth), static_cast<int>(capturedHeight));

                        const auto stableEdges = monitor.tracker.Update(detected);
                        monitor.surfaces.clear();
                        monitor.surfaces.reserve(stableEdges.size());
                        for (const auto& edge : stableEdges) {
                            monitor.surfaces.push_back({
                                static_cast<float>(monitor.bounds.left - overlay.ScreenBounds().left + edge.left),
                                static_cast<float>(monitor.bounds.left - overlay.ScreenBounds().left + edge.right),
                                static_cast<float>(monitor.bounds.top - overlay.ScreenBounds().top + edge.y),
                                edge.id
                            });
                        }
                        surfacesChanged = true;
                    }
                    if (surfacesChanged) {
                        snow.SetSurfaces(CollectAllSurfaces(monitors, overlay.ScreenBounds()));
                    }
                }

                if (overlay.RefreshVirtualScreen()) {
                    const RECT updated = overlay.ScreenBounds();
                    snow.Update(0.001f, updated.right - updated.left, updated.bottom - updated.top);
                    snow.SetSurfaces(CollectAllSurfaces(monitors, updated));
                }

                bool framePresented = false;
                if (synchronizeRenderResources()) {
                    const RECT screen = overlay.ScreenBounds();
                    snow.Update(dt, screen.right - screen.left, screen.bottom - screen.top);
                    if (overlay.BeginFrame()) {
                        snow.Render(overlay.Context());
                        framePresented = overlay.EndFrame();
                    }
                }
                if (!framePresented) {
                    // Nothing paced this iteration, so wait without blocking messages.
                    MsgWaitForMultipleObjectsEx(0, nullptr, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                }

                if (framePresented) ++framesInWindow;
                now = Clock::now();
                if (now - fpsWindowStart >= std::chrono::seconds(3)) {
                    currentFps = static_cast<int>(framesInWindow * 1000.0 /
                        std::chrono::duration_cast<std::chrono::milliseconds>(now - fpsWindowStart).count());
                    framesInWindow = 0;
                    fpsWindowStart = now;
                }
                if (now - lastTrayUpdate >= std::chrono::milliseconds(500)) {
                    tray.UpdateStatus(false, overlay.IsVisible(), CountDetectedEdges(monitors),
                                      currentFps, snow.CollisionCount());
                    lastTrayUpdate = now;
                }
            }

            if (pauseHotkeyRegistered) UnregisterHotKey(overlay.Hwnd(), kTogglePauseHotkey);
            if (exitHotkeyRegistered) UnregisterHotKey(overlay.Hwnd(), kExitHotkey);
            if (overlayHotkeyRegistered) UnregisterHotKey(overlay.Hwnd(), kToggleOverlayHotkey);
        }
    }

    tray.Remove();
    overlay.Shutdown();
    if (comInitialized) CoUninitialize();
    timeEndPeriod(1);
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    WinterfallLog(L"Winterfall shutdown complete");
    return exitCode;
    } catch (const std::exception& error) {
        (void)error;
        WinterfallLog(L"FATAL: unhandled C++ std::exception in wWinMain");
        ShowStartupError(L"Winterfall сталася внутрішня помилка. Деталі записано в %LOCALAPPDATA%\\Winterfall\\Logs\\winterfall.log.");
        return 90;
    } catch (...) {
        WinterfallLog(L"FATAL: unknown C++ exception in wWinMain");
        ShowStartupError(L"Winterfall сталася невідома внутрішня помилка. Деталі записано в журналі.");
        return 91;
    }
}
