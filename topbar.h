#pragma once

void action(HWND, int);
void openPanel(HWND);

namespace topbar {
constexpr auto cls = L"Qijing.Topbar.9E4345FC";
constexpr auto trayCls = L"Qijing.TrayPopup.9E4345FC";
constexpr UINT Notify = WM_APP + 11, Reposition = WM_APP + 12, MusicChanged = WM_APP + 13;
constexpr UINT_PTR Clock = 2, Anim = 4, CollapseDelay = 5, ToastTimer = 6, MusicSyncTimer = 7, TrayPosTimer = 8, AppHoldTimer = 9, HoverGuardTimer = 10;
int trayPosTries = 0;
HWND window;
HWND trayWin = nullptr;
bool registered, backdrop, fullscreen, arranging, positioning, keyboardRestore;
int length, hot, down;

// Fixed layered canvas size (logical px) large enough for expanded card + app dock + drop shadow + overshoot.
constexpr int canvasW = 440, canvasH = 236;
constexpr float padTop = 10.0f;

// Island geometry targets (logical px).
constexpr float compactW = 286.0f, compactH = 48.0f, compactR = 24.0f;
constexpr float toastW = 344.0f;
constexpr float expandedW = 396.0f, expandedH = 198.0f, expandedR = 28.0f;

// Interactive hit zones in expanded mode (1..19).
enum IslandBtn {
    BtnNone = 0,
    BtnPrev = 1,
    BtnPlay = 2,
    BtnNext = 3,
    BtnVolDown = 4,
    BtnMute = 5,
    BtnVolUp = 6,
    BtnRestore = 7,
    BtnClean = 8,
    BtnPanel = 9,
    BtnAlert = 10,
    BtnMusic = 11,
    BtnApp0 = 12, // 12..18: up to 7 custom quick-launch apps
    BtnAddApp = 19,
    BtnLyrics = 20,
    BtnTray = 21
};

constexpr int maxApps = 7;
struct QuickApp {
    WCHAR path[MAX_PATH]{};
    WCHAR name[64]{};
    HICON icon = nullptr;
};
QuickApp apps[maxApps]{};
int appCount = 0;
bool appsLoaded = false;
bool pickingApp = false;

// Long-press drag-to-reorder state for quick-launch app icons.
int appHoldIdx = -1;
bool appReordering = false;
float appHoldStartX = 0.0f;
float appDragX = 0.0f;

// Lightweight WeChat / QQ new-message alert state (via Shell Hook HSHELL_FLASH, zero polling).
UINT shellHookMsg = 0;
bool shellHooked = false;
enum AlertApp { AppNone = 0, AppWeChat = 1, AppQQ = 2 };
AlertApp alertApp = AppNone;
HWND alertHwnd = nullptr;
ULONGLONG lastAlertTick = 0;
WCHAR alertTitle[32]{};
WCHAR alertDetail[48]{};

// Lightweight NetEase Cloud Music / KuGou status (pure Win32 WinEventHook EVENT_OBJECT_NAMECHANGE, zero polling).
enum MusicApp { MusicNone = 0, MusicNetEase = 1, MusicKuGou = 2 };
MusicApp musicApp = MusicNone;
HWND musicHwnd = nullptr;
HWINEVENTHOOK musicHook = nullptr;
DWORD musicPid = 0;
WCHAR musicTrack[96]{};

// Drag-to-move state (persists position in session; double-click non-button area resets to top-center).
bool customPos = false;
int posX = 0, posY = 0;
bool dragCandidate = false, dragging = false;
POINT dragStartCursor{}, dragStartWin{};

bool wantExpanded = false;
bool pinnedOpen = false;
bool mediaPlaying = false;
bool lyricsOn = false;
bool muted = false;

// Second-order damped spring state for Apple-like elastic morphing.
float expandPos = 0.0f, expandVel = 0.0f;
float toastPos = 0.0f, toastVel = 0.0f;
bool toastActive = false;
WCHAR toastText[48]{};
float wavePhase = 0.0f;

float hoverT[22]{}, pressT[22]{};
Ripple ripple{};
ULONGLONG lastTick = 0;
bool animRunning = false;

AlertApp detectChatApp(HWND w) {
    if (!w || !IsWindow(w)) return AppNone;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!pid) return AppNone;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return AppNone;
    WCHAR path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    AlertApp found = AppNone;
    if (QueryFullProcessImageNameW(proc, 0, path, &len)) {
        LPCWSTR base = path;
        for (LPCWSTR p = path; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
        if (!lstrcmpiW(base, L"WeChat.exe") || !lstrcmpiW(base, L"Weixin.exe")) found = AppWeChat;
        else if (!lstrcmpiW(base, L"QQ.exe") || !lstrcmpiW(base, L"TIM.exe")) found = AppQQ;
    }
    CloseHandle(proc);
    return found;
}

void clearAlert() {
    alertApp = AppNone;
    alertHwnd = nullptr;
    lastAlertTick = 0;
    alertTitle[0] = 0;
    alertDetail[0] = 0;
}

void jumpToAlert() {
    HWND target = alertHwnd;
    clearAlert();
    toastActive = false;
    if (target && IsWindow(target)) {
        if (IsIconic(target)) ShowWindow(target, SW_RESTORE);
        SetForegroundWindow(target);
    }
}

MusicApp detectMusicPid(DWORD pid) {
    if (!pid) return MusicNone;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return MusicNone;
    WCHAR path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    MusicApp found = MusicNone;
    if (QueryFullProcessImageNameW(proc, 0, path, &len)) {
        LPCWSTR base = path;
        for (LPCWSTR p = path; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
        if (!lstrcmpiW(base, L"cloudmusic.exe")) found = MusicNetEase;
        else if (!lstrcmpiW(base, L"KuGou.exe")) found = MusicKuGou;
    }
    CloseHandle(proc);
    return found;
}

MusicApp detectMusicApp(HWND w) {
    if (!w || !IsWindow(w)) return MusicNone;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    return detectMusicPid(pid);
}

// Query real WASAPI audio session state (Win7+) to detect whether NetEase / KuGou is actively playing.
bool queryPlayerAudioActive(MusicApp targetApp) {
    if (targetApp == MusicNone) return false;
    IMMDeviceEnumerator* enumerator = nullptr;
    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    if (FAILED(hr) || !enumerator) return false;
    IMMDevice* device = nullptr;
    bool playing = false;
    if (SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) && device) {
        IAudioSessionManager2* mgr = nullptr;
        if (SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                       reinterpret_cast<void**>(&mgr))) && mgr) {
            IAudioSessionEnumerator* sessions = nullptr;
            if (SUCCEEDED(mgr->GetSessionEnumerator(&sessions)) && sessions) {
                int count = 0;
                if (SUCCEEDED(sessions->GetCount(&count))) {
                    for (int i = 0; i < count && !playing; ++i) {
                        IAudioSessionControl* ctrl = nullptr;
                        if (SUCCEEDED(sessions->GetSession(i, &ctrl)) && ctrl) {
                            AudioSessionState st = AudioSessionStateInactive;
                            if (SUCCEEDED(ctrl->GetState(&st)) && st == AudioSessionStateActive) {
                                IAudioSessionControl2* ctrl2 = nullptr;
                                if (SUCCEEDED(ctrl->QueryInterface(__uuidof(IAudioSessionControl2),
                                                                   reinterpret_cast<void**>(&ctrl2))) && ctrl2) {
                                    DWORD spid = 0;
                                    if (SUCCEEDED(ctrl2->GetProcessId(&spid)) && detectMusicPid(spid) == targetApp) {
                                        // Check actual live audio peak so paused players holding an active silent session report false.
                                        IAudioMeterInformation* meter = nullptr;
                                        float peak = 1.0f;
                                        if (SUCCEEDED(ctrl->QueryInterface(__uuidof(IAudioMeterInformation),
                                                                           reinterpret_cast<void**>(&meter))) && meter) {
                                            meter->GetPeakValue(&peak);
                                            meter->Release();
                                        }
                                        if (peak > 0.003f) playing = true;
                                    }
                                    ctrl2->Release();
                                }
                            }
                            ctrl->Release();
                        }
                    }
                }
                sessions->Release();
            }
            mgr->Release();
        }
        device->Release();
    }
    enumerator->Release();
    return playing;
}

bool cleanTrackTitle(LPCWSTR raw, WCHAR* out, int cap) {
    if (!raw || !*raw) return false;
    // Skip generic idle, lyrics, lock, and auxiliary helper window titles.
    if (!lstrcmpiW(raw, L"网易云音乐") || !lstrcmpiW(raw, L"酷狗音乐") ||
        !lstrcmpiW(raw, L"桌面歌词") || !lstrcmpiW(raw, L"桌面歌词解锁") ||
        !lstrcmpiW(raw, L"迷你模式") || !lstrcmpiW(raw, L"KuGou") ||
        !lstrcmpiW(raw, L"CloudMusic") || wcsstr(raw, L"桌面歌词") != nullptr)
        return false;
    WCHAR buf[128]{};
    lstrcpynW(buf, raw, 128);
    // Strip trailing app suffixes like " - 酷狗音乐" or " - 网易云音乐".
    const LPCWSTR suffixes[] = {L" - 酷狗音乐", L" - 网易云音乐", L" - KuGou", L" - CloudMusic"};
    int len = lstrlenW(buf);
    for (LPCWSTR suf : suffixes) {
        int slen = lstrlenW(suf);
        if (len > slen && !lstrcmpiW(buf + len - slen, suf)) {
            buf[len - slen] = 0;
            len -= slen;
            break;
        }
    }
    while (len > 0 && buf[len - 1] == L' ') buf[--len] = 0;
    if (len <= 0) return false;
    lstrcpynW(out, buf, cap);
    return true;
}

struct MusicScan {
    MusicApp app = MusicNone;
    HWND hwnd = nullptr;
    WCHAR track[96]{};
    bool lyricsVisible = false;
    bool mainMatched = false;
};

BOOL CALLBACK visitMusic(HWND w, LPARAM lp) {
    auto& scan = *reinterpret_cast<MusicScan*>(lp);
    MusicApp app = detectMusicApp(w);
    if (app == MusicNone) return TRUE;
    WCHAR clsName[64]{};
    GetClassNameW(w, clsName, 64);
    WCHAR raw[128]{};
    int tlen = GetWindowTextLengthW(w);
    if (tlen > 0 && tlen <= 200) GetWindowTextW(w, raw, 128);
    // Detect NetEase / KuGou desktop lyrics window visibility.
    if (IsWindowVisible(w) &&
        (!lstrcmpiW(clsName, L"DesktopLyrics") || !lstrcmpiW(clsName, L"kugou_desktop_lyric") ||
         !lstrcmpiW(raw, L"桌面歌词"))) {
        scan.lyricsVisible = true;
        return TRUE;
    }
    // Check main player window even when closed/minimized to the system tray!
    bool isMainCls = (!lstrcmpiW(clsName, L"OrpheusBrowserHost") || !lstrcmpiW(clsName, L"kugou_ui_window"));
    if (!isMainCls && !IsWindowVisible(w) && !IsIconic(w)) return TRUE;
    if (tlen <= 0 || tlen > 200) return TRUE;
    WCHAR cleaned[96]{};
    if (cleanTrackTitle(raw, cleaned, 96)) {
        if (!scan.mainMatched || isMainCls) {
            scan.app = app;
            scan.hwnd = w;
            lstrcpynW(scan.track, cleaned, 96);
            if (isMainCls) scan.mainMatched = true;
        }
    } else if (scan.app == MusicNone || (isMainCls && !scan.mainMatched)) {
        scan.app = app;
        scan.hwnd = w;
    }
    return TRUE;
}

// Scaled fonts for Dynamic Island (rebuilt cleanly whenever islandScalePct changes).
HFONT fBody = nullptr, fHint = nullptr, fBold = nullptr;
int fontScalePct = 0;

float scaleFactor() { return float(islandScalePct) / 100.0f; }

void freeFonts() {
    if (fBody) { DeleteObject(fBody); fBody = nullptr; }
    if (fHint) { DeleteObject(fHint); fHint = nullptr; }
    if (fBold) { DeleteObject(fBold); fBold = nullptr; }
    fontScalePct = 0;
}

void ensureFonts() {
    if (fontScalePct == islandScalePct && fBody && fHint && fBold) return;
    freeFonts();
    auto mk = [&](int sz, int wt) {
        int h = max(8, int(pxf(float(sz)) * scaleFactor() + 0.5f));
        return CreateFontW(-h, 0, 0, 0, wt, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH, L"Microsoft YaHei UI");
    };
    fBody = mk(15, FW_NORMAL);
    fHint = mk(13, FW_NORMAL);
    fBold = mk(16, FW_BOLD);
    fontScalePct = islandScalePct;
}

void fitText(HDC dc, HFONT face, LPCWSTR src, WCHAR* dst, int cap, float maxLogicalW) {
    if (!src || !*src || cap <= 1) { if (dst && cap > 0) dst[0] = 0; return; }
    SelectObject(dc, face);
    int limit = max(1, int(pxf(maxLogicalW) * scaleFactor()));
    int len = lstrlenW(src);
    if (len >= cap) len = cap - 1;
    SIZE sz{};
    GetTextExtentPoint32W(dc, src, len, &sz);
    if (sz.cx <= limit) {
        lstrcpynW(dst, src, len + 1);
        return;
    }
    int n = len;
    WCHAR buf[128]{};
    while (n > 1) {
        --n;
        lstrcpynW(buf, src, n + 1);
        buf[n] = L'…';
        buf[n + 1] = 0;
        GetTextExtentPoint32W(dc, buf, n + 1, &sz);
        if (sz.cx <= limit) {
            lstrcpynW(dst, buf, cap);
            return;
        }
    }
    dst[0] = src[0];
    dst[1] = L'…';
    dst[2] = 0;
}

