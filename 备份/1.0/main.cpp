#define UNICODE
#define _UNICODE
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <initializer_list>
#include "desktop.h"
#include "panel.h"

constexpr auto windowClass = L"Qijing.Desktop.9E4345FC";
constexpr UINT Tray = WM_APP + 1, Open = WM_APP + 2;
UINT taskbarCreated;
NOTIFYICONDATAW tray{};

void openPanel(HWND w) {
    ShowWindow(w, SW_SHOW);
    SetForegroundWindow(w);
}

void action(HWND w, int id) {
    bool bar = desktop::taskbar, icons = desktop::icons;
    switch (id) {
    case Bar: bar = !bar; break;
    case Icons: icons = !icons; break;
    case Clean: bar = icons = !(bar && icons); break;
    case Restore: bar = icons = false; break;
    case Panel: case Collapse:
        if (IsWindowVisible(w)) ShowWindow(w, SW_HIDE);
        else openPanel(w);
        return;
    case Quit: DestroyWindow(w); return;
    default: return;
    }
    if (!desktop::set(bar, icons)) {
        openPanel(w);
        MessageBoxW(w, L"无法切换桌面显示。请确认 Windows 资源管理器正在运行，然后重试。",
                    L"栖景", MB_ICONWARNING);
    }
    InvalidateRect(w, nullptr, FALSE);
}

void menu(HWND w) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, Panel, IsWindowVisible(w) ? L"收起面板" : L"打开栖景");
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, desktop::taskbar ? MF_CHECKED : 0, Bar, L"隐藏任务栏");
    AppendMenuW(m, desktop::icons ? MF_CHECKED : 0, Icons, L"隐藏桌面图标");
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
    if (msg == taskbarCreated) {
        // Explorer may still be rebuilding its windows after a restart.
        SetTimer(w, 1, 850, nullptr);
        return 0;
    }
    switch (msg) {
    case WM_TIMER:
        KillTimer(w, 1);
        Shell_NotifyIconW(NIM_ADD, &tray);
        desktop::set(desktop::taskbar, desktop::icons);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case Open: openPanel(w); return 0;
    case Tray:
        if (lp == WM_LBUTTONUP) openPanel(w);
        if (lp == WM_RBUTTONUP) menu(w);
        return 0;
    case WM_HOTKEY: action(w, static_cast<int>(wp)); return 0;
    case WM_PAINT: paint(w); return 0;
    case WM_MOUSEMOVE: {
        int id = hit(lp);
        if (hover != id) {
            hover = id;
            TRACKMOUSEEVENT tracking{sizeof(tracking), TME_LEAVE, w, 0};
            TrackMouseEvent(&tracking);
            InvalidateRect(w, nullptr, FALSE);
        }
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        hover = 0;
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONDOWN:
        focus = 0;
        pressed = hit(lp);
        if (pressed) SetCapture(w);
        else SendMessageW(w, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        InvalidateRect(w, nullptr, FALSE);
        return 0;
    case WM_LBUTTONUP: {
        int id = pressed;
        ReleaseCapture();
        if (id && hit(lp) == id) action(w, id);
        return 0;
    }
    case WM_CAPTURECHANGED:
        pressed = 0;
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
        if (wp) desktop::set(false, false);
        return 0;
    case WM_DESTROY:
        desktop::set(false, false);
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
    HDC screen = GetDC(nullptr);
    dpi = GetDeviceCaps(screen, LOGPIXELSX);
    ReleaseDC(nullptr, screen);
    body = font(15, FW_NORMAL);
    hintFont = font(13, FW_NORMAL);
    bold = font(16, FW_BOLD);
    title = font(24, FW_BOLD);
    logo = LoadIconW(instance, MAKEINTRESOURCEW(1));
    lake = LoadBitmapW(instance, MAKEINTRESOURCEW(2));
    taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = logo;
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) return 1;
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
    HWND w = CreateWindowExW(WS_EX_APPWINDOW, windowClass, L"栖景 · 桌面助手", WS_POPUP,
        (area.left+area.right-px(width))/2, (area.top+area.bottom-px(height))/2,
        px(width), px(height), nullptr, nullptr, instance, nullptr);
    if (!w) return 1;
    desktop::set(false, false);
    for (int i = Bar; i <= Panel; ++i)
        keys[i] = RegisterHotKey(w, i, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F8 + i - Bar) != 0;
    tray.cbSize = sizeof(tray);
    tray.hWnd = w;
    tray.uID = 1;
    tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    tray.uCallbackMessage = Tray;
    tray.hIcon = logo;
    lstrcpyW(tray.szTip, L"栖景 · 桌面助手");
    Shell_NotifyIconW(NIM_ADD, &tray);
    openPanel(w);
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    DeleteObject(lake);
    DeleteObject(body);
    DeleteObject(hintFont);
    DeleteObject(bold);
    DeleteObject(title);
    CloseHandle(single);
    return 0;
}
