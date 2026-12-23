#pragma once
#include <math.h>
#include <dwmapi.h>

enum Action { Bar = 1, Icons, Clean, Panel, Top, Restore, Collapse, Quit, ShowBar };
constexpr int width = 480, height = 450;
const RECT areas[] = {
    {}, {20,178,460,246}, {20,246,460,314}, {28,104,266,148},
    {22,393,310,440}, {20,314,460,382}, {339,393,460,440}, {391,15,427,51}, {429,15,465,51}
};
int dpi, hover, pressed, focus;
bool keys[5], useTop, topFailed, retrying, panelGlass, contrast;
HFONT body, hintFont, bold, title;
HBITMAP silk;
HICON logo;

int px(int v) { return MulDiv(v, dpi, 96); }
RECT scaled(RECT r) { return {px(r.left), px(r.top), px(r.right), px(r.bottom)}; }

int hit(LPARAM pos) {
    POINT p{GET_X_LPARAM(pos), GET_Y_LPARAM(pos)};
    for (int i = Bar; i <= Quit; ++i) {
        RECT r = scaled(areas[i]);
        if (PtInRect(&r, p)) return i;
    }
    return 0;
}

HFONT font(int size, int weight) {
    return CreateFontW(-px(size), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
}

// DWMWA_SYSTEMBACKDROP_TYPE is available on Windows 11 build 22621+.
// Older compositors reject it. Leave their client area completely opaque.
bool glass(HWND w) {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    contrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    int dark = 1, kind = contrast ? 1 : 3;
    DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));
    bool enabled = SUCCEEDED(DwmSetWindowAttribute(w, 38, &kind, sizeof(kind))) && !contrast;
    MARGINS margins{enabled ? -1 : 0,0,0,0};
    return SUCCEEDED(DwmExtendFrameIntoClientArea(w, &margins)) && enabled;
}

