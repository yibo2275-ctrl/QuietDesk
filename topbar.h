#pragma once

void action(HWND, int);
void openPanel(HWND);

namespace topbar {
constexpr auto cls = L"Qijing.Topbar.9E4345FC";
constexpr UINT Notify = WM_APP + 11, Reposition = WM_APP + 12, MusicChanged = WM_APP + 13;
constexpr UINT_PTR Clock = 2, Anim = 4, CollapseDelay = 5, ToastTimer = 6, MusicSyncTimer = 7;
HWND window;
bool registered, backdrop, fullscreen, arranging, positioning, keyboardRestore;
int length, hot, down;

// Fixed layered canvas size (logical px) large enough for expanded card + drop shadow + spring overshoot.
constexpr int canvasW = 440, canvasH = 176;
constexpr float padTop = 10.0f;

// Island geometry targets (logical px).
constexpr float compactW = 286.0f, compactH = 48.0f, compactR = 24.0f;
constexpr float toastW = 344.0f;
constexpr float expandedW = 396.0f, expandedH = 140.0f, expandedR = 28.0f;

// Interactive hit zones in expanded mode (1..10).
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
    BtnMusic = 11
};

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
bool muted = false;

// Second-order damped spring state for Apple-like elastic morphing.
float expandPos = 0.0f, expandVel = 0.0f;
float toastPos = 0.0f, toastVel = 0.0f;
bool toastActive = false;
WCHAR toastText[48]{};
float wavePhase = 0.0f;

float hoverT[12]{}, pressT[12]{};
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
                                        if (peak > 0.0005f) playing = true;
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
    // Skip generic idle/auxiliary window titles.
    if (!lstrcmpiW(raw, L"网易云音乐") || !lstrcmpiW(raw, L"酷狗音乐") ||
        !lstrcmpiW(raw, L"桌面歌词") || !lstrcmpiW(raw, L"迷你模式") ||
        !lstrcmpiW(raw, L"KuGou") || !lstrcmpiW(raw, L"CloudMusic"))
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
};

