#pragma once
#include <math.h>
#include <dwmapi.h>

enum Action { Bar = 1, Icons, Clean, Panel, Top, Restore, Collapse, Quit, SizeDown, SizeUp, ShowBar };
constexpr int width = 480, height = 452;
const RECT areas[] = {
    {},
    {22, 172, 458, 240}, // Bar
    {22, 240, 458, 308}, // Icons
    {22, 98, 458, 152},  // Clean (full-width glass hero button)
    {22, 392, 276, 434}, // Panel (collapse/open shortcut pill)
    {22, 308, 458, 376}, // Top
    {344, 392, 458, 434},// Restore
    {392, 18, 424, 50},  // Collapse
    {430, 18, 462, 50},  // Quit
    {278, 329, 304, 355},// SizeDown (-)
    {348, 329, 374, 355} // SizeUp (+)
};
int dpi, hover, pressed, focus;
int islandScalePct = 100;
bool keys[5], useTop = true, topFailed, retrying, panelGlass, contrast;
HFONT body, hintFont, bold, title;
HICON logo;

int px(int v) { return MulDiv(v, dpi, 96); }
float pxf(float v) { return v * float(dpi) / 96.0f; }
RECT scaled(RECT r) { return {px(r.left), px(r.top), px(r.right), px(r.bottom)}; }

