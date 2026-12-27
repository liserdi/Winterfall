#include "screen_capture.h"

#include <cstring>
#include <limits>

ScreenCapture::~ScreenCapture() {
    Shutdown();
}

bool ScreenCapture::InitializeForMonitor(HMONITOR targetMonitor) noexcept {
    Shutdown();
    if (!targetMonitor) return false;

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(targetMonitor, &info)) return false;

    const LONG monitorWidth = info.rcMonitor.right - info.rcMonitor.left;
    const LONG monitorHeight = info.rcMonitor.bottom - info.rcMonitor.top;
    if (monitorWidth <= 0 || monitorHeight <= 0) return false;

    const std::uint64_t rowBytes = static_cast<std::uint64_t>(monitorWidth) * 4u;
    const std::uint64_t totalBytes = rowBytes * static_cast<std::uint64_t>(monitorHeight);
    if (rowBytes > std::numeric_limits<UINT>::max() ||
        totalBytes > std::numeric_limits<std::size_t>::max()) return false;

    screenDc_ = GetDC(nullptr);
    if (!screenDc_) {
        Shutdown();
        return false;
    }

    memoryDc_ = CreateCompatibleDC(screenDc_);
    if (!memoryDc_) {
        Shutdown();
        return false;
    }

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = monitorWidth;
    bitmapInfo.bmiHeader.biHeight = -monitorHeight; // top-down BGRA rows
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    dib_ = CreateDIBSection(screenDc_, &bitmapInfo, DIB_RGB_COLORS,
                            &bits_, nullptr, 0);
    if (!dib_ || !bits_) {
        Shutdown();
        return false;
    }

    previousBitmap_ = SelectObject(memoryDc_, dib_);
    if (!previousBitmap_ || previousBitmap_ == HGDI_ERROR) {
        previousBitmap_ = nullptr;
        Shutdown();
        return false;
    }

    monitorBounds_ = info.rcMonitor;
    width_ = static_cast<UINT>(monitorWidth);
    height_ = static_cast<UINT>(monitorHeight);
    return true;
}

bool ScreenCapture::TryCapture(std::vector<std::uint8_t>& pixels,
                               UINT& width,
                               UINT& height,
                               UINT& stride) noexcept {
    if (!IsInitialized()) return false;

    // Do not use CAPTUREBLT: layered windows such as Winterfall stay out of the
    // detector image, while normal Windows screenshot tools can still capture them.
    if (!BitBlt(memoryDc_, 0, 0, static_cast<int>(width_), static_cast<int>(height_),
                screenDc_, monitorBounds_.left, monitorBounds_.top,
                SRCCOPY)) {
        return false;
    }
    GdiFlush();

    const std::uint64_t rowBytes64 = static_cast<std::uint64_t>(width_) * 4u;
    const std::uint64_t totalBytes64 = rowBytes64 * height_;
    if (rowBytes64 > std::numeric_limits<UINT>::max() ||
        totalBytes64 > std::numeric_limits<std::size_t>::max()) return false;

    try {
        pixels.resize(static_cast<std::size_t>(totalBytes64));
        std::memcpy(pixels.data(), bits_, static_cast<std::size_t>(totalBytes64));
    } catch (...) {
        pixels.clear();
        return false;
    }

    width = width_;
    height = height_;
    stride = static_cast<UINT>(rowBytes64);
    return true;
}

void ScreenCapture::Shutdown() noexcept {
    if (memoryDc_ && previousBitmap_) {
        SelectObject(memoryDc_, previousBitmap_);
    }
    previousBitmap_ = nullptr;

    if (dib_) DeleteObject(dib_);
    dib_ = nullptr;
    bits_ = nullptr;

    if (memoryDc_) DeleteDC(memoryDc_);
    memoryDc_ = nullptr;

    if (screenDc_) ReleaseDC(nullptr, screenDc_);
    screenDc_ = nullptr;

    width_ = 0;
    height_ = 0;
    monitorBounds_ = RECT{};
}
