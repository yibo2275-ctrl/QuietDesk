#pragma once

namespace desktop {
constexpr auto mark = L"Qijing.Hidden.9E4345FC";
constexpr auto workMark = L"Qijing.WorkArea.9E4345FC";
bool taskbar, icons;
bool barOK, iconsOK, ownBar;
bool workExpanded;
RECT savedWork{};
HWINEVENTHOOK watch;
DWORD watchedProcess;
HWND panel;
constexpr UINT Refresh = WM_APP + 3;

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
    if (!isClass(w, L"Button") || GetWindowThreadProcessId(w, nullptr) !=
                                  GetWindowThreadProcessId(mainBar, nullptr)) return false;
    RECT button, bar, overlap;
    return GetWindowRect(w, &button) && GetWindowRect(mainBar, &bar) &&
           IntersectRect(&overlap, &button, &bar);
}

// Window properties survive an app crash but disappear when Explorer destroys
// the window. A new instance can therefore undo only our own changes.
bool change(HWND w, bool hide) {
    bool marked = GetPropW(w, mark) != nullptr;
    if (!hide && !marked) return true;
    if (hide && !(GetWindowLongW(w, GWL_STYLE) & WS_VISIBLE)) return true;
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

// Only schedule reconciliation here. Explorer can emit events during SetWindowPos.
void CALLBACK shown(HWINEVENTHOOK, DWORD, HWND w, LONG object, LONG child, DWORD, DWORD) {
    if (!w || object != OBJID_WINDOW || child != CHILDID_SELF || !IsWindowVisible(w)) return;
    if ((taskbar && isBar(w, FindWindowW(L"Shell_TrayWnd", nullptr))) ||
        (icons && isClass(w, L"SysListView32") && w == iconList()))
        PostMessageW(panel, Refresh, 0, 0);
}

struct FitCtx {
    HMONITOR mon;
    RECT work;
    HWND primary;
};

BOOL CALLBACK fitZoomed(HWND w, LPARAM lp) {
    auto& ctx = *reinterpret_cast<FitCtx*>(lp);
    if (!IsWindowVisible(w) || !IsZoomed(w) || w == ctx.primary || w == panel) return TRUE;
    if (MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST) != ctx.mon) return TRUE;
    RECT wr{};
    if (!GetWindowRect(w, &wr)) return TRUE;
    // Preserve Win10/11 invisible maximized frame overhang (typically 7-8px on each edge).
    int padX = max(0, min(16, ctx.work.left - wr.left));
    int padY = max(0, min(16, ctx.work.top - wr.top));
    int nx = ctx.work.left - padX;
    int ny = ctx.work.top - padY;
    int nw = (ctx.work.right - ctx.work.left) + padX * 2;
    int nh = (ctx.work.bottom - ctx.work.top) + padY * 2;
    if (wr.left != nx || wr.top != ny || (wr.right - wr.left) != nw || (wr.bottom - wr.top) != nh) {
        SetWindowPos(w, nullptr, nx, ny, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS);
    }
    return TRUE;
}

// Reclaim primary taskbar space into the desktop work area when we hide Shell_TrayWnd,
// and restore it cleanly when showing the taskbar (or recovering after a crash).
void syncWorkArea(HWND primary, bool expand) {
    if (!primary || !isClass(primary, L"Shell_TrayWnd")) return;
    HMONITOR mon = MonitorFromWindow(primary, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) return;
    RECT bar{};
    if (!GetWindowRect(primary, &bar)) return;

    if (expand) {
        RECT expanded = mi.rcWork;
        // Expand only the edge occupied by the taskbar so other docked bars remain untouched.
        int bw = bar.right - bar.left, bh = bar.bottom - bar.top;
        if (bw >= bh) {
            if (bar.top >= (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2)
                expanded.bottom = mi.rcMonitor.bottom;
            else
                expanded.top = mi.rcMonitor.top;
        } else {
            if (bar.left >= (mi.rcMonitor.left + mi.rcMonitor.right) / 2)
                expanded.right = mi.rcMonitor.right;
            else
                expanded.left = mi.rcMonitor.left;
        }
        if (EqualRect(&expanded, &mi.rcWork)) return;
        if (!workExpanded) savedWork = mi.rcWork;
        // Pass fWinIni = 0 so Shell_TrayWnd does not immediately reset the work area back.
        if (SystemParametersInfoW(SPI_SETWORKAREA, 0, &expanded, 0)) {
            workExpanded = true;
            SetPropW(primary, workMark, reinterpret_cast<HANDLE>(1));
            FitCtx ctx{mon, expanded, primary};
            EnumWindows(fitZoomed, reinterpret_cast<LPARAM>(&ctx));
        }
    } else {
        bool marked = GetPropW(primary, workMark) != nullptr;
        if (!workExpanded && !marked) return;
        RECT restoreRect = savedWork;
        if (!workExpanded) {
            // Crash recovery: rebuild work area by subtracting taskbar edge from full monitor rect.
            restoreRect = mi.rcWork;
            int bw = bar.right - bar.left, bh = bar.bottom - bar.top;
            if (bw >= bh) {
                if (bar.top >= (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2)
                    restoreRect.bottom = min(restoreRect.bottom, bar.top);
                else
                    restoreRect.top = max(restoreRect.top, bar.bottom);
            } else {
                if (bar.left >= (mi.rcMonitor.left + mi.rcMonitor.right) / 2)
                    restoreRect.right = min(restoreRect.right, bar.left);
                else
                    restoreRect.left = max(restoreRect.left, bar.right);
            }
        }
        SystemParametersInfoW(SPI_SETWORKAREA, 0, &restoreRect, 0);
        workExpanded = false;
        RemovePropW(primary, workMark);
        FitCtx ctx{mon, restoreRect, primary};
        EnumWindows(fitZoomed, reinterpret_cast<LPARAM>(&ctx));
    }
}

void apply() {
    DWORD pid = taskbar || icons ? process(GetShellWindow()) : 0;
    if (watch && watchedProcess != pid) {
        UnhookWinEvent(watch);
        watch = nullptr;
    }
    if (!watch && pid) {
        watchedProcess = pid;
        watch = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, nullptr,
                                shown, pid, 0, WINEVENT_OUTOFCONTEXT);
    }

    HWND primary = FindWindowW(L"Shell_TrayWnd", nullptr);
    Bars bars{primary, taskbar, primary != nullptr || !taskbar};
    barOK = EnumWindows(visit, reinterpret_cast<LPARAM>(&bars)) && bars.ok;
    ownBar = taskbar && barOK && primary && GetPropW(primary, mark);
    syncWorkArea(primary, ownBar);
    HWND list = iconList();
    iconsOK = list ? change(list, icons) : !icons;
}

bool restore() {
    taskbar = icons = false;
    apply();
    return barOK && iconsOK;
}
}
