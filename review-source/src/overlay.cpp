#include "overlay.h"
#include "diagnostics.h"

#include <algorithm>
#include <array>

#include <d2d1helper.h>
#include <dwmapi.h>

namespace {
constexpr wchar_t kWindowClassName[] = L"Winterfall.TransparentOverlay";

RECT GetVirtualScreenRect() noexcept {
    RECT rect{};
    rect.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    rect.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    rect.right = rect.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    rect.bottom = rect.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);

    if (rect.right <= rect.left || rect.bottom <= rect.top) {
        rect.left = 0;
        rect.top = 0;
        rect.right = std::max(1, GetSystemMetrics(SM_CXSCREEN));
        rect.bottom = std::max(1, GetSystemMetrics(SM_CYSCREEN));
    }

    // Keep the render target within the D3D11 maximum texture dimensions.
    if (rect.right - rect.left > 16384 || rect.bottom - rect.top > 16384) {
        rect.right = rect.left + std::min<LONG>(16384, rect.right - rect.left);
        rect.bottom = rect.top + std::min<LONG>(16384, rect.bottom - rect.top);
    }
    return rect;
}
} // namespace

OverlayWindow::~OverlayWindow() {
    Shutdown();
}

bool OverlayWindow::Initialize(HINSTANCE instance) {
    instance_ = instance;
    screenBounds_ = GetVirtualScreenRect();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &OverlayWindow::StaticWindowProc;
    wc.hInstance = instance_;
    wc.lpszClassName = kWindowClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    classAtom_ = RegisterClassExW(&wc);
    if (classAtom_ == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    // No activation + transparent hit testing: mouse and keyboard remain with the game/app.
    const DWORD exStyle = WS_EX_NOREDIRECTIONBITMAP |
                          WS_EX_LAYERED |
                          WS_EX_TRANSPARENT |
                          WS_EX_TOPMOST |
                          WS_EX_TOOLWINDOW |
                          WS_EX_NOACTIVATE;

    hwnd_ = CreateWindowExW(
        exStyle,
        kWindowClassName,
        L"Winterfall Overlay",
        WS_POPUP,
        screenBounds_.left,
        screenBounds_.top,
        screenBounds_.right - screenBounds_.left,
        screenBounds_.bottom - screenBounds_.top,
        nullptr,
        nullptr,
        instance_,
        this);

    if (!hwnd_) {
        Shutdown();
        return false;
    }

    // A layered window must have its layered attributes initialized before it is shown.
    // Alpha 255 keeps the window fully eligible for composition; per-pixel transparency
    // comes from the premultiplied-alpha DirectComposition swap chain.
    if (!SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA)) {
        Shutdown();
        return false;
    }

    // Leave display affinity unrestricted so Windows capture tools can include the snow.
    // The internal GDI capture deliberately omits CAPTUREBLT to avoid feeding this layered
    // overlay back into the HUD detector.

    const BOOL disableTransitions = TRUE;
    DwmSetWindowAttribute(hwnd_, DWMWA_TRANSITIONS_FORCEDISABLED,
                          &disableTransitions, sizeof(disableTransitions));

    D2D1_FACTORY_OPTIONS options{};
    options.debugLevel = D2D1_DEBUG_LEVEL_NONE;
    HRESULT hr = D2D1CreateFactory(
        D2D1_FACTORY_TYPE_SINGLE_THREADED,
        __uuidof(ID2D1Factory1),
        &options,
        reinterpret_cast<void**>(d2dFactory_.ReleaseAndGetAddressOf()));
    if (FAILED(hr) || !CreateDeviceResources()) {
        Shutdown();
        return false;
    }

    ShowWindow(hwnd_, SW_SHOWNOACTIVATE);
    visible_ = true;
    topmost_ = true;
    return true;
}

void OverlayWindow::Shutdown() noexcept {
    ReleaseDeviceResources();
    d2dFactory_.Reset();

    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    visible_ = false;
    if (classAtom_ != 0 && instance_) {
        UnregisterClassW(kWindowClassName, instance_);
        classAtom_ = 0;
    }
}