void jumpToMusic() {
    if (musicHwnd && IsWindow(musicHwnd)) {
        if (IsIconic(musicHwnd)) ShowWindow(musicHwnd, SW_RESTORE);
        else if (!IsWindowVisible(musicHwnd)) ShowWindow(musicHwnd, SW_SHOWNORMAL);
        SetForegroundWindow(musicHwnd);
    }
}

// --- Custom Quick-Launch Apps (Persisted in %LOCALAPPDATA%\Qijing\apps.txt) ---

bool appsFilePath(WCHAR* out, int cap, bool createDir) {
    WCHAR dir[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, dir))) return false;
    if (lstrlenW(dir) + 20 >= cap) return false;
    lstrcpynW(out, dir, cap);
    lstrcatW(out, L"\\Qijing");
    if (createDir) CreateDirectoryW(out, nullptr);
    lstrcatW(out, L"\\apps.txt");
    return true;
}

void extractAppName(LPCWSTR path, WCHAR* out, int cap) {
    LPCWSTR base = path;
    for (LPCWSTR p = path; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
    lstrcpynW(out, base, cap);
    int len = lstrlenW(out);
    for (int i = len - 1; i > 0; --i) {
        if (out[i] == L'.') { out[i] = 0; break; }
    }
}

void freeAppIcons() {
    for (int i = 0; i < maxApps; ++i) {
        if (apps[i].icon) { DestroyIcon(apps[i].icon); apps[i].icon = nullptr; }
    }
}

void ensureAppIcons() {
    for (int i = 0; i < appCount; ++i) {
        if (!apps[i].icon && apps[i].path[0]) {
            SHFILEINFOW sfi{};
            if (SHGetFileInfoW(apps[i].path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON)) {
                apps[i].icon = sfi.hIcon;
            }
        }
    }
}

void saveApps() {
    WCHAR file[MAX_PATH]{};
    if (!appsFilePath(file, MAX_PATH, true)) return;
    HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    for (int i = 0; i < appCount; ++i) {
        char utf8[MAX_PATH * 3 + 4]{};
        int n = WideCharToMultiByte(CP_UTF8, 0, apps[i].path, -1, utf8, MAX_PATH * 3, nullptr, nullptr);
        if (n > 1) {
            utf8[n - 1] = '\n';
            DWORD written = 0;
            WriteFile(h, utf8, DWORD(n), &written, nullptr);
        }
    }
    CloseHandle(h);
}

void loadApps() {
    if (appsLoaded) { ensureAppIcons(); return; }
    appsLoaded = true;
    appCount = 0;
    WCHAR file[MAX_PATH]{};
    if (!appsFilePath(file, MAX_PATH, false)) return;
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    char buf[8192]{};
    DWORD read = 0;
    if (ReadFile(h, buf, sizeof(buf) - 1, &read, nullptr) && read > 0) {
        char* p = buf;
        char* end = buf + read;
        while (p < end && appCount < maxApps) {
            char* nl = p;
            while (nl < end && *nl != '\n' && *nl != '\r') ++nl;
            int len = int(nl - p);
            if (len > 0) {
                WCHAR wpath[MAX_PATH]{};
                int wn = MultiByteToWideChar(CP_UTF8, 0, p, len, wpath, MAX_PATH - 1);
                if (wn > 0) {
                    wpath[wn] = 0;
                    lstrcpynW(apps[appCount].path, wpath, MAX_PATH);
                    extractAppName(wpath, apps[appCount].name, 64);
                    ++appCount;
                }
            }
            p = nl + 1;
            while (p < end && (*p == '\n' || *p == '\r')) ++p;
        }
    }
    CloseHandle(h);
    ensureAppIcons();
}

void removeApp(int idx) {
    if (idx < 0 || idx >= appCount) return;
    if (apps[idx].icon) { DestroyIcon(apps[idx].icon); apps[idx].icon = nullptr; }
    for (int i = idx; i + 1 < appCount; ++i) apps[i] = apps[i + 1];
    apps[appCount - 1] = QuickApp{};
    --appCount;
    saveApps();
}

bool addAppPath(LPCWSTR path) {
    if (!path || !*path || appCount >= maxApps) return false;
    for (int i = 0; i < appCount; ++i) {
        if (!lstrcmpiW(apps[i].path, path)) return false;
    }
    lstrcpynW(apps[appCount].path, path, MAX_PATH);
    extractAppName(path, apps[appCount].name, 64);
    apps[appCount].icon = nullptr;
    ++appCount;
    ensureAppIcons();
    saveApps();
    return true;
}

void addCustomAppDialog() {
    if (appCount >= maxApps || pickingApp) return;
    pickingApp = true;
    WCHAR file[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = window;
    ofn.lpstrFilter = L"应用程序与快捷方式 (*.exe;*.lnk)\0*.exe;*.lnk;*.bat;*.cmd;*.url\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"选择要添加到灵动岛的常用软件";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NODEREFERENCELINKS;
    bool ok = GetOpenFileNameW(&ofn) != 0;
    pickingApp = false;
    if (ok && file[0]) addAppPath(file);
}

struct CandApp {
    WCHAR path[MAX_PATH]{};
    WCHAR name[64]{};
};

struct CandList {
    CandApp items[28]{};
    int count = 0;
    bool contains(LPCWSTR path, LPCWSTR name) const {
        for (int i = 0; i < appCount; ++i)
            if (!lstrcmpiW(apps[i].path, path) || !lstrcmpiW(apps[i].name, name)) return true;
        for (int i = 0; i < count; ++i)
            if (!lstrcmpiW(items[i].path, path) || !lstrcmpiW(items[i].name, name)) return true;
        return false;
    }
    void push(LPCWSTR path, int maxCount) {
        if (count >= maxCount || count >= 28) return;
        WCHAR name[64]{};
        extractAppName(path, name, 64);
        if (!name[0] || !lstrcmpiW(name, L"Qijing") || !lstrcmpiW(name, L"explorer") ||
            !lstrcmpiW(name, L"ApplicationFrameHost") || !lstrcmpiW(name, L"TextInputHost") ||
            !lstrcmpiW(name, L"ShellExperienceHost") || !lstrcmpiW(name, L"SearchHost") ||
            !lstrcmpiW(name, L"NVIDIA Overlay"))
            return;
        if (contains(path, name)) return;
        lstrcpynW(items[count].path, path, MAX_PATH);
        lstrcpynW(items[count].name, name, 64);
        ++count;
    }
};

BOOL CALLBACK visitRunningApps(HWND w, LPARAM lp) {
    auto& list = *reinterpret_cast<CandList*>(lp);
    if (list.count >= 8) return FALSE;
    if (!IsWindowVisible(w) || w == window || w == desktop::panel) return TRUE;
    if (GetWindowTextLengthW(w) <= 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!pid || pid == GetCurrentProcessId()) return TRUE;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return TRUE;
    WCHAR path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    if (QueryFullProcessImageNameW(proc, 0, path, &len)) list.push(path, 8);
    CloseHandle(proc);
    return TRUE;
}

void scanDesktopShortcuts(int csidl, CandList& list, int maxTotal) {
    WCHAR dir[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, csidl, nullptr, 0, dir))) return;
    WCHAR pattern[MAX_PATH]{};
    wsprintfW(pattern, L"%s\\*.lnk", dir);
    WIN32_FIND_DATAW fd{};
    HANDLE fh = FindFirstFileW(pattern, &fd);
    if (fh == INVALID_HANDLE_VALUE) return;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            WCHAR full[MAX_PATH]{};
            wsprintfW(full, L"%s\\%s", dir, fd.cFileName);
            list.push(full, maxTotal);
        }
    } while (list.count < maxTotal && FindNextFileW(fh, &fd));
    FindClose(fh);
}

HBITMAP iconToMenuBitmap(HICON ico);

void addCustomApp() {
    if (appCount >= maxApps || pickingApp || !window) return;
    CandList list{};
    EnumWindows(visitRunningApps, reinterpret_cast<LPARAM>(&list));
    int runningCount = list.count;
    scanDesktopShortcuts(CSIDL_DESKTOPDIRECTORY, list, 24);
    scanDesktopShortcuts(CSIDL_COMMON_DESKTOPDIRECTORY, list, 28);

    HMENU m = CreatePopupMenu();
    HBITMAP menuBmps[28]{};
    auto addMenuApp = [&](int i) {
        UINT id = UINT(i + 1);
        SHFILEINFOW sfi{};
        if (SHGetFileInfoW(list.items[i].path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_SMALLICON) && sfi.hIcon) {
            menuBmps[i] = iconToMenuBitmap(sfi.hIcon);
            DestroyIcon(sfi.hIcon);
        }
        MENUITEMINFOW mii{};
        mii.cbSize = sizeof(mii);
        mii.fMask = MIIM_ID | MIIM_STRING | (menuBmps[i] ? MIIM_BITMAP : 0);
        mii.wID = id;
        mii.dwTypeData = list.items[i].name;
        mii.hbmpItem = menuBmps[i];
        InsertMenuItemW(m, GetMenuItemCount(m), TRUE, &mii);
    };
    if (runningCount > 0) {
        AppendMenuW(m, MF_STRING | MF_DISABLED | MF_GRAYED, 0, L"— 正在运行 —");
        for (int i = 0; i < runningCount; ++i) addMenuApp(i);
    }
    if (list.count > runningCount) {
        if (runningCount > 0) AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(m, MF_STRING | MF_DISABLED | MF_GRAYED, 0, L"— 桌面快捷方式 —");
        for (int i = runningCount; i < list.count; ++i) addMenuApp(i);
    }
    if (list.count > 0) AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 999, L"浏览其他文件…");

    POINT pt{};
    GetCursorPos(&pt);
    pickingApp = true;
    SetForegroundWindow(window);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, pt.x, pt.y, 0, window, nullptr);
    DestroyMenu(m);
    for (int i = 0; i < 28; ++i) if (menuBmps[i]) DeleteObject(menuBmps[i]);
    pickingApp = false;
    if (cmd == 999) {
        addCustomAppDialog();
    } else if (cmd >= 1 && cmd <= list.count) {
        addAppPath(list.items[cmd - 1].path);
    }
}

void resolveShortcutTarget(LPCWSTR path, WCHAR* out, int cap) {
    lstrcpynW(out, path, cap);
    int len = lstrlenW(path);
    if (len < 4 || lstrcmpiW(path + len - 4, L".lnk") != 0) return;
    IShellLinkW* psl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW, reinterpret_cast<void**>(&psl))) && psl) {
        IPersistFile* ppf = nullptr;
        if (SUCCEEDED(psl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&ppf))) && ppf) {
            if (SUCCEEDED(ppf->Load(path, STGM_READ))) {
                WCHAR target[MAX_PATH]{};
                if (SUCCEEDED(psl->GetPath(target, MAX_PATH, nullptr, 0)) && target[0]) {
                    lstrcpynW(out, target, cap);
                }
            }
            ppf->Release();
        }
        psl->Release();
    }
}

HBITMAP iconToMenuBitmap(HICON ico) {
    if (!ico) return nullptr;
    int sz = GetSystemMetrics(SM_CXSMICON);
    if (sz < 16) sz = 16;
    if (sz > 32) sz = 32;
    HDC screen = GetDC(nullptr);
    if (!screen) return nullptr;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bmp && bits) {
        HDC dc = CreateCompatibleDC(screen);
        HGDIOBJ old = SelectObject(dc, bmp);
        auto* pxBuf = static_cast<DWORD*>(bits);
        for (int i = 0; i < sz * sz; ++i) pxBuf[i] = 0;
        DrawIconEx(dc, 0, 0, ico, sz, sz, 0, nullptr, DI_NORMAL);
        GdiFlush();
        // Ensure legacy non-alpha icons stay visible while preserving native 32-bit ARGB icons.
        bool hasAlpha = false;
        for (int i = 0; i < sz * sz; ++i) if (pxBuf[i] & 0xFF000000u) { hasAlpha = true; break; }
        if (!hasAlpha) {
            for (int i = 0; i < sz * sz; ++i) if (pxBuf[i] & 0x00FFFFFFu) pxBuf[i] |= 0xFF000000u;
        }
        SelectObject(dc, old);
        DeleteDC(dc);
    }
    ReleaseDC(nullptr, screen);
    return bmp;
}

struct FindRunningCtx {
    WCHAR targetExe[MAX_PATH]{};
    HWND visibleFound = nullptr;
    HWND hiddenFound = nullptr;
};

