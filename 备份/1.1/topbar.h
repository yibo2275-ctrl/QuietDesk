#pragma once

void action(HWND, int);
void openPanel(HWND);

namespace topbar {
constexpr auto cls = L"Qijing.Topbar.9E4345FC";
constexpr UINT Notify = WM_APP+11, Reposition = WM_APP+12;
constexpr UINT_PTR Clock = 2;
HWND window;
bool registered, backdrop, fullscreen, arranging, positioning, keyboardRestore;
int length, hot;
constexpr int height = 40;

void draw(const Surface& s) {
    HDC dc = s.dc;
    s.box({0,0,length,height},41,17,0);
    s.box({0,0,length,1},90,90,0);
    s.box({0,height-1,length,height},76,76,0);
    DrawIconEx(dc,px(14),px(8),logo,px(24),px(24),0,nullptr,DI_NORMAL);
    label(dc,46,20,L"栖景",body,hot==1 ? 255 : 227);
    if (length >= 650) label(dc,100,20,L"任务栏已隐藏",hintFont,189);
    if (length >= 770 && keys[Bar])
        label(dc,length-130,20,L"Ctrl + Alt + F8",hintFont,191,DT_RIGHT);
    s.box({length-111,6,length-13,34},255,hot==2 ? 252 : 205,14);
    label(dc,length-62,20,L"恢复任务栏",hintFont,12,DT_CENTER);

    SYSTEMTIME now;
    GetLocalTime(&now);
    WCHAR time[48];
    if (length >= 650)
        wsprintfW(time,L"%u 月 %u 日   周%c     %02u:%02u",now.wMonth,now.wDay,
                  L"日一二三四五六"[now.wDayOfWeek],now.wHour,now.wMinute);
    else wsprintfW(time,L"%02u:%02u",now.wHour,now.wMinute);
    SIZE size;
    SelectObject(dc,body);
    GetTextExtentPoint32W(dc,time,lstrlenW(time),&size);
    int reserved = length>=770 ? 240 : length>=650 ? 196 : 116;
    if (size.cx+2*px(reserved) <= s.stride)
        label(dc,length/2,20,time,body,249,DT_CENTER);
    if (GetFocus()==window) {
        RECT r = scaled(keyboardRestore ? RECT{length-115,3,length-9,37} : RECT{8,3,89,37});
        DrawFocusRect(dc,&r);
    }
}

void tick() {
    KillTimer(window,Clock);
    if (fullscreen || arranging) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    SetTimer(window,Clock,60000-t.wSecond*1000-t.wMilliseconds,nullptr);
    RECT clock = scaled({length/2-110,0,length/2+110,height});
    InvalidateRect(window,&clock,FALSE);
}

void close() {
    if (!window) return;
    HWND old = window;
    window = nullptr;
    if (registered) {
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.hWnd = old;
        registered = false;
        SHAppBarMessage(ABM_REMOVE,&data);
    }
    DestroyWindow(old);
    hot = 0;
    fullscreen = arranging = keyboardRestore = false;
}

bool position() {
    APPBARDATA data{};
    data.cbSize = sizeof(data);
    data.hWnd = window;
    data.uEdge = ABE_TOP;
    data.rc = {0,0,GetSystemMetrics(SM_CXSCREEN),px(height)};
    if (!SHAppBarMessage(ABM_QUERYPOS,&data)) return false;
    RECT& r = data.rc;
    r.bottom = r.top+px(height);
    if (!SHAppBarMessage(ABM_SETPOS,&data)) return false;
    length = MulDiv(r.right-r.left,96,dpi);
    if (px(length)>r.right-r.left) --length;
    if (length < 212 || r.bottom-r.top != px(height)) return false;
    return SetWindowPos(window, fullscreen ? HWND_BOTTOM : HWND_TOPMOST, r.left,r.top,
                        r.right-r.left,r.bottom-r.top,SWP_NOACTIVATE | (arranging ? 0 : SWP_SHOWWINDOW)) != 0;
}

void update() {
    topFailed = false;
    if (!useTop || !desktop::ownBar || desktop::icons) {
        close();
        return;
    }
    if (window || positioning) return;
    window = CreateWindowExW(WS_EX_TOOLWINDOW,cls,L"栖景 · 顶栏",WS_POPUP,0,0,0,0,
                             nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    if (window) {
        backdrop = glass(window);
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.hWnd = window;
        data.uCallbackMessage = Notify;
        positioning = true;
        registered = SHAppBarMessage(ABM_NEW,&data) != 0;
        bool placed = registered && position();
        positioning = false;
        if (placed) {
            tick();
            return;
        }
        close();
    }
    topFailed = true;
}

int target(LPARAM lp) {
    int x = GET_X_LPARAM(lp);
    return x<px(90) ? 1 : x>=px(length-116) ? 2 : 0;
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (w != window) return DefWindowProcW(w,msg,wp,lp);
    switch (msg) {
    case Notify:
        if (wp==ABN_POSCHANGED && !positioning) PostMessageW(w,Reposition,0,0);
        if (wp==ABN_FULLSCREENAPP) {
            fullscreen = lp!=0;
            SetWindowPos(w,fullscreen ? HWND_BOTTOM : HWND_TOPMOST,0,0,0,0,
                         SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
            tick();
        }
        if (wp==ABN_WINDOWARRANGE) {
            arranging = lp!=0;
            ShowWindow(w,arranging ? SW_HIDE : SW_SHOWNOACTIVATE);
            tick();
        }
        return 0;
    case Reposition:
        if (!positioning) {
            positioning = true;
            if (!position()) {
                close();
                topFailed = true;
                InvalidateRect(desktop::panel,nullptr,FALSE);
            } else InvalidateRect(w,nullptr,FALSE);
            positioning = false;
        }
        return 0;
    case WM_TIMECHANGE: case WM_POWERBROADCAST: tick(); return TRUE;
    case WM_TIMER: if (wp==Clock) tick(); return 0;
    case WM_PAINT: paint(w,backdrop,draw); return 0;
    case WM_MOUSEMOVE: {
        int id = target(lp);
        if (hot != id) {
            hot = id;
            TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};
            TrackMouseEvent(&t);
            InvalidateRect(w,nullptr,FALSE);
        }
        SetCursor(LoadCursorW(nullptr,id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE: hot=0; InvalidateRect(w,nullptr,FALSE); return 0;
    case WM_LBUTTONDOWN:
        keyboardRestore = target(lp)==2;
        InvalidateRect(w,nullptr,FALSE);
        return 0;
    case WM_LBUTTONUP:
        if (target(lp)==1 && !keyboardRestore) openPanel(desktop::panel);
        if (target(lp)==2 && keyboardRestore) action(desktop::panel,ShowBar);
        return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(w,nullptr,FALSE); return 0;
    case WM_KEYDOWN:
        if (wp==VK_TAB) {
            keyboardRestore=!keyboardRestore;
            InvalidateRect(w,nullptr,FALSE);
        }
        if (wp==VK_ESCAPE) openPanel(desktop::panel);
        if (wp==VK_SPACE || wp==VK_RETURN) {
            if (keyboardRestore) action(desktop::panel,ShowBar);
            else openPanel(desktop::panel);
        }
        return 0;
    case WM_CLOSE: action(desktop::panel,ShowBar); return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
}