bool OverlayWindow::CreateDeviceResources() noexcept {
    ReleaseDeviceResources();

    constexpr std::array<D3D_FEATURE_LEVEL, 3> levels{
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0
    };

    D3D_FEATURE_LEVEL createdLevel{};
    const UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

    HRESULT hr = D3D11CreateDevice(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        flags,
        levels.data(),
        static_cast<UINT>(levels.size()),
        D3D11_SDK_VERSION,
        d3dDevice_.ReleaseAndGetAddressOf(),
        &createdLevel,
        d3dContext_.ReleaseAndGetAddressOf());

    if (FAILED(hr)) {
        hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_WARP,
            nullptr,
            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            levels.data(),
            static_cast<UINT>(levels.size()),
            D3D11_SDK_VERSION,
            d3dDevice_.ReleaseAndGetAddressOf(),
            &createdLevel,
            d3dContext_.ReleaseAndGetAddressOf());
    }
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }

    if (FAILED(d3dDevice_.As(&dxgiDevice_))) {
        ReleaseDeviceResources();
        return false;
    }

    dxgiDevice_->SetMaximumFrameLatency(1);

    hr = d2dFactory_->CreateDevice(dxgiDevice_.Get(), d2dDevice_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }
    hr = d2dDevice_->CreateDeviceContext(
        D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
        d2dContext_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }

    d2dContext_->SetDpi(96.0f, 96.0f);
    d2dContext_->SetUnitMode(D2D1_UNIT_MODE_PIXELS);
    d2dContext_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    if (FAILED(dxgiDevice_->GetAdapter(adapter.ReleaseAndGetAddressOf()))) {
        ReleaseDeviceResources();
        return false;
    }
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgiFactory;
    hr = adapter->GetParent(
        __uuidof(IDXGIFactory2),
        reinterpret_cast<void**>(dxgiFactory.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(screenBounds_.right - screenBounds_.left);
    desc.Height = static_cast<UINT>(screenBounds_.bottom - screenBounds_.top);
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
    desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

    hr = dxgiFactory->CreateSwapChainForComposition(
        d3dDevice_.Get(), &desc, nullptr, swapChain_.ReleaseAndGetAddressOf());
    if (FAILED(hr) || !CreateTargetBitmap()) {
        ReleaseDeviceResources();
        return false;
    }

    hr = DCompositionCreateDevice(
        dxgiDevice_.Get(),
        __uuidof(IDCompositionDevice),
        reinterpret_cast<void**>(compositionDevice_.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }
    hr = compositionDevice_->CreateTargetForHwnd(
        hwnd_, TRUE, compositionTarget_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }
    hr = compositionDevice_->CreateVisual(compositionVisual_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }
    hr = compositionVisual_->SetContent(swapChain_.Get());
    if (SUCCEEDED(hr)) hr = compositionTarget_->SetRoot(compositionVisual_.Get());
    if (SUCCEEDED(hr)) hr = compositionDevice_->Commit();
    if (FAILED(hr)) {
        ReleaseDeviceResources();
        return false;
    }
    ++deviceGeneration_;
    return true;
}

bool OverlayWindow::CreateTargetBitmap() noexcept {
    if (!swapChain_ || !d2dContext_) return false;

    Microsoft::WRL::ComPtr<IDXGISurface> surface;
    HRESULT hr = swapChain_->GetBuffer(
        0, __uuidof(IDXGISurface), reinterpret_cast<void**>(surface.ReleaseAndGetAddressOf()));
    if (FAILED(hr)) return false;

    D2D1_BITMAP_PROPERTIES1 props{};
    props.pixelFormat = D2D1::PixelFormat(
        DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    props.dpiX = 96.0f;
    props.dpiY = 96.0f;
    props.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

    hr = d2dContext_->CreateBitmapFromDxgiSurface(
        surface.Get(), &props, targetBitmap_.ReleaseAndGetAddressOf());
    if (FAILED(hr)) return false;
    d2dContext_->SetTarget(targetBitmap_.Get());
    return true;
}

void OverlayWindow::ReleaseDeviceResources() noexcept {
    if (d2dContext_) d2dContext_->SetTarget(nullptr);
    if (compositionTarget_) compositionTarget_->SetRoot(nullptr);
    if (compositionVisual_) compositionVisual_->SetContent(nullptr);

    compositionVisual_.Reset();
    compositionTarget_.Reset();
    compositionDevice_.Reset();
    targetBitmap_.Reset();
    d2dContext_.Reset();
    d2dDevice_.Reset();
    swapChain_.Reset();
    dxgiDevice_.Reset();
    d3dContext_.Reset();
    d3dDevice_.Reset();
}

bool OverlayWindow::BeginFrame() noexcept {
    if (recovery_.IsLost() || !d2dContext_) return false;
    d2dContext_->BeginDraw();
    d2dContext_->SetTransform(D2D1::Matrix3x2F::Identity());
    d2dContext_->Clear(D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f));
    return true;
}

bool OverlayWindow::EndFrame() noexcept {
    if (!d2dContext_ || !swapChain_) return false;
    const wchar_t* operation = L"Direct2D EndDraw";
    HRESULT hr = d2dContext_->EndDraw();
    if (SUCCEEDED(hr)) {
        operation = L"DXGI Present";
        hr = swapChain_->Present(1, 0);
    }
    if (SUCCEEDED(hr)) return true;

    const HRESULT removedReason = d3dDevice_ ? d3dDevice_->GetDeviceRemovedReason() : S_OK;
    if (hr == D2DERR_RECREATE_TARGET || hr == DXGI_ERROR_DEVICE_REMOVED ||
        hr == DXGI_ERROR_DEVICE_RESET || hr == DXGI_ERROR_DEVICE_HUNG ||
        FAILED(removedReason)) {
        WinterfallLogHresult(operation, hr);
        if (FAILED(removedReason)) WinterfallLogHresult(L"D3D11 device removed reason", removedReason);
        MarkDeviceLost();
    }
    return false;
}

void OverlayWindow::MarkDeviceLost() noexcept {
    if (!recovery_.IsLost()) WinterfallLog(L"Graphics device lost, recovery started");
    recovery_.MarkLost();
}

bool OverlayWindow::TryRecoverDevice() noexcept {
    if (!recovery_.IsLost()) return true;
    if (!recovery_.BeginAttempt(DeviceRecovery::Clock::now())) return false;
    if (!CreateDeviceResources()) {
        // Log only the first failure so a long outage does not flood the log.
        if (recovery_.Attempts() == 1) {
            WinterfallLog(L"Graphics recovery failed, retrying in the background");
        }
        return false;
    }
    recovery_.Succeeded();
    WinterfallLog(L"Graphics resources recreated");
    return true;
}

bool OverlayWindow::RefreshVirtualScreen() noexcept {
    const RECT updated = GetVirtualScreenRect();
    const bool changed = updated.left != screenBounds_.left ||
                         updated.top != screenBounds_.top ||
                         updated.right != screenBounds_.right ||
                         updated.bottom != screenBounds_.bottom;
    if (!changed) return false;

    screenBounds_ = updated;
    SetWindowPos(
        hwnd_, topmost_ ? HWND_TOPMOST : HWND_BOTTOM,
        screenBounds_.left,
        screenBounds_.top,
        screenBounds_.right - screenBounds_.left,
        screenBounds_.bottom - screenBounds_.top,
        SWP_NOACTIVATE | SWP_NOOWNERZORDER);

    // A lost device is rebuilt by TryRecoverDevice with the new bounds.
    if (recovery_.IsLost()) return true;
    if (!swapChain_ || !d2dContext_) {
        MarkDeviceLost();
        return true;
    }

    d2dContext_->SetTarget(nullptr);
    targetBitmap_.Reset();
    HRESULT hr = swapChain_->ResizeBuffers(
        2,
        static_cast<UINT>(screenBounds_.right - screenBounds_.left),
        static_cast<UINT>(screenBounds_.bottom - screenBounds_.top),
        DXGI_FORMAT_B8G8R8A8_UNORM,
        0);
    if (FAILED(hr) || !CreateTargetBitmap()) MarkDeviceLost();
    return true;
}


void OverlayWindow::EnsureTopmost() noexcept {
    SetTopmost(true);
}

void OverlayWindow::SetTopmost(bool enabled) noexcept {
    if (!hwnd_) return;
    topmost_ = enabled;
    SetWindowPos(hwnd_, enabled ? HWND_TOPMOST : HWND_BOTTOM, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

void OverlayWindow::SetBelowWindow(HWND foregroundWindow) noexcept {
    if (!hwnd_ || !foregroundWindow || foregroundWindow == hwnd_) return;
    topmost_ = false;
    SetWindowPos(hwnd_, HWND_NOTOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    SetWindowPos(hwnd_, foregroundWindow, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
}

void OverlayWindow::SetVisible(bool visible) noexcept {
    if (!hwnd_ || visible_ == visible) return;
    visible_ = visible;
    ShowWindow(hwnd_, visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (visible && topmost_) {
        SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
    }
}

LRESULT CALLBACK OverlayWindow::StaticWindowProc(
    HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) noexcept {
    OverlayWindow* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<OverlayWindow*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<OverlayWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->WindowProc(message, wParam, lParam)
                : DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT OverlayWindow::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) noexcept {
    switch (message) {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        case WM_CLOSE:
            DestroyWindow(hwnd_);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
}
