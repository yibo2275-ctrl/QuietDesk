#define UNICODE
#define _UNICODE
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <shlobj.h>
#include <tlhelp32.h>
#include <uiautomation.h>
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <initializer_list>
#include "desktop.h"
#include "panel.h"
#include "topbar.h"

constexpr auto windowClass = L"Qijing.Desktop.9E4345FC";
constexpr UINT Tray = WM_APP + 1, Open = WM_APP + 2;
UINT taskbarCreated;
NOTIFYICONDATAW tray{};

bool trayOK, closing;
int attempts;
constexpr UINT_PTR Retry = 1;

void openPanel(HWND w) {
    bool wasHidden = !IsWindowVisible(w);
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
    if (wasHidden) anim.triggerOpen(w);
}

void reconcile(HWND w, bool reset) {
    if (closing) return;
    KillTimer(w,Retry);
    if (reset) attempts = 0;
    if (!trayOK)
        trayOK = Shell_NotifyIconW(NIM_ADD,&tray) || Shell_NotifyIconW(NIM_MODIFY,&tray);
    HWND oldTop = topbar::window;
    desktop::apply();
    topbar::update();
    // Shell can change visibility again as it rearranges the work area.
    bool verifyLayout = oldTop != topbar::window && (desktop::taskbar || desktop::icons);
    constexpr UINT delays[] = {250,750,2000};
    bool missing = !trayOK || !desktop::barOK || !desktop::iconsOK || topFailed ||
                   ((desktop::taskbar || desktop::icons) && !desktop::watch);
    retrying = (missing || verifyLayout) && attempts < 3 &&
               SetTimer(w,Retry,delays[attempts++],nullptr);
    if (missing && !retrying && (!desktop::barOK || !desktop::iconsOK || topFailed))
        openPanel(w);
    anim.start(w);
    InvalidateRect(w,nullptr,FALSE);
}

void action(HWND w, int id) {
    bool bar = desktop::taskbar, icons = desktop::icons;
    switch (id) {
    case Bar: bar = !bar; break;
    case ShowBar: bar = false; break;
    case Top: useTop = !useTop; break;
    case SizeDown: topbar::adjustScale(-10); return;
    case SizeUp: topbar::adjustScale(10); return;
    case Icons: icons = !icons; break;
    case Clean: bar = icons = !(bar && icons); break;
    case Restore: bar = icons = false; break;
    case Panel: case Collapse:
        if (IsWindowVisible(w)) {
            if (bar && !keys[Panel] && !keys[Bar] && !keys[Clean] && !topbar::window)
                MessageBoxW(w,L"快捷键已被占用。再次运行 Qijing.exe 可以找回面板。",L"栖景",MB_OK);
            anim.stop(w);
            anim.snapToState();
            ShowWindow(w, SW_HIDE);
        }
        else openPanel(w);
        return;
    case Quit: SendMessageW(w, WM_CLOSE, 0, 0); return;
    default: return;
    }
    bool oldBar = desktop::taskbar;
    bool oldClean = desktop::taskbar && desktop::icons;
    desktop::taskbar = bar;
    desktop::icons = icons;
    reconcile(w,true);
    bool newClean = desktop::taskbar && desktop::icons;
    if (topbar::window) {
        if (oldClean != newClean)
            topbar::showToast(newClean ? L"已进入净屏" : L"已退出净屏");
        else if (oldBar != desktop::taskbar)
            topbar::showToast(desktop::taskbar ? L"任务栏已隐藏" : L"任务栏已恢复");
    }
}

void menu(HWND w) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, Panel, IsWindowVisible(w) ? L"收起面板" : L"打开栖景");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, desktop::taskbar ? MF_CHECKED : 0, Bar, L"隐藏任务栏");
    AppendMenuW(m, desktop::icons ? MF_CHECKED : 0, Icons, L"隐藏桌面图标");
    AppendMenuW(m, useTop ? MF_CHECKED : 0, Top, L"常驻灵动岛");
    AppendMenuW(m, MF_STRING, Clean, desktop::icons && desktop::taskbar ? L"退出净屏" : L"一键净屏");
    AppendMenuW(m, MF_STRING, Restore, L"全部恢复");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, Quit, L"恢复并退出");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(w);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x,p.y,0,w,nullptr);
    DestroyMenu(m);
    PostMessageW(w, WM_NULL, 0, 0);
    if (id) action(w, id);
}

