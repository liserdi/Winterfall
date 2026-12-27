#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>

#include <cstdint>
#include <vector>

// Captures the desktop through the Windows desktop DC without CAPTUREBLT.
// This keeps layered overlays out of internal analysis while leaving normal
// Windows capture tools free to record the visible overlay.
// No target application, process memory, DLL, or game-specific API is used.
class ScreenCapture final {
public:
    ScreenCapture() = default;
    ~ScreenCapture();
    ScreenCapture(const ScreenCapture&) = delete;
    ScreenCapture& operator=(const ScreenCapture&) = delete;

    bool InitializeForMonitor(HMONITOR monitor) noexcept;
    bool TryCapture(std::vector<std::uint8_t>& pixels,
                    UINT& width, UINT& height, UINT& stride) noexcept;
    void Shutdown() noexcept;

    bool IsInitialized() const noexcept { return screenDc_ && memoryDc_ && dib_ && bits_; }
    RECT MonitorBounds() const noexcept { return monitorBounds_; }

private:
    HDC screenDc_ = nullptr;
    HDC memoryDc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ previousBitmap_ = nullptr;
    void* bits_ = nullptr;
    UINT width_ = 0;
    UINT height_ = 0;
    RECT monitorBounds_{};
};