int hit(LPARAM pos) {
    POINT p{GET_X_LPARAM(pos), GET_Y_LPARAM(pos)};
    // Check inner stepper buttons before the parent Top row.
    for (int i : {SizeDown, SizeUp}) {
        RECT r = scaled(areas[i]);
        if (PtInRect(&r, p)) return i;
    }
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

// DWMWA_SYSTEMBACKDROP_TYPE (38) = DWMSBT_TRANSIENTWINDOW (3, Acrylic) on Win11 22621+.
// DWMWA_WINDOW_CORNER_PREFERENCE (33) = DWMWCP_ROUND (2) on Win11 22000+.
bool applyCorners(HWND w, bool rounded) {
    int pref = rounded ? 2 : 1; // DWMWCP_ROUND : DWMWCP_DONOTROUND
    return SUCCEEDED(DwmSetWindowAttribute(w, 33, &pref, sizeof(pref)));
}

bool glass(HWND w, bool roundCorners = true) {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    contrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    int dark = 1, kind = contrast ? 1 : 3;
    DwmSetWindowAttribute(w, 20, &dark, sizeof(dark));
    if (roundCorners) applyCorners(w, true);
    bool enabled = SUCCEEDED(DwmSetWindowAttribute(w, 38, &kind, sizeof(kind))) && !contrast;
    MARGINS margins{enabled ? -1 : 0, 0, 0, 0};
    return SUCCEEDED(DwmExtendFrameIntoClientArea(w, &margins)) && enabled;
}

// --- Color & Premultiplied ARGB Software Glass Renderer ---

struct RGBA {
    int r, g, b, a;
};

inline int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline int lerpi(int a, int b, float t) { return clamp255(int(a + (b - a) * t + 0.5f)); }
inline RGBA lerpColor(RGBA a, RGBA b, float t) {
    return {lerpi(a.r, b.r, t), lerpi(a.g, b.g, t), lerpi(a.b, b.b, t), lerpi(a.a, b.a, t)};
}

struct FRect {
    float l, t, r, b;
    float w() const { return r - l; }
    float h() const { return b - t; }
    FRect inset(float dx, float dy) const { return {l + dx, t + dy, r - dx, b - dy}; }
    FRect scaledAroundCenter(float s) const {
        float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
        float hw = (r - l) * 0.5f * s, hh = (b - t) * 0.5f * s;
        return {cx - hw, cy - hh, cx + hw, cy + hh};
    }
};

inline FRect toFRect(RECT r) { return {float(r.left), float(r.top), float(r.right), float(r.bottom)}; }

// Signed distance to a rounded box centered at (0,0) with half-extents (hx, hy) and corner radius rad.
inline float sdRoundBox(float px, float py, float hx, float hy, float rad) {
    float qx = fabsf(px) - hx + rad;
    float qy = fabsf(py) - hy + rad;
    float ox = qx > 0.0f ? qx : 0.0f;
    float oy = qy > 0.0f ? qy : 0.0f;
    float inner = qx > qy ? qx : qy;
    if (inner > 0.0f) inner = 0.0f;
    return sqrtf(ox * ox + oy * oy) + inner - rad;
}

// Blend straight-alpha (sr, sg, sb, sa) over premultiplied BGRA pixel *dst.
inline void blendOver(DWORD& dst, int sr, int sg, int sb, int sa) {
    if (sa <= 0) return;
    if (sa >= 255) {
        dst = (255u << 24) | (DWORD(sr) << 16) | (DWORD(sg) << 8) | DWORD(sb);
        return;
    }
    int inv = 255 - sa;
    int da = (dst >> 24) & 255;
    int dr = (dst >> 16) & 255;
    int dg = (dst >> 8) & 255;
    int db = dst & 255;
    int oa = sa + (da * inv + 127) / 255;
    int or_ = (sr * sa + dr * inv + 127) / 255;
    int og = (sg * sa + dg * inv + 127) / 255;
    int ob = (sb * sa + db * inv + 127) / 255;
    dst = (DWORD(oa > 255 ? 255 : oa) << 24) |
          (DWORD(or_ > 255 ? 255 : or_) << 16) |
          (DWORD(og > 255 ? 255 : og) << 8) |
          DWORD(ob > 255 ? 255 : ob);
}

// Blend premultiplied (pr, pg, pb, pa) over premultiplied BGRA pixel *dst.
inline void blendPremulOver(DWORD& dst, int pr, int pg, int pb, int pa) {
    if (pa <= 0) return;
    if (pa >= 255) {
        dst = (255u << 24) | (DWORD(pr) << 16) | (DWORD(pg) << 8) | DWORD(pb);
        return;
    }
    int inv = 255 - pa;
    int da = (dst >> 24) & 255;
    int dr = (dst >> 16) & 255;
    int dg = (dst >> 8) & 255;
    int db = dst & 255;
    int oa = pa + (da * inv + 127) / 255;
    int or_ = pr + (dr * inv + 127) / 255;
    int og = pg + (dg * inv + 127) / 255;
    int ob = pb + (db * inv + 127) / 255;
    dst = (DWORD(oa > 255 ? 255 : oa) << 24) |
          (DWORD(or_ > 255 ? 255 : or_) << 16) |
          (DWORD(og > 255 ? 255 : og) << 8) |
          DWORD(ob > 255 ? 255 : ob);
}

struct Surface {
    HDC dc;
    DWORD* pixels;
    HDC scratchDC;
    DWORD* scratch;
    int stride, rows;
    float scale = 1.0f;

    float spx(float v) const { return pxf(v) * scale; }

    void fillBackdrop(RGBA top, RGBA bottom, bool opaque) const {
        int h = max(1, rows - 1);
        for (int y = 0; y < rows; ++y) {
            float t = float(y) / float(h);
            RGBA c = lerpColor(top, bottom, t);
            int a = opaque ? 255 : c.a;
            DWORD pr = (c.r * a + 127) / 255;
            DWORD pg = (c.g * a + 127) / 255;
            DWORD pb = (c.b * a + 127) / 255;
            DWORD val = (DWORD(a) << 24) | (pr << 16) | (pg << 8) | pb;
            DWORD* row = pixels + y * stride;
            for (int x = 0; x < stride; ++x) row[x] = val;
        }
    }

    void fillRoundRect(FRect logical, float radius, RGBA top, RGBA bottom) const {
        float l = spx(logical.l), t = spx(logical.t), r = spx(logical.r), b = spx(logical.b);
        float w = r - l, h = b - t;
        if (w <= 0.0f || h <= 0.0f) return;
        float rad = min(spx(radius), min(w, h) * 0.5f);
        float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
        float hx = w * 0.5f, hy = h * 0.5f;
        int x0 = max(0, int(floorf(l - 1.0f)));
        int y0 = max(0, int(floorf(t - 1.0f)));
        int x1 = min(stride, int(ceilf(r + 1.0f)));
        int y1 = min(rows, int(ceilf(b + 1.0f)));
        float invH = 1.0f / max(1.0f, h);
        float inL = l + rad + 1.0f, inR = r - rad - 1.0f;
        float inT = t + 1.0f, inB = b - 1.0f;
        for (int y = y0; y < y1; ++y) {
            float fy = float(y) + 0.5f;
            float py = fy - cy;
            float gt = clamp01((fy - t) * invH);
            RGBA c = lerpColor(top, bottom, gt);
            DWORD* row = pixels + y * stride;
            bool midY = (fy >= t + rad + 1.0f && fy <= b - rad - 1.0f);
            int fastX0 = midY ? max(x0, int(ceilf(l + 1.0f))) : (fy >= inT && fy <= inB ? max(x0, int(ceilf(inL))) : x1);
            int fastX1 = midY ? min(x1, int(floorf(r - 1.0f))) : (fy >= inT && fy <= inB ? min(x1, int(floorf(inR))) : x0);
            for (int x = x0; x < x1; ++x) {
                if (x >= fastX0 && x < fastX1) {
                    if (c.a > 0) blendOver(row[x], c.r, c.g, c.b, c.a);
                    continue;
                }
                float px_ = (float(x) + 0.5f) - cx;
                float d = sdRoundBox(px_, py, hx, hy, rad);
                if (d >= 0.5f) continue;
                float cov = d <= -0.5f ? 1.0f : (0.5f - d);
                int a = int(c.a * cov + 0.5f);
                if (a > 0) blendOver(row[x], c.r, c.g, c.b, a);
            }
        }
    }

    void strokeRoundRect(FRect logical, float radius, float thickness, RGBA top, RGBA bottom) const {
        float l = spx(logical.l), t = spx(logical.t), r = spx(logical.r), b = spx(logical.b);
        float w = r - l, h = b - t;
        if (w <= 0.0f || h <= 0.0f) return;
        float rad = min(spx(radius), min(w, h) * 0.5f);
        float th = max(1.0f, spx(thickness));
        float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
        float hx = w * 0.5f, hy = h * 0.5f;
        int x0 = max(0, int(floorf(l - 1.0f)));
        int y0 = max(0, int(floorf(t - 1.0f)));
        int x1 = min(stride, int(ceilf(r + 1.0f)));
        int y1 = min(rows, int(ceilf(b + 1.0f)));
        float invH = 1.0f / max(1.0f, h);
        float skipY0 = t + max(rad, th) + 2.0f, skipY1 = b - max(rad, th) - 2.0f;
        int skipX0 = int(ceilf(l + th + 2.0f)), skipX1 = int(floorf(r - th - 2.0f));
        for (int y = y0; y < y1; ++y) {
            float fy = float(y) + 0.5f;
            float py = fy - cy;
            float gt = clamp01((fy - t) * invH);
            RGBA c = lerpColor(top, bottom, gt);
            DWORD* row = pixels + y * stride;
            bool skipMid = (fy > skipY0 && fy < skipY1 && skipX0 < skipX1);
            for (int x = x0; x < x1; ++x) {
                if (skipMid && x == skipX0) { x = skipX1 - 1; continue; }
                float px_ = (float(x) + 0.5f) - cx;
                float d = sdRoundBox(px_, py, hx, hy, rad);
                if (d >= 0.5f || d <= -(th + 0.5f)) continue;
                float outerCov = d <= -0.5f ? 1.0f : (0.5f - d);
                float innerCov = d >= -(th - 0.5f) ? 1.0f : clamp01(d + th + 0.5f);
                float cov = min(outerCov, innerCov);
                int a = int(c.a * cov + 0.5f);
                if (a > 0) blendOver(row[x], c.r, c.g, c.b, a);
            }
        }
    }

    void dropShadow(FRect logical, float radius, float dy, float spread, int alpha) const {
        if (alpha <= 0) return;
        float l = spx(logical.l), t = spx(logical.t + dy), r = spx(logical.r), b = spx(logical.b + dy);
        float w = r - l, h = b - t;
        float rad = min(spx(radius), min(w, h) * 0.5f);
        float sp = max(1.0f, spx(spread));
        float cx = (l + r) * 0.5f, cy = (t + b) * 0.5f;
        float hx = w * 0.5f, hy = h * 0.5f;
        int x0 = max(0, int(floorf(l - sp)));
        int y0 = max(0, int(floorf(t - sp)));
        int x1 = min(stride, int(ceilf(r + sp)));
        int y1 = min(rows, int(ceilf(b + sp)));
        for (int y = y0; y < y1; ++y) {
            float py = (float(y) + 0.5f) - cy;
            DWORD* row = pixels + y * stride;
            for (int x = x0; x < x1; ++x) {
                float px_ = (float(x) + 0.5f) - cx;
                float d = sdRoundBox(px_, py, hx, hy, rad);
                if (d >= sp) continue;
                float k = d <= 0.0f ? 1.0f : (1.0f - d / sp);
                int a = int(alpha * k * k + 0.5f);
                if (a > 0) blendOver(row[x], 0, 0, 0, a);
            }
        }
    }

    // Smooth radial ambient light or click ripple, optionally clipped to a rounded rect.
    void radialGlow(float cxL, float cyL, float radL, RGBA col, const FRect* clip = nullptr, float clipRad = 0.0f) const {
        if (col.a <= 0 || radL <= 0.0f) return;
        float cx = spx(cxL), cy = spx(cyL), rad = spx(radL);
        int x0 = max(0, int(floorf(cx - rad)));
        int y0 = max(0, int(floorf(cy - rad)));
        int x1 = min(stride, int(ceilf(cx + rad)));
        int y1 = min(rows, int(ceilf(cy + rad)));
        float cl = 0, ct = 0, cr = 0, cb = 0, ccx = 0, ccy = 0, chx = 0, chy = 0, crad = 0;
        if (clip) {
            cl = spx(clip->l); ct = spx(clip->t); cr = spx(clip->r); cb = spx(clip->b);
            x0 = max(x0, int(floorf(cl - 1.0f)));
            y0 = max(y0, int(floorf(ct - 1.0f)));
            x1 = min(x1, int(ceilf(cr + 1.0f)));
            y1 = min(y1, int(ceilf(cb + 1.0f)));
            ccx = (cl + cr) * 0.5f; ccy = (ct + cb) * 0.5f;
            chx = (cr - cl) * 0.5f; chy = (cb - ct) * 0.5f;
            crad = min(spx(clipRad), min(chx, chy));
        }
        float invR = 1.0f / max(1.0f, rad);
        float rSq = rad * rad;
        for (int y = y0; y < y1; ++y) {
            float dy = (float(y) + 0.5f) - cy;
            float dy2 = dy * dy;
            DWORD* row = pixels + y * stride;
            for (int x = x0; x < x1; ++x) {
                float dx = (float(x) + 0.5f) - cx;
                float d2 = dx * dx + dy2;
                if (d2 >= rSq) continue;
                float dist = sqrtf(d2) * invR;
                float falloff = 1.0f - dist;
                falloff = falloff * falloff * (3.0f - 2.0f * falloff);
                if (clip) {
                    float d = sdRoundBox((float(x) + 0.5f) - ccx, (float(y) + 0.5f) - ccy, chx, chy, crad);
                    if (d >= 0.5f) continue;
                    if (d > -0.5f) falloff *= (0.5f - d);
                }
                int a = int(col.a * falloff + 0.5f);
                if (a > 0) blendOver(row[x], col.r, col.g, col.b, a);
            }
        }
    }

    // Crisp antialiased GDI text composited with exact alpha onto premultiplied ARGB canvas.
    void text(float xL, float yL, LPCWSTR str, HFONT face, RGBA col, int align = DT_LEFT, float maxW = 500.0f) const {
        if (!str || !*str || col.a <= 0 || !scratchDC || !scratch) return;
        if (contrast && col.r > 100) col = {255, 255, 255, 255};
        SelectObject(scratchDC, face);
        SIZE sz{};
        int len = lstrlenW(str);
        GetTextExtentPoint32W(scratchDC, str, len, &sz);
        int bw = min(stride, sz.cx + 8);
        int bh = min(rows, sz.cy + 6);
        int x0 = 0;
        if (align == DT_LEFT) x0 = int(spx(xL));
        else if (align == DT_RIGHT) x0 = int(spx(xL)) - sz.cx;
        else if (align == DT_CENTER) x0 = int(spx(xL)) - sz.cx / 2;
        int y0 = int(spx(yL)) - sz.cy / 2;
        int rx0 = max(0, x0 - 2), ry0 = max(0, y0 - 2);
        int rx1 = min(stride, x0 + bw), ry1 = min(rows, y0 + bh);
        if (rx0 >= rx1 || ry0 >= ry1) return;
        for (int y = ry0; y < ry1; ++y) {
            DWORD* srow = scratch + y * stride;
            for (int x = rx0; x < rx1; ++x) srow[x] = 0;
        }
        SetTextColor(scratchDC, RGB(255, 255, 255));
        RECT rc{x0, y0, x0 + int(spx(maxW)), y0 + bh};
        DrawTextW(scratchDC, str, len, &rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
        GdiFlush();
        for (int y = ry0; y < ry1; ++y) {
            DWORD* srow = scratch + y * stride;
            DWORD* drow = pixels + y * stride;
            for (int x = rx0; x < rx1; ++x) {
                int cov = srow[x] & 255;
                if (cov > 0) {
                    int a = (col.a * cov + 127) / 255;
                    if (a > 0) blendOver(drow[x], col.r, col.g, col.b, a);
                }
            }
        }
    }

    // Draw an HICON with exact recovered alpha (dual-pass black/white matting) onto premultiplied ARGB canvas.
    void icon(float xL, float yL, float sizeL, HICON ico) const {
        if (!ico || !scratchDC || !scratch) return;
        int x0 = int(spx(xL) + 0.5f), y0 = int(spx(yL) + 0.5f);
        int sz = max(1, int(spx(sizeL) + 0.5f));
        int rx0 = max(0, x0), ry0 = max(0, y0);
        int rx1 = min(stride, x0 + sz), ry1 = min(rows, y0 + sz);
        if (rx0 >= rx1 || ry0 >= ry1) return;
        // Pass 1: draw on black to get premultiplied RGB.
        for (int y = ry0; y < ry1; ++y)
            for (int x = rx0; x < rx1; ++x) scratch[y * stride + x] = 0x00000000;
        DrawIconEx(scratchDC, x0, y0, ico, sz, sz, 0, nullptr, DI_NORMAL);
        GdiFlush();
        // Store black pass in temporary small stack buffer (max 64x64 covers up to 200%+ DPI).
        DWORD blackBuf[64 * 64];
        int cw = min(64, rx1 - rx0), ch = min(64, ry1 - ry0);
        for (int y = 0; y < ch; ++y)
            for (int x = 0; x < cw; ++x)
                blackBuf[y * cw + x] = scratch[(ry0 + y) * stride + (rx0 + x)];
        // Pass 2: draw on white to recover exact alpha = 255 - (white - black).
        for (int y = ry0; y < ry1; ++y)
            for (int x = rx0; x < rx1; ++x) scratch[y * stride + x] = 0x00FFFFFF;
        DrawIconEx(scratchDC, x0, y0, ico, sz, sz, 0, nullptr, DI_NORMAL);
        GdiFlush();
        for (int y = 0; y < ch; ++y) {
            DWORD* drow = pixels + (ry0 + y) * stride + rx0;
            DWORD* wrow = scratch + (ry0 + y) * stride + rx0;
            for (int x = 0; x < cw; ++x) {
                DWORD bp = blackBuf[y * cw + x];
                DWORD wp = wrow[x];
                int br = (bp >> 16) & 255, bg = (bp >> 8) & 255, bb = bp & 255;
                int wr = (wp >> 16) & 255, wg = (wp >> 8) & 255, wb = wp & 255;
                int ar = 255 - (wr - br);
                int ag = 255 - (wg - bg);
                int ab = 255 - (wb - bb);
                int a = clamp255((ar + ag + ab + 1) / 3);
                if (a > 0) blendPremulOver(drow[x], min(br, a), min(bg, a), min(bb, a), a);
            }
        }
    }
};

// --- Micro-Animation Engine (Zero Idle CPU) ---

constexpr UINT_PTR AnimTimer = 3;

struct Ripple {
    bool active;
    int id;
    float x, y; // logical coords
    float t;    // 0..1
};

struct PanelAnim {
    float hoverT[12]{};
    float pressT[12]{};
    float toggleT[3]{}; // 0:Bar, 1:Icons, 2:Top
    float cleanT = 0.0f;
    float sheenT = 1.0f; // 0..1 entrance glass sheen
    Ripple ripple{};
    ULONGLONG lastTick = 0;
    bool running = false;

    void snapToState() {
        toggleT[0] = desktop::taskbar ? 1.0f : 0.0f;
        toggleT[1] = desktop::icons ? 1.0f : 0.0f;
        toggleT[2] = useTop ? 1.0f : 0.0f;
        cleanT = (desktop::taskbar && desktop::icons) ? 1.0f : 0.0f;
        for (int i = 0; i < 12; ++i) {
            hoverT[i] = (hover == i) ? 1.0f : 0.0f;
            pressT[i] = (pressed == i) ? 1.0f : 0.0f;
        }
        ripple.active = false;
        sheenT = 1.0f;
    }

    void start(HWND w) {
        if (!w || !IsWindowVisible(w)) return;
        lastTick = GetTickCount64();
        if (!running) {
            running = SetTimer(w, AnimTimer, 16, nullptr) != 0;
        }
    }

    void stop(HWND w) {
        if (running && w) KillTimer(w, AnimTimer);
        running = false;
    }

    void triggerRipple(HWND w, int id, LPARAM lp) {
        ripple.active = true;
        ripple.id = id;
        ripple.x = float(GET_X_LPARAM(lp)) * 96.0f / float(max(96, dpi));
        ripple.y = float(GET_Y_LPARAM(lp)) * 96.0f / float(max(96, dpi));
        ripple.t = 0.0f;
        start(w);
    }

    void triggerOpen(HWND w) {
        sheenT = 0.0f;
        start(w);
    }

    bool step(HWND w) {
        ULONGLONG now = GetTickCount64();
        float dt = float(now - lastTick) / 1000.0f;
        lastTick = now;
        if (dt <= 0.0f) dt = 0.016f;
        if (dt > 0.05f) dt = 0.05f;

        bool active = false;
        auto approach = [&](float& val, float target, float speed) {
            float diff = target - val;
            if (fabsf(diff) < 0.003f) {
                val = target;
            } else {
                val += diff * min(1.0f, dt * speed);
                active = true;
            }
        };

        for (int i = Bar; i <= SizeUp; ++i) {
            approach(hoverT[i], hover == i ? 1.0f : 0.0f, hover == i ? 18.0f : 12.0f);
            approach(pressT[i], pressed == i ? 1.0f : 0.0f, pressed == i ? 28.0f : 16.0f);
        }
        approach(toggleT[0], desktop::taskbar ? 1.0f : 0.0f, 15.0f);
        approach(toggleT[1], desktop::icons ? 1.0f : 0.0f, 15.0f);
        approach(toggleT[2], useTop ? 1.0f : 0.0f, 15.0f);
        approach(cleanT, (desktop::taskbar && desktop::icons) ? 1.0f : 0.0f, 13.0f);

        if (ripple.active) {
            ripple.t += dt * 3.1f; // ~320ms
            if (ripple.t >= 1.0f) ripple.active = false;
            else active = true;
        }
        if (sheenT < 1.0f) {
            sheenT += dt * 2.2f; // ~450ms
            if (sheenT >= 1.0f) sheenT = 1.0f;
            else active = true;
        }

        if (!active) stop(w);
        return true;
    }
};

PanelAnim anim;

// --- Panel Drawing ---

void drawPanel(const Surface& s) {
    // 1. Deep obsidian black frosted glass base (rich glassy black over Win11 Acrylic).
    if (panelGlass) {
        s.fillBackdrop({4, 4, 4, 156}, {0, 0, 0, 186}, false);
    } else {
        s.fillBackdrop({14, 14, 14, 255}, {4, 4, 4, 255}, true);
    }

    // 2. Crisp pure-white liquid-glass specular sheen (contrasts sharply against deep black glass).
    if (!contrast) {
        s.radialGlow(430.0f, 14.0f, 255.0f, {255, 255, 255, panelGlass ? 34 : 24});
        s.radialGlow(54.0f, 110.0f, 190.0f, {255, 255, 255, panelGlass ? 16 : 11});
        if (anim.sheenT < 1.0f) {
            float sx = lerpf(-80.0f, float(width) + 80.0f, anim.sheenT);
            int sa = int(sinf(anim.sheenT * 3.14159f) * 34.0f);
            s.radialGlow(sx, 80.0f, 210.0f, {255, 255, 255, sa});
        }
    }

    // Crisp outer pure-white glass specular rim around the window edge.
    s.strokeRoundRect({0.5f, 0.5f, float(width) - 0.5f, float(height) - 0.5f}, 8.0f, 1.0f,
                      {255, 255, 255, 88}, {255, 255, 255, 20});

    // 3. Header: Logo + Title + Frosted Pill Badge + Circular Glass Window Controls.
    s.dropShadow({25.0f, 21.0f, 61.0f, 57.0f}, 9.0f, 2.0f, 5.0f, 55);
    s.icon(25.0f, 21.0f, 36.0f, logo);

    s.text(74.0f, 38.0f, L"栖景", title, {255, 255, 255, 252});
    FRect tagBox{132.0f, 28.0f, 196.0f, 50.0f};
    s.fillRoundRect(tagBox, 11.0f, {255, 255, 255, 20}, {255, 255, 255, 10});
    s.strokeRoundRect(tagBox, 11.0f, 1.0f, {255, 255, 255, 56}, {255, 255, 255, 16});
    s.text(164.0f, 39.0f, L"桌面助手", hintFont, {240, 240, 240, 200}, DT_CENTER);

    for (int id : {Collapse, Quit}) {
        float ht = anim.hoverT[id], pt = anim.pressT[id];
        FRect btn = toFRect(areas[id]).scaledAroundCenter(1.0f - pt * 0.09f);
        int bgA = lerpi(16, 46, ht) + lerpi(0, 22, pt);
        int rimTop = lerpi(54, 128, ht);
        s.fillRoundRect(btn, 16.0f, {255, 255, 255, bgA}, {255, 255, 255, max(8, bgA - 10)});
        s.strokeRoundRect(btn, 16.0f, 1.0f, {255, 255, 255, rimTop}, {255, 255, 255, 20});
        if (anim.ripple.active && anim.ripple.id == id) {
            float rt = anim.ripple.t;
            s.radialGlow(anim.ripple.x, anim.ripple.y, lerpf(6.0f, 28.0f, rt),
                         {255, 255, 255, int((1.0f - rt) * 75.0f)}, &btn, 16.0f);
        }
        float cx = (btn.l + btn.r) * 0.5f, cy = (btn.t + btn.b) * 0.5f - 0.5f;
        s.text(cx, cy, id == Quit ? L"×" : L"−", bold, {255, 255, 255, lerpi(205, 255, ht)}, DT_CENTER);
    }

    // Status line with live indicator dot.
    bool clean = desktop::taskbar && desktop::icons;
    bool anyActive = desktop::taskbar || desktop::icons;
    LPCWSTR note = clean ? L"已进入净屏模式 · 仅留壁纸" : L"一键隐藏任务栏与桌面图标";
    if (desktop::taskbar && !desktop::icons) note = L"任务栏隐藏中";
    if (!desktop::taskbar && desktop::icons) note = L"桌面图标隐藏中";
    if (!desktop::barOK || !desktop::iconsOK)
        note = retrying ? L"等待资源管理器就绪…" : L"部分操作失败，请重试";
    else if (topFailed) note = L"灵动岛暂不可用，请重新开启";
    else if (anyActive && !desktop::watch) note = L"仅本次隐藏，系统监听不可用";

    FRect dot{26.0f, 73.0f, 32.0f, 79.0f};
    if (anyActive) s.radialGlow(29.0f, 76.0f, 9.0f, {255, 255, 255, 95});
    s.fillRoundRect(dot, 3.0f, anyActive ? RGBA{255, 255, 255, 248} : RGBA{255, 255, 255, 92},
                    anyActive ? RGBA{232, 232, 232, 228} : RGBA{255, 255, 255, 72});
    s.text(40.0f, 76.0f, note, hintFont, {236, 236, 236, anyActive ? 230 : 190});

    // 4. Full-width Luminous Frosted Glass Hero Button ("一键净屏" / "退出净屏").
    {
        float ht = anim.hoverT[Clean], pt = anim.pressT[Clean], ct = anim.cleanT;
        FRect btn = toFRect(areas[Clean]).scaledAroundCenter(1.0f - pt * 0.025f);
        s.dropShadow(btn, 16.0f, 4.0f, 10.0f, lerpi(48, 22, pt));

        // Normal: luminous frosted pearl-white glass. Clean mode: translucent black glass with bright white rim.
        RGBA topCol = lerpColor({255, 255, 255, lerpi(218, 242, ht)}, {255, 255, 255, lerpi(34, 52, ht)}, ct);
        RGBA botCol = lerpColor({232, 232, 232, lerpi(192, 220, ht)}, {255, 255, 255, lerpi(14, 26, ht)}, ct);
        if (pt > 0.01f) {
            topCol.a = clamp255(topCol.a - int(pt * 22.0f));
            botCol.a = clamp255(botCol.a - int(pt * 14.0f));
        }
        s.fillRoundRect(btn, 16.0f, topCol, botCol);
        RGBA rimTop = lerpColor({255, 255, 255, 255}, {255, 255, 255, lerpi(130, 195, ht)}, ct);
        RGBA rimBot = lerpColor({255, 255, 255, 110}, {255, 255, 255, 42}, ct);
        s.strokeRoundRect(btn, 16.0f, 1.0f, rimTop, rimBot);

        // Soft hover radial highlight & click ripple clipped to button.
        if (ht > 0.01f) {
            s.radialGlow((btn.l + btn.r) * 0.5f, btn.t + 6.0f, 160.0f,
                         {255, 255, 255, int(ht * (ct > 0.5f ? 32.0f : 42.0f))}, &btn, 16.0f);
        }
        if (anim.ripple.active && anim.ripple.id == Clean) {
            float rt = anim.ripple.t;
            RGBA rc = ct > 0.5f ? RGBA{255, 255, 255, int((1.0f - rt) * 85.0f)}
                                : RGBA{16, 16, 16, int((1.0f - rt) * 52.0f)};
            s.radialGlow(anim.ripple.x, anim.ripple.y, lerpf(16.0f, 240.0f, rt), rc, &btn, 16.0f);
        }

        float cy = (btn.t + btn.b) * 0.5f;
        RGBA mainTxt = lerpColor({14, 14, 14, 248}, {255, 255, 255, 250}, ct);
        s.text(btn.l + 22.0f, cy, clean ? L"退出净屏" : L"一键净屏", bold, mainTxt);

        // Shortcut capsule inside hero button.
        FRect keyPill{btn.r - 144.0f, cy - 13.0f, btn.r - 14.0f, cy + 13.0f};
        RGBA kpBg = lerpColor({16, 16, 16, 24}, {255, 255, 255, 22}, ct);
        RGBA kpRim = lerpColor({16, 16, 16, 30}, {255, 255, 255, 52}, ct);
        s.fillRoundRect(keyPill, 9.0f, kpBg, kpBg);
        s.strokeRoundRect(keyPill, 9.0f, 1.0f, kpRim, kpRim);
        RGBA keyTxt = lerpColor({28, 28, 28, 200}, {242, 242, 242, 215}, ct);
        s.text((keyPill.l + keyPill.r) * 0.5f, cy,
               keys[Clean] ? L"Ctrl + Alt + F10" : L"快捷键冲突", hintFont, keyTxt, DT_CENTER);
    }

    // 5. Layered Frosted Glass Control Card.
    FRect card{22.0f, 172.0f, 458.0f, 376.0f};
    s.fillRoundRect(card, 20.0f, {255, 255, 255, 15}, {255, 255, 255, 6});
    s.strokeRoundRect(card, 20.0f, 1.0f, {255, 255, 255, 82}, {255, 255, 255, 18});

    int rowIdx = 0;
    for (int id : {Bar, Icons, Top}) {
        float y = float(areas[id].top + areas[id].bottom) * 0.5f;
        float ht = anim.hoverT[id], pt = anim.pressT[id];
        float tt = anim.toggleT[rowIdx++];
        bool failed = id == Bar ? !desktop::barOK : id == Icons ? !desktop::iconsOK : topFailed;

        // Animated hover & press glass highlight pill.
        FRect rowBox{28.0f, y - 29.0f, 452.0f, y + 29.0f};
        if (ht > 0.01f || pt > 0.01f) {
            FRect rDraw = rowBox.scaledAroundCenter(1.0f - pt * 0.012f);
            int ra = lerpi(0, 22, ht) + lerpi(0, 14, pt);
            s.fillRoundRect(rDraw, 14.0f, {255, 255, 255, ra}, {255, 255, 255, max(0, ra - 6)});
            if (ht > 0.05f)
                s.strokeRoundRect(rDraw, 14.0f, 1.0f, {255, 255, 255, int(ht * 42.0f)}, {255, 255, 255, int(ht * 10.0f)});
        }
        if (anim.ripple.active && anim.ripple.id == id) {
            float rt = anim.ripple.t;
            s.radialGlow(anim.ripple.x, anim.ripple.y, lerpf(12.0f, 190.0f, rt),
                         {255, 255, 255, int((1.0f - rt) * 52.0f)}, &rowBox, 14.0f);
        }

        // Glass icon squircle tile (illuminates smoothly when toggle is ON).
        FRect tile{38.0f, y - 17.0f, 72.0f, y + 17.0f};
        RGBA tileTop = lerpColor({255, 255, 255, lerpi(18, 28, ht)}, {255, 255, 255, 232}, tt);
        RGBA tileBot = lerpColor({255, 255, 255, 10}, {230, 230, 230, 208}, tt);
        s.fillRoundRect(tile, 10.0f, tileTop, tileBot);
        s.strokeRoundRect(tile, 10.0f, 1.0f,
                          lerpColor({255, 255, 255, 62}, {255, 255, 255, 255}, tt),
                          lerpColor({255, 255, 255, 18}, {255, 255, 255, 115}, tt));

        RGBA glyphCol = lerpColor({244, 244, 244, 228}, {14, 14, 14, 245}, tt);
        if (id == Icons) {
            for (float gx : {47.0f, 56.5f})
                for (float gy : {y - 8.0f, y + 1.5f})
                    s.fillRoundRect({gx, gy, gx + 6.5f, gy + 6.5f}, 2.0f, glyphCol, glyphCol);
        } else {
            s.strokeRoundRect({45.5f, y - 7.5f, 64.5f, y + 7.5f}, 3.5f, 1.5f, glyphCol, glyphCol);
            float lineY = id == Bar ? y + 2.5f : y - 5.0f;
            s.fillRoundRect({49.0f, lineY, 61.0f, lineY + 2.5f}, 1.2f, glyphCol, glyphCol);
        }

        // Row label & shortcut hint (or Dynamic Island size stepper on Top row).
        s.text(86.0f, y, id == Bar ? L"隐藏任务栏" : id == Icons ? L"隐藏桌面图标" : L"常驻灵动岛",
               body, {255, 255, 255, lerpi(232, 252, max(ht, tt))});
        if (id == Top && !failed) {
            // Sleek monochrome glass size stepper: [ - ] 100% [ + ]
            FRect pill{276.0f, y - 14.0f, 376.0f, y + 14.0f};
            s.fillRoundRect(pill, 14.0f, {255, 255, 255, 16}, {255, 255, 255, 8});
            s.strokeRoundRect(pill, 14.0f, 1.0f, {255, 255, 255, 58}, {255, 255, 255, 18});
            for (int sid : {SizeDown, SizeUp}) {
                float sht = anim.hoverT[sid], spt = anim.pressT[sid];
                bool disabled = (sid == SizeDown && islandScalePct <= 70) || (sid == SizeUp && islandScalePct >= 140);
                FRect sb = toFRect(areas[sid]).scaledAroundCenter(1.0f - spt * 0.10f);
                if (!disabled && (sht > 0.01f || spt > 0.01f)) {
                    int sa = lerpi(0, 44, sht) + lerpi(0, 22, spt);
                    s.fillRoundRect(sb, 12.0f, {255, 255, 255, sa}, {255, 255, 255, max(0, sa - 10)});
                }
                s.text((sb.l + sb.r) * 0.5f, (sb.t + sb.b) * 0.5f - 0.5f,
                       sid == SizeDown ? L"−" : L"+", body,
                       {255, 255, 255, disabled ? 75 : lerpi(210, 255, sht)}, DT_CENTER);
            }
            WCHAR pct[12];
            wsprintfW(pct, L"%d%%", islandScalePct);
            s.text(326.0f, y, pct, hintFont, {240, 240, 240, 225}, DT_CENTER);
        } else {
            LPCWSTR hint = id == Top ? L"顶部胶囊" : !keys[id] ? L"快捷键冲突" :
                id == Bar ? L"Ctrl + Alt + F8" : L"Ctrl + Alt + F9";
            if (failed) hint = retrying ? L"等待中" : L"未完成";
            s.text(374.0f, y, hint, hintFont, {224, 224, 224, lerpi(160, 212, ht)}, DT_RIGHT);
        }

        // Animated iOS/macOS Frosted Glass Toggle Switch.
        FRect track{390.0f, y - 13.0f, 438.0f, y + 13.0f};
        RGBA trTop = lerpColor({255, 255, 255, lerpi(28, 42, ht)}, {255, 255, 255, 242}, tt);
        RGBA trBot = lerpColor({255, 255, 255, lerpi(16, 26, ht)}, {228, 228, 228, 222}, tt);
        s.fillRoundRect(track, 13.0f, trTop, trBot);
        s.strokeRoundRect(track, 13.0f, 1.0f,
                          lerpColor({255, 255, 255, 68}, {255, 255, 255, 255}, tt),
                          lerpColor({255, 255, 255, 20}, {255, 255, 255, 120}, tt));

        // Knob glides smoothly and stretches subtly when pressed or mid-slide.
        float midMotion = 4.0f * tt * (1.0f - tt);
        float stretch = (pt * 2.5f + midMotion * 2.2f);
        float kx = lerpf(403.0f, 425.0f, tt);
        float khw = 10.0f + stretch;
        FRect knob{kx - khw, y - 10.0f, kx + khw, y + 10.0f};
        s.dropShadow(knob, 10.0f, 1.5f, 4.0f, 65);
        RGBA kTop = lerpColor({255, 255, 255, 252}, {38, 38, 38, 250}, tt);
        RGBA kBot = lerpColor({232, 232, 232, 245}, {12, 12, 12, 250}, tt);
        s.fillRoundRect(knob, 10.0f, kTop, kBot);
    }

    // Whisper-thin glass dividers between rows.
    for (float dy : {240.0f, 308.0f}) {
        s.fillRoundRect({86.0f, dy, 438.0f, dy + 1.0f}, 0.0f, {255, 255, 255, 22}, {255, 255, 255, 22});
    }

    // 6. Footer: Collapse/Summon Glass Pill + Restore All Glass Button.
    {
        float ht = anim.hoverT[Panel], pt = anim.pressT[Panel];
        FRect pill = toFRect(areas[Panel]).scaledAroundCenter(1.0f - pt * 0.025f);
        if (ht > 0.01f || pt > 0.01f) {
            int pa = lerpi(0, 22, ht) + lerpi(0, 12, pt);
            s.fillRoundRect(pill, 14.0f, {255, 255, 255, pa}, {255, 255, 255, max(0, pa - 6)});
            s.strokeRoundRect(pill, 14.0f, 1.0f, {255, 255, 255, int(ht * 56.0f)}, {255, 255, 255, int(ht * 16.0f)});
        }
        if (anim.ripple.active && anim.ripple.id == Panel) {
            float rt = anim.ripple.t;
            s.radialGlow(anim.ripple.x, anim.ripple.y, lerpf(10.0f, 130.0f, rt),
                         {255, 255, 255, int((1.0f - rt) * 55.0f)}, &pill, 14.0f);
        }
        float cy = (pill.t + pill.b) * 0.5f;
        s.text(pill.l + 10.0f, cy, L"收起 / 唤出", hintFont, {244, 244, 244, lerpi(188, 252, ht)});
        s.text(pill.l + 94.0f, cy, keys[Panel] ? L"Ctrl + Alt + F11" : L"双击程序唤出",
               hintFont, {212, 212, 212, lerpi(148, 218, ht)});
    }

    {
        float ht = anim.hoverT[Restore], pt = anim.pressT[Restore];
        FRect btn = toFRect(areas[Restore]).scaledAroundCenter(1.0f - pt * 0.045f);
        int bgA = lerpi(20, 44, ht) + lerpi(0, 18, pt);
        s.fillRoundRect(btn, 16.0f, {255, 255, 255, bgA}, {255, 255, 255, max(8, bgA - 10)});
        s.strokeRoundRect(btn, 16.0f, 1.0f, {255, 255, 255, lerpi(68, 135, ht)}, {255, 255, 255, 22});
        if (anim.ripple.active && anim.ripple.id == Restore) {
            float rt = anim.ripple.t;
            s.radialGlow(anim.ripple.x, anim.ripple.y, lerpf(10.0f, 95.0f, rt),
                         {255, 255, 255, int((1.0f - rt) * 75.0f)}, &btn, 16.0f);
        }
        float cx = (btn.l + btn.r) * 0.5f, cy = (btn.t + btn.b) * 0.5f;
        s.text(cx, cy, L"全部恢复", body, {255, 255, 255, lerpi(228, 255, ht)}, DT_CENTER);
    }

    // Keyboard focus ring (crisp frosted white outline).
    if (focus >= Bar && focus <= Quit) {
        FRect fr = toFRect(areas[focus]).inset(1.0f, 1.0f);
        float rad = (focus == Collapse || focus == Quit) ? 16.0f : 15.0f;
        s.strokeRoundRect(fr, rad, 1.5f, {255, 255, 255, 190}, {255, 255, 255, 140});
    }
}

void paint(HWND w, bool backdrop, void (*draw)(const Surface&)) {
    PAINTSTRUCT ps;
    HDC dest = BeginPaint(w, &ps);
    RECT r;
    GetClientRect(w, &r);
    if (r.right > 0 && r.bottom > 0) {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = r.right;
        info.bmiHeader.biHeight = -r.bottom;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        void* data = nullptr;
        void* scratchData = nullptr;
        HBITMAP bmp = CreateDIBSection(dest, &info, DIB_RGB_COLORS, &data, nullptr, 0);
        HBITMAP sbmp = CreateDIBSection(dest, &info, DIB_RGB_COLORS, &scratchData, nullptr, 0);
        if (bmp && sbmp) {
            HDC dc = CreateCompatibleDC(dest);
            HDC sdc = CreateCompatibleDC(dest);
            HGDIOBJ oldB = SelectObject(dc, bmp);
            HGDIOBJ oldS = SelectObject(sdc, sbmp);
            SetBkMode(sdc, TRANSPARENT);
            auto pixels = static_cast<DWORD*>(data);
            auto scratch = static_cast<DWORD*>(scratchData);
            draw({dc, pixels, sdc, scratch, r.right, r.bottom});
            GdiFlush();
            if (!backdrop) {
                for (int i = 0; i < r.right * r.bottom; ++i) pixels[i] |= 0xFF000000u;
            }
            BitBlt(dest, 0, 0, r.right, r.bottom, dc, 0, 0, SRCCOPY);
            SelectObject(dc, oldB);
            SelectObject(sdc, oldS);
            DeleteDC(dc);
            DeleteDC(sdc);
        }
        if (bmp) DeleteObject(bmp);
        if (sbmp) DeleteObject(sbmp);
    }
    EndPaint(w, &ps);
}