BOOL CALLBACK visitFindRunningApp(HWND w, LPARAM lp) {
    auto& ctx = *reinterpret_cast<FindRunningCtx*>(lp);
    if (w == window || w == desktop::panel) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    if (GetWindow(w, GW_OWNER) != nullptr) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!pid || pid == GetCurrentProcessId()) return TRUE;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return TRUE;
    WCHAR path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool match = false;
    if (QueryFullProcessImageNameW(proc, 0, path, &len)) {
        LPCWSTR base = path;
        for (LPCWSTR p = path; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
        match = (lstrcmpiW(base, ctx.targetExe) == 0);
    }
    CloseHandle(proc);
    if (!match) return TRUE;

    bool vis = IsWindowVisible(w) != 0;
    bool iconic = IsIconic(w) != 0;
    int tlen = GetWindowTextLengthW(w);
    if (tlen <= 0) return TRUE;
    RECT wr{};
    GetWindowRect(w, &wr);
    if ((vis || iconic) && !ctx.visibleFound && (iconic || (wr.right - wr.left >= 120 && wr.bottom - wr.top >= 80))) {
        ctx.visibleFound = w;
        return FALSE;
    }
    if (!vis && !ctx.hiddenFound && (GetWindowLongPtrW(w, GWL_STYLE) & (WS_CAPTION | WS_OVERLAPPEDWINDOW | WS_SYSMENU))) {
        ctx.hiddenFound = w;
    }
    return TRUE;
}

void launchApp(int idx) {
    if (idx < 0 || idx >= appCount || !apps[idx].path[0]) return;
    WCHAR resolved[MAX_PATH]{};
    resolveShortcutTarget(apps[idx].path, resolved, MAX_PATH);
    LPCWSTR base = resolved;
    for (LPCWSTR p = resolved; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
    int blen = lstrlenW(base);
    if (blen > 4 && !lstrcmpiW(base + blen - 4, L".exe")) {
        FindRunningCtx ctx{};
        lstrcpynW(ctx.targetExe, base, MAX_PATH);
        EnumWindows(visitFindRunningApp, reinterpret_cast<LPARAM>(&ctx));
        HWND existing = ctx.visibleFound ? ctx.visibleFound : ctx.hiddenFound;
        if (existing && IsWindow(existing)) {
            if (IsIconic(existing)) ShowWindow(existing, SW_RESTORE);
            else if (!IsWindowVisible(existing)) ShowWindow(existing, SW_SHOWNORMAL);
            SetForegroundWindow(existing);
            return;
        }
    }
    ShellExecuteW(nullptr, L"open", apps[idx].path, nullptr, nullptr, SW_SHOWNORMAL);
}

void sendMediaKey(WORD vk) {
    INPUT in[2]{};
    in[0].type = INPUT_KEYBOARD;
    in[0].ki.wVk = vk;
    in[1].type = INPUT_KEYBOARD;
    in[1].ki.wVk = vk;
    in[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof(INPUT));
}

bool placeSystemTrayBesideIsland() {
    if (!window) return true;
    HWND ov = FindWindowW(L"TopLevelWindowForOverflowXamlIsland", nullptr);
    if (!ov) ov = FindWindowW(L"NotifyIconOverflowWindow", nullptr);
    if (!ov || !IsWindowVisible(ov)) return false;
    RECT wr{}, or_{};
    if (!GetWindowRect(window, &wr) || !GetWindowRect(ov, &or_)) return true;
    int ow = or_.right - or_.left, oh = or_.bottom - or_.top;
    if (ow <= 0 || oh <= 0) return false;
    float sf = scaleFactor();
    int islandLeft  = wr.left + int(pxf((float(canvasW) - expandedW) * 0.5f) * sf);
    int islandRight = wr.left + int(pxf((float(canvasW) + expandedW) * 0.5f) * sf);
    int islandTop   = wr.top  + int(pxf(padTop) * sf);
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int gap = px(10);
    int tx = islandRight + gap;
    if (tx + ow > screenW - px(8)) tx = islandLeft - ow - gap;
    if (tx < px(8)) tx = px(8);
    int ty = islandTop;
    if (ty + oh > screenH - px(8)) ty = max(px(8), screenH - oh - px(8));
    SetWindowPos(ov, HWND_TOPMOST, tx, ty, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    return true;
}

// --- Self-Drawn Obsidian Glass Tray Companion Panel ---

constexpr int trayMaxApps = 12;
constexpr int trayCanvasW = 286, trayCanvasH = 236;
constexpr float trayCardW = 252.0f, trayCardH = 198.0f, trayCardR = 28.0f;

struct TrayAppItem {
    WCHAR path[MAX_PATH]{};
    WCHAR name[64]{};
    DWORD pid = 0;
    HWND hwnd = nullptr;
    HICON icon = nullptr;
};
TrayAppItem trayItems[trayMaxApps]{};
int trayItemCount = 0;
int trayHot = -1, trayDown = -1; // 0..11: app tile, 100: native tray button
bool trayNativeHot = false;
WCHAR trayNote[48]{};
ULONGLONG trayNoteUntil = 0;

void freeTrayItems() {
    for (int i = 0; i < trayMaxApps; ++i) {
        if (trayItems[i].icon) { DestroyIcon(trayItems[i].icon); trayItems[i].icon = nullptr; }
        trayItems[i] = TrayAppItem{};
    }
    trayItemCount = 0;
}

void startAnim();
bool isCursorOverIsland();

void closeTrayPopup() {
    if (trayWin) {
        HWND old = trayWin;
        trayWin = nullptr;
        DestroyWindow(old);
    }
    trayHot = trayDown = -1;
    trayNativeHot = false;
    freeTrayItems();
    if (window && (wantExpanded || pinnedOpen) && !isCursorOverIsland()) {
        pinnedOpen = false;
        SetTimer(window, CollapseDelay, 200, nullptr);
    }
}

void openNativeSystemTray();
void addAppPathAndRefresh(LPCWSTR path);
void showToast(LPCWSTR text, UINT ms = 1500);
void render();

struct TrayScan {
    TrayAppItem* list;
    int count;
    bool contains(LPCWSTR path, LPCWSTR name) const {
        for (int i = 0; i < count; ++i)
            if (!lstrcmpiW(list[i].path, path) || !lstrcmpiW(list[i].name, name)) return true;
        return false;
    }
};

BOOL CALLBACK visitTrayApps(HWND w, LPARAM lp) {
    auto& scan = *reinterpret_cast<TrayScan*>(lp);
    if (scan.count >= trayMaxApps) return FALSE;
    if (w == window || w == trayWin || w == desktop::panel) return TRUE;
    if (GetWindow(w, GW_OWNER) != nullptr) return TRUE;
    LONG_PTR ex = GetWindowLongPtrW(w, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!pid || pid == GetCurrentProcessId()) return TRUE;
    // Only show normal user-level apps that Qijing can actually control (skip elevated/protected processes).
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, pid);
    if (!proc) return TRUE;
    WCHAR path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool got = QueryFullProcessImageNameW(proc, 0, path, &len) != 0;
    CloseHandle(proc);
    if (!got) return TRUE;

    // Skip Windows system binaries (CompareStringOrdinal returns CSTR_EQUAL == 2 on match).
    WCHAR winDir[MAX_PATH]{};
    if (GetWindowsDirectoryW(winDir, MAX_PATH) &&
        CompareStringOrdinal(path, lstrlenW(winDir), winDir, lstrlenW(winDir), TRUE) == CSTR_EQUAL)
        return TRUE;
    WCHAR name[64]{};
    extractAppName(path, name, 64);
    if (!name[0] || !lstrcmpiW(name, L"Qijing") || !lstrcmpiW(name, L"NVIDIA Overlay") ||
        !lstrcmpiW(name, L"ApplicationFrameHost") || !lstrcmpiW(name, L"TextInputHost"))
        return TRUE;
    if (scan.contains(path, name)) return TRUE;

    // Accept visible/minimized windows OR hidden top-level windows with a title (tray-resident apps).
    bool vis = IsWindowVisible(w) != 0;
    bool iconic = IsIconic(w) != 0;
    int tlen = GetWindowTextLengthW(w);
    if (!vis && !iconic && tlen <= 0) return TRUE;

    auto& item = scan.list[scan.count++];
    lstrcpynW(item.path, path, MAX_PATH);
    lstrcpynW(item.name, name, 64);
    item.pid = pid;
    item.hwnd = w;
    SHFILEINFOW sfi{};
    if (SHGetFileInfoW(path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON))
        item.icon = sfi.hIcon;
    return TRUE;
}

void scanTrayApps() {
    freeTrayItems();
    TrayScan scan{trayItems, 0};
    EnumWindows(visitTrayApps, reinterpret_cast<LPARAM>(&scan));
    trayItemCount = scan.count;
}

FRect trayCardRect() {
    float cx = float(trayCanvasW) * 0.5f;
    return {cx - trayCardW * 0.5f, padTop, cx + trayCardW * 0.5f, padTop + trayCardH};
}

FRect trayTileRect(int idx) {
    FRect c = trayCardRect();
    int col = idx % 4, row = idx / 4;
    float x = c.l + 18.0f + float(col) * 56.0f;
    float y = c.t + 46.0f + float(row) * 48.0f;
    return {x, y, x + 46.0f, y + 40.0f};
}

FRect trayNativeBtnRect() {
    FRect c = trayCardRect();
    return {c.r - 68.0f, c.t + 12.0f, c.r - 16.0f, c.t + 34.0f};
}

void drawTrayPopup(const Surface& s) {
    ensureFonts();
    HFONT iBody = fBody ? fBody : body;
    HFONT iHint = fHint ? fHint : hintFont;
    int total = s.stride * s.rows;
    for (int i = 0; i < total; ++i) s.pixels[i] = 0x00000000u;

    FRect card = trayCardRect();
    s.dropShadow(card, trayCardR, 10.0f, 16.0f, 136);
    RGBA bodyTop = contrast ? RGBA{8, 8, 8, 255} : RGBA{6, 6, 6, 212};
    RGBA bodyBot = contrast ? RGBA{4, 4, 4, 255} : RGBA{0, 0, 0, 236};
    s.fillRoundRect(card, trayCardR, bodyTop, bodyBot);
    if (!contrast) {
        s.radialGlow((card.l + card.r) * 0.5f, card.t - 8.0f, card.w() * 0.6f,
                     {255, 255, 255, 28}, &card, trayCardR);
    }
    s.strokeRoundRect(card, trayCardR, 1.0f,
                      {255, 255, 255, contrast ? 220 : 122},
                      {255, 255, 255, contrast ? 160 : 28});

    // Header: transient feedback note > hovered app name > native button hint > default count.
    if (trayNote[0] && GetTickCount64() < trayNoteUntil) {
        WCHAR fitted[48]{};
        fitText(s.scratchDC, iHint, trayNote, fitted, 48, 152.0f);
        s.text(card.l + 18.0f, card.t + 23.0f, fitted, iHint, {255, 255, 255, 250});
    } else if (trayHot >= 0 && trayHot < trayItemCount) {
        WCHAR fitted[48]{};
        fitText(s.scratchDC, iHint, trayItems[trayHot].name, fitted, 48, 152.0f);
        s.text(card.l + 18.0f, card.t + 23.0f, fitted, iHint, {250, 250, 250, 245});
    } else if (trayNativeHot) {
        s.text(card.l + 18.0f, card.t + 23.0f, L"打开系统原生托盘", iHint, {240, 240, 240, 230});
    } else {
        WCHAR hdr[32];
        wsprintfW(hdr, L"托盘应用 · %d", trayItemCount);
        s.text(card.l + 18.0f, card.t + 23.0f, hdr, iHint, {236, 236, 236, 220});
    }

    FRect nb = trayNativeBtnRect();
    if (trayDown == 100) nb = nb.scaledAroundCenter(0.94f);
    int nbg = trayNativeHot ? 46 : 20;
    s.fillRoundRect(nb, 11.0f, {255, 255, 255, nbg}, {255, 255, 255, max(8, nbg - 10)});
    s.strokeRoundRect(nb, 11.0f, 1.0f, {255, 255, 255, trayNativeHot ? 132 : 54}, {255, 255, 255, 18});
    s.text((nb.l + nb.r) * 0.5f, (nb.t + nb.b) * 0.5f, L"原生 ↗", iHint, {245, 245, 245, trayNativeHot ? 255 : 210}, DT_CENTER);

    // Subtle divider under header.
    s.fillRoundRect({card.l + 18.0f, card.t + 39.0f, card.r - 18.0f, card.t + 40.0f}, 0.0f,
                    {255, 255, 255, 20}, {255, 255, 255, 20});

    if (trayItemCount == 0) {
        s.text((card.l + card.r) * 0.5f, (card.t + card.b) * 0.5f + 12.0f,
               L"暂无后台应用", iHint, {195, 195, 195, 165}, DT_CENTER);
        return;
    }

    for (int i = 0; i < trayItemCount; ++i) {
        FRect tr = trayTileRect(i);
        bool isHot = (trayHot == i), isDown = (trayDown == i);
        if (isDown) tr = tr.scaledAroundCenter(0.92f);
        int bg = isDown ? 64 : isHot ? 46 : 18;
        s.fillRoundRect(tr, 12.0f, {255, 255, 255, bg}, {255, 255, 255, max(6, bg - 10)});
        s.strokeRoundRect(tr, 12.0f, 1.0f, {255, 255, 255, isHot ? 142 : 52}, {255, 255, 255, 16});
        if (trayItems[i].icon) {
            float isz = isDown ? 22.0f : 24.0f;
            s.icon((tr.l + tr.r - isz) * 0.5f, (tr.t + tr.b - isz) * 0.5f, isz, trayItems[i].icon);
        } else if (trayItems[i].name[0]) {
            WCHAR ch[2]{trayItems[i].name[0], 0};
            s.text((tr.l + tr.r) * 0.5f, (tr.t + tr.b) * 0.5f, ch, iBody, {245, 245, 245, 235}, DT_CENTER);
        }
    }
}

void renderTrayPopup() {
    if (!trayWin) return;
    float sf = scaleFactor();
    int w = max(1, int(pxf(float(trayCanvasW)) * sf + 0.5f));
    int h = max(1, int(pxf(float(trayCanvasH)) * sf + 0.5f));
    HDC screen = GetDC(nullptr);
    if (!screen) return;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = nullptr;
    void* scratchData = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    HBITMAP sbmp = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &scratchData, nullptr, 0);
    if (bmp && sbmp) {
        HDC dc = CreateCompatibleDC(screen);
        HDC sdc = CreateCompatibleDC(screen);
        HGDIOBJ oldB = SelectObject(dc, bmp);
        HGDIOBJ oldS = SelectObject(sdc, sbmp);
        SetBkMode(sdc, TRANSPARENT);
        drawTrayPopup({dc, static_cast<DWORD*>(data), sdc, static_cast<DWORD*>(scratchData), w, h, sf});
        GdiFlush();
        RECT wr{};
        GetWindowRect(trayWin, &wr);
        POINT ptDst{wr.left, wr.top};
        SIZE sz{w, h};
        POINT ptSrc{0, 0};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(trayWin, screen, &ptDst, &sz, dc, &ptSrc, 0, &bf, ULW_ALPHA);
        SelectObject(dc, oldB);
        SelectObject(sdc, oldS);
        DeleteDC(dc);
        DeleteDC(sdc);
    }
    if (bmp) DeleteObject(bmp);
    if (sbmp) DeleteObject(sbmp);
    ReleaseDC(nullptr, screen);
}

