#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>

constexpr UINT kWinterfallTrayCallback = WM_APP + 71;

enum class TrayAction : WPARAM {
    None = 0,
    TogglePause = 1,
    ToggleOverlay = 2,
    Exit = 3
};

class TrayIcon final {
public:
    TrayIcon() = default;
    ~TrayIcon();
    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Initialize(HINSTANCE instance, HWND actionTarget) noexcept;
    void UpdateStatus(bool paused, bool overlayVisible, std::size_t detectedEdges,
                      int fps, std::uint64_t collisions) noexcept;
    void Remove() noexcept;

    static constexpr UINT CallbackMessage = kWinterfallTrayCallback;
    static constexpr UINT ActionMessage = WM_APP + 72;

private:
    static LRESULT CALLBACK StaticWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) noexcept;
    LRESULT WindowProc(UINT message, WPARAM wParam, LPARAM lParam) noexcept;
    void HandleNotification(UINT event, UINT iconId) noexcept;
    TrayAction ShowMenu() noexcept;

    HINSTANCE instance_ = nullptr;
    HWND host_ = nullptr;
    HWND actionTarget_ = nullptr;
    HICON icon_ = nullptr;
    bool added_ = false;
    bool paused_ = false;
    bool overlayVisible_ = true;
    std::size_t detectedEdges_ = 0;
    int fps_ = 0;
    std::uint64_t collisions_ = 0;
};
