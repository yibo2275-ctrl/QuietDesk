#pragma once

namespace desktop {
constexpr auto mark = L"Qijing.Hidden.9E4345FC";
bool taskbar, icons;
HWINEVENTHOOK watch;

DWORD process(HWND w) {
    DWORD id = 0;
    GetWindowThreadProcessId(w, &id);
    return id;
}

bool isClass(HWND w, LPCWSTR name) {
    WCHAR cls[64];
    return GetClassNameW(w, cls, 64) && !lstrcmpiW(cls, name);
}

HWND iconList() {
    HWND shell = GetShellWindow();
    if (!shell) return nullptr;
    HWND view = FindWindowExW(shell, nullptr, L"SHELLDLL_DefView", nullptr);
    // In some wallpaper modes Explorer moves its desktop view to a WorkerW.
    for (HWND w = nullptr; !view && (w = FindWindowExW(nullptr, w, L"WorkerW", nullptr)); ) {
        if (process(w) == process(shell))
            view = FindWindowExW(w, nullptr, L"SHELLDLL_DefView", nullptr);
    }
    return view ? FindWindowExW(view, nullptr, L"SysListView32", nullptr) : nullptr;
}

bool isBar(HWND w, HWND mainBar) {
    if (!mainBar) return false;
    if (w == mainBar) return true;
    if (isClass(w, L"Shell_SecondaryTrayWnd")) return process(w) == process(mainBar);
    // Windows 7 has a separate top-level Start orb on the taskbar thread.
    return isClass(w, L"Button") && GetWindowThreadProcessId(w, nullptr) ==
                                    GetWindowThreadProcessId(mainBar, nullptr);
}

// Window properties survive an app crash but disappear when Explorer destroys
// the window. A new instance can therefore undo only our own changes.
bool change(HWND w, bool hide) {
    bool marked = GetPropW(w, mark) != nullptr;
    if (!hide && !marked) return true;
    if (hide && !IsWindowVisible(w)) return true;
    if (hide && !marked && !SetPropW(w, mark, reinterpret_cast<HANDLE>(1))) return false;
    UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER |
                 (hide ? SWP_HIDEWINDOW : SWP_SHOWWINDOW);
    SetWindowPos(w, nullptr, 0, 0, 0, 0, flags);
    bool ok = !IsWindow(w) || ((GetWindowLongW(w, GWL_STYLE) & WS_VISIBLE) != 0) != hide;
    if ((!hide && ok) || (hide && !ok && !marked)) RemovePropW(w, mark);
    return ok;
}

struct Bars {
    HWND primary;
    bool hide;
    bool ok;
};

BOOL CALLBACK visit(HWND w, LPARAM param) {
    auto& bars = *reinterpret_cast<Bars*>(param);
    if (isBar(w, bars.primary) && !change(w, bars.hide)) bars.ok = false;
    return TRUE;
}

bool apply() {
    HWND primary = FindWindowW(L"Shell_TrayWnd", nullptr);
    Bars bars{primary, taskbar, primary != nullptr || !taskbar};
    EnumWindows(visit, reinterpret_cast<LPARAM>(&bars));
    HWND list = iconList();
    bool ok = list ? change(list, icons) : !icons;
    return bars.ok && ok;
}

void CALLBACK shown(HWINEVENTHOOK, DWORD, HWND w, LONG object, LONG child, DWORD, DWORD) {
    if (!w || object != OBJID_WINDOW || child != CHILDID_SELF || !IsWindowVisible(w)) return;
    if ((taskbar && isBar(w, FindWindowW(L"Shell_TrayWnd", nullptr))) ||
        (icons && isClass(w, L"SysListView32") && w == iconList()))
        change(w, true);
}

bool set(bool hideBar, bool hideIcons) {
    if (watch) UnhookWinEvent(watch);
    watch = nullptr;
    taskbar = hideBar;
    icons = hideIcons;
    // Start listening before the visibility change so an immediate re-show is queued.
    if (taskbar || icons) {
        DWORD pid = process(GetShellWindow());
        if (pid) watch = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr,
                                         shown, pid, 0, WINEVENT_OUTOFCONTEXT);
    }
    if (apply()) return true;
    if (watch) UnhookWinEvent(watch);
    watch = nullptr;
    taskbar = icons = false;
    apply();
    return false;
}
}