bool terminateAppByPath(LPCWSTR targetPath, DWORD fallbackPid) {
    bool killed = false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        DWORD selfPid = GetCurrentProcessId();
        if (Process32FirstW(snap, &pe)) {
            do {
                if (!pe.th32ProcessID || pe.th32ProcessID == selfPid) continue;
                HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                if (!h) continue;
                WCHAR p[MAX_PATH]{};
                DWORD len = MAX_PATH;
                if (QueryFullProcessImageNameW(h, 0, p, &len) && !lstrcmpiW(p, targetPath)) {
                    if (TerminateProcess(h, 0)) killed = true;
                }
                CloseHandle(h);
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
    if (!killed && fallbackPid && fallbackPid != GetCurrentProcessId()) {
        HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, fallbackPid);
        if (h) {
            if (TerminateProcess(h, 0)) killed = true;
            CloseHandle(h);
        }
    }
    return killed;
}

void activateTrayApp(int idx) {
    if (idx < 0 || idx >= trayItemCount) return;
    LPCWSTR base = trayItems[idx].path;
    for (LPCWSTR p = trayItems[idx].path; *p; ++p) if (*p == L'\\' || *p == L'/') base = p + 1;
    FindRunningCtx ctx{};
    lstrcpynW(ctx.targetExe, base, MAX_PATH);
    EnumWindows(visitFindRunningApp, reinterpret_cast<LPARAM>(&ctx));
    HWND target = ctx.visibleFound ? ctx.visibleFound : (ctx.hiddenFound ? ctx.hiddenFound : trayItems[idx].hwnd);
    if (target && IsWindow(target)) {
        if (IsIconic(target)) ShowWindow(target, SW_RESTORE);
        else if (!IsWindowVisible(target)) ShowWindow(target, SW_SHOWNORMAL);
        SetForegroundWindow(target);
        closeTrayPopup();
        return;
    }
    if (trayItems[idx].path[0]) {
        ShellExecuteW(nullptr, L"open", trayItems[idx].path, nullptr, nullptr, SW_SHOWNORMAL);
        closeTrayPopup();
    }
}

int trayHit(LPARAM lp) {
    float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
    float x = float(GET_X_LPARAM(lp)) * inv;
    float y = float(GET_Y_LPARAM(lp)) * inv;
    FRect nb = trayNativeBtnRect();
    if (x >= nb.l && x <= nb.r && y >= nb.t && y <= nb.b) return 100;
    for (int i = 0; i < trayItemCount; ++i) {
        FRect r = trayTileRect(i);
        if (x >= r.l && x <= r.r && y >= r.t && y <= r.b) return i;
    }
    return -1;
}

LRESULT CALLBACK trayProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (w != trayWin) return DefWindowProcW(w, msg, wp, lp);
    switch (msg) {
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(w, &pt);
        float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
        float x = float(pt.x) * inv, y = float(pt.y) * inv;
        FRect c = trayCardRect();
        return (x >= c.l && x <= c.r && y >= c.t && y <= c.b) ? HTCLIENT : HTTRANSPARENT;
    }
    case WM_MOUSEMOVE: {
        int id = trayHit(lp);
        bool nh = (id == 100);
        int th = (id >= 0 && id < trayItemCount) ? id : -1;
        if (th != trayHot || nh != trayNativeHot) {
            trayHot = th;
            trayNativeHot = nh;
            TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
            TrackMouseEvent(&t);
            renderTrayPopup();
        }
        SetCursor(LoadCursorW(nullptr, id >= 0 ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        trayHot = -1;
        trayNativeHot = false;
        renderTrayPopup();
        return 0;
    case WM_LBUTTONDOWN:
        trayDown = trayHit(lp);
        if (trayDown >= 0) SetCapture(w);
        renderTrayPopup();
        return 0;
    case WM_LBUTTONUP: {
        int id = trayDown;
        trayDown = -1;
        ReleaseCapture();
        int cur = trayHit(lp);
        if (id == 100 && cur == 100) {
            closeTrayPopup();
            openNativeSystemTray();
        } else if (id >= 0 && id < trayItemCount && cur == id) {
            activateTrayApp(id);
        } else {
            renderTrayPopup();
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        int id = trayHit(lp);
        if (id >= 0 && id < trayItemCount) {
            WCHAR appPath[MAX_PATH]{};
            WCHAR appName[64]{};
            DWORD appPid = trayItems[id].pid;
            HWND appHwnd = trayItems[id].hwnd;
            lstrcpynW(appPath, trayItems[id].path, MAX_PATH);
            lstrcpynW(appName, trayItems[id].name, 64);

            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 1, L"打开窗口");
            AppendMenuW(m, MF_STRING, 2, L"固定到灵动岛快捷栏");
            AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(m, MF_STRING, 3, L"关闭窗口");
            AppendMenuW(m, MF_STRING, 4, L"彻底退出（结束进程）");
            POINT p{};
            GetCursorPos(&p);
            pickingApp = true;
            SetForegroundWindow(w);
            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, p.x, p.y, 0, w, nullptr);
            DestroyMenu(m);
            PostMessageW(w, WM_NULL, 0, 0);
            pickingApp = false;
            auto setTrayNote = [&](LPCWSTR txt) {
                lstrcpynW(trayNote, txt, 48);
                trayNoteUntil = GetTickCount64() + 2000;
                renderTrayPopup();
            };
            if (cmd == 1) {
                activateTrayApp(id);
            } else if (cmd == 2) {
                if (appCount >= maxApps) {
                    setTrayNote(L"快捷栏已满(最多7个)");
                } else if (addAppPath(appPath)) {
                    if (window) render();
                    setTrayNote(L"已固定到快捷栏");
                } else {
                    setTrayNote(L"已在快捷栏中");
                }
            } else if (cmd == 3) {
                if (appHwnd && IsWindow(appHwnd)) {
                    PostMessageW(appHwnd, WM_CLOSE, 0, 0);
                    setTrayNote(L"已发送关闭指令");
                }
            } else if (cmd == 4) {
                bool ok = terminateAppByPath(appPath, appPid);
                if (ok) {
                    Sleep(150);
                    scanTrayApps();
                    WCHAR note[48];
                    wsprintfW(note, L"已退出 %s", appName);
                    setTrayNote(note);
                } else {
                    setTrayNote(L"需管理员权限结束");
                }
            }
        }
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wp) == WA_INACTIVE && !pickingApp) {
            HWND next = reinterpret_cast<HWND>(lp);
            if (next != window) closeTrayPopup();
        }
        return 0;
    case WM_KEYDOWN:
        if (wp == VK_ESCAPE) closeTrayPopup();
        return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}

void openTrayPopup() {
    if (!window) return;
    if (trayWin) { closeTrayPopup(); return; }
    scanTrayApps();
    float sf = scaleFactor();
    int tw = max(1, int(pxf(float(trayCanvasW)) * sf + 0.5f));
    int th = max(1, int(pxf(float(trayCanvasH)) * sf + 0.5f));
    RECT wr{};
    GetWindowRect(window, &wr);
    int islandLeft  = wr.left + int(pxf((float(canvasW) - expandedW) * 0.5f) * sf);
    int islandRight = wr.left + int(pxf((float(canvasW) + expandedW) * 0.5f) * sf);
    int padSide = int(pxf((float(trayCanvasW) - trayCardW) * 0.5f) * sf);
    int gap = px(10);
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int tx = islandRight + gap - padSide;
    int cardRight = tx + tw - padSide;
    if (cardRight > screenW - px(8)) {
        tx = islandLeft - gap - (tw - padSide);
    }
    if (tx < -padSide + px(8)) tx = -padSide + px(8);
    int ty = wr.top;
    if (ty + th > screenH) ty = max(0, screenH - th);
    trayWin = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, trayCls, L"栖景 · 托盘",
                              WS_POPUP, tx, ty, tw, th, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (trayWin) {
        renderTrayPopup();
        ShowWindow(trayWin, SW_SHOW);
        SetForegroundWindow(trayWin);
    }
}

void openNativeSystemTray() {
    HWND ov = FindWindowW(L"TopLevelWindowForOverflowXamlIsland", nullptr);
    if (!ov) ov = FindWindowW(L"NotifyIconOverflowWindow", nullptr);
    bool wasVisible = (ov && IsWindowVisible(ov));
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    bool invoked = false;
    HWND bridge = tray ? FindWindowExW(tray, nullptr, L"Windows.UI.Composition.DesktopWindowContentBridge", nullptr) : nullptr;
    if (bridge) {
        IUIAutomation* uia = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_IUIAutomation, reinterpret_cast<void**>(&uia))) && uia) {
            IUIAutomationElement* root = nullptr;
            if (SUCCEEDED(uia->ElementFromHandle(bridge, &root)) && root) {
                VARIANT var{};
                var.vt = VT_BSTR;
                var.bstrVal = SysAllocString(L"SystemTray.NormalButton");
                IUIAutomationCondition* cond = nullptr;
                if (var.bstrVal && SUCCEEDED(uia->CreatePropertyCondition(UIA_ClassNamePropertyId, var, &cond)) && cond) {
                    IUIAutomationElement* btn = nullptr;
                    if (SUCCEEDED(root->FindFirst(TreeScope_Descendants, cond, &btn)) && btn) {
                        IUIAutomationInvokePattern* inv = nullptr;
                        if (SUCCEEDED(btn->GetCurrentPatternAs(UIA_InvokePatternId, IID_IUIAutomationInvokePattern,
                                                               reinterpret_cast<void**>(&inv))) && inv) {
                            invoked = SUCCEEDED(inv->Invoke());
                            inv->Release();
                        }
                        btn->Release();
                    }
                    cond->Release();
                }
                VariantClear(&var);
                root->Release();
            }
            uia->Release();
        }
    }
    if (!invoked) {
        HWND notify = tray ? FindWindowExW(tray, nullptr, L"TrayNotifyWnd", nullptr) : nullptr;
        HWND chevron = notify ? FindWindowExW(notify, nullptr, L"Button", nullptr) : nullptr;
        if (chevron) { PostMessageW(chevron, BM_CLICK, 0, 0); invoked = true; }
        else if (ov && IsWindow(ov)) {
            if (wasVisible) ShowWindow(ov, SW_HIDE);
            else { ShowWindow(ov, SW_SHOW); SetForegroundWindow(ov); }
            invoked = true;
        }
    }
    if (invoked && !wasVisible && window) {
        trayPosTries = 0;
        if (!placeSystemTrayBesideIsland()) SetTimer(window, TrayPosTimer, 35, nullptr);
    }
}

void toggleSystemTray() {
    openTrayPopup();
}
// Toggle NetEase Cloud Music / KuGou desktop lyrics via their standard Ctrl + Alt + D hotkey.
void sendLyricsHotkey() {
    INPUT in[6]{};
    in[0].type = INPUT_KEYBOARD; in[0].ki.wVk = VK_CONTROL;
    in[1].type = INPUT_KEYBOARD; in[1].ki.wVk = VK_MENU;
    in[2].type = INPUT_KEYBOARD; in[2].ki.wVk = 'D';
    in[3].type = INPUT_KEYBOARD; in[3].ki.wVk = 'D';          in[3].ki.dwFlags = KEYEVENTF_KEYUP;
    in[4].type = INPUT_KEYBOARD; in[4].ki.wVk = VK_MENU;      in[4].ki.dwFlags = KEYEVENTF_KEYUP;
    in[5].type = INPUT_KEYBOARD; in[5].ki.wVk = VK_CONTROL;   in[5].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(6, in, sizeof(INPUT));
}