LRESULT CALLBACK windowProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == taskbarCreated && taskbarCreated && tray.hWnd) {
        trayOK = false;
        topbar::close();
        reconcile(w,true);
        return 0;
    }
    switch (msg) {
    case WM_DISPLAYCHANGE:
        desktop::workExpanded = false;
        topbar::close();
        reconcile(w,true);
        return 0;
    case WM_SETTINGCHANGE:
        if (wp == SPI_SETWORKAREA && desktop::ownBar) {
            desktop::syncWorkArea(FindWindowW(L"Shell_TrayWnd", nullptr), true);
            return 0;
        }
        if (wp!=SPI_SETHIGHCONTRAST) break;
        [[fallthrough]];
    case WM_DWMCOMPOSITIONCHANGED:
    case WM_THEMECHANGED:
        panelGlass = glass(w, true);
        if (topbar::window) topbar::render();
        InvalidateRect(w,nullptr,FALSE);
        return 0;
    case WM_TIMER:
        if (wp==Retry && retrying) reconcile(w,false);
        if (wp==AnimTimer && anim.step(w)) InvalidateRect(w,nullptr,FALSE);
        return 0;
    case desktop::Refresh: reconcile(w,false); return 0;
    case Open: openPanel(w); return 0;
    case Tray:
        if (lp == WM_LBUTTONUP) openPanel(w);
        if (lp == WM_RBUTTONUP) menu(w);
        return 0;
    case WM_HOTKEY: action(w, static_cast<int>(wp)); return 0;
    case WM_PAINT: paint(w,panelGlass,drawPanel); return 0;
    case WM_MOUSEMOVE: {
        int id = hit(lp);
        if (hover != id) {
            hover = id;
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, w, 0};
            TrackMouseEvent(&tracking);
            anim.start(w);
            InvalidateRect(w, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = 0;
        anim.start(w);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        focus = 0;
        pressed = hit(lp);
        if (pressed) {
            SetCapture(w);
            anim.triggerRipple(w, pressed, lp);
        } else {
            SendMessageW(w, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        }
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        int id = pressed;
        ReleaseCapture();
        pressed = 0;
        anim.start(w);
        if (id && hit(lp) == id) action(w, id);
        return 0;
    }
    case WM_CAPTURECHANGED:
        pressed = 0;
        anim.start(w);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_KEYDOWN:
        if (lp & (1L << 30)) return 0;
        if (wp == VK_ESCAPE) action(w, Collapse);
        if (wp == VK_TAB) {
            if (GetKeyState(VK_SHIFT) < 0) focus = focus <= 1 ? Quit : focus-1;
            else focus = focus % Quit + 1;
            InvalidateRect(w, nullptr, FALSE);
        }
        if (wp == VK_SPACE || wp == VK_RETURN) action(w, focus);
        return 0;
    case WM_ENDSESSION:
        if (wp) { closing=true; topbar::close(); desktop::restore(); }
        return 0;
    case WM_CLOSE:
        closing = true;
        KillTimer(w,Retry);
        anim.stop(w);
        topbar::close();
        if (!desktop::restore() && MessageBoxW(w,L"未能完全恢复桌面。是否重试？取消后可重新运行栖景恢复。",
                L"栖景",MB_RETRYCANCEL | MB_ICONWARNING)==IDRETRY) {
            closing = false;
            openPanel(w);
            reconcile(w,true);
            return 0;
        }
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        Shell_NotifyIconW(NIM_DELETE, &tray);
        for (int i = Bar; i <= Panel; ++i) if (keys[i]) UnregisterHotKey(w, i);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    HANDLE single = CreateMutexW(nullptr, FALSE, L"Local\\Qijing.Desktop.9E4345FC");
    if (!single) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(windowClass, nullptr);
        if (existing) {
            DWORD pid = desktop::process(existing);
            AllowSetForegroundWindow(pid);
            PostMessageW(existing, Open, 0, 0);
        }
        return 0;
    }
    SetProcessDPIAware();
    HRESULT comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HDC screen = GetDC(nullptr);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    dpi = min(dpi, max(96, MulDiv(area.bottom-area.top-16,96,height)));
    body = font(15, FW_NORMAL);
    hintFont = font(13, FW_NORMAL);
    bold = font(16, FW_BOLD);
    title = font(24, FW_BOLD);
    logo = LoadIconW(instance, MAKEINTRESOURCEW(1));
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = logo;
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) return 1;
    wc.style = CS_DBLCLKS;
    wc.lpszClassName = topbar::cls;
    wc.lpfnWndProc = topbar::proc;
    if (!RegisterClassW(&wc)) return 1;
    wc.style = 0;
    wc.lpszClassName = topbar::trayCls;
    wc.lpfnWndProc = topbar::trayProc;
    if (!RegisterClassW(&wc)) return 1;
    HWND w = CreateWindowExW(WS_EX_APPWINDOW, windowClass, L"栖景 · 桌面助手", WS_POPUP,
        (area.left+area.right-px(width))/2, (area.top+area.bottom-px(height))/2,
        px(width), px(height), nullptr, nullptr, instance, nullptr);
    if (!w) return 1;
    desktop::panel = w;
    bool nativeCorners = applyCorners(w, true);
    panelGlass = glass(w, true);
    if (!nativeCorners) {
        HRGN shape = CreateRoundRectRgn(0,0,px(width)+1,px(height)+1,px(40),px(40));
        if (shape && !SetWindowRgn(w,shape,FALSE)) DeleteObject(shape);
    }
    for (int i = Bar; i <= Panel; ++i)
        keys[i] = RegisterHotKey(w, i, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F8 + i - Bar) != 0;
    tray.cbSize = sizeof(tray);
    tray.hWnd = w;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = Tray;
    tray.hIcon = logo;
    lstrcpyW(tray.szTip, L"栖景 · 桌面助手");
    reconcile(w,true);
    anim.snapToState();
    openPanel(w);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(body);
    DeleteObject(hintFont);
    DeleteObject(bold);
    DeleteObject(title);
    if (SUCCEEDED(comInit)) CoUninitialize();
    CloseHandle(single);
    return 0;
}