BOOL CALLBACK visitMusic(HWND w, LPARAM lp) {
    auto& scan = *reinterpret_cast<MusicScan*>(lp);
    if (!IsWindowVisible(w) && !IsIconic(w)) return TRUE;
    int tlen = GetWindowTextLengthW(w);
    if (tlen <= 0 || tlen > 200) return TRUE;
    MusicApp app = detectMusicApp(w);
    if (app == MusicNone) return TRUE;
    WCHAR raw[128]{};
    GetWindowTextW(w, raw, 128);
    WCHAR cleaned[96]{};
    if (cleanTrackTitle(raw, cleaned, 96)) {
        scan.app = app;
        scan.hwnd = w;
        lstrcpynW(scan.track, cleaned, 96);
        return FALSE;
    }
    if (scan.app == MusicNone) {
        // Remember running player window even when idle/paused with generic title.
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
        SetForegroundWindow(musicHwnd);
    }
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
    case BtnPrev:    return {l + 162.0f, t + 50.0f, l + 192.0f, t + 80.0f};
    case BtnPlay:    return {l + 197.0f, t + 48.0f, l + 231.0f, t + 82.0f};
    case BtnNext:    return {l + 236.0f, t + 50.0f, l + 266.0f, t + 80.0f};
    case BtnVolDown: return {l + 278.0f, t + 52.0f, l + 306.0f, t + 80.0f};
    case BtnMute:    return {l + 311.0f, t + 52.0f, l + 339.0f, t + 80.0f};
    case BtnVolUp:   return {l + 344.0f, t + 52.0f, l + 372.0f, t + 80.0f};
    case BtnRestore: return {l + 16.0f,  t + 96.0f, l + 152.0f, t + 126.0f};
    case BtnClean:   return {l + 160.0f, t + 96.0f, l + 266.0f, t + 126.0f};
    case BtnPanel:   return {l + 274.0f, t + 96.0f, l + 380.0f, t + 126.0f};
    case BtnAlert:   return {l + 84.0f,  t + 11.0f, l + 258.0f, t + 37.0f};
    case BtnMusic:   return {l + 18.0f,  t + 46.0f, l + 156.0f, t + 86.0f};
    default:         return {0, 0, 0, 0};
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
    RGBA bodyTop = contrast ? RGBA{8, 8, 8, 255} : RGBA{6, 6, 6, 208};
    RGBA bodyBot = contrast ? RGBA{4, 4, 4, 255} : RGBA{0, 0, 0, 232};
    s.fillRoundRect(island, rad, bodyTop, bodyBot);

    // Crisp pure-white upper glass reflection sheen clipped inside the island.
    if (!contrast) {
        s.radialGlow((island.l + island.r) * 0.5f, island.t - 8.0f, island.w() * 0.55f,
                     {255, 255, 255, lerpi(36, 28, e)}, &island, rad);
        s.radialGlow(island.r - 24.0f, island.t + 10.0f, 90.0f,
                     {255, 255, 255, 20}, &island, rad);
    }

    // Razor-sharp pure-white directional specular glass rim.
    s.strokeRoundRect(island, rad, 1.0f,
                      {255, 255, 255, contrast ? 220 : 122},
                      {255, 255, 255, contrast ? 160 : 28});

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
        } else {
            WCHAR dateStr[40];
            wsprintfW(dateStr, L"%u月%u日 · 周%c", now.wMonth, now.wDay, L"日一二三四五六"[now.wDayOfWeek]);
            s.text(l + 86.0f, t + 24.0f + slideY, dateStr, iHint, {220, 220, 220, int(expAlpha * 180.0f)});
        }

        // Optional laptop battery indicator (zero overhead Win32 call).
        SYSTEM_POWER_STATUS sps{};
        if (GetSystemPowerStatus(&sps) && sps.BatteryFlag != 128 && sps.BatteryLifePercent <= 100) {
            WCHAR bat[16];
            wsprintfW(bat, sps.ACLineStatus == 1 ? L"+%u%%" : L"%u%%", sps.BatteryLifePercent);
            FRect bp{r - 118.0f, t + 14.0f + slideY, r - 72.0f, t + 34.0f + slideY};
            s.fillRoundRect(bp, 10.0f, {255, 255, 255, int(expAlpha * 20.0f)}, {255, 255, 255, int(expAlpha * 10.0f)});
            s.strokeRoundRect(bp, 10.0f, 1.0f, {255, 255, 255, int(expAlpha * 48.0f)}, {255, 255, 255, int(expAlpha * 16.0f)});
            s.text((bp.l + bp.r) * 0.5f, (bp.t + bp.b) * 0.5f, bat, iHint,
                   {235, 240, 248, int(expAlpha * 210.0f)}, DT_CENTER);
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
            fitText(s.scratchDC, iHint, musicTrack, shortTrack, 48, 98.0f);
            s.text(mediaBar.l + 40.0f, my - 7.5f, shortTrack, iHint,
                   {252, 252, 252, int(expAlpha * lerpi(230, 255, mht))});
            s.text(mediaBar.l + 40.0f, my + 8.5f, musicApp == MusicNetEase ? L"网易云音乐" : L"酷狗音乐",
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

        drawPillBtn(BtnRestore, desktop::taskbar ? L"恢复任务栏" : L"隐藏任务栏", true);
        drawPillBtn(BtnClean, (desktop::taskbar && desktop::icons) ? L"退出净屏" : L"一键净屏", false);
        drawPillBtn(BtnPanel, L"打开面板", false);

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

void showToast(LPCWSTR text, UINT ms = 1500) {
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
    bool stateChanged = (scan.app != musicApp) || (lstrcmpW(scan.track, musicTrack) != 0) || (realPlaying != mediaPlaying);
    musicApp = scan.app;
    musicHwnd = scan.hwnd;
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
    for (int i = BtnPrev; i <= BtnMusic; ++i) {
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

void close() {
    if (!window) return;
    stopAnim();
    KillTimer(window, CollapseDelay);
    KillTimer(window, ToastTimer);
    KillTimer(window, MusicSyncTimer);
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
    hot = down = 0;
    dragCandidate = dragging = false;
    clearAlert();
    musicApp = MusicNone; musicHwnd = nullptr; musicTrack[0] = 0;
    wantExpanded = pinnedOpen = toastActive = false;
    expandPos = expandVel = toastPos = toastVel = 0.0f;
    for (int i = 0; i < 12; ++i) hoverT[i] = pressT[i] = 0.0f;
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
            if (!shellHookMsg) shellHookMsg = RegisterWindowMessageW(L"SHELLHOOK");
            shellHooked = RegisterShellHookWindow(window) != 0;
            expandPos = 0.0f; expandVel = 0.0f;
            toastPos = 0.0f; toastVel = 0.0f;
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
        for (int i = BtnPrev; i <= BtnMusic; ++i) {
            if (i == BtnAlert && alertApp == AppNone) continue;
            if (i == BtnMusic && musicApp == MusicNone) continue;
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

void triggerBtn(int id) {
    switch (id) {
    case BtnPrev:    sendMediaKey(VK_MEDIA_PREV_TRACK); SetTimer(window, MusicSyncTimer, 450, nullptr); break;
    case BtnPlay:    mediaPlaying = !mediaPlaying; sendMediaKey(VK_MEDIA_PLAY_PAUSE); SetTimer(window, MusicSyncTimer, 650, nullptr); startAnim(); break;
    case BtnNext:    sendMediaKey(VK_MEDIA_NEXT_TRACK); SetTimer(window, MusicSyncTimer, 450, nullptr); break;
    case BtnVolDown: muted = false; sendMediaKey(VK_VOLUME_DOWN); break;
    case BtnMute:    muted = !muted; sendMediaKey(VK_VOLUME_MUTE); startAnim(); break;
    case BtnVolUp:   muted = false; sendMediaKey(VK_VOLUME_UP); break;
    case BtnRestore: action(desktop::panel, Bar); break;
    case BtnClean:   action(desktop::panel, Clean); break;
    case BtnPanel:   openPanel(desktop::panel); break;
    case BtnAlert:   jumpToAlert(); startAnim(); break;
    case BtnMusic:   jumpToMusic(); break;
    default: break;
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
            wantExpanded = false;
            startAnim();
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
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        BeginPaint(w, &ps);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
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
        if (!pinnedOpen && !dragging) SetTimer(w, CollapseDelay, 220, nullptr);
        startAnim();
        return 0;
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
        bool wasDragCandidate = dragCandidate;
        bool wasDragging = dragging;
        dragCandidate = dragging = false;
        down = 0;
        ReleaseCapture();
        startAnim();
        if (id && target(lp) == id) {
            triggerBtn(id);
        } else if (wasDragCandidate && !wasDragging) {
            if (expandPos < 0.35f && alertApp != AppNone) {
                jumpToAlert();
                startAnim();
            } else {
                pinnedOpen = !pinnedOpen;
                wantExpanded = pinnedOpen;
                startAnim();
            }
        }
        return 0;
    }
    case WM_CAPTURECHANGED:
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
