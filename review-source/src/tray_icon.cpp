#include "tray_icon.h"

#include <shellapi.h>

#include <algorithm>
#include <string>

namespace {
constexpr wchar_t kTrayHostClass[] = L"Winterfall.TrayHostWindow";
constexpr UINT kTrayId = 1;
constexpr UINT kMenuPause = 1001;
constexpr UINT kMenuToggleOverlay = 1002;
constexpr UINT kMenuExit = 1003;
constexpr UINT kMenuStatusSurfaces = 1004;
constexpr UINT kMenuStatusFps = 1005;
constexpr UINT kMenuStatusCollisions = 1006;

std::wstring MakeTooltip(bool paused, bool overlayVisible, std::size_t detectedEdges, int fps) {
    std::wstring text = L"Winterfall — ";
    text += paused ? L"Пауза" : L"Активний";
    text += overlayVisible ? L" | Сніг: увімкнено" : L" | Сніг: приховано";
    text += L" | UI: ";
    text += std::to_wstring(detectedEdges);
    text += L" | FPS: ";
    text += std::to_wstring(std::max(0, fps));
    if (text.size() >= 128) text.resize(127);
    return text;
}
} // namespace

TrayIcon::~TrayIcon() {
    Remove();
}

bool TrayIcon::Initialize(HINSTANCE instance, HWND actionTarget) noexcept {
    Remove();
    if (!actionTarget || !IsWindow(actionTarget)) return false;

    instance_ = instance;
    actionTarget_ = actionTarget;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &TrayIcon::StaticWindowProc;
    wc.hInstance = instance_;
    wc.lpszClassName = kTrayHostClass;
    RegisterClassExW(&wc);

    host_ = CreateWindowExW(
        WS_EX_TOOLWINDOW,
        kTrayHostClass,
        L"Winterfall Tray Host",
        WS_POPUP,
        -32000, -32000, 1, 1,
        nullptr, nullptr, instance_, this);
    if (!host_) {
        UnregisterClassW(kTrayHostClass, instance_);
        actionTarget_ = nullptr;
        return false;
    }
    ShowWindow(host_, SW_HIDE);

    icon_ = LoadIconW(instance_, MAKEINTRESOURCEW(101));
    if (!icon_) icon_ = LoadIconW(nullptr, IDI_APPLICATION);
    if (!icon_) {
        Remove();
        return false;
    }

    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = host_;
    data.uID = kTrayId;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = CallbackMessage;
    data.hIcon = icon_;
    const auto tooltip = MakeTooltip(paused_, overlayVisible_, detectedEdges_, fps_);
    wcscpy_s(data.szTip, tooltip.c_str());

    if (!Shell_NotifyIconW(NIM_ADD, &data)) {
        Remove();
        return false;
    }
    added_ = true;

    data.uVersion = NOTIFYICON_VERSION_4;
    if (!Shell_NotifyIconW(NIM_SETVERSION, &data)) {
        // Older shells still work through the legacy callback format.
        data.uVersion = NOTIFYICON_VERSION;
        Shell_NotifyIconW(NIM_SETVERSION, &data);
    }
    return true;
}

void TrayIcon::UpdateStatus(bool paused, bool overlayVisible, std::size_t detectedEdges,
                            int fps, std::uint64_t collisions) noexcept {
    paused_ = paused;
    overlayVisible_ = overlayVisible;
    detectedEdges_ = detectedEdges;
    fps_ = std::max(0, fps);
    collisions_ = collisions;
    if (!added_ || !host_) return;

    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = host_;
    data.uID = kTrayId;
    data.uFlags = NIF_TIP;
    const auto tooltip = MakeTooltip(paused_, overlayVisible_, detectedEdges_, fps_);
    wcscpy_s(data.szTip, tooltip.c_str());
    Shell_NotifyIconW(NIM_MODIFY, &data);
}