FRect currentIslandRect() {
    float e = expandPos;
    float baseW = lerpf(compactW, toastW, clamp01(toastPos));
    float w = lerpf(baseW, expandedW, e);
    float h = lerpf(compactH, expandedH, e);
    if (w < compactW - 12.0f) w = compactW - 12.0f;
    if (h < compactH - 4.0f) h = compactH - 4.0f;
    float cx = float(canvasW) * 0.5f;
    return {cx - w * 0.5f, padTop, cx + w * 0.5f, padTop + h};
}

FRect btnRect(int id) {
    float cx = float(canvasW) * 0.5f;
    float l = cx - expandedW * 0.5f;
    float t = padTop;
    switch (id) {
    case BtnPrev:    return {l + 148.0f, t + 52.0f, l + 176.0f, t + 80.0f};
    case BtnPlay:    return {l + 180.0f, t + 49.0f, l + 214.0f, t + 83.0f};
    case BtnNext:    return {l + 218.0f, t + 52.0f, l + 246.0f, t + 80.0f};
    case BtnLyrics:  return {l + 254.0f, t + 52.0f, l + 282.0f, t + 80.0f};
    case BtnVolDown: return {l + 288.0f, t + 53.0f, l + 314.0f, t + 79.0f};
    case BtnMute:    return {l + 318.0f, t + 53.0f, l + 344.0f, t + 79.0f};
    case BtnVolUp:   return {l + 348.0f, t + 53.0f, l + 374.0f, t + 79.0f};
    case BtnRestore: return {l + 16.0f,  t + 96.0f, l + 132.0f, t + 126.0f};
    case BtnClean:   return {l + 140.0f, t + 96.0f, l + 256.0f, t + 126.0f};
    case BtnPanel:   return {l + 264.0f, t + 96.0f, l + 380.0f, t + 126.0f};
    case BtnAlert:   return {l + 84.0f,  t + 11.0f, l + 258.0f, t + 37.0f};
    case BtnMusic:   return {l + 18.0f,  t + 46.0f, l + 144.0f, t + 86.0f};
    case BtnTray:    return {l + expandedW - 122.0f, t + 13.0f, l + expandedW - 72.0f, t + 35.0f};
    default:
        if (id >= BtnApp0 && id < BtnApp0 + maxApps) {
            int idx = id - BtnApp0;
            float x = l + 16.0f + float(idx) * 53.0f;
            return {x, t + 142.0f, x + 42.0f, t + 184.0f};
        }
        if (id == BtnAddApp && appCount < maxApps) {
            float x = l + 16.0f + float(appCount) * 53.0f;
            return {x, t + 142.0f, x + 42.0f, t + 184.0f};
        }
        return {0, 0, 0, 0};
    }
}

