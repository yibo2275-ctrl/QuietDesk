#define UNICODE
#define _UNICODE
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include <assert.h>

HWND fakeTask, fakeList, fakeShell;
bool haveList, haveTask, reserve, failReg;
unsigned registrations;

UINT_PTR WINAPI fakeAppBar(DWORD msg, APPBARDATA* data) {
    if (msg == ABM_SETPOS) data->rc = {-2900,-2000,-1940,-1960};
    if (msg == ABM_NEW) {
        if (failReg) return FALSE;
        assert(!reserve);
        reserve=true;
        ++registrations;
    }
    if (msg == ABM_REMOVE) { assert(reserve); reserve=false; }
    return TRUE;
}
HWND WINAPI findPrimary(LPCWSTR, LPCWSTR) { return haveTask ? fakeTask : nullptr; }
HWND WINAPI findChild(HWND parent,HWND,LPCWSTR cls,LPCWSTR) {
    if (!haveList) return nullptr;
    if (!lstrcmpW(cls,L"SHELLDLL_DefView") && parent==fakeShell) return fakeShell;
    if (!lstrcmpW(cls,L"SysListView32") && parent==fakeShell) return fakeList;
    return nullptr;
}
BOOL WINAPI enumerate(WNDENUMPROC p, LPARAM l) { return haveTask ? p(fakeTask,l) : TRUE; }

#define SHAppBarMessage fakeAppBar
#define GetShellWindow() fakeShell
#define FindWindowExW findChild
#define FindWindowW findPrimary
#define EnumWindows enumerate
#include "../main.cpp"

HWND fake() {
    return CreateWindowW(L"Static",L"",WS_POPUP|WS_VISIBLE,-2000,-2000,10,10,nullptr,nullptr,nullptr,nullptr);
}
void pump(int ms) {
    ULONGLONG start=GetTickCount64();
    MSG msg;
    while (GetTickCount64()-start < (unsigned)ms) {
        while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        Sleep(5);
    }
}
int main() {
    // No Explorer windows are used. Screen space and AppBar registration are simulated.
    SetProcessDPIAware();
    dpi=96;
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=windowProc;
    wc.lpszClassName=windowClass;
    assert(RegisterClassW(&wc));
    wc.lpfnWndProc=topbar::proc;
    wc.lpszClassName=topbar::cls;
    assert(RegisterClassW(&wc));
    fakeShell=fake(); fakeTask=fake(); fakeList=fake();
    HWND p=CreateWindowW(windowClass,L"",WS_POPUP,0,0,width,height,nullptr,nullptr,wc.hInstance,nullptr);
    assert(p && fakeShell && fakeTask && fakeList);
    desktop::panel=p;
    trayOK=true;
    useTop=false;
    haveTask=true;
    action(p,Clean);
    assert(!IsWindowVisible(fakeTask) && desktop::barOK && !desktop::iconsOK && retrying);
    pump(2030);
    assert(!IsWindowVisible(fakeTask) && IsWindowVisible(fakeList));
    haveList=true;
    pump(1300);
    assert(!IsWindowVisible(fakeTask) && !IsWindowVisible(fakeList) && !retrying);
    action(p,Restore);
    assert(IsWindowVisible(fakeTask) && IsWindowVisible(fakeList));
    puts("late icon list PASS");
    haveTask=false;
    action(p,Clean);
    assert(!desktop::barOK && desktop::iconsOK && !IsWindowVisible(fakeList));
    action(p,Restore);
    haveTask=true;
    pump(3350);
    assert(IsWindowVisible(fakeTask) && IsWindowVisible(fakeList) && !retrying);
    puts("cancel queued hide PASS");
    useTop=false;
    failReg=true;
    action(p,Top);
    assert(topFailed && retrying && !reserve && !topbar::window);
    failReg=false;
    pump(1300);
    assert(reserve && topbar::window && !retrying);
    action(p,Top);
    assert(!reserve && !topbar::window);
    puts("registration failure and retry PASS");
    DWORD gdi=GetGuiResources(GetCurrentProcess(),0),user=GetGuiResources(GetCurrentProcess(),1);
    for(int i=0;i<100;i++) {
        action(p,Top);
        action(p,Bar);
        assert(reserve && topbar::window);
        UpdateWindow(topbar::window);
        action(p,Top);
        action(p,Restore);
        assert(!reserve && !topbar::window && !desktop::watch && !retrying && IsWindowVisible(fakeTask));
    }
    pump(300);
    DWORD gdi2=GetGuiResources(GetCurrentProcess(),0),user2=GetGuiResources(GetCurrentProcess(),1);
    printf("100 cycles: GDI %lu->%lu USER %lu->%lu, registrations %u\n",gdi,gdi2,user,user2,registrations);
    return (gdi2>gdi+1 || user2>user+1 || registrations!=101);
}