LRESULT CALLBACK TrayIcon::StaticWindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) noexcept {
    TrayIcon* self = nullptr;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<TrayIcon*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->host_ = hwnd;
    } else {
        self = reinterpret_cast<TrayIcon*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->WindowProc(message, wParam, lParam)
                : DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT TrayIcon::WindowProc(UINT message, WPARAM wParam, LPARAM lParam) noexcept {
    if (message == CallbackMessage) {
        const UINT packed = static_cast<UINT>(lParam);
        // NOTIFYICON_VERSION_4 packs the callback event in LOWORD and icon ID in HIWORD.
        if (HIWORD(packed) == kTrayId) {
            HandleNotification(LOWORD(packed), HIWORD(packed));
        } else {
            // Compatibility with pre-v4 shells.
            HandleNotification(packed, kTrayId);
        }
        return 0;
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongPtrW(host_, GWLP_USERDATA, 0);
    }
    return DefWindowProcW(host_, message, wParam, lParam);
}

void TrayIcon::HandleNotification(UINT event, UINT iconId) noexcept {
    if (iconId != kTrayId) return;
    TrayAction action = TrayAction::None;
    if (event == WM_CONTEXTMENU || event == WM_RBUTTONUP) {
        action = ShowMenu();
    } else if (event == NIN_SELECT || event == NIN_KEYSELECT || event == WM_LBUTTONUP) {
        action = TrayAction::TogglePause;
    }
    if (action != TrayAction::None && actionTarget_ && IsWindow(actionTarget_)) {
        PostMessageW(actionTarget_, ActionMessage, static_cast<WPARAM>(action), 0);
    }
}

TrayAction TrayIcon::ShowMenu() noexcept {
    if (!host_) return TrayAction::None;
    HMENU menu = CreatePopupMenu();
    if (!menu) return TrayAction::None;

    AppendMenuW(menu, MF_STRING, kMenuPause, paused_ ? L"Продовжити" : L"Пауза");
    AppendMenuW(menu, MF_STRING, kMenuToggleOverlay,
                overlayVisible_ ? L"Приховати сніг" : L"Показати сніг");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    const auto surfaceText = L"Виявлено меж UI: " + std::to_wstring(detectedEdges_);
    const auto fpsText = L"Швидкість: " + std::to_wstring(fps_) + L" FPS";
    const auto collisionText = L"Зіткнень сніжинок: " + std::to_wstring(collisions_);
    AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuStatusSurfaces, surfaceText.c_str());
    AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuStatusFps, fpsText.c_str());
    AppendMenuW(menu, MF_STRING | MF_GRAYED, kMenuStatusCollisions, collisionText.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuExit, L"Вийти з Winterfall");

    POINT cursor{};
    GetCursorPos(&cursor);
    SetWindowPos(host_, HWND_TOP, cursor.x, cursor.y, 1, 1,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
    ShowWindow(host_, SW_SHOW);
    SetForegroundWindow(host_);
    const UINT selected = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
        cursor.x, cursor.y, 0, host_, nullptr);
    PostMessageW(host_, WM_NULL, 0, 0);
    ShowWindow(host_, SW_HIDE);
    NOTIFYICONDATAW focusData{};
    focusData.cbSize = sizeof(focusData);
    focusData.hWnd = host_;
    focusData.uID = kTrayId;
    Shell_NotifyIconW(NIM_SETFOCUS, &focusData);
    DestroyMenu(menu);

    if (selected == kMenuPause) return TrayAction::TogglePause;
    if (selected == kMenuToggleOverlay) return TrayAction::ToggleOverlay;
    if (selected == kMenuExit) return TrayAction::Exit;
    return TrayAction::None;
}

void TrayIcon::Remove() noexcept {
    if (added_ && host_) {
        NOTIFYICONDATAW data{};
        data.cbSize = sizeof(data);
        data.hWnd = host_;
        data.uID = kTrayId;
        Shell_NotifyIconW(NIM_DELETE, &data);
    }
    added_ = false;
    if (host_) {
        DestroyWindow(host_);
        host_ = nullptr;
    }
    if (instance_) UnregisterClassW(kTrayHostClass, instance_);
    instance_ = nullptr;
    actionTarget_ = nullptr;
    icon_ = nullptr;
}
