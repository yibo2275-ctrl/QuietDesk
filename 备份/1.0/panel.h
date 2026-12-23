#pragma once

enum Action { Bar = 1, Icons, Clean, Panel, Restore, Collapse, Quit };
constexpr int width = 480, height = 384;
const RECT areas[] = {
    {}, {22,184,458,252}, {22,252,458,320}, {28,108,238,150},
    {22,330,312,374}, {344,330,458,374}, {397,10,433,46}, {433,10,469,46}
};
int dpi, hover, pressed, focus;
bool keys[5];
HFONT body, hintFont, bold, title;
HBITMAP lake;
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
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Microsoft YaHei UI");
}

void box(HDC dc, RECT r, COLORREF c, int radius = 0) {
    r = scaled(r);
    SetDCBrushColor(dc, c);
    if (radius) RoundRect(dc, r.left, r.top, r.right, r.bottom, px(radius*2), px(radius*2));
    else FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}

void line(HDC dc, int x, int y, int x2, int y2, COLORREF c) {
    HPEN pen = CreatePen(PS_SOLID, px(2), c);
    auto old = SelectObject(dc, pen);
    MoveToEx(dc, px(x), px(y), nullptr);
    LineTo(dc, px(x2), px(y2));
    SelectObject(dc, old);
    DeleteObject(pen);
}

void label(HDC dc, int x, int y, LPCWSTR text, HFONT face, COLORREF color) {
    SelectObject(dc, face);
    SetTextColor(dc, color);
    RECT r = scaled({x,y-16,width,y+16});
    DrawTextW(dc, text, -1, &r, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void draw(HDC dc) {
    constexpr COLORREF bg = RGB(14,22,37), card = RGB(24,36,55), mint = RGB(133,235,207);
    constexpr COLORREF white = RGB(239,246,255), muted = RGB(171,192,216), ink = RGB(13,39,50);
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetBkMode(dc, TRANSPARENT);
    HDC src = CreateCompatibleDC(dc);
    SelectObject(src, lake);
    StretchBlt(dc, 0, 0, px(width), px(184), src, 0, 0, width, 184, SRCCOPY);
    DeleteDC(src);
    box(dc, {0,184,width,height}, bg);
    DrawIconEx(dc, px(26), px(24), logo, px(32), px(32), 0, nullptr, DI_NORMAL);
    label(dc, 68, 39, L"栖景", title, white);
    if (hover == Collapse || hover == Quit)
        box(dc, areas[hover], hover == Quit ? RGB(180,61,75) : RGB(46,76,101), 8);
    line(dc, 409,28,421,28,white);
    line(dc, 446,23,456,33,white);
    line(dc, 456,23,446,33,white);

    bool clean = desktop::taskbar && desktop::icons;
    label(dc, 29, 80, clean ? L"任务栏与图标已隐藏" : L"隐藏任务栏和桌面图标", body, muted);
    box(dc, areas[Clean], pressed == Clean ? RGB(96,198,179) :
        hover == Clean ? RGB(169,250,225) : mint, 10);
    label(dc, 44, 129, clean ? L"退出净屏" : L"一键净屏", bold, ink);
    label(dc, 123, 129, keys[Clean] ? L"Ctrl + Alt + F10" : L"快捷键冲突", hintFont, RGB(30,79,83));

    box(dc, {22,184,458,320}, card, 15);
    for (int id : {Bar, Icons}) {
        int y = id == Bar ? 218 : 286;
        bool on = id == Bar ? desktop::taskbar : desktop::icons;
        if (hover == id) box(dc, areas[id], RGB(32,48,70), 14);
        if (id == Bar) {
            box(dc, {44,y-9,68,y+9}, mint, 3);
            box(dc, {46,y-7,66,y+3}, card, 1);
            box(dc, {49,y+5,53,y+7}, card);
        } else {
            for (int x : {45,57}) for (int dy : {-11,1})
                box(dc, {x,y+dy,x+10,y+dy+10}, RGB(164,176,252), 2);
        }
        label(dc, 85,y, id == Bar ? L"隐藏任务栏" : L"隐藏桌面图标", body, white);
        label(dc, 274,y, !keys[id] ? L"快捷键冲突" :
            id == Bar ? L"Ctrl + Alt + F8" : L"Ctrl + Alt + F9", hintFont, muted);
        box(dc, {394,y-12,438,y+12}, on ? mint : RGB(70,89,115), 12);
        int x = on ? 426 : 406;
        box(dc, {x-9,y-9,x+9,y+9}, on ? ink : white, 9);
    }
    box(dc, {44,251,436,252}, RGB(43,60,81));
    COLORREF hint = hover == Panel ? white : muted;
    label(dc, 29,351,L"收起 / 唤出面板",hintFont,hint);
    label(dc, 139,351,keys[Panel] ? L"Ctrl + Alt + F11" : L"快捷键冲突 · 双击程序唤出",hintFont,hint);
    label(dc, 390,351,L"全部恢复",body,hover == Restore ? white : mint);
    if (focus) {
        RECT r = scaled(areas[focus]);
        InflateRect(&r, -px(2), -px(2));
        DrawFocusRect(dc, &r);
    }
}

void paint(HWND w) {
    PAINTSTRUCT ps;
    HDC dest = BeginPaint(w, &ps);
    HDC dc = CreateCompatibleDC(dest);
    HBITMAP bmp = CreateCompatibleBitmap(dest, px(width), px(height));
    SelectObject(dc, bmp);
    draw(dc);
    BitBlt(dest, 0,0,px(width),px(height),dc,0,0,SRCCOPY);
    DeleteDC(dc);
    DeleteObject(bmp);
    EndPaint(w, &ps);
}