void draw(const Surface& s) {
    ensureFonts();
    HFONT iBody = fBody ? fBody : body;
    HFONT iHint = fHint ? fHint : hintFont;
    HFONT iBold = fBold ? fBold : bold;

    // Fully transparent background outside the floating Dynamic Island.
    int total = s.stride * s.rows;
    for (int i = 0; i < total; ++i) s.pixels[i] = 0x00000000u;

    FRect island = currentIslandRect();
    float e = clamp01(expandPos);
    float rad = lerpf(compactR, expandedR, e);
    rad = min(rad, min(island.w(), island.h()) * 0.5f);

    // 1. Soft floating ambient drop shadow.
    s.dropShadow(island, rad, lerpf(5.0f, 10.0f, e), lerpf(10.0f, 16.0f, e), lerpi(96, 136, e));

    // 2. Deep glossy obsidian-black glass body (rich pitch black with subtle glass translucency).
    RGBA bodyTop = contrast ? RGBA{8, 8, 8, 255} : RGBA{4, 4, 4, 214};
    RGBA bodyBot = contrast ? RGBA{4, 4, 4, 255} : RGBA{0, 0, 0, 236};
    s.fillRoundRect(island, rad, bodyTop, bodyBot);

    // Crisp pure-white upper glass reflection sheen clipped inside the island.
    if (!contrast) {
        s.radialGlow((island.l + island.r) * 0.5f, island.t - 8.0f, island.w() * 0.55f,
                     {255, 255, 255, lerpi(34, 26, e)}, &island, rad);
        s.radialGlow(island.r - 24.0f, island.t + 10.0f, 90.0f,
                     {255, 255, 255, 18}, &island, rad);
    }

    // Razor-sharp pure-white directional specular glass rim.
    s.strokeRoundRect(island, rad, 1.0f,
                      {255, 255, 255, contrast ? 220 : 128},
                      {255, 255, 255, contrast ? 160 : 30});

    SYSTEMTIME now;
    GetLocalTime(&now);
    WCHAR clockStr[16];
    wsprintfW(clockStr, L"%02u:%02u", now.wHour, now.wMinute);

    // 3. Compact Pill Content (fades out smoothly as island expands).
    float compactAlpha = clamp01(1.0f - expandPos * 2.6f);
    if (compactAlpha > 0.02f) {
        int a = int(compactAlpha * 255.0f + 0.5f);
        float cy = (island.t + island.b) * 0.5f;

        // Left: logo + pure monochrome glowing status dot (brighter pulse on unread alert).
        if (compactAlpha > 0.45f) s.icon(island.l + 14.0f, cy - 12.0f, 24.0f, logo);
        RGBA dotCol{255, 255, 255, a};
        s.radialGlow(island.l + 48.0f, cy, alertApp ? 11.0f : 8.0f,
                     {255, 255, 255, int(compactAlpha * (alertApp ? 150.0f : 95.0f))});
        s.fillRoundRect({island.l + 45.0f, cy - 3.0f, island.l + 51.0f, cy + 3.0f}, 3.0f, dotCol, dotCol);

        // Middle: toast > unread chat alert > NetEase/KuGou song > default "栖景".
        if (toastPos > 0.15f && toastText[0]) {
            WCHAR fitted[48]{};
            fitText(s.scratchDC, iBody, toastText, fitted, 48, island.w() - 142.0f);
            int ta = int(compactAlpha * clamp01(toastPos) * 248.0f);
            s.text((island.l + island.r) * 0.5f - 6.0f, cy, fitted, iBody, {248, 248, 248, ta}, DT_CENTER);
        } else if (alertApp != AppNone && alertDetail[0]) {
            WCHAR fitted[48]{};
            fitText(s.scratchDC, iBody, alertDetail, fitted, 48, island.w() - 134.0f);
            s.text(island.l + 60.0f, cy, fitted, iBody, {250, 250, 250, int(compactAlpha * 245.0f)});
        } else if (musicApp != MusicNone && musicTrack[0]) {
            WCHAR shortTrack[48]{};
            float reservedRight = mediaPlaying ? 98.0f : 74.0f;
            fitText(s.scratchDC, iBody, musicTrack, shortTrack, 48, island.w() - 60.0f - reservedRight);
            s.text(island.l + 60.0f, cy, shortTrack, iBody, {244, 244, 244, int(compactAlpha * 238.0f)});
            if (mediaPlaying) {
                float bx = island.r - 92.0f;
                for (int i = 0; i < 4; ++i) {
                    float h = 5.0f + 7.0f * (0.5f + 0.5f * sinf(wavePhase + float(i) * 1.4f));
                    s.fillRoundRect({bx + i * 4.6f, cy - h * 0.5f, bx + i * 4.6f + 2.6f, cy + h * 0.5f},
                                    1.3f, {255, 255, 255, int(compactAlpha * 225.0f)},
                                    {215, 215, 215, int(compactAlpha * 185.0f)});
                }
            }
        } else {
            s.text(island.l + 60.0f, cy, musicApp == MusicNetEase ? L"网易云" : musicApp == MusicKuGou ? L"酷狗" : L"栖景",
                   iBody, {240, 240, 240, int(compactAlpha * 226.0f)});
            if (mediaPlaying) {
                float bx = island.r - 92.0f;
                for (int i = 0; i < 4; ++i) {
                    float h = 5.0f + 7.0f * (0.5f + 0.5f * sinf(wavePhase + float(i) * 1.4f));
                    s.fillRoundRect({bx + i * 4.6f, cy - h * 0.5f, bx + i * 4.6f + 2.6f, cy + h * 0.5f},
                                    1.3f, {255, 255, 255, int(compactAlpha * 225.0f)},
                                    {215, 215, 215, int(compactAlpha * 185.0f)});
                }
            }
        }

        // Right: crisp bold clock.
        s.text(island.r - 18.0f, cy, clockStr, iBold, {255, 255, 255, int(compactAlpha * 252.0f)}, DT_RIGHT);
    }

    // 4. Expanded Interactive Island Content (fades & glides in smoothly).
    float expAlpha = clamp01((expandPos - 0.32f) * 1.55f);
    if (expAlpha > 0.02f) {
        float l = island.l, t = island.t, r = island.r;
        float slideY = (1.0f - expAlpha) * 6.0f;

        // Top Header: Logo + Brand + Date + Battery + Big Clock.
        if (expAlpha > 0.35f) s.icon(l + 16.0f, t + 12.0f + slideY, 24.0f, logo);
        s.text(l + 46.0f, t + 24.0f + slideY, L"栖景", iBody, {255, 255, 255, int(expAlpha * 250.0f)});

        if (alertApp != AppNone && alertDetail[0]) {
            float ht = hoverT[BtnAlert], pt = pressT[BtnAlert];
            FRect ab = btnRect(BtnAlert);
            ab.t += slideY; ab.b += slideY;
            ab = ab.scaledAroundCenter(1.0f - pt * 0.04f);
            int bg = int(expAlpha * (lerpi(34, 62, ht) + lerpi(0, 18, pt)));
            s.fillRoundRect(ab, 13.0f, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 14)});
            s.strokeRoundRect(ab, 13.0f, 1.0f, {255, 255, 255, int(expAlpha * lerpi(115, 190, ht))},
                              {255, 255, 255, int(expAlpha * 28.0f)});
            float acy = (ab.t + ab.b) * 0.5f;
            s.fillRoundRect({ab.l + 10.0f, acy - 3.0f, ab.l + 16.0f, acy + 3.0f}, 3.0f,
                            {255, 255, 255, int(expAlpha * 250.0f)}, {230, 230, 230, int(expAlpha * 240.0f)});
            WCHAR chip[48];
            wsprintfW(chip, L"%s · 查看", alertDetail);
            s.text(ab.l + 23.0f, acy, chip, iHint, {255, 255, 255, int(expAlpha * 246.0f)});
        } else if (appReordering) {
            s.text(l + 86.0f, t + 24.0f + slideY, L"左右拖动调整图标顺序", iHint, {250, 250, 250, int(expAlpha * 245.0f)});
        } else if (hot >= BtnApp0 && hot < BtnApp0 + appCount) {
            WCHAR tip[80];
            wsprintfW(tip, L"打开 · %s", apps[hot - BtnApp0].name);
            WCHAR fitted[48]{};
            fitText(s.scratchDC, iHint, tip, fitted, 48, 165.0f);
            s.text(l + 86.0f, t + 24.0f + slideY, fitted, iHint, {242, 242, 242, int(expAlpha * 235.0f)});
        } else if (hot == BtnAddApp) {
            s.text(l + 86.0f, t + 24.0f + slideY, L"添加常用软件 (右键可移除)", iHint, {235, 235, 235, int(expAlpha * 215.0f)});
        } else if (hot == BtnLyrics) {
            s.text(l + 86.0f, t + 24.0f + slideY, lyricsOn ? L"桌面歌词 · 已开启" : L"桌面歌词 · 点击开启", iHint, {235, 235, 235, int(expAlpha * 225.0f)});
        } else if (hot == BtnTray) {
            s.text(l + 86.0f, t + 24.0f + slideY, L"任务栏托盘图标管理", iHint, {235, 235, 235, int(expAlpha * 225.0f)});
        } else {
            WCHAR dateStr[40];
            wsprintfW(dateStr, L"%u月%u日 · 周%c", now.wMonth, now.wDay, L"日一二三四五六"[now.wDayOfWeek]);
            s.text(l + 86.0f, t + 24.0f + slideY, dateStr, iHint, {220, 220, 220, int(expAlpha * 180.0f)});
        }

        // System Tray Overflow toggle pill (replaces battery indicator).
        {
            float ht = hoverT[BtnTray], pt = pressT[BtnTray];
            FRect tp = btnRect(BtnTray);
            tp.t += slideY; tp.b += slideY;
            tp = tp.scaledAroundCenter(1.0f - pt * 0.06f);
            int bg = int(expAlpha * (lerpi(20, 48, ht) + lerpi(0, 20, pt)));
            s.fillRoundRect(tp, 11.0f, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 10)});
            s.strokeRoundRect(tp, 11.0f, 1.0f,
                              {255, 255, 255, int(expAlpha * lerpi(54, 136, ht))},
                              {255, 255, 255, int(expAlpha * 18.0f)});
            if (ripple.active && ripple.id == BtnTray) {
                float rt = ripple.t;
                s.radialGlow(ripple.x, ripple.y, lerpf(6.0f, 40.0f, rt),
                             {255, 255, 255, int((1.0f - rt) * 80.0f)}, &tp, 11.0f);
            }
            s.text((tp.l + tp.r) * 0.5f, (tp.t + tp.b) * 0.5f, L"托盘", iHint,
                   {248, 248, 248, int(expAlpha * lerpi(215, 255, ht))}, DT_CENTER);
        }
        s.text(r - 18.0f, t + 24.0f + slideY, clockStr, iBold, {255, 255, 255, int(expAlpha * 252.0f)}, DT_RIGHT);

        // Middle Frosted Glass Media Control Bar.
        FRect mediaBar{l + 16.0f, t + 44.0f + slideY, r - 16.0f, t + 88.0f + slideY};
        s.fillRoundRect(mediaBar, 14.0f, {255, 255, 255, int(expAlpha * 18.0f)}, {255, 255, 255, int(expAlpha * 9.0f)});
        s.strokeRoundRect(mediaBar, 14.0f, 1.0f, {255, 255, 255, int(expAlpha * 56.0f)}, {255, 255, 255, int(expAlpha * 16.0f)});

        // Animated 5-bar monochrome waveform + NetEase / KuGou track title (clickable to jump to player).
        float my = (mediaBar.t + mediaBar.b) * 0.5f;
        float mht = hoverT[BtnMusic];
        if (musicApp != MusicNone && mht > 0.01f) {
            FRect mb = btnRect(BtnMusic);
            mb.t += slideY; mb.b += slideY;
            s.fillRoundRect(mb, 10.0f, {255, 255, 255, int(expAlpha * mht * 24.0f)},
                            {255, 255, 255, int(expAlpha * mht * 12.0f)});
        }
        float wx = mediaBar.l + 12.0f;
        for (int i = 0; i < 5; ++i) {
            float bh = mediaPlaying
                ? (5.0f + 9.0f * (0.5f + 0.5f * sinf(wavePhase + float(i) * 1.15f)))
                : (4.0f + float((i == 2) ? 6 : (i == 1 || i == 3) ? 3 : 0));
            s.fillRoundRect({wx + i * 4.6f, my - bh * 0.5f, wx + i * 4.6f + 2.6f, my + bh * 0.5f},
                            1.3f, {255, 255, 255, int(expAlpha * (mediaPlaying ? 240.0f : 165.0f))},
                            {215, 215, 215, int(expAlpha * 140.0f)});
        }
        if (musicApp != MusicNone && musicTrack[0]) {
            WCHAR shortTrack[48]{};
            fitText(s.scratchDC, iHint, musicTrack, shortTrack, 48, 86.0f);
            s.text(mediaBar.l + 38.0f, my - 7.5f, shortTrack, iHint,
                   {252, 252, 252, int(expAlpha * lerpi(230, 255, mht))});
            s.text(mediaBar.l + 38.0f, my + 8.5f, musicApp == MusicNetEase ? L"网易云音乐" : L"酷狗音乐",
                   iHint, {205, 205, 205, int(expAlpha * 150.0f)});
        } else {
            LPCWSTR fallback = musicApp == MusicNetEase ? L"网易云音乐"
                             : musicApp == MusicKuGou   ? L"酷狗音乐"
                             : mediaPlaying             ? L"媒体播放"
                                                        : L"媒体控制";
            s.text(mediaBar.l + 42.0f, my, fallback, iHint, {236, 236, 236, int(expAlpha * 208.0f)});
        }

        // Media & Volume circular glass buttons.
        auto drawRoundBtn = [&](int id, LPCWSTR glyph, bool primary) {
            float ht = hoverT[id], pt = pressT[id];
            FRect br = btnRect(id);
            br.t += slideY; br.b += slideY;
            br = br.scaledAroundCenter(1.0f - pt * 0.10f);
            float rBtn = br.h() * 0.5f;
            if (primary) {
                int aTop = int(expAlpha * lerpi(216, 246, ht));
                int aBot = int(expAlpha * lerpi(188, 220, ht));
                s.fillRoundRect(br, rBtn, {255, 255, 255, aTop}, {232, 232, 232, aBot});
                s.strokeRoundRect(br, rBtn, 1.0f, {255, 255, 255, int(expAlpha * 255.0f)}, {255, 255, 255, int(expAlpha * 110.0f)});
            } else {
                int bg = int(expAlpha * (lerpi(14, 44, ht) + lerpi(0, 22, pt)));
                s.fillRoundRect(br, rBtn, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 8)});
                s.strokeRoundRect(br, rBtn, 1.0f, {255, 255, 255, int(expAlpha * lerpi(40, 118, ht))},
                                  {255, 255, 255, int(expAlpha * 14.0f)});
            }
            if (ripple.active && ripple.id == id) {
                float rt = ripple.t;
                RGBA rc = primary ? RGBA{14, 16, 20, int((1.0f - rt) * 55.0f)}
                                  : RGBA{255, 255, 255, int((1.0f - rt) * 80.0f)};
                s.radialGlow(ripple.x, ripple.y, lerpf(6.0f, 26.0f, rt), rc, &br, rBtn);
            }
            RGBA tc = primary ? RGBA{14, 14, 14, int(expAlpha * 245.0f)}
                              : RGBA{255, 255, 255, int(expAlpha * lerpi(205, 255, ht))};
            if (id == BtnPlay) {
                float cx = (br.l + br.r) * 0.5f, cy = (br.t + br.b) * 0.5f;
                if (mediaPlaying) {
                    // Crisp geometric Pause bars (perfectly centered).
                    s.fillRoundRect({cx - 5.2f, cy - 5.8f, cx - 1.8f, cy + 5.8f}, 1.5f, tc, tc);
                    s.fillRoundRect({cx + 1.8f, cy - 5.8f, cx + 5.2f, cy + 5.8f}, 1.5f, tc, tc);
                } else {
                    // Optically centered Play glyph (+1px right).
                    s.text(cx + 1.0f, cy, L"▶", iHint, tc, DT_CENTER);
                }
            } else {
                s.text((br.l + br.r) * 0.5f, (br.t + br.b) * 0.5f, glyph, iHint, tc, DT_CENTER);
            }
        };

        drawRoundBtn(BtnPrev, L"◁", false);
        drawRoundBtn(BtnPlay, L"", true);
        drawRoundBtn(BtnNext, L"▷", false);
        drawRoundBtn(BtnLyrics, L"词", lyricsOn);
        drawRoundBtn(BtnVolDown, L"−", false);
        drawRoundBtn(BtnMute, muted ? L"×" : L"♪", false);
        drawRoundBtn(BtnVolUp, L"+", false);

        // Bottom Qijing Quick-Action Capsules.
        auto drawPillBtn = [&](int id, LPCWSTR labelText, bool primary) {
            float ht = hoverT[id], pt = pressT[id];
            FRect br = btnRect(id);
            br.t += slideY; br.b += slideY;
            br = br.scaledAroundCenter(1.0f - pt * 0.045f);
            float rBtn = 14.0f;
            if (primary) {
                int aTop = int(expAlpha * (lerpi(216, 246, ht) - int(pt * 18.0f)));
                int aBot = int(expAlpha * (lerpi(188, 220, ht) - int(pt * 12.0f)));
                s.fillRoundRect(br, rBtn, {255, 255, 255, clamp255(aTop)}, {232, 232, 232, clamp255(aBot)});
                s.strokeRoundRect(br, rBtn, 1.0f, {255, 255, 255, int(expAlpha * 255.0f)}, {255, 255, 255, int(expAlpha * 110.0f)});
            } else {
                int bg = int(expAlpha * (lerpi(22, 46, ht) + lerpi(0, 18, pt)));
                s.fillRoundRect(br, rBtn, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 10)});
                s.strokeRoundRect(br, rBtn, 1.0f, {255, 255, 255, int(expAlpha * lerpi(62, 132, ht))},
                                  {255, 255, 255, int(expAlpha * 18.0f)});
            }
            if (ripple.active && ripple.id == id) {
                float rt = ripple.t;
                RGBA rc = primary ? RGBA{14, 16, 20, int((1.0f - rt) * 52.0f)}
                                  : RGBA{255, 255, 255, int((1.0f - rt) * 76.0f)};
                s.radialGlow(ripple.x, ripple.y, lerpf(10.0f, 96.0f, rt), rc, &br, rBtn);
            }
            RGBA tc = primary ? RGBA{14, 16, 20, int(expAlpha * 245.0f)}
                              : RGBA{255, 255, 255, int(expAlpha * lerpi(228, 255, ht))};
            s.text((br.l + br.r) * 0.5f, (br.t + br.b) * 0.5f, labelText, iHint, tc, DT_CENTER);
        };

        drawPillBtn(BtnRestore, desktop::taskbar ? L"恢复任务栏" : L"隐藏任务栏", false);
        drawPillBtn(BtnClean, (desktop::taskbar && desktop::icons) ? L"退出净屏" : L"一键净屏", false);
        drawPillBtn(BtnPanel, L"打开面板", false);

        // Whisper-thin glass divider before Quick-Launch App Dock.
        s.fillRoundRect({l + 18.0f, t + 134.0f + slideY, r - 18.0f, t + 135.0f + slideY}, 0.0f,
                        {255, 255, 255, int(expAlpha * 22.0f)}, {255, 255, 255, int(expAlpha * 22.0f)});

        // Quick-Launch Custom App Tiles (up to 7, supports long-press drag-to-reorder) + "+" Add Button.
        auto drawAppTile = [&](int i, bool floating) {
            int bid = BtnApp0 + i;
            float ht = floating ? 1.0f : hoverT[bid];
            float pt = floating ? 0.0f : pressT[bid];
            FRect br = btnRect(bid);
            if (floating) {
                float hw = br.w() * 0.5f;
                br.l = appDragX - hw;
                br.r = appDragX + hw;
                br = br.scaledAroundCenter(1.12f);
                br.t += slideY - 3.0f;
                br.b += slideY - 3.0f;
                s.dropShadow(br, 13.0f, 6.0f, 10.0f, int(expAlpha * 130.0f));
            } else {
                br.t += slideY; br.b += slideY;
                br = br.scaledAroundCenter(1.0f - pt * 0.08f);
            }
            int bg = floating ? int(expAlpha * 62.0f)
                              : int(expAlpha * (lerpi(20, 48, ht) + lerpi(0, 22, pt)));
            s.fillRoundRect(br, 12.0f, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 10)});
            s.strokeRoundRect(br, 12.0f, floating ? 1.4f : 1.0f,
                              {255, 255, 255, int(expAlpha * (floating ? 225.0f : float(lerpi(56, 145, ht))))},
                              {255, 255, 255, int(expAlpha * (floating ? 80.0f : 18.0f))});
            if (!floating && ripple.active && ripple.id == bid) {
                float rt = ripple.t;
                s.radialGlow(ripple.x, ripple.y, lerpf(6.0f, 34.0f, rt),
                             {255, 255, 255, int((1.0f - rt) * 80.0f)}, &br, 12.0f);
            }
            if (apps[i].icon && expAlpha > 0.35f) {
                float isz = floating ? 28.0f : 26.0f * (1.0f - pt * 0.08f);
                float ix = (br.l + br.r - isz) * 0.5f;
                float iy = (br.t + br.b - isz) * 0.5f;
                s.icon(ix, iy, isz, apps[i].icon);
            } else if (apps[i].name[0]) {
                WCHAR ch[2]{apps[i].name[0], 0};
                s.text((br.l + br.r) * 0.5f, (br.t + br.b) * 0.5f, ch, iBody,
                       {255, 255, 255, int(expAlpha * 235.0f)}, DT_CENTER);
            }
        };
        for (int i = 0; i < appCount; ++i) {
            if (appReordering && i == appHoldIdx) continue;
            drawAppTile(i, false);
        }
        if (appReordering && appHoldIdx >= 0 && appHoldIdx < appCount) {
            drawAppTile(appHoldIdx, true);
        }
        if (appCount < maxApps) {
            float ht = hoverT[BtnAddApp], pt = pressT[BtnAddApp];
            FRect br = btnRect(BtnAddApp);
            br.t += slideY; br.b += slideY;
            br = br.scaledAroundCenter(1.0f - pt * 0.08f);
            int bg = int(expAlpha * (lerpi(14, 40, ht) + lerpi(0, 20, pt)));
            s.fillRoundRect(br, 12.0f, {255, 255, 255, bg}, {255, 255, 255, max(0, bg - 8)});
            s.strokeRoundRect(br, 12.0f, 1.0f,
                              {255, 255, 255, int(expAlpha * lerpi(52, 136, ht))},
                              {255, 255, 255, int(expAlpha * 16.0f)});
            if (ripple.active && ripple.id == BtnAddApp) {
                float rt = ripple.t;
                s.radialGlow(ripple.x, ripple.y, lerpf(6.0f, 34.0f, rt),
                             {255, 255, 255, int((1.0f - rt) * 80.0f)}, &br, 12.0f);
            }
            s.text((br.l + br.r) * 0.5f, (br.t + br.b) * 0.5f - 0.5f, L"+", iBold,
                   {255, 255, 255, int(expAlpha * lerpi(190, 255, ht))}, DT_CENTER);
            if (appCount == 0) {
                s.text(br.r + 12.0f, (br.t + br.b) * 0.5f, L"点击 + 快选，或直接拖入软件图标",
                       iHint, {205, 205, 205, int(expAlpha * 165.0f)});
            }
        }

        if (GetFocus() == window) {
            FRect fr = btnRect(keyboardRestore ? BtnRestore : BtnPanel);
            fr.t += slideY; fr.b += slideY;
            s.strokeRoundRect(fr, 14.0f, 1.5f, {255, 255, 255, int(expAlpha * 210.0f)}, {255, 255, 255, int(expAlpha * 140.0f)});
        }
    }
}