void label(HDC dc, int x, int y, LPCWSTR text, HFONT face, int shade, int align = DT_LEFT) {
    SelectObject(dc, face);
    if (contrast && shade > 100) shade = 255;
    SetTextColor(dc, RGB(shade,shade,shade));
    RECT r = scaled({x,y-19,x+500,y+19});
    if (align == DT_RIGHT) { r.right = px(x); r.left = 0; }
    if (align == DT_CENTER) { r.left = 0; r.right = px(x*2); }
    DrawTextW(dc, text, -1, &r, align | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
}

// A single temporary DIB per repaint. Antialias only the rounded corners.
struct Surface {
    HDC dc;
    DWORD* pixels;
    int stride, rows;

    void box(RECT rect, int from, int to, int radius) const {
        RECT r = scaled(rect);
        if (r.top < 0 || r.left < 0 || r.bottom > rows || r.right > stride) return;
        int h = r.bottom-r.top, w = r.right-r.left;
        int rad = min(px(radius),min(w,h)/2);
        GdiFlush();
        for (int y=0; y<h; ++y) {
            DWORD* row = pixels + (r.top+y)*stride + r.left;
            int gray = from+(to-from)*y/max(1,h-1);
            int dy = rad-min(y,h-1-y);
            float cut = dy > 0 ? rad-sqrtf(float(rad*rad)-(dy-.5f)*(dy-.5f)) : 0;
            int edge = int(cut);
            for (int x=edge; x<w-edge; ++x) {
                int v = gray;
                if (cut && (x==edge || x==w-edge-1))
                    v += int((int(row[x]&255)-gray)*(cut-edge));
                row[x] = RGB(v,v,v);
            }
        }
    }
};

void drawPanel(const Surface& s) {
    HDC dc = s.dc;
    s.box({0,0,width,height}, 24, 14, 0);
    if (!contrast) {
        HDC src = CreateCompatibleDC(dc);
        SelectObject(src, silk);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc,0,0,nullptr);
        StretchBlt(dc,0,0,px(width),px(180),src,0,0,480,180,SRCCOPY);
        DeleteDC(src);
    }
    DrawIconEx(dc,px(27),px(23),logo,px(36),px(36),0,nullptr,DI_NORMAL);
    label(dc,74,40,L"栖景",title,251);
    label(dc,137,43,L"桌面助手",hintFont,192);
    for (int id : {Collapse,Quit}) {
        int x = id == Quit ? 447 : 409;
        s.box({x-14,19,x+14,47},hover==id ? 119 : 82,40,14);
        s.box({x-13,20,x+13,46},hover==id ? 91 : 49,32,13);
        label(dc,x,32,id==Quit ? L"×" : L"−",bold,240,DT_CENTER);
    }
    bool clean = desktop::taskbar && desktop::icons;
    LPCWSTR note = clean ? L"已进入净屏模式" : L"一键隐藏任务栏与桌面图标";
    if (desktop::taskbar && !desktop::icons) note = L"任务栏隐藏中";
    if (!desktop::taskbar && desktop::icons) note = L"桌面图标隐藏中";
    if (!desktop::barOK || !desktop::iconsOK)
        note = retrying ? L"等待资源管理器就绪…" : L"部分操作失败，请重试";
    else if (topFailed) note = L"顶栏暂不可用，请重新开启";
    else if ((desktop::taskbar || desktop::icons) && !desktop::watch) note = L"仅本次隐藏，系统监听不可用";
    label(dc,29,77,note,body,209);
    s.box(areas[Clean],255,pressed==Clean ? 171 : hover==Clean ? 251 : 215,22);
    label(dc,49,126,clean ? L"退出净屏" : L"一键净屏",bold,16);
    s.box({132,119,133,134},170,170,0);
    label(dc,149,126,keys[Clean] ? L"Ctrl + Alt + F10" : L"快捷键冲突",hintFont,53);

    s.box({20,178,460,382},119,51,24);
    s.box({21,179,459,381},52,26,23);
    for (int id : {Bar,Icons,Top}) {
        int y = (areas[id].top+areas[id].bottom)/2;
        bool on = id == Bar ? desktop::taskbar : id == Icons ? desktop::icons : useTop;
        bool failed = id == Bar ? !desktop::barOK : id == Icons ? !desktop::iconsOK : topFailed;
        if (hover == id) s.box({24,y-30,456,y+30},64,51,20);
        if (id == Icons) {
            for (int x : {43,55}) for (int dy : {-11,1})
                s.box({x,y+dy,x+10,y+dy+10},243,187,3);
        } else {
            s.box({42,y-9,66,y+9},252,182,4);
            s.box({44,y-7,64,y+7},42,42,2);
            int line = id==Bar ? y+3 : y-6;
            s.box({46,line,62,line+3},230,230,1);
        }
        label(dc,82,y,id == Bar ? L"隐藏任务栏" : id == Icons ? L"隐藏桌面图标" : L"隐藏任务栏时显示顶栏",body,248);
        LPCWSTR hint = id == Top ? L"仅主屏" : !keys[id] ? L"快捷键冲突" :
            id == Bar ? L"Ctrl + Alt + F8" : L"Ctrl + Alt + F9";
        if (failed) hint = retrying ? L"等待中" : L"未完成";
        label(dc,376,y,hint,hintFont,188,DT_RIGHT);
        s.box({394,y-13,440,y+13},on ? 255 : 74,on ? 215 : 104,13);
        int x = on ? 427 : 407;
        s.box({x-10,y-10,x+10,y+10},on ? 48 : 255,on ? 8 : 231,10);
    }
    for (int y : {246,314}) s.box({82,y,438,y+1},70,70,0);
    label(dc,30,416,L"收起 / 唤出",hintFont,hover == Panel ? 255 : 195);
    label(dc,118,416,keys[Panel] ? L"Ctrl + Alt + F11" : L"双击程序唤出",hintFont,178);
    s.box({348,398,458,434},hover==Restore ? 113 : 75,48,18);
    s.box({349,399,457,433},hover==Restore ? 66 : 43,28,17);
    label(dc,403,416,L"全部恢复",body,240,DT_CENTER);
    if (focus) {
        RECT r = scaled(areas[focus]);
        InflateRect(&r,-px(2),-px(2));
        DrawFocusRect(dc,&r);
    }
}

void paint(HWND w, bool backdrop, void (*draw)(const Surface&)) {
    PAINTSTRUCT ps;
    HDC dest = BeginPaint(w,&ps);
    RECT r;
    GetClientRect(w,&r);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = r.right;
    info.bmiHeader.biHeight = -r.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* data = nullptr;
    HBITMAP bmp = CreateDIBSection(dest,&info,DIB_RGB_COLORS,&data,nullptr,0);
    if (bmp) {
        HDC dc = CreateCompatibleDC(dest);
        SelectObject(dc,bmp);
        SetBkMode(dc,TRANSPARENT);
        auto pixels = static_cast<DWORD*>(data);
        draw({dc,pixels,r.right,r.bottom});
        GdiFlush();
        // Keep text opaque while letting the system backdrop through darker tones.
        for (int i=0; i<r.right*r.bottom; ++i) {
            DWORD a = backdrop ? min(255u,159u+(pixels[i]&255)) : 255u;
            pixels[i] |= a<<24;
        }
        BitBlt(dest,0,0,r.right,r.bottom,dc,0,0,SRCCOPY);
        DeleteDC(dc);
        DeleteObject(bmp);
    }
    EndPaint(w,&ps);
}
