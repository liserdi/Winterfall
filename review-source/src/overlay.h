#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "device_recovery.h"

#include <windows.h>
#include <cstdint>
#include <d2d1_1.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

class OverlayWindow final {
public:
    OverlayWindow() = default;
    ~OverlayWindow();

    OverlayWindow(const OverlayWindow&) = delete;
    OverlayWindow& operator=(const OverlayWindow&) = delete;

    bool Initialize(HINSTANCE instance);
    void Shutdown() noexcept;

    bool BeginFrame() noexcept;
    bool EndFrame() noexcept;
    bool RefreshVirtualScreen() noexcept;
    bool IsDeviceLost() const noexcept { return recovery_.IsLost(); }
    void MarkDeviceLost() noexcept;
    // Recreates a lost device when a retry is due. True when the device is usable.
    bool TryRecoverDevice() noexcept;
    void EnsureTopmost() noexcept;
    void SetTopmost(bool enabled) noexcept;
    void SetBelowWindow(HWND foregroundWindow) noexcept;
    void SetVisible(bool visible) noexcept;
    bool IsVisible() const noexcept { return visible_; }

    ID2D1DeviceContext* Context() const noexcept { return d2dContext_.Get(); }
    HWND Hwnd() const noexcept { return hwnd_; }
    const RECT& ScreenBounds() const noexcept { return screenBounds_; }
    uint32_t DeviceGeneration() const noexcept { return deviceGeneration_; }

private:
    static LRESULT CALLBACK StaticWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) noexcept;
    LRESULT WindowProc(UINT message, WPARAM wParam, LPARAM lParam) noexcept;

    bool CreateDeviceResources() noexcept;
    bool CreateTargetBitmap() noexcept;
    void ReleaseDeviceResources() noexcept;

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    ATOM classAtom_ = 0;
    RECT screenBounds_{0, 0, 1, 1};
    uint32_t deviceGeneration_ = 0;
    DeviceRecovery recovery_;
    bool visible_ = false;
    bool topmost_ = true;

    Microsoft::WRL::ComPtr<ID2D1Factory1> d2dFactory_;
    Microsoft::WRL::ComPtr<ID3D11Device> d3dDevice_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3dContext_;
    Microsoft::WRL::ComPtr<IDXGIDevice1> dxgiDevice_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID2D1Device> d2dDevice_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2dContext_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> targetBitmap_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> compositionDevice_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> compositionTarget_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> compositionVisual_;
};