void render() {
    if (!window) return;
    float sf = scaleFactor();
    int w = max(1, int(pxf(float(canvasW)) * sf + 0.5f));
    int h = max(1, int(pxf(float(canvasH)) * sf + 0.5f));
    if (w <= 0 || h <= 0) return;
    HDC screen = GetDC(nullptr);
    if (!screen) return;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = w;
    info.bmiHeader.biHeight = -h;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = nullptr;
    void* scratchData = nullptr;
    HBITMAP bmp = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    HBITMAP sbmp = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &scratchData, nullptr, 0);
    if (bmp && sbmp) {
        HDC dc = CreateCompatibleDC(screen);
        HDC sdc = CreateCompatibleDC(screen);
        HGDIOBJ oldB = SelectObject(dc, bmp);
        HGDIOBJ oldS = SelectObject(sdc, sbmp);
        SetBkMode(sdc, TRANSPARENT);
        draw({dc, static_cast<DWORD*>(data), sdc, static_cast<DWORD*>(scratchData), w, h, sf});
        GdiFlush();
        RECT wr{};
        GetWindowRect(window, &wr);
        POINT ptDst{wr.left, wr.top};
        SIZE sz{w, h};
        POINT ptSrc{0, 0};
        BLENDFUNCTION bf{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(window, screen, &ptDst, &sz, dc, &ptSrc, 0, &bf, ULW_ALPHA);
        SelectObject(dc, oldB);
        SelectObject(sdc, oldS);
        DeleteDC(dc);
        DeleteDC(sdc);
    }
    if (bmp) DeleteObject(bmp);
    if (sbmp) DeleteObject(sbmp);
    ReleaseDC(nullptr, screen);
}

void stopAnim() {
    if (animRunning && window) KillTimer(window, Anim);
    animRunning = false;
}

void startAnim() {
    if (!window) return;
    lastTick = GetTickCount64();
    if (!animRunning) animRunning = SetTimer(window, Anim, 16, nullptr) != 0;
}

void showToast(LPCWSTR text, UINT ms) {
    if (!window) return;
    lstrcpynW(toastText, text, 48);
    toastActive = true;
    KillTimer(window, ToastTimer);
    SetTimer(window, ToastTimer, ms, nullptr);
    startAnim();
}

void CALLBACK onMusicTitleEvent(HWINEVENTHOOK, DWORD, HWND w, LONG obj, LONG child, DWORD, DWORD) {
    if (!window || !w || obj != OBJID_WINDOW || child != CHILDID_SELF) return;
    PostMessageW(window, MusicChanged, 0, 0);
}

void syncMusicHook() {
    DWORD pid = 0;
    if (musicHwnd && IsWindow(musicHwnd)) GetWindowThreadProcessId(musicHwnd, &pid);
    if (musicHook && musicPid != pid) {
        UnhookWinEvent(musicHook);
        musicHook = nullptr;
        musicPid = 0;
    }
    if (!musicHook && pid && window) {
        musicPid = pid;
        musicHook = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, nullptr,
                                    onMusicTitleEvent, pid, 0, WINEVENT_OUTOFCONTEXT);
    }
}

void refreshMusic(bool allowToast) {
    MusicScan scan{};
    EnumWindows(visitMusic, reinterpret_cast<LPARAM>(&scan));
    bool realPlaying = (scan.app != MusicNone) ? queryPlayerAudioActive(scan.app) : false;
    bool trackChanged = (scan.app != MusicNone && scan.track[0] && lstrcmpW(scan.track, musicTrack) != 0);
    bool stateChanged = (scan.app != musicApp) || (lstrcmpW(scan.track, musicTrack) != 0) ||
                        (realPlaying != mediaPlaying) || (scan.lyricsVisible != lyricsOn);
    musicApp = scan.app;
    musicHwnd = scan.hwnd;
    lyricsOn = scan.lyricsVisible;
    lstrcpynW(musicTrack, scan.track, 96);
    if (scan.app != MusicNone) mediaPlaying = realPlaying;
    else mediaPlaying = false;
    syncMusicHook();
    if (trackChanged && allowToast && window && alertApp == AppNone && !wantExpanded && !pinnedOpen) {
        WCHAR msg[128]{};
        wsprintfW(msg, L"%s · %s", musicApp == MusicNetEase ? L"网易云" : L"酷狗", musicTrack);
        showToast(msg, 2400);
    } else if (stateChanged && window) {
        if (mediaPlaying) startAnim();
        else render();
    }
}

void onChatAlert(AlertApp app, HWND src) {
    if (!window || app == AppNone) return;
    ULONGLONG now = GetTickCount64();
    // FlashWindowEx fires multiple HSHELL_FLASH events (typically 3-5) for a single message.
    // Debounce repeated flashes from the same app so one message only triggers one clean alert.
    if (alertApp == app && (now - lastAlertTick) < 12000) {
        alertHwnd = src;
        return;
    }
    alertApp = app;
    alertHwnd = src;
    lastAlertTick = now;
    LPCWSTR name = (app == AppWeChat) ? L"微信" : L"QQ";
    lstrcpynW(alertTitle, name, 32);
    wsprintfW(alertDetail, L"%s有新消息", name);
    showToast(alertDetail, 3200);
}

void stepAnim() {
    ULONGLONG now = GetTickCount64();
    float dt = float(now - lastTick) / 1000.0f;
    lastTick = now;
    if (dt <= 0.0f) dt = 0.016f;
    if (dt > 0.04f) dt = 0.04f;

    bool active = false;

    // Damped spring physics (Apple Dynamic Island elastic bounce).
    auto stepSpring = [&](float& pos, float& vel, float target, float stiffness, float damping) {
        float force = (target - pos) * stiffness - vel * damping;
        vel += force * dt;
        pos += vel * dt;
        if (fabsf(target - pos) < 0.002f && fabsf(vel) < 0.008f) {
            pos = target;
            vel = 0.0f;
        } else {
            active = true;
        }
    };

    stepSpring(expandPos, expandVel, (wantExpanded || pinnedOpen) ? 1.0f : 0.0f, 300.0f, 23.0f);
    stepSpring(toastPos, toastVel, toastActive ? 1.0f : 0.0f, 280.0f, 22.0f);

    auto approach = [&](float& v, float target, float speed) {
        float diff = target - v;
        if (fabsf(diff) < 0.003f) v = target;
        else { v += diff * min(1.0f, dt * speed); active = true; }
    };
    for (int i = BtnPrev; i <= BtnTray; ++i) {
        approach(hoverT[i], hot == i ? 1.0f : 0.0f, hot == i ? 18.0f : 12.0f);
        approach(pressT[i], down == i ? 1.0f : 0.0f, down == i ? 28.0f : 16.0f);
    }
    if (ripple.active) {
        ripple.t += dt * 3.2f;
        if (ripple.t >= 1.0f) ripple.active = false;
        else active = true;
    }
    if (mediaPlaying && (expandPos > 0.05f || !fullscreen)) {
        wavePhase += dt * 7.5f;
        if (wavePhase > 62.8318f) wavePhase -= 62.8318f;
        active = true;
    }

    if (!active) stopAnim();
    render();
}

void tick() {
    KillTimer(window, Clock);
    if (fullscreen || arranging) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    SetTimer(window, Clock, 60000 - t.wSecond * 1000 - t.wMilliseconds, nullptr);
    render();
}

void addAppPathAndRefresh(LPCWSTR path) {
    if (addAppPath(path) && window) render();
}

void close() {
    closeTrayPopup();
    if (!window) return;
    stopAnim();
    KillTimer(window, CollapseDelay);
    KillTimer(window, ToastTimer);
    KillTimer(window, MusicSyncTimer);
    KillTimer(window, TrayPosTimer);
    KillTimer(window, AppHoldTimer);
    KillTimer(window, HoverGuardTimer);
    appHoldIdx = -1;
    appReordering = false;
    HWND old = window;
    window = nullptr;
    if (musicHook) {
        UnhookWinEvent(musicHook);
        musicHook = nullptr;
        musicPid = 0;
    }
    if (shellHooked) {
        DeregisterShellHookWindow(old);
        shellHooked = false;
    }
    if (registered) {
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.hWnd = old;
        registered = false;
        SHAppBarMessage(ABM_REMOVE, &data);
    }
    DestroyWindow(old);
    freeFonts();
    freeAppIcons();
    hot = down = 0;
    dragCandidate = dragging = false;
    clearAlert();
    musicApp = MusicNone; musicHwnd = nullptr; musicTrack[0] = 0;
    wantExpanded = pinnedOpen = toastActive = false;
    expandPos = expandVel = toastPos = toastVel = 0.0f;
    for (int i = 0; i < 22; ++i) hoverT[i] = pressT[i] = 0.0f;
    ripple.active = false;
    fullscreen = arranging = keyboardRestore = false;
}

bool position() {
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    float sf = scaleFactor();
    int w = max(1, int(pxf(float(canvasW)) * sf + 0.5f));
    int h = max(1, int(pxf(float(canvasH)) * sf + 0.5f));
    int x = customPos ? posX : (screenW - w) / 2;
    int y = customPos ? posY : 0;
    int minX = -int(pxf(90.0f) * sf), maxX = screenW - w + int(pxf(90.0f) * sf);
    int minY = 0, maxY = max(0, screenH - int(pxf(60.0f) * sf));
    if (x < minX) x = minX;
    if (x > maxX) x = maxX;
    if (y < minY) y = minY;
    if (y > maxY) y = maxY;
    posX = x; posY = y;
    length = canvasW;
    return SetWindowPos(window, fullscreen ? HWND_BOTTOM : HWND_TOPMOST, x, y, w, h,
                        SWP_NOACTIVATE | (arranging ? 0 : SWP_SHOWWINDOW)) != 0;
}

void adjustScale(int deltaPct) {
    int next = islandScalePct + deltaPct;
    if (next < 70) next = 70;
    if (next > 140) next = 140;
    if (next == islandScalePct) return;
    if (customPos && window) {
        RECT wr{};
        GetWindowRect(window, &wr);
        int oldCenter = (wr.left + wr.right) / 2;
        int newW = max(1, int(pxf(float(canvasW)) * (float(next) / 100.0f) + 0.5f));
        posX = oldCenter - newW / 2;
    }
    islandScalePct = next;
    if (window) {
        position();
        WCHAR msg[32];
        wsprintfW(msg, L"尺寸 %d%%", islandScalePct);
        showToast(msg, 1200);
        render();
    }
    if (desktop::panel) InvalidateRect(desktop::panel, nullptr, FALSE);
}

void update() {
    topFailed = false;
    if (!useTop) {
        close();
        return;
    }
    if (window || positioning) {
        render();
        return;
    }
    window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, cls, L"栖景 · 灵动岛",
                             WS_POPUP, 0, 0, px(canvasW), px(canvasH),
                             nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (window) {
        backdrop = true;
        APPBARDATA data{};
        data.cbSize = sizeof(data);
        data.hWnd = window;
        data.uCallbackMessage = Notify;
        positioning = true;
        // Register as AppBar (without ABM_SETPOS) purely for zero-polling ABN_FULLSCREENAPP notifications.
        registered = SHAppBarMessage(ABM_NEW, &data) != 0;
        bool placed = registered && position();
        positioning = false;
        if (placed) {
            DragAcceptFiles(window, TRUE);
            if (!shellHookMsg) shellHookMsg = RegisterWindowMessageW(L"SHELLHOOK");
            shellHooked = RegisterShellHookWindow(window) != 0;
            expandPos = 0.0f; expandVel = 0.0f;
            toastPos = 0.0f; toastVel = 0.0f;
            loadApps();
            refreshMusic(false);
            tick();
            if (desktop::taskbar) showToast(L"任务栏已隐藏");
            return;
        }
        close();
    }
    topFailed = true;
}

int target(LPARAM lp) {
    float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
    float x = float(GET_X_LPARAM(lp)) * inv;
    float y = float(GET_Y_LPARAM(lp)) * inv;
    if (expandPos > 0.55f) {
        for (int i = BtnPrev; i <= BtnTray; ++i) {
            if (i == BtnAlert && alertApp == AppNone) continue;
            if (i == BtnMusic && musicApp == MusicNone) continue;
            if (i >= BtnApp0 && i < BtnApp0 + maxApps && (i - BtnApp0) >= appCount) continue;
            if (i == BtnAddApp && appCount >= maxApps) continue;
            FRect r = btnRect(i);
            if (x >= r.l && x <= r.r && y >= r.t && y <= r.b) return i;
        }
    }
    return BtnNone;
}

bool inIsland(POINT clientPt) {
    float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
    float x = float(clientPt.x) * inv;
    float y = float(clientPt.y) * inv;
    FRect r = currentIslandRect();
    return x >= r.l && x <= r.r && y >= r.t && y <= r.b;
}

bool isCursorOverIsland() {
    if (!window) return false;
    POINT pt{};
    if (!GetCursorPos(&pt)) return false;
    POINT cp = pt;
    ScreenToClient(window, &cp);
    if (inIsland(cp)) return true;
    if (trayWin && IsWindowVisible(trayWin)) {
        RECT tr{};
        if (GetWindowRect(trayWin, &tr) && PtInRect(&tr, pt)) return true;
    }
    return false;
}

void collapseIsland() {
    if (!window) return;
    KillTimer(window, CollapseDelay);
    KillTimer(window, HoverGuardTimer);
    wantExpanded = false;
    pinnedOpen = false;
    hot = 0;
    startAnim();
}

void triggerBtn(int id) {
    switch (id) {
    case BtnPrev:    sendMediaKey(VK_MEDIA_PREV_TRACK); SetTimer(window, MusicSyncTimer, 600, nullptr); break;
    case BtnPlay:    mediaPlaying = !mediaPlaying; sendMediaKey(VK_MEDIA_PLAY_PAUSE); SetTimer(window, MusicSyncTimer, 1450, nullptr); startAnim(); break;
    case BtnNext:    sendMediaKey(VK_MEDIA_NEXT_TRACK); SetTimer(window, MusicSyncTimer, 600, nullptr); break;
    case BtnLyrics:  lyricsOn = !lyricsOn; sendLyricsHotkey(); SetTimer(window, MusicSyncTimer, 350, nullptr); startAnim(); break;
    case BtnTray:    toggleSystemTray(); break;
    case BtnVolDown: muted = false; sendMediaKey(VK_VOLUME_DOWN); break;
    case BtnMute:    muted = !muted; sendMediaKey(VK_VOLUME_MUTE); startAnim(); break;
    case BtnVolUp:   muted = false; sendMediaKey(VK_VOLUME_UP); break;
    case BtnRestore: action(desktop::panel, Bar); break;
    case BtnClean:   action(desktop::panel, Clean); break;
    case BtnPanel:   openPanel(desktop::panel); collapseIsland(); break;
    case BtnAlert:   jumpToAlert(); collapseIsland(); break;
    case BtnMusic:   jumpToMusic(); collapseIsland(); break;
    case BtnAddApp:  addCustomApp(); render(); break;
    default:
        if (id >= BtnApp0 && id < BtnApp0 + appCount) {
            launchApp(id - BtnApp0);
            collapseIsland();
        }
        break;
    }
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (w != window) return DefWindowProcW(w, msg, wp, lp);
    if (shellHookMsg && msg == shellHookMsg) {
        HWND src = reinterpret_cast<HWND>(lp);
        if (wp == HSHELL_FLASH && src && src != GetForegroundWindow()) {
            AlertApp app = detectChatApp(src);
            if (app != AppNone) onChatAlert(app, src);
        } else if ((wp == HSHELL_REDRAW || wp == HSHELL_WINDOWCREATED || wp == HSHELL_WINDOWDESTROYED) && src) {
            if (src == musicHwnd || detectMusicApp(src) != MusicNone) {
                refreshMusic(wp == HSHELL_REDRAW);
            }
        } else if ((wp == HSHELL_WINDOWACTIVATED || wp == HSHELL_RUDEAPPACTIVATED) && alertApp != AppNone && src) {
            if (src == alertHwnd || detectChatApp(src) == alertApp) {
                clearAlert();
                toastActive = false;
                startAnim();
            }
        }
        return 0;
    }
    switch (msg) {
    case WM_NCHITTEST: {
        POINT pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        ScreenToClient(w, &pt);
        return inIsland(pt) ? HTCLIENT : HTTRANSPARENT;
    }
    case Notify:
        if (wp == ABN_POSCHANGED && !positioning) PostMessageW(w, Reposition, 0, 0);
        if (wp == ABN_FULLSCREENAPP) {
            fullscreen = lp != 0;
            ShowWindow(w, (fullscreen || arranging) ? SW_HIDE : SW_SHOWNOACTIVATE);
            if (fullscreen) {
                wantExpanded = pinnedOpen = false;
                stopAnim();
            } else {
                tick();
            }
        }
        if (wp == ABN_WINDOWARRANGE) {
            arranging = lp != 0;
            ShowWindow(w, (fullscreen || arranging) ? SW_HIDE : SW_SHOWNOACTIVATE);
            tick();
        }
        return 0;
    case Reposition:
        if (!positioning) {
            positioning = true;
            if (!position()) {
                close();
                topFailed = true;
                InvalidateRect(desktop::panel, nullptr, FALSE);
            } else render();
            positioning = false;
        }
        return 0;
    case MusicChanged:
        refreshMusic(true);
        return 0;
    case WM_TIMECHANGE: case WM_POWERBROADCAST: tick(); return TRUE;
    case WM_TIMER:
        if (wp == Clock) tick();
        if (wp == Anim) stepAnim();
        if (wp == CollapseDelay) {
            KillTimer(w, CollapseDelay);
            if (!dragging && !appReordering && !pickingApp && !trayWin && !isCursorOverIsland()) {
                collapseIsland();
            }
        }
        if (wp == HoverGuardTimer) {
            if (!wantExpanded && !pinnedOpen) {
                KillTimer(w, HoverGuardTimer);
            } else if (!dragging && !appReordering && !pickingApp && !trayWin && !isCursorOverIsland()) {
                collapseIsland();
            }
        }
        if (wp == ToastTimer) {
            KillTimer(w, ToastTimer);
            toastActive = false;
            startAnim();
        }
        if (wp == MusicSyncTimer) {
            KillTimer(w, MusicSyncTimer);
            refreshMusic(false);
        }
        if (wp == TrayPosTimer) {
            if (placeSystemTrayBesideIsland() || ++trayPosTries >= 6) {
                KillTimer(w, TrayPosTimer);
            }
        }
        if (wp == AppHoldTimer) {
            KillTimer(w, AppHoldTimer);
            if (appHoldIdx >= 0 && appHoldIdx < appCount && !appReordering) {
                appReordering = true;
                FRect br = btnRect(BtnApp0 + appHoldIdx);
                appDragX = (br.l + br.r) * 0.5f;
                render();
            }
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(w, &ps);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (appHoldIdx >= 0 && appHoldIdx < appCount) {
            float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
            float lx = float(GET_X_LPARAM(lp)) * inv;
            if (!appReordering && fabsf(lx - appHoldStartX) >= 8.0f) {
                KillTimer(w, AppHoldTimer);
                appReordering = true;
            }
            if (appReordering) {
                float cx = float(canvasW) * 0.5f;
                float l = cx - expandedW * 0.5f;
                float minX = l + 37.0f;
                float maxX = l + 37.0f + float(max(0, appCount - 1)) * 53.0f;
                appDragX = max(minX, min(maxX, lx));
                int targetIdx = int((appDragX - (l + 16.0f)) / 53.0f);
                if (targetIdx < 0) targetIdx = 0;
                if (targetIdx >= appCount) targetIdx = appCount - 1;
                if (targetIdx != appHoldIdx) {
                    QuickApp moved = apps[appHoldIdx];
                    if (targetIdx > appHoldIdx) {
                        for (int i = appHoldIdx; i < targetIdx; ++i) apps[i] = apps[i + 1];
                    } else {
                        for (int i = appHoldIdx; i > targetIdx; --i) apps[i] = apps[i - 1];
                    }
                    apps[targetIdx] = moved;
                    appHoldIdx = targetIdx;
                    down = BtnApp0 + appHoldIdx;
                    hot = down;
                }
                SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
                render();
                return 0;
            }
        }
        if (dragCandidate) {
            POINT cur{};
            GetCursorPos(&cur);
            int dx = cur.x - dragStartCursor.x;
            int dy = cur.y - dragStartCursor.y;
            if (!dragging && (abs(dx) >= 5 || abs(dy) >= 5)) dragging = true;
            if (dragging) {
                int screenW = GetSystemMetrics(SM_CXSCREEN);
                int screenH = GetSystemMetrics(SM_CYSCREEN);
                int cw = px(canvasW);
                int nx = dragStartWin.x + dx;
                int ny = dragStartWin.y + dy;
                int minX = -px(90), maxX = screenW - cw + px(90);
                int minY = 0, maxY = max(0, screenH - px(60));
                if (nx < minX) nx = minX;
                if (nx > maxX) nx = maxX;
                if (ny < minY) ny = minY;
                if (ny > maxY) ny = maxY;
                customPos = true;
                posX = nx; posY = ny;
                SetWindowPos(w, nullptr, nx, ny, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
                return 0;
            }
        }
        KillTimer(w, CollapseDelay);
        if (!wantExpanded) {
            wantExpanded = true;
            SetTimer(w, HoverGuardTimer, 300, nullptr);
            refreshMusic(false);
            startAnim();
        }
        TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, w, 0};
        TrackMouseEvent(&t);
        int id = target(lp);
        if (hot != id) {
            hot = id;
            startAnim();
        }
        SetCursor(LoadCursorW(nullptr, id ? IDC_HAND : IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:
        hot = 0;
        if (!pinnedOpen && !dragging && !pickingApp && !trayWin) SetTimer(w, CollapseDelay, 220, nullptr);
        startAnim();
        return 0;
    case WM_DROPFILES: {
        HDROP hDrop = reinterpret_cast<HDROP>(wp);
        UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
        int added = 0;
        WCHAR lastName[64]{};
        for (UINT i = 0; i < count && appCount < maxApps; ++i) {
            WCHAR path[MAX_PATH]{};
            if (DragQueryFileW(hDrop, i, path, MAX_PATH) && addAppPath(path)) {
                lstrcpynW(lastName, apps[appCount - 1].name, 64);
                ++added;
            }
        }
        DragFinish(hDrop);
        if (added > 0) {
            WCHAR toast[80];
            if (added == 1) wsprintfW(toast, L"已添加 %s", lastName);
            else wsprintfW(toast, L"已添加 %d 个软件", added);
            showToast(toast, 1800);
            render();
        }
        return 0;
    }
    case WM_RBUTTONUP: {
        int id = target(lp);
        if (id >= BtnApp0 && id < BtnApp0 + appCount) {
            int idx = id - BtnApp0;
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 1, L"打开");
            AppendMenuW(m, MF_STRING, 2, L"从灵动岛移除");
            POINT p{};
            GetCursorPos(&p);
            pickingApp = true;
            SetForegroundWindow(w);
            int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, w, nullptr);
            DestroyMenu(m);
            pickingApp = false;
            if (cmd == 1) launchApp(idx);
            else if (cmd == 2) { removeApp(idx); render(); }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        short delta = GET_WHEEL_DELTA_WPARAM(wp);
        if (delta != 0) adjustScale(delta > 0 ? 10 : -10);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        if (target(lp) == BtnNone) {
            customPos = false;
            position();
            showToast(L"已重置顶部居中", 1400);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int id = target(lp);
        down = id;
        keyboardRestore = (id == BtnRestore);
        if (id) {
            SetCapture(w);
            ripple.active = true;
            ripple.id = id;
            float inv = 96.0f / (float(max(96, dpi)) * scaleFactor());
            ripple.x = float(GET_X_LPARAM(lp)) * inv;
            ripple.y = float(GET_Y_LPARAM(lp)) * inv;
            ripple.t = 0.0f;
            if (id >= BtnApp0 && id < BtnApp0 + appCount) {
                appHoldIdx = id - BtnApp0;
                appReordering = false;
                appHoldStartX = ripple.x;
                appDragX = ripple.x;
                SetTimer(w, AppHoldTimer, 240, nullptr);
            }
            startAnim();
        } else {
            dragCandidate = true;
            dragging = false;
            GetCursorPos(&dragStartCursor);
            RECT wr{};
            GetWindowRect(w, &wr);
            dragStartWin = {wr.left, wr.top};
            SetCapture(w);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int id = down;
        bool wasReordering = appReordering;
        bool wasDragCandidate = dragCandidate;
        bool wasDragging = dragging;
        KillTimer(w, AppHoldTimer);
        appHoldIdx = -1;
        appReordering = false;
        dragCandidate = dragging = false;
        down = 0;
        ReleaseCapture();
        if (wasReordering) {
            saveApps();
            render();
        } else {
            startAnim();
            if (id && target(lp) == id) {
                triggerBtn(id);
            } else if (wasDragCandidate && !wasDragging) {
                if (expandPos < 0.35f && alertApp != AppNone) {
                    jumpToAlert();
                    startAnim();
                } else if (wantExpanded) {
                    collapseIsland();
                } else {
                    wantExpanded = true;
                    SetTimer(w, HoverGuardTimer, 300, nullptr);
                    refreshMusic(false);
                    startAnim();
                }
            }
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
        KillTimer(w, AppHoldTimer);
        if (appReordering) saveApps();
        appHoldIdx = -1;
        appReordering = false;
        down = 0;
        dragCandidate = dragging = false;
        startAnim();
        return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: render(); return 0;
    case WM_KEYDOWN:
        if (wp == VK_TAB) {
            wantExpanded = true;
            keyboardRestore = !keyboardRestore;
            startAnim();
        }
        if (wp == VK_ESCAPE) {
            pinnedOpen = wantExpanded = false;
            openPanel(desktop::panel);
        }
        if (wp == VK_SPACE || wp == VK_RETURN) {
            if (keyboardRestore) action(desktop::panel, ShowBar);
            else openPanel(desktop::panel);
        }
        return 0;
    case WM_CLOSE: action(desktop::panel, ShowBar); return 0;
    }
    return DefWindowProcW(w, msg, wp, lp);
}
}
