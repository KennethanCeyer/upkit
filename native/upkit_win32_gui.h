/*
 * upkit_win32_gui.h - True native Win32 + DWM + GDI + ConPTY terminal window
 *                     implementing Microsoft Windows Terminal's NonClientIslandWindow pattern:
 *                     - WM_NCCALCSIZE removes standard titlebar (zero double bar)
 *                     - DwmExtendFrameIntoClientArea keeps Win10/11 Aero Snap & rounded corners
 *                     - WM_NCHITTEST returns HTCAPTION on drag space, HTCLIENT on tabs/controls
 *                     - Direct ConPTY pipe I/O (zero HTTP, zero browser, zero polling)
 */
#ifndef UPKIT_WIN32_GUI_H
#define UPKIT_WIN32_GUI_H

#if defined(UPKIT_WINDOWS)

#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <commdlg.h>
#include <math.h>
#include "upkit_term_core.h"

#define UP_WM_PTY_DATA  (WM_APP + 1)
#define UP_TIMER_AURA   1
#define UP_TITLEBAR_H   38
#define UP_RESIZE_EDGE  6
#define UP_DRAWER_W     308

static const wchar_t* g_win_class_name = L"UptermNonClientIslandWindow";
static int    g_win_capture_mode = 0;
static HICON  g_win_icon = NULL;
static HFONT  g_font_ui = NULL;
static HFONT  g_font_ui_sm = NULL;
static HFONT  g_font_mono = NULL;
static HFONT  g_font_mono_b = NULL;
static HFONT  g_font_cjk = NULL;
static HFONT  g_font_cjk_b = NULL;
static int    g_cell_w = 8;
static int    g_cell_h = 18;
static wchar_t g_win_high_surrogate = 0;

typedef struct {
    int ready;
    HFONT mono;
    HFONT mono_b;
    HFONT cjk;
    HFONT cjk_b;
    int cell_w;
    int cell_h;
} UpWinFontSet;

static UpWinFontSet g_win_fcache[32];
static wchar_t g_win_mono_face[LF_FACESIZE] = L"Consolas";
static wchar_t g_win_cjk_face[LF_FACESIZE] = L"Malgun Gothic";
static int g_win_faces_probed = 0;

static void up_win_alpha_fill(HDC hdc, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha);
static void up_win_paint_text_input(HDC hdc, int ix, int iy, int iw, int ih, const UpTextInput* ti, const char* placeholder, int show_ime);

/* Dynamic imm32.dll API for native inline IME composition & candidate positioning */
#ifndef GCS_COMPSTR
#define GCS_COMPSTR   0x0008
#define GCS_CURSORPOS 0x0080
#define GCS_RESULTSTR 0x0800
#define CFS_POINT     0x0002
#define CFS_CANDIDATEPOS 0x0040
#endif

typedef struct {
    DWORD dwStyle;
    POINT ptCurrentPos;
    RECT  rcArea;
} UpWinCompForm;

typedef struct {
    DWORD dwIndex;
    DWORD dwStyle;
    POINT ptCurrentPos;
    RECT  rcArea;
} UpWinCandForm;

typedef struct {
    int loaded;
    void* (WINAPI *ImmGetContext)(HWND);
    BOOL  (WINAPI *ImmReleaseContext)(HWND, void*);
    LONG  (WINAPI *ImmGetCompositionStringW)(void*, DWORD, LPVOID, DWORD);
    BOOL  (WINAPI *ImmSetCompositionWindow)(void*, UpWinCompForm*);
    BOOL  (WINAPI *ImmSetCandidateWindow)(void*, UpWinCandForm*);
} UpWinImmApi;

static UpWinImmApi g_win_imm = {0};

static void up_win_load_imm(void) {
    if (g_win_imm.loaded) return;
    g_win_imm.loaded = 1;
    HMODULE m = LoadLibraryA("imm32.dll");
    if (!m) return;
    g_win_imm.ImmGetContext = (void* (WINAPI *)(HWND))GetProcAddress(m, "ImmGetContext");
    g_win_imm.ImmReleaseContext = (BOOL (WINAPI *)(HWND, void*))GetProcAddress(m, "ImmReleaseContext");
    g_win_imm.ImmGetCompositionStringW = (LONG (WINAPI *)(void*, DWORD, LPVOID, DWORD))GetProcAddress(m, "ImmGetCompositionStringW");
    g_win_imm.ImmSetCompositionWindow = (BOOL (WINAPI *)(void*, UpWinCompForm*))GetProcAddress(m, "ImmSetCompositionWindow");
    g_win_imm.ImmSetCandidateWindow = (BOOL (WINAPI *)(void*, UpWinCandForm*))GetProcAddress(m, "ImmSetCandidateWindow");
}

static int up_win_is_cjk_cp(uint32_t cp) {
    return (cp >= 0x1100 && cp <= 0x11FF) ||
           (cp >= 0x2E80 && cp <= 0xA4CF) ||
           (cp >= 0xA960 && cp <= 0xA97F) ||
           (cp >= 0xAC00 && cp <= 0xD7FF) ||
           (cp >= 0xF900 && cp <= 0xFAFF) ||
           (cp >= 0xFE30 && cp <= 0xFE6F) ||
           (cp >= 0xFF00 && cp <= 0xFFEF) ||
           (cp >= 0x20000 && cp <= 0x3FFFD);
}

static int up_win_cp_to_utf16(uint32_t cp, wchar_t* out) {
    if (cp <= 0xFFFF) {
        out[0] = (wchar_t)cp;
        return 1;
    } else if (cp <= 0x10FFFF) {
        uint32_t v = cp - 0x10000;
        out[0] = (wchar_t)(0xD800 + (v >> 10));
        out[1] = (wchar_t)(0xDC00 + (v & 0x3FF));
        return 2;
    }
    out[0] = L'?';
    return 1;
}

/* Draw mixed ASCII + Hangul/CJK/Unicode UTF-8 string aligned strictly to monospace cell_w grid */
static int up_win_draw_text_clusters_font(HDC hdc, HFONT f_mono, HFONT f_mono_b, HFONT f_cjk, HFONT f_cjk_b,
                                          int x, int y, int cell_w, int cell_h, const char* utf8, int byte_len, COLORREF fg, int bold) {
    if (!utf8 || byte_len <= 0) return 0;
    SetTextColor(hdc, fg);
    SetBkMode(hdc, TRANSPARENT);
    int pos = 0, cols = 0;
    while (pos < byte_len) {
        uint32_t cp = up_utf8_decode_next(utf8, byte_len, &pos);
        if (cp < 0x20) continue;
        int w = up_wcwidth(cp);
        if (w <= 0) continue;
        wchar_t wbuf[8];
        int wn = up_win_cp_to_utf16(cp, wbuf);
        /* Attach following zero-width combining codepoints */
        while (pos < byte_len && wn < 6) {
            int save = pos;
            uint32_t ncp = up_utf8_decode_next(utf8, byte_len, &pos);
            if (up_wcwidth(ncp) == 0 && ncp >= 0x20) {
                wn += up_win_cp_to_utf16(ncp, wbuf + wn);
            } else {
                pos = save;
                break;
            }
        }
        int use_cjk = up_win_is_cjk_cp(cp) && f_cjk != NULL;
        SelectObject(hdc, use_cjk ? (bold ? f_cjk_b : f_cjk) : (bold ? f_mono_b : f_mono));
        int px = x + cols * cell_w;
        int bw = w * cell_w;
        if (use_cjk) {
            RECT cr = { px, y, px + bw, y + cell_h };
            DrawTextW(hdc, wbuf, wn, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
        } else {
            TextOutW(hdc, px, y, wbuf, wn);
        }
        cols += w;
    }
    return cols;
}

static int up_win_draw_text_clusters(HDC hdc, int x, int y, int cell_w, int cell_h, const char* utf8, int byte_len, COLORREF fg, int bold) {
    return up_win_draw_text_clusters_font(hdc, g_font_mono, g_font_mono_b, g_font_cjk, g_font_cjk_b,
                                          x, y, cell_w, cell_h, utf8, byte_len, fg, bold);
}

static COLORREF up_rgb_to_cref(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

static void up_win_invalidate_all(void) {
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use && g_app.windows[i].os_win) {
            HWND hw = (HWND)g_app.windows[i].os_win;
            if (IsWindow(hw)) InvalidateRect(hw, NULL, FALSE);
        }
    }
}

static volatile LONG g_win_pty_notify_pending = 0;
static DWORD g_win_clip_img_seq = 0;

static void up_win_notify(void* userdata) {
    (void)userdata;
    if (InterlockedCompareExchange(&g_win_pty_notify_pending, 1, 0) != 0) return;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use && g_app.windows[i].os_win) {
            HWND hw = (HWND)g_app.windows[i].os_win;
            if (IsWindow(hw)) PostMessageW(hw, UP_WM_PTY_DATA, 0, 0);
        }
    }
}

static int CALLBACK up_win_font_probe_cb(const LOGFONTW* lf, const TEXTMETRICW* tm, DWORD type, LPARAM lParam) {
    (void)lf; (void)tm; (void)type;
    *(int*)lParam = 1;
    return 0;
}

static const wchar_t* up_win_pick_mono_font(HDC hdc) {
    /* Menlo (if locally installed) -> Meslo (Apache 2.0 Menlo equivalent) -> DejaVu Sans Mono -> Cascadia Mono -> Consolas */
    static const wchar_t* cands[] = {
        L"Menlo",
        L"MesloLGS NF",
        L"Meslo LG M",
        L"MesloLGM Nerd Font",
        L"DejaVu Sans Mono",
        L"Cascadia Mono",
        L"Consolas",
        NULL
    };
    for (int i = 0; cands[i] != NULL; i++) {
        LOGFONTW lf;
        memset(&lf, 0, sizeof(lf));
        lf.lfCharSet = DEFAULT_CHARSET;
        wcsncpy(lf.lfFaceName, cands[i], LF_FACESIZE - 1);
        int found = 0;
        EnumFontFamiliesExW(hdc, &lf, up_win_font_probe_cb, (LPARAM)&found, 0);
        if (found) return cands[i];
    }
    return L"Consolas";
}

static const wchar_t* up_win_pick_cjk_font(HDC hdc) {
    static const wchar_t* cands[] = {
        L"D2Coding",
        L"Malgun Gothic",
        L"GulimChe",
        L"Yu Gothic UI",
        L"Microsoft YaHei UI",
        L"Segoe UI",
        NULL
    };
    for (int i = 0; cands[i] != NULL; i++) {
        LOGFONTW lf;
        memset(&lf, 0, sizeof(lf));
        lf.lfCharSet = DEFAULT_CHARSET;
        wcsncpy(lf.lfFaceName, cands[i], LF_FACESIZE - 1);
        int found = 0;
        EnumFontFamiliesExW(hdc, &lf, up_win_font_probe_cb, (LPARAM)&found, 0);
        if (found) return cands[i];
    }
    return L"Malgun Gothic";
}

static UpWinFontSet* up_win_get_font_set(HDC hdc, int fs) {
    if (fs < 10) fs = 10;
    if (fs > 28) fs = 28;
    UpWinFontSet* s = &g_win_fcache[fs];
    if (s->ready) return s;
    HDC use_dc = hdc;
    int release_dc = 0;
    if (!use_dc) {
        use_dc = GetDC(NULL);
        release_dc = 1;
    }
    if (!g_win_faces_probed && use_dc) {
        wcsncpy(g_win_mono_face, up_win_pick_mono_font(use_dc), LF_FACESIZE - 1);
        g_win_mono_face[LF_FACESIZE - 1] = L'\0';
        wcsncpy(g_win_cjk_face, up_win_pick_cjk_font(use_dc), LF_FACESIZE - 1);
        g_win_cjk_face[LF_FACESIZE - 1] = L'\0';
        g_win_faces_probed = 1;
    }
    s->mono = CreateFontW(-(fs + 2), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                          DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, g_win_mono_face);
    s->mono_b = CreateFontW(-(fs + 2), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, g_win_mono_face);
    s->cjk = CreateFontW(-(fs + 1), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                         CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, g_win_cjk_face);
    s->cjk_b = CreateFontW(-(fs + 1), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, g_win_cjk_face);
    s->cell_w = (fs * 6) / 10;
    if (s->cell_w < 6) s->cell_w = 6;
    s->cell_h = fs + 5;
    if (use_dc && s->mono) {
        HGDIOBJ old = SelectObject(use_dc, s->mono);
        TEXTMETRICW tm;
        if (GetTextMetricsW(use_dc, &tm)) {
            SIZE sz;
            if (GetTextExtentPoint32W(use_dc, L"MMMMMMMMMM", 10, &sz) && sz.cx >= 40) {
                s->cell_w = (sz.cx + 5) / 10;
            } else {
                s->cell_w = tm.tmAveCharWidth > 4 ? tm.tmAveCharWidth : 8;
            }
            /* Tight line height so Unicode Block Elements & Box Drawing join seamlessly across rows */
            s->cell_h = (tm.tmHeight + tm.tmExternalLeading);
            if (s->cell_h < 12) s->cell_h = 15;
        }
        SelectObject(use_dc, old);
    }
    if (release_dc && use_dc) ReleaseDC(NULL, use_dc);
    s->ready = 1;
    return s;
}

static void up_win_free_font_cache(void) {
    for (int i = 0; i < 32; i++) {
        if (g_win_fcache[i].ready) {
            if (g_win_fcache[i].mono) DeleteObject(g_win_fcache[i].mono);
            if (g_win_fcache[i].mono_b) DeleteObject(g_win_fcache[i].mono_b);
            if (g_win_fcache[i].cjk) DeleteObject(g_win_fcache[i].cjk);
            if (g_win_fcache[i].cjk_b) DeleteObject(g_win_fcache[i].cjk_b);
            memset(&g_win_fcache[i], 0, sizeof(g_win_fcache[i]));
        }
    }
    g_font_mono = NULL;
    g_font_mono_b = NULL;
    g_font_cjk = NULL;
    g_font_cjk_b = NULL;
}

static void up_win_rebuild_fonts(HWND hwnd) {
    if (g_font_ui) DeleteObject(g_font_ui);
    if (g_font_ui_sm) DeleteObject(g_font_ui_sm);

    HDC hdc = GetDC(hwnd);
    g_font_ui = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g_font_ui_sm = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    int fs = g_app.font_size > 8 ? g_app.font_size : 13;
    UpWinFontSet* def = up_win_get_font_set(hdc, fs);
    g_font_mono = def->mono;
    g_font_mono_b = def->mono_b;
    g_font_cjk = def->cjk;
    g_font_cjk_b = def->cjk_b;
    g_cell_w = def->cell_w;
    g_cell_h = def->cell_h;
    if (hdc) ReleaseDC(hwnd, hdc);
}

/* Signed distance to a rounded box centered at (cx, cy) with half-size (hx, hy) and corner radius r */
static double up_sdf_rbox(double x, double y, double cx, double cy, double hx, double hy, double r) {
    double dx = fabs(x - cx) - (hx - r);
    double dy = fabs(y - cy) - (hy - r);
    double ox = dx > 0.0 ? dx : 0.0;
    double oy = dy > 0.0 ? dy : 0.0;
    double inside = (dx > dy ? dx : dy);
    if (inside > 0.0) inside = 0.0;
    return sqrt(ox * ox + oy * oy) + inside - r;
}

/* Signed distance to line segment AB */
static double up_sdf_seg(double px, double py, double ax, double ay, double bx, double by) {
    double vx = bx - ax, vy = by - ay;
    double wx = px - ax, wy = py - ay;
    double c1 = vx * wx + vy * wy;
    double c2 = vx * vx + vy * vy;
    double t = (c2 > 1e-6) ? (c1 / c2) : 0.0;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    double dx = px - (ax + t * vx), dy = py - (ay + t * vy);
    return sqrt(dx * dx + dy * dy);
}

/* Dynamically synthesize a crisp 64x64 anti-aliased ARGB native Windows HICON or load custom .ico */
static HICON up_win_build_app_icon(int preset, const char* custom_path) {
    if (custom_path && custom_path[0]) {
        HICON loaded = (HICON)LoadImageA(NULL, custom_path, IMAGE_ICON, 64, 64, LR_LOADFROMFILE);
        if (loaded) return loaded;
    }
    const int S = 64;
    BITMAPV5HEADER bi;
    memset(&bi, 0, sizeof(bi));
    bi.bV5Size = sizeof(bi);
    bi.bV5Width = S;
    bi.bV5Height = -S;
    bi.bV5Planes = 1;
    bi.bV5BitCount = 32;
    bi.bV5Compression = BI_BITFIELDS;
    bi.bV5RedMask   = 0x00FF0000;
    bi.bV5GreenMask = 0x0000FF00;
    bi.bV5BlueMask  = 0x000000FF;
    bi.bV5AlphaMask = 0xFF000000;

    uint32_t* px = NULL;
    HDC hdc = GetDC(NULL);
    HBITMAP hColor = CreateDIBSection(hdc, (BITMAPINFO*)&bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    ReleaseDC(NULL, hdc);
    if (!hColor || !px) return LoadIconW(NULL, MAKEINTRESOURCEW(32512));

    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            double fx = (double)x + 0.5, fy = (double)y + 0.5;
            double d_outer = up_sdf_rbox(fx, fy, 32.0, 32.0, 29.0, 29.0, 13.0);
            double bg_a = 0.5 - d_outer;
            if (bg_a < 0.0) bg_a = 0.0;
            if (bg_a > 1.0) bg_a = 1.0;

            /* Subtle top-edge inner hairline */
            double d_rim = fabs(d_outer + 1.2) - 0.6;
            double rim_a = 0.5 - d_rim;
            if (rim_a < 0.0) rim_a = 0.0;
            if (rim_a > 1.0) rim_a = 1.0;

            double fg_a = 0.0;
            double fg_r = 244.0, fg_g = 244.0, fg_b = 245.0;

            if (preset == 2) {
                /* Crisp 4-pane Windows grid with rounded tiles */
                double d1 = up_sdf_rbox(fx, fy, 23.0, 23.0, 7.5, 7.5, 1.5);
                double d2 = up_sdf_rbox(fx, fy, 41.0, 23.0, 7.5, 7.5, 1.5);
                double d3 = up_sdf_rbox(fx, fy, 23.0, 41.0, 7.5, 7.5, 1.5);
                double d4 = up_sdf_rbox(fx, fy, 41.0, 41.0, 7.5, 7.5, 1.5);
                double dm = d1 < d2 ? d1 : d2;
                if (d3 < dm) dm = d3;
                if (d4 < dm) dm = d4;
                fg_a = 0.5 - dm;
                fg_r = 96.0; fg_g = 165.0; fg_b = 250.0;
            } else if (preset == 3) {
                /* Smooth Ubuntu ring + 3 nodes */
                double dist = sqrt((fx - 32.0) * (fx - 32.0) + (fy - 32.0) * (fy - 32.0));
                double dring = fabs(dist - 14.5) - 2.2;
                double n1 = sqrt((fx - 32.0)*(fx - 32.0) + (fy - 17.5)*(fy - 17.5)) - 4.0;
                double n2 = sqrt((fx - 19.4)*(fx - 19.4) + (fy - 39.2)*(fy - 39.2)) - 4.0;
                double n3 = sqrt((fx - 44.6)*(fx - 44.6) + (fy - 39.2)*(fy - 39.2)) - 4.0;
                double dm = dring;
                if (n1 < dm) dm = n1;
                if (n2 < dm) dm = n2;
                if (n3 < dm) dm = n3;
                fg_a = 0.5 - dm;
                fg_r = 251.0; fg_g = 146.0; fg_b = 60.0;
            } else if (preset == 1) {
                /* Precision framed terminal window + >_ */
                double dframe = fabs(up_sdf_rbox(fx, fy, 32.0, 32.0, 20.0, 17.0, 4.0)) - 1.5;
                double dbar = up_sdf_seg(fx, fy, 13.0, 21.5, 51.0, 21.5) - 1.0;
                double ds1 = up_sdf_seg(fx, fy, 20.0, 29.0, 27.5, 35.0) - 1.9;
                double ds2 = up_sdf_seg(fx, fy, 27.5, 35.0, 20.0, 41.0) - 1.9;
                double ds3 = up_sdf_seg(fx, fy, 32.0, 41.0, 43.0, 41.0) - 1.9;
                double dm = dframe < dbar ? dframe : dbar;
                if (ds1 < dm) dm = ds1;
                if (ds2 < dm) dm = ds2;
                if (ds3 < dm) dm = ds3;
                fg_a = 0.5 - dm;
            } else {
                /* Default sleek monochrome upterm geometric mark: crisp > chevron + _ bar */
                double ds1 = up_sdf_seg(fx, fy, 17.0, 21.0, 30.0, 32.0) - 2.8;
                double ds2 = up_sdf_seg(fx, fy, 30.0, 32.0, 17.0, 43.0) - 2.8;
                double ds3 = up_sdf_seg(fx, fy, 33.5, 43.0, 47.0, 43.0) - 2.6;
                double dm = ds1 < ds2 ? ds1 : ds2;
                if (ds3 < dm) dm = ds3;
                fg_a = 0.5 - dm;
            }
            if (fg_a < 0.0) fg_a = 0.0;
            if (fg_a > 1.0) fg_a = 1.0;

            /* Subtle vertical dark charcoal gradient inside squircle */
            double base_v = 11.0 + (fy / 64.0) * 10.0;
            double r = base_v + rim_a * 32.0;
            double g = base_v + rim_a * 32.0;
            double b = base_v + 2.0 + rim_a * 36.0;
            r = r * (1.0 - fg_a) + fg_r * fg_a;
            g = g * (1.0 - fg_a) + fg_g * fg_a;
            b = b * (1.0 - fg_a) + fg_b * fg_a;
            uint8_t al = (uint8_t)(bg_a * 255.0);
            uint8_t pr = (uint8_t)((r * al) / 255.0);
            uint8_t pg = (uint8_t)((g * al) / 255.0);
            uint8_t pb = (uint8_t)((b * al) / 255.0);
            px[y * S + x] = ((uint32_t)al << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | pb;
        }
    }

    HBITMAP hMask = CreateBitmap(S, S, 1, 1, NULL);
    ICONINFO ii;
    memset(&ii, 0, sizeof(ii));
    ii.fIcon = TRUE;
    ii.hbmColor = hColor;
    ii.hbmMask = hMask;
    HICON hi = CreateIconIndirect(&ii);
    DeleteObject(hColor);
    DeleteObject(hMask);
    return hi ? hi : LoadIconW(NULL, MAKEINTRESOURCEW(32512));
}

static void up_win_apply_icon(HWND hwnd, int preset, const char* custom_path) {
    (void)hwnd;
    g_app.app_icon_preset = preset;
    if (custom_path) snprintf(g_app.custom_icon_path, sizeof(g_app.custom_icon_path), "%s", custom_path);
    up_app_persist_prefs();
    HICON ni = up_win_build_app_icon(preset, custom_path);
    if (ni) {
        for (int i = 0; i < UP_MAX_WINDOWS; i++) {
            if (g_app.windows[i].in_use && g_app.windows[i].os_win) {
                HWND hw = (HWND)g_app.windows[i].os_win;
                SendMessageW(hw, WM_SETICON, ICON_SMALL, (LPARAM)ni);
                SendMessageW(hw, WM_SETICON, ICON_BIG, (LPARAM)ni);
            }
        }
        if (g_win_icon) DestroyIcon(g_win_icon);
        g_win_icon = ni;
    }
}

static void up_win_sync_dwm(HWND hwnd) {
    BOOL dark = up_cur_theme()->is_dark ? TRUE : FALSE;
    DWORD corner = 2 /* DWMWCP_ROUND */;
    if (hwnd && IsWindow(hwnd)) {
        DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
        DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));
    }
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use && g_app.windows[i].os_win) {
            HWND hw = (HWND)g_app.windows[i].os_win;
            if (hw != hwnd && IsWindow(hw)) {
                DwmSetWindowAttribute(hw, 20, &dark, sizeof(dark));
                DwmSetWindowAttribute(hw, 33, &corner, sizeof(corner));
            }
        }
    }
}

static void up_win_layout_panes(UpWindow* win, int w, int h) {
    if (!win) return;
    UpTab* tab = up_win_active_tab(win);
    if (!tab || tab->pane_count <= 0) return;
    int top = UP_TITLEBAR_H;
    int usable_w = w - (win->settings_open ? UP_DRAWER_W : 0);
    if (usable_w < 120) usable_w = w;
    int usable_h = h - top;
    if (usable_h < 60) usable_h = 60;

    up_tab_layout_panes(tab, win->zoomed_pane_active, 0, top, usable_w, usable_h);

    int n = tab->pane_count;
    int is_multi = (n > 1 && !win->zoomed_pane_active);
    int hdr_h = is_multi ? UP_PANE_HDR_H : 0;
    HWND hw = (HWND)win->os_win;
    HDC hdc = hw ? GetDC(hw) : NULL;
    for (int i = 0; i < n; i++) {
        UpPane* p = tab->panes[i];
        if (!p || p->rect_w <= 0 || p->rect_h <= 0) continue;
        int pfs = p->font_size >= 10 ? p->font_size : g_app.font_size;
        UpWinFontSet* fset = up_win_get_font_set(hdc, pfs);
        p->cell_w = fset->cell_w;
        p->cell_h = fset->cell_h;
        int cols = (p->rect_w - 20) / (p->cell_w > 0 ? p->cell_w : 8);
        int rows = (p->rect_h - hdr_h - 14) / (p->cell_h > 0 ? p->cell_h : 16);
        if (cols < 20) cols = 20;
        if (rows < 4) rows = 4;
        if (cols != p->vt.cols || rows != p->vt.rows) {
            EnterCriticalSection(&p->lock);
            up_vt_resize(&p->vt, cols, rows);
            LeaveCriticalSection(&p->lock);
            if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
        }
    }
    if (hdc) ReleaseDC(hw, hdc);
}

static void up_win_fill_rect(HDC hdc, int x, int y, int w, int h, COLORREF c) {
    if (w <= 0 || h <= 0) return;
    HBRUSH br = CreateSolidBrush(c);
    RECT r = { x, y, x + w, y + h };
    FillRect(hdc, &r, br);
    DeleteObject(br);
}

static void up_win_draw_line(HDC hdc, int x1, int y1, int x2, int y2, COLORREF c, int width) {
    HPEN pen = CreatePen(PS_SOLID, width, c);
    HGDIOBJ old = SelectObject(hdc, pen);
    MoveToEx(hdc, x1, y1, NULL);
    LineTo(hdc, x2, y2);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

/* Draw crisp distinct vector OS/shell icons:
 * 1=PowerShell (Windows 4-pane blue), 2=Ubuntu/WSL (3-node ring orange),
 * 3=CMD (framed prompt box), 4=Bash ($ prompt), 0=Zsh/Terminal (>_ chevron) */
static void up_win_draw_shell_icon(HDC hdc, int kind, int cx, int cy, COLORREF c) {
    if (kind == 1) {
        COLORREF wc = RGB(56, 152, 248);
        up_win_fill_rect(hdc, cx - 5, cy - 5, 4, 4, wc);
        up_win_fill_rect(hdc, cx + 1, cy - 5, 4, 4, wc);
        up_win_fill_rect(hdc, cx - 5, cy + 1, 4, 4, wc);
        up_win_fill_rect(hdc, cx + 1, cy + 1, 4, 4, wc);
    } else if (kind == 2) {
        COLORREF uc = RGB(233, 84, 32);
        HPEN pen = CreatePen(PS_SOLID, 1, uc);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Ellipse(hdc, cx - 5, cy - 5, cx + 6, cy + 6);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
        up_win_fill_rect(hdc, cx - 1, cy - 6, 3, 3, uc);
        up_win_fill_rect(hdc, cx - 6, cy + 2, 3, 3, uc);
        up_win_fill_rect(hdc, cx + 4, cy + 2, 3, 3, uc);
    } else if (kind == 3) {
        /* Command Prompt: crisp framed console box + >_ */
        HPEN pen = CreatePen(PS_SOLID, 1, c);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, cx - 6, cy - 5, cx + 7, cy + 6);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
        up_win_draw_line(hdc, cx - 3, cy - 2, cx - 1, cy, c, 1);
        up_win_draw_line(hdc, cx - 1, cy, cx - 3, cy + 2, c, 1);
        up_win_draw_line(hdc, cx + 1, cy + 2, cx + 4, cy + 2, c, 1);
    } else if (kind == 4) {
        /* Bash: crisp $_ indicator */
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, c);
        SetBkMode(hdc, TRANSPARENT);
        RECT r = { cx - 6, cy - 6, cx + 7, cy + 7 };
        DrawTextW(hdc, L"$", 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    } else {
        /* Minimal >_ terminal mark */
        up_win_draw_line(hdc, cx - 5, cy - 3, cx - 1, cy, c, 1);
        up_win_draw_line(hdc, cx - 1, cy, cx - 5, cy + 3, c, 1);
        up_win_draw_line(hdc, cx + 1, cy + 3, cx + 5, cy + 3, c, 1);
    }
}

/* Smooth translucent blue pulsing gradient border using Win32 AlphaBlend when agent operates */
static void up_win_draw_agent_aura(HDC hdc, int w, int h) {
    if (!g_app.agent_operating) return;
    double pulse = 0.40 + 0.50 * (0.5 + 0.5 * sin((double)g_app.agent_pulse_phase * 0.22));
    int band = 22;
    HDC mem = CreateCompatibleDC(hdc);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 1;
    bi.bmiHeader.biHeight = -band;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    uint32_t* px = NULL;
    HBITMAP bmp = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    if (!bmp || !px) { DeleteDC(mem); return; }
    HGDIOBJ old = SelectObject(mem, bmp);
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };

    /* Top edge gradient */
    for (int i = 0; i < band; i++) {
        double a = (1.0 - (double)i / (double)band) * 0.48 * pulse;
        uint8_t al = (uint8_t)(a * 255.0);
        uint8_t r = (uint8_t)(59 * al / 255), g = (uint8_t)(130 * al / 255), b = (uint8_t)(246 * al / 255);
        px[i] = ((uint32_t)al << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }
    AlphaBlend(hdc, 0, 0, w, band, mem, 0, 0, 1, band, bf);

    /* Bottom edge gradient */
    for (int i = 0; i < band; i++) {
        double a = ((double)(i + 1) / (double)band) * 0.48 * pulse;
        uint8_t al = (uint8_t)(a * 255.0);
        uint8_t r = (uint8_t)(59 * al / 255), g = (uint8_t)(130 * al / 255), b = (uint8_t)(246 * al / 255);
        px[i] = ((uint32_t)al << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
    }
    AlphaBlend(hdc, 0, h - band, w, band, mem, 0, 0, 1, band, bf);
    SelectObject(mem, old);
    DeleteObject(bmp);

    /* Left & Right edge gradients */
    bi.bmiHeader.biWidth = band;
    bi.bmiHeader.biHeight = -1;
    bmp = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    if (bmp && px) {
        old = SelectObject(mem, bmp);
        for (int i = 0; i < band; i++) {
            double a = (1.0 - (double)i / (double)band) * 0.48 * pulse;
            uint8_t al = (uint8_t)(a * 255.0);
            uint8_t r = (uint8_t)(59 * al / 255), g = (uint8_t)(130 * al / 255), b = (uint8_t)(246 * al / 255);
            px[i] = ((uint32_t)al << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        AlphaBlend(hdc, 0, 0, band, h, mem, 0, 0, band, 1, bf);
        for (int i = 0; i < band; i++) {
            double a = ((double)(i + 1) / (double)band) * 0.48 * pulse;
            uint8_t al = (uint8_t)(a * 255.0);
            uint8_t r = (uint8_t)(59 * al / 255), g = (uint8_t)(130 * al / 255), b = (uint8_t)(246 * al / 255);
            px[i] = ((uint32_t)al << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
        }
        AlphaBlend(hdc, w - band, 0, band, h, mem, 0, 0, band, 1, bf);
        SelectObject(mem, old);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
}

static void up_win_draw_x_sym(HDC hdc, int cx, int cy, int r, COLORREF c) {
    HPEN pen = CreatePen(PS_SOLID, 1, c);
    HGDIOBJ old = SelectObject(hdc, pen);
    MoveToEx(hdc, cx - r, cy - r, NULL); LineTo(hdc, cx + r + 1, cy + r + 1);
    MoveToEx(hdc, cx + r, cy - r, NULL); LineTo(hdc, cx - r - 1, cy + r + 1);
    SelectObject(hdc, old);
    DeleteObject(pen);
}

static void up_win_draw_btn_box(HDC hdc, int x, int y, int w, int h, const UpTheme* t, int is_base_elev, int is_selected, int is_hover, int is_pressed) {
    COLORREF bg = up_rgb_to_cref(is_base_elev ? t->bg_elevated : t->bg_subtle);
    if (is_selected) bg = up_rgb_to_cref(t->bg_active);
    if (is_hover) bg = up_rgb_to_cref(is_base_elev ? t->bg_active : t->bg_elevated);
    if (is_pressed) bg = up_rgb_to_cref(up_ui_press_bg(t));
    if (is_base_elev || is_selected || is_hover || is_pressed) {
        up_win_fill_rect(hdc, x, y, w, h, bg);
    }
    if (is_hover || is_pressed) {
        COLORREF bc = up_rgb_to_cref(is_pressed ? up_ui_press_border(t) : up_ui_hover_border(t));
        HPEN bp = CreatePen(PS_SOLID, 1, bc);
        HGDIOBJ op = SelectObject(hdc, bp);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, x, y, x + w, y + h);
        SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(bp);
    }
}

static int up_win_hit_drawer_btn(UpWindow* win, int x, int y) {
    if (!win || !win->settings_open || win->theme_dd_open) return 0;
    int dx = win->win_w - UP_DRAWER_W;
    if (x < dx || y < UP_TITLEBAR_H) return 0;
    int bw = (UP_DRAWER_W - 38) / 2;
    int ty = UP_TITLEBAR_H + 66;
    if (y >= ty && y < ty + 28 && x >= dx + 16 && x < dx + UP_DRAWER_W - 16) return 1;
    int my = ty + 36;
    if (y >= my && y < my + 28) {
        if (x >= dx + 16 && x < dx + 16 + bw) return 2;
        if (x >= dx + 22 + bw && x < dx + 22 + bw * 2) return 3;
    }
    int iy = my + 62;
    int iw = (UP_DRAWER_W - 32 - 18) / 4;
    if (y >= iy && y < iy + 30) {
        for (int i = 0; i < 4; i++) {
            int ix = dx + 16 + i * (iw + 6);
            if (x >= ix && x < ix + iw) return 4 + i;
        }
    }
    int cy = iy + 38;
    if (y >= cy && y < cy + 26 && x >= dx + 16 && x < dx + UP_DRAWER_W - 16) return 8;
    int fy = cy + 62;
    if (y >= fy && y < fy + 26) {
        if (x >= dx + 16 && x < dx + 16 + bw) return 9;
        if (x >= dx + 22 + bw && x < dx + 22 + bw * 2) return 10;
    }
    return 0;
}

static void up_win_paint_titlebar(HDC hdc, UpWindow* win, int w) {
    if (!win) return;
    const UpTheme* t = up_cur_theme();
    COLORREF bg_bar = up_rgb_to_cref(t->bg_subtle);
    COLORREF bg_elev = up_rgb_to_cref(t->bg_elevated);
    COLORREF bg_press = up_rgb_to_cref(up_ui_press_bg(t));
    COLORREF bg_term = up_rgb_to_cref(t->term_bg);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(38, 38, 43) : RGB(224, 224, 228);
    COLORREF hborder = up_rgb_to_cref(up_ui_hover_border(t));
    COLORREF pborder = up_rgb_to_cref(up_ui_press_border(t));

    up_win_fill_rect(hdc, 0, 0, w, UP_TITLEBAR_H, bg_bar);
    up_win_draw_line(hdc, 0, UP_TITLEBAR_H - 1, w, UP_TITLEBAR_H - 1, border, 1);

    int cw = 46;
    up_win_layout_tabbar(win, w, cw);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui);

    /* Clipped horizontal scrollable tab strip (O(visible) rendering even with 256 tabs) */
    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, win->tab_area_x, 0, win->tab_area_x + win->tab_area_w, UP_TITLEBAR_H);
    for (int i = 0; i < win->tab_count; i++) {
        UpTab* tab = &win->tabs[i];
        int x = tab->tab_x;
        int tab_w = tab->tab_w;
        if (x + tab_w < win->tab_area_x || x > win->tab_area_x + win->tab_area_w) continue;

        int is_act = (i == win->active_tab);
        int is_hov = (win->hover_zone == 1000 + i || win->hover_zone == 2000 + i);
        int is_prs = (win->pressed_zone == 1000 + i);
        int is_ren = (win->rename_tab_idx == i);
        if (is_act || is_ren) {
            up_win_fill_rect(hdc, x, 6, tab_w, UP_TITLEBAR_H - 5, is_prs ? bg_press : bg_term);
            COLORREF tb = is_ren ? pborder : (is_prs ? pborder : (is_hov ? hborder : border));
            up_win_draw_line(hdc, x, 6, x + tab_w, 6, tb, 1);
            up_win_draw_line(hdc, x, 6, x, UP_TITLEBAR_H, tb, 1);
            up_win_draw_line(hdc, x + tab_w - 1, 6, x + tab_w - 1, UP_TITLEBAR_H, tb, 1);
        } else if (is_prs) {
            up_win_fill_rect(hdc, x, 6, tab_w, UP_TITLEBAR_H - 7, bg_press);
            up_win_draw_line(hdc, x, 6, x + tab_w, 6, pborder, 1);
        } else if (is_hov) {
            up_win_fill_rect(hdc, x, 6, tab_w, UP_TITLEBAR_H - 7, bg_elev);
            up_win_draw_line(hdc, x, 6, x + tab_w, 6, hborder, 1);
        }

        COLORREF ic_col = (is_act || is_hov || is_prs || is_ren) ? fg1 : fg2;
        if (g_app.alt_hints_visible && i < 9 && !is_ren) {
            up_win_fill_rect(hdc, x + 9, 14, 15, 16, up_rgb_to_cref(t->bg_active));
            HPEN bpen = CreatePen(PS_SOLID, 1, fg2);
            HGDIOBJ bop = SelectObject(hdc, bpen);
            HGDIOBJ bob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, x + 9, 14, x + 24, 30);
            SelectObject(hdc, bob); SelectObject(hdc, bop); DeleteObject(bpen);
            SelectObject(hdc, g_font_ui_sm);
            SetTextColor(hdc, fg1);
            wchar_t digit[2] = { (wchar_t)(L'1' + i), 0 };
            RECT dr = { x + 9, 14, x + 24, 30 };
            DrawTextW(hdc, digit, 1, &dr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(hdc, g_font_ui);
        } else {
            up_win_draw_shell_icon(hdc, tab->icon_kind, x + 16, 22, ic_col);
        }

        if (is_ren) {
            up_win_paint_text_input(hdc, x + 24, 9, tab_w - 28, UP_TITLEBAR_H - 12, &win->rename_input, "Tab name...", 1);
        } else {
            SelectObject(hdc, g_font_ui);
            SetTextColor(hdc, (is_act || is_hov || is_prs) ? fg1 : fg2);
            RECT tr = { x + 28, 10, x + tab_w - 24, UP_TITLEBAR_H - 2 };
            wchar_t wtitle[128];
            MultiByteToWideChar(CP_UTF8, 0, tab->title, -1, wtitle, 128);
            DrawTextW(hdc, wtitle, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

            if (is_act || is_hov) {
                int cx = x + tab_w - 14, cy = 22;
                int x_hov = (win->hover_zone == 2000 + i);
                int x_prs = (win->pressed_zone == 2000 + i);
                COLORREF xfg = ic_col;
                if (x_prs) {
                    up_win_fill_rect(hdc, cx - 8, cy - 8, 16, 16, RGB(185, 28, 28));
                    xfg = RGB(255, 255, 255);
                } else if (x_hov) {
                    up_win_fill_rect(hdc, cx - 8, cy - 8, 16, 16, up_rgb_to_cref(t->bg_active));
                    xfg = fg1;
                }
                up_win_draw_line(hdc, cx - 3, cy - 3, cx + 4, cy + 4, xfg, 1);
                up_win_draw_line(hdc, cx + 3, cy - 3, cx - 4, cy + 4, xfg, 1);
            }
        }
    }
    RestoreDC(hdc, saved);

    /* Overflow tab navigation controls (<, >, v N) when many tabs are open */
    if (win->tab_overflow) {
        up_win_draw_btn_box(hdc, win->tab_left_x, 8, win->tab_left_w, 24, t, 0, 0, win->hover_zone == 7, win->pressed_zone == 7);
        int lcx = win->tab_left_x + win->tab_left_w / 2, lcy = 20;
        up_win_draw_line(hdc, lcx + 2, lcy - 4, lcx - 2, lcy, fg1, 1);
        up_win_draw_line(hdc, lcx - 2, lcy, lcx + 3, lcy + 5, fg1, 1);

        up_win_draw_btn_box(hdc, win->tab_right_x, 8, win->tab_right_w, 24, t, 0, 0, win->hover_zone == 8, win->pressed_zone == 8);
        int rcx = win->tab_right_x + win->tab_right_w / 2, rcy = 20;
        up_win_draw_line(hdc, rcx - 2, rcy - 4, rcx + 2, rcy, fg1, 1);
        up_win_draw_line(hdc, rcx + 2, rcy, rcx - 3, rcy + 5, fg1, 1);

        up_win_draw_btn_box(hdc, win->tab_list_x, 8, win->tab_list_w, 24, t, 0, win->tab_list_open, win->hover_zone == 9, win->pressed_zone == 9);
        wchar_t cntw[16];
        swprintf(cntw, 16, L"%d", win->tab_count);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, fg1);
        RECT tcr = { win->tab_list_x + 2, 8, win->tab_list_x + win->tab_list_w - 14, 32 };
        DrawTextW(hdc, cntw, -1, &tcr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        int vcx = win->tab_list_x + win->tab_list_w - 9, vcy = 20;
        up_win_draw_line(hdc, vcx - 3, vcy - 1, vcx, vcy + 2, fg2, 1);
        up_win_draw_line(hdc, vcx, vcy + 2, vcx + 4, vcy - 2, fg2, 1);
    }

    /* [+] New Tab button */
    up_win_draw_btn_box(hdc, win->plus_x, 8, win->plus_w, 24, t, 0, 0, win->hover_zone == 1, win->pressed_zone == 1);
    int pcx = win->plus_x + 14, pcy = 20;
    up_win_draw_line(hdc, pcx - 4, pcy, pcx + 5, pcy, fg1, 1);
    up_win_draw_line(hdc, pcx, pcy - 4, pcx, pcy + 5, fg1, 1);

    /* Immediately right of [+]: Default Shell OS icon */
    up_win_draw_btn_box(hdc, win->shell_btn_x, 8, win->shell_btn_w, 24, t, 0, win->shell_menu_open, win->hover_zone == 2, win->pressed_zone == 2);
    int def_icon = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count)
        ? g_app.shells[g_app.default_shell].icon_kind : 1;
    up_win_draw_shell_icon(hdc, def_icon, win->shell_btn_x + 14, 20, fg1);

    /* Single [...] button at far right before window caption buttons */
    up_win_draw_btn_box(hdc, win->more_x, 6, win->more_w, 26, t, 0, win->settings_open, win->hover_zone == 3, win->pressed_zone == 3);
    int mcx = win->more_x + win->more_w / 2, mcy = 19;
    up_win_fill_rect(hdc, mcx - 6, mcy - 1, 2, 2, fg1);
    up_win_fill_rect(hdc, mcx - 1, mcy - 1, 2, 2, fg1);
    up_win_fill_rect(hdc, mcx + 4, mcy - 1, 2, 2, fg1);

    /* Minimize button */
    if (win->pressed_zone == 4) up_win_fill_rect(hdc, win->min_x, 0, cw, UP_TITLEBAR_H - 1, bg_press);
    else if (win->hover_zone == 4) up_win_fill_rect(hdc, win->min_x, 0, cw, UP_TITLEBAR_H - 1, bg_elev);
    up_win_draw_line(hdc, win->min_x + 18, 19, win->min_x + 28, 19, fg1, 1);

    /* Maximize / Restore button */
    if (win->pressed_zone == 5) up_win_fill_rect(hdc, win->max_x, 0, cw, UP_TITLEBAR_H - 1, bg_press);
    else if (win->hover_zone == 5) up_win_fill_rect(hdc, win->max_x, 0, cw, UP_TITLEBAR_H - 1, bg_elev);
    HPEN cpen = CreatePen(PS_SOLID, 1, fg1);
    HGDIOBJ op = SelectObject(hdc, cpen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, win->max_x + 18, 14, win->max_x + 28, 24);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(cpen);

    /* Close button */
    COLORREF close_fg = fg1;
    if (win->pressed_zone == 6) {
        up_win_fill_rect(hdc, win->close_x, 0, cw, UP_TITLEBAR_H - 1, RGB(185, 28, 28));
        close_fg = RGB(255, 255, 255);
    } else if (win->hover_zone == 6) {
        up_win_fill_rect(hdc, win->close_x, 0, cw, UP_TITLEBAR_H - 1, RGB(232, 17, 35));
        close_fg = RGB(255, 255, 255);
    }
    int clx = win->close_x + 23, cly = 19;
    up_win_draw_line(hdc, clx - 4, cly - 4, clx + 5, cly + 5, close_fg, 1);
    up_win_draw_line(hdc, clx + 4, cly - 4, clx - 5, cly + 5, close_fg, 1);
}

static void up_win_paint_pane(HDC hdc, UpWindow* win, UpPane* p, int is_active, int is_multi) {
    const UpTheme* t = up_cur_theme();
    int win_focused = win ? win->is_focused : 1;
    int pane_dimmed = (!win_focused || (is_multi && !is_active));
    int fg_pct = (!win_focused) ? 62 : ((is_multi && !is_active) ? 52 : 100);
    int pfs = p->font_size >= 10 ? p->font_size : g_app.font_size;
    UpWinFontSet* fset = up_win_get_font_set(hdc, pfs);
    int cw_px = fset->cell_w > 0 ? fset->cell_w : g_cell_w;
    int ch_px = fset->cell_h > 0 ? fset->cell_h : g_cell_h;
    p->cell_w = cw_px;
    p->cell_h = ch_px;

    COLORREF tbg = up_rgb_to_cref(t->term_bg);
    COLORREF active_border = t->is_dark ? RGB(92, 92, 104) : RGB(140, 140, 152);
    COLORREF inactive_border = t->is_dark ? RGB(34, 34, 40) : RGB(220, 220, 226);
    up_win_fill_rect(hdc, p->rect_x, p->rect_y, p->rect_w, p->rect_h, tbg);

    /* Minimal 20px split-pane drag grip bar when multiple panes are visible */
    int hdr_h = is_multi ? UP_PANE_HDR_H : 0;
    if (is_multi) {
        COLORREF hbg = up_rgb_to_cref((is_active && win_focused) ? t->bg_elevated : t->bg_subtle);
        uint32_t hfg_rgb = (is_active && win_focused) ? t->text_primary : up_blend_rgb(t->text_secondary, t->bg_subtle, 65);
        COLORREF hfg = up_rgb_to_cref(hfg_rgb);
        COLORREF hsep = t->is_dark ? RGB(38, 38, 44) : RGB(222, 222, 226);
        up_win_fill_rect(hdc, p->rect_x, p->rect_y, p->rect_w, hdr_h, hbg);
        up_win_draw_line(hdc, p->rect_x, p->rect_y + hdr_h - 1, p->rect_x + p->rect_w, p->rect_y + hdr_h - 1, hsep, 1);
        /* 6-dot minimalist drag grip on left */
        int gx = p->rect_x + 8, gy = p->rect_y + 6;
        for (int r = 0; r < 3; r++) {
            up_win_fill_rect(hdc, gx, gy + r * 3, 2, 2, hfg);
            up_win_fill_rect(hdc, gx + 4, gy + r * 3, 2, 2, hfg);
        }
        up_win_draw_shell_icon(hdc, p->icon_kind, p->rect_x + 24, p->rect_y + 10, hfg);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, hfg);
        wchar_t wpt[128];
        MultiByteToWideChar(CP_UTF8, 0, p->title, -1, wpt, 128);
        RECT pr = { p->rect_x + 36, p->rect_y, p->rect_x + p->rect_w - 28, p->rect_y + hdr_h };
        DrawTextW(hdc, wpt, -1, &pr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        /* Subtle pane close x */
        int cx = p->rect_x + p->rect_w - 13, cy = p->rect_y + 10;
        up_win_draw_line(hdc, cx - 3, cy - 3, cx + 4, cy + 4, hfg, 1);
        up_win_draw_line(hdc, cx + 3, cy - 3, cx - 4, cy + 4, hfg, 1);
    }

    EnterCriticalSection(&p->lock);
    up_scan_pane_inline_images(p);
    int pad_x = p->rect_x + 10;
    int pad_y = p->rect_y + hdr_h + 8;
    int cols = p->vt.cols;
    int rows = p->vt.rows;

    for (int r = 0; r < rows; r++) {
        int y = pad_y + r * ch_px;
        if (y + ch_px > p->rect_y + p->rect_h) break;

        UpCell* row_cells = NULL;
        int row_cols = cols;
        int eff = r - p->vt.scroll_offset;
        if (eff < 0) {
            int sb_idx = p->vt.sb_count + eff;
            int sc = 0;
            row_cells = up_vt_sb_row(&p->vt, sb_idx, &sc);
            if (sc < row_cols) row_cols = sc;
        } else if (eff < rows) {
            row_cells = up_vt_row(&p->vt, eff);
        }
        if (!row_cells) continue;

        /* Batch adjacent ASCII narrow cells via ExtTextOutW dx grid; render wide/Unicode/combining cells with CJK fallback */
        int c = 0;
        while (c < row_cols) {
            /* Skip wide continuation spacer cells */
            if (row_cells[c].width == 0) { c++; continue; }

            uint32_t fg = row_cells[c].fg;
            uint32_t bg = row_cells[c].bg;
            uint8_t bold = row_cells[c].bold;
            uint32_t draw_fg = (fg_pct < 100) ? up_blend_rgb(fg, t->term_bg, fg_pct) : fg;
            uint32_t draw_bg = (bg != t->term_bg && fg_pct < 100) ? up_blend_rgb(bg, t->term_bg, fg_pct) : bg;

            /* Non-ASCII, wide, or combining cluster -> render with CJK/Unicode cluster alignment */
            if (row_cells[c].width > 1 || row_cells[c].ch >= 128 || row_cells[c].comb_len > 0) {
                int cw = row_cells[c].width > 0 ? row_cells[c].width : 1;
                int rx = pad_x + c * cw_px;
                if (bg != t->term_bg) {
                    up_win_fill_rect(hdc, rx, y, cw * cw_px, ch_px, up_rgb_to_cref(draw_bg));
                }
                for (int k = 0; k < cw && (c + k) < cols; k++) {
                    int cc = c + k;
                    int sm = (eff >= 0 && eff < rows) ? up_cell_search_match(win->search_open, eff, cc) : 0;
                    int sel = (eff >= 0 && eff < rows) ? up_cell_in_selection(p, eff, cc) : 0;
                    if (sm == 2) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, RGB(234, 179, 8));
                    else if (sm == 1) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, t->is_dark ? RGB(92, 74, 24) : RGB(254, 240, 138));
                    else if (sel) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, t->is_dark ? RGB(38, 79, 120) : RGB(191, 219, 254));
                }
                /* Pixel-exact procedural renderer for Block Elements, Box Drawing, Braille, & Geometric blocks */
                UpCellRect grects[16];
                int gn = (row_cells[c].comb_len == 0) ? up_decode_cell_glyph(row_cells[c].ch, grects, 16) : 0;
                if (gn != 0) {
                    uint32_t cell_bg_rgb = (bg != t->term_bg) ? draw_bg : t->term_bg;
                    for (int gi = 0; gi < gn; gi++) {
                        int gx0 = rx + (grects[gi].x0 * cw_px) / 1000;
                        int gy0 = y + (grects[gi].y0 * ch_px) / 1000;
                        int gx1 = rx + (grects[gi].x1 * cw_px) / 1000;
                        int gy1 = y + (grects[gi].y1 * ch_px) / 1000;
                        if (gx1 <= gx0) gx1 = gx0 + 1;
                        if (gy1 <= gy0) gy1 = gy0 + 1;
                        uint32_t col_rgb = (grects[gi].shade_pct < 100)
                            ? up_blend_rgb(draw_fg, cell_bg_rgb, grects[gi].shade_pct) : draw_fg;
                        up_win_fill_rect(hdc, gx0, gy0, gx1 - gx0, gy1 - gy0, up_rgb_to_cref(col_rgb));
                    }
                    c += cw;
                    continue;
                }
                wchar_t wbuf[12];
                int wn = up_win_cp_to_utf16(row_cells[c].ch, wbuf);
                for (int ci = 0; ci < row_cells[c].comb_len && ci < 3 && wn < 10; ci++) {
                    wn += up_win_cp_to_utf16(row_cells[c].comb[ci], wbuf + wn);
                }
                int use_cjk = up_win_is_cjk_cp(row_cells[c].ch) && fset->cjk != NULL;
                SelectObject(hdc, use_cjk ? (bold ? fset->cjk_b : fset->cjk) : (bold ? fset->mono_b : fset->mono));
                SetTextColor(hdc, up_rgb_to_cref(draw_fg));
                SetBkMode(hdc, TRANSPARENT);
                RECT cr = { rx, y, rx + cw * cw_px, y + ch_px };
                if (use_cjk) {
                    DrawTextW(hdc, wbuf, wn, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
                } else {
                    ExtTextOutW(hdc, rx, y, ETO_CLIPPED, &cr, wbuf, (UINT)wn, NULL);
                }
                c += cw;
                continue;
            }

            wchar_t run[UP_VT_MAX_COLS + 1];
            INT dx_arr[UP_VT_MAX_COLS + 1];
            int rlen = 0;
            int start_c = c;
            while (c < row_cols && row_cells[c].width == 1 && row_cells[c].ch < 128 && row_cells[c].comb_len == 0 &&
                   row_cells[c].fg == fg && row_cells[c].bg == bg && row_cells[c].bold == bold) {
                uint32_t cp = row_cells[c].ch;
                run[rlen] = (cp >= 32 && cp < 128) ? (wchar_t)cp : L' ';
                dx_arr[rlen] = cw_px;
                rlen++;
                c++;
            }
            int rx = pad_x + start_c * cw_px;
            if (bg != t->term_bg) {
                up_win_fill_rect(hdc, rx, y, rlen * cw_px, ch_px, up_rgb_to_cref(draw_bg));
            }
            /* Draw selection and search highlights cleanly per cell */
            for (int k = 0; k < rlen; k++) {
                int cc = start_c + k;
                int sm = (eff >= 0 && eff < rows) ? up_cell_search_match(win->search_open, eff, cc) : 0;
                int sel = (eff >= 0 && eff < rows) ? up_cell_in_selection(p, eff, cc) : 0;
                if (sm == 2) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, RGB(234, 179, 8));
                else if (sm == 1) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, t->is_dark ? RGB(92, 74, 24) : RGB(254, 240, 138));
                else if (sel) up_win_fill_rect(hdc, pad_x + cc * cw_px, y, cw_px, ch_px, t->is_dark ? RGB(38, 79, 120) : RGB(191, 219, 254));
            }
            /* Skip drawing pure-space runs with default background */
            int has_ink = 0;
            for (int k = 0; k < rlen; k++) { if (run[k] != L' ') { has_ink = 1; break; } }
            if (has_ink) {
                SelectObject(hdc, bold ? fset->mono_b : fset->mono);
                SetTextColor(hdc, up_rgb_to_cref(draw_fg));
                SetBkMode(hdc, TRANSPARENT);
                ExtTextOutW(hdc, rx, y, 0, NULL, run, (UINT)rlen, dx_arr);
            }
        }
        /* Underline hovered URL, file path, or clickable local image link (scrollback-aware) */
        if (r == p->hover_link_row && p->hover_link_c1 >= p->hover_link_c0) {
            int ux0 = pad_x + p->hover_link_c0 * cw_px;
            int ux1 = pad_x + (p->hover_link_c1 + 1) * cw_px;
            up_win_draw_line(hdc, ux0, y + ch_px - 2, ux1, y + ch_px - 2, RGB(96, 165, 250), 1);
        }
    }

    /* Inline @ command text + live ghost Auto-Suggestion directly at cursor (no modal panel!) */
    int ime_in_pane = (win_focused && is_active && p->vt.scroll_offset == 0 && !win->search_open && !win->fzf_open &&
                       !win->clip_open && !g_app.agent_consent_open && !g_app.agent_config_open &&
                       g_app.ime_active && g_app.ime_preedit_len > 0);
    if (win_focused && is_active && p->vt.scroll_offset == 0 && p->inline_at_active) {
        int gx = pad_x + p->vt.cur_col * cw_px;
        int gy = pad_y + p->vt.cur_row * ch_px;
        if (p->inline_at_len > 0) {
            int cols_drawn = up_win_draw_text_clusters_font(hdc, fset->mono, fset->mono_b, fset->cjk, fset->cjk_b,
                gx, gy, cw_px, ch_px, p->inline_at_buf, p->inline_at_len, t->is_dark ? RGB(96, 165, 250) : RGB(37, 99, 235), 1);
            gx += cols_drawn * cw_px;
        }
        if (ime_in_pane) {
            int pw = up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len);
            if (pw < 1) pw = 1;
            up_win_fill_rect(hdc, gx, gy, pw * cw_px, ch_px, t->is_dark ? RGB(37, 99, 235) : RGB(191, 219, 254));
            up_win_draw_text_clusters_font(hdc, fset->mono, fset->mono_b, fset->cjk, fset->cjk_b,
                gx, gy, cw_px, ch_px, g_app.ime_preedit, g_app.ime_preedit_len,
                t->is_dark ? RGB(255, 255, 255) : RGB(17, 17, 19), 0);
            up_win_fill_rect(hdc, gx, gy + ch_px - 2, pw * cw_px, 2, t->is_dark ? RGB(147, 197, 253) : RGB(37, 99, 235));
            gx += pw * cw_px;
        }
        if (up_cursor_is_visible()) up_win_fill_rect(hdc, gx, gy + 1, 2, ch_px - 2, RGB(96, 165, 250));
        char gbuf[128] = {0};
        const char* ghost = up_at_inline_ghost(p, gbuf, sizeof(gbuf));
        if (ghost && ghost[0]) {
            wchar_t wg[128];
            int gn = MultiByteToWideChar(CP_UTF8, 0, ghost, -1, wg, 128);
            if (gn > 1) {
                SelectObject(hdc, fset->mono);
                SetTextColor(hdc, t->is_dark ? RGB(106, 106, 116) : RGB(161, 161, 170));
                TextOutW(hdc, gx + 2, gy, wg, gn - 1);
            }
        }
    } else if (win_focused && is_active && p->vt.scroll_offset == 0 && !win->search_open && !win->fzf_open && !win->clip_open) {
        const char* ghost = up_pane_autosuggest(p);
        if (ghost && ghost[0]) {
            wchar_t wg[256];
            int wn = MultiByteToWideChar(CP_UTF8, 0, ghost, -1, wg, 256);
            if (wn > 1) {
                SelectObject(hdc, fset->mono);
                SetTextColor(hdc, t->is_dark ? RGB(106, 106, 116) : RGB(161, 161, 170));
                SetBkMode(hdc, TRANSPARENT);
                int gx = pad_x + p->vt.cur_col * cw_px;
                int gy = pad_y + p->vt.cur_row * ch_px;
                TextOutW(hdc, gx, gy, wg, wn - 1);
            }
        }
    }

    /* Native inline IME preedit right inside the shell: selected-style highlight box + bottom underline */
    if (ime_in_pane && !p->inline_at_active) {
        int ix = pad_x + p->vt.cur_col * cw_px;
        int iy = pad_y + p->vt.cur_row * ch_px;
        int pw = up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len);
        if (pw < 1) pw = 1;
        COLORREF sel_bg = t->is_dark ? RGB(37, 99, 235) : RGB(191, 219, 254);
        COLORREF sel_fg = t->is_dark ? RGB(255, 255, 255) : RGB(17, 17, 19);
        COLORREF ul_col = t->is_dark ? RGB(147, 197, 253) : RGB(37, 99, 235);
        up_win_fill_rect(hdc, ix, iy, pw * cw_px, ch_px, sel_bg);
        up_win_draw_text_clusters_font(hdc, fset->mono, fset->mono_b, fset->cjk, fset->cjk_b,
            ix, iy, cw_px, ch_px, g_app.ime_preedit, g_app.ime_preedit_len, sel_fg, 0);
        up_win_fill_rect(hdc, ix, iy + ch_px - 2, pw * cw_px, 2, ul_col);
    } else if (win_focused && is_active && p->vt.show_cursor && p->vt.scroll_offset == 0 && !p->inline_at_active &&
               !win->search_open && !win->fzf_open && up_cursor_is_visible()) {
        /* Crisp native blinking vertical bar cursor when at live bottom */
        int cx = pad_x + p->vt.cur_col * cw_px;
        int cy = pad_y + p->vt.cur_row * ch_px;
        up_win_fill_rect(hdc, cx, cy + 1, 2, ch_px - 2, up_rgb_to_cref(t->term_fg));
    }

    /* Cursor-anchored WYSIWYG rounded-box cropped inline images (multi-image supported) */
    for (int i = 0; i < p->img_count; i++) {
        UpInlineImage* im = &p->imgs[i];
        if (!im->active || !im->bgra) continue;
        int draw_row = im->anchor_row + (im->is_auto_path ? p->vt.scroll_offset : 0);
        if (draw_row < 0 || draw_row >= rows) continue;
        int ix = pad_x + im->anchor_col * cw_px;
        int iy = pad_y + draw_row * ch_px - 4;
        if (ix + UP_INLINE_THUMB_W > p->rect_x + p->rect_w - 8) ix = p->rect_x + p->rect_w - UP_INLINE_THUMB_W - 8;
        if (iy < p->rect_y + 4) iy = p->rect_y + 4;
        if (iy + UP_INLINE_THUMB_H > p->rect_y + p->rect_h - 6) iy = p->rect_y + p->rect_h - UP_INLINE_THUMB_H - 6;
        int is_sel = up_img_in_selection(p, im);
        uint32_t bcol = is_sel ? 0x3B82F6u : (t->is_dark ? 0x3F3F46u : 0xD4D4D8u);
        uint32_t* thumb = up_make_rounded_thumb(im, UP_INLINE_THUMB_W, UP_INLINE_THUMB_H, UP_INLINE_THUMB_R, bcol);
        if (thumb) {
            HDC mdc = CreateCompatibleDC(hdc);
            BITMAPINFO bmi;
            memset(&bmi, 0, sizeof(bmi));
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = UP_INLINE_THUMB_W;
            bmi.bmiHeader.biHeight = -UP_INLINE_THUMB_H;
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            uint32_t* dpx = NULL;
            HBITMAP hbm = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void**)&dpx, NULL, 0);
            if (hbm && dpx) {
                memcpy(dpx, thumb, (size_t)UP_INLINE_THUMB_W * (size_t)UP_INLINE_THUMB_H * 4);
                HGDIOBJ oldb = SelectObject(mdc, hbm);
                BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
                AlphaBlend(hdc, ix, iy, UP_INLINE_THUMB_W, UP_INLINE_THUMB_H, mdc, 0, 0, UP_INLINE_THUMB_W, UP_INLINE_THUMB_H, bf);
                SelectObject(mdc, oldb);
                DeleteObject(hbm);
            }
            DeleteDC(mdc);
            free(thumb);
        }
    }
    LeaveCriticalSection(&p->lock);

    /* Subtle dimming veil over inactive split panes and unfocused windows so the active pane stands out cleanly */
    if (pane_dimmed) {
        uint8_t vr = t->is_dark ? 0 : 244;
        uint8_t vg = t->is_dark ? 0 : 244;
        uint8_t vb = t->is_dark ? 0 : 246;
        uint8_t va = (!win_focused) ? 38 : 64;
        up_win_alpha_fill(hdc, p->rect_x, p->rect_y + hdr_h, p->rect_w, p->rect_h - hdr_h, vr, vg, vb, va);
    }

    if (is_multi) {
        HPEN pen = CreatePen(PS_SOLID, 1, (is_active && win_focused) ? active_border : inactive_border);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, p->rect_x, p->rect_y, p->rect_x + p->rect_w, p->rect_y + p->rect_h);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

static void up_win_paint_settings_drawer(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !win->settings_open) return;
    const UpTheme* t = up_cur_theme();
    int dx = w - UP_DRAWER_W;
    int dy = UP_TITLEBAR_H;
    int dh = h - dy;
    COLORREF bg = up_rgb_to_cref(t->bg_subtle);
    COLORREF elev = up_rgb_to_cref(t->bg_elevated);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(42, 42, 48) : RGB(220, 220, 224);

    up_win_fill_rect(hdc, dx, dy, UP_DRAWER_W, dh, bg);
    up_win_draw_line(hdc, dx, dy, dx, h, border, 1);

    SetBkMode(hdc, TRANSPARENT);
    int y = dy + 16;

    SelectObject(hdc, g_font_ui);
    SetTextColor(hdc, fg1);
    TextOutW(hdc, dx + 16, y, L"Settings", 8);
    y += 30;

    /* Theme section: real Dropdown button with color swatch + chevron */
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    wchar_t tlbl[48];
    swprintf(tlbl, 48, L"Color Theme (%d)", g_app.theme_count);
    TextOutW(hdc, dx + 16, y, tlbl, (int)wcslen(tlbl));
    y += 20;

    up_win_draw_btn_box(hdc, dx + 16, y, UP_DRAWER_W - 32, 28, t, 1, win->theme_dd_open, win->hover_drawer_btn == 1, win->pressed_drawer_btn == 1);
    if (!win->theme_dd_open && win->hover_drawer_btn != 1 && win->pressed_drawer_btn != 1) {
        HPEN ddpen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ ddop = SelectObject(hdc, ddpen);
        HGDIOBJ ddob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, dx + 16, y, dx + UP_DRAWER_W - 16, y + 28);
        SelectObject(hdc, ddob); SelectObject(hdc, ddop); DeleteObject(ddpen);
    }
    /* Swatch dot */
    up_win_fill_rect(hdc, dx + 24, y + 8, 12, 12, up_rgb_to_cref(t->term_bg));
    up_win_fill_rect(hdc, dx + 30, y + 8, 6, 12, up_rgb_to_cref(t->term_fg));
    SelectObject(hdc, g_font_ui);
    SetTextColor(hdc, fg1);
    wchar_t tname[96];
    MultiByteToWideChar(CP_UTF8, 0, t->name, -1, tname, 96);
    RECT tr = { dx + 44, y, dx + UP_DRAWER_W - 36, y + 28 };
    DrawTextW(hdc, tname, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    /* Crisp dropdown chevron v */
    int chx = dx + UP_DRAWER_W - 28, chy = y + 13;
    up_win_draw_line(hdc, chx - 4, chy - 2, chx, chy + 2, fg2, 1);
    up_win_draw_line(hdc, chx, chy + 2, chx + 4, chy - 2, fg2, 1);
    y += 36;

    /* Light/Dark + Load .colortheme buttons */
    int bw = (UP_DRAWER_W - 38) / 2;
    up_win_draw_btn_box(hdc, dx + 16, y, bw, 28, t, 1, 0, win->hover_drawer_btn == 2, win->pressed_drawer_btn == 2);
    SetTextColor(hdc, fg1);
    RECT r1 = { dx + 16, y, dx + 16 + bw, y + 28 };
    DrawTextW(hdc, L"Light / Dark", -1, &r1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    up_win_draw_btn_box(hdc, dx + 22 + bw, y, bw, 28, t, 1, 0, win->hover_drawer_btn == 3, win->pressed_drawer_btn == 3);
    RECT r2 = { dx + 22 + bw, y, dx + 22 + bw * 2, y + 28 };
    DrawTextW(hdc, L".colortheme", -1, &r2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 42;

    /* App Icon setting */
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    TextOutW(hdc, dx + 16, y, L"App Icon", 8);
    y += 20;
    const wchar_t* iconLabels[4] = { L"Up", L"Box", L"Win", L"Linux" };
    int iw = (UP_DRAWER_W - 32 - 18) / 4;
    SelectObject(hdc, g_font_ui_sm);
    for (int i = 0; i < 4; i++) {
        int ix = dx + 16 + i * (iw + 6);
        int sel = (i == g_app.app_icon_preset);
        int hov = (win->hover_drawer_btn == 4 + i);
        int prs = (win->pressed_drawer_btn == 4 + i);
        up_win_draw_btn_box(hdc, ix, y, iw, 30, t, 1, sel, hov, prs);
        SetTextColor(hdc, (sel || hov || prs) ? fg1 : fg2);
        RECT ir = { ix, y, ix + iw, y + 30 };
        DrawTextW(hdc, iconLabels[i], -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    y += 38;
    up_win_draw_btn_box(hdc, dx + 16, y, UP_DRAWER_W - 32, 26, t, 1, 0, win->hover_drawer_btn == 8, win->pressed_drawer_btn == 8);
    SetTextColor(hdc, fg1);
    RECT icf = { dx + 16, y, dx + UP_DRAWER_W - 16, y + 26 };
    DrawTextW(hdc, L"Load Custom .ico", -1, &icf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 42;

    /* Font size (per active pane / window) */
    SetTextColor(hdc, fg2);
    UpPane* fsp = up_win_active_pane(win);
    int cur_fs = (fsp && fsp->font_size >= 10) ? fsp->font_size : g_app.font_size;
    char flbl[64];
    snprintf(flbl, sizeof(flbl), "Font Size: %d px", cur_fs);
    wchar_t wfl[64];
    MultiByteToWideChar(CP_UTF8, 0, flbl, -1, wfl, 64);
    TextOutW(hdc, dx + 16, y, wfl, (int)wcslen(wfl));
    y += 20;
    up_win_draw_btn_box(hdc, dx + 16, y, bw, 26, t, 1, 0, win->hover_drawer_btn == 9, win->pressed_drawer_btn == 9);
    SetTextColor(hdc, fg1);
    RECT fm = { dx + 16, y, dx + 16 + bw, y + 26 };
    DrawTextW(hdc, L"A-", -1, &fm, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    up_win_draw_btn_box(hdc, dx + 22 + bw, y, bw, 26, t, 1, 0, win->hover_drawer_btn == 10, win->pressed_drawer_btn == 10);
    RECT fp = { dx + 22 + bw, y, dx + 22 + bw * 2, y + 26 };
    DrawTextW(hdc, L"A+", -1, &fp, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 42;

    /* Shortcuts reference (clean 2-column alignment) */
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    TextOutW(hdc, dx + 16, y, L"Shortcuts", 9);
    y += 22;
    const wchar_t* klabels[12] = { L"Tabs 1-9 (Hold Alt)", L"Next / Prev Tab", L"Split Right / Down", L"Focus Split Pane", L"Zoom Split Pane", L"Copy / Paste", L"Clipboard History", L"Find / History", L"Inline @ IntelliSense", L"Font Zoom / Reset", L"Clear Screen", L"Light / Dark" };
    const wchar_t* kchords[12] = { L"Alt+1..9", L"Ctrl+Tab", L"Ctrl+D / +Shift", L"Alt+Arrows", L"Ctrl+Shift+Ent", L"Alt+C / Alt+V", L"Alt+Shift+V", L"Ctrl+F / +Shift", L"Type @", L"Ctrl++ / - / 0", L"Ctrl+L", L"Ctrl+Shift+L" };
    for (int i = 0; i < 12; i++) {
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, fg2);
        RECT lr = { dx + 16, y, dx + UP_DRAWER_W - 110, y + 17 };
        DrawTextW(hdc, klabels[i], -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(hdc, fg1);
        RECT kr = { dx + UP_DRAWER_W - 120, y, dx + UP_DRAWER_W - 16, y + 17 };
        DrawTextW(hdc, kchords[i], -1, &kr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        y += 19;
    }

    /* Scrollable Theme Dropdown overlay inside Settings drawer when expanded */
    if (win->theme_dd_open && g_app.theme_count > 0) {
        int ddx = dx + 16, ddy = dy + 96, ddw = UP_DRAWER_W - 32;
        int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
        int ddh = vis * 28 + 8;
        up_win_fill_rect(hdc, ddx, ddy, ddw, ddh, bg);
        HPEN lp = CreatePen(PS_SOLID, 1, fg2);
        HGDIOBJ lop = SelectObject(hdc, lp);
        HGDIOBJ lob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, ddx, ddy, ddx + ddw, ddy + ddh);
        SelectObject(hdc, lob); SelectObject(hdc, lop); DeleteObject(lp);

        for (int i = 0; i < vis; i++) {
            int tidx = win->theme_dd_scroll + i;
            if (tidx >= g_app.theme_count) break;
            const UpTheme* ti = &g_app.themes[tidx];
            int iy = ddy + 4 + i * 28;
            int is_act = (tidx == g_app.active_theme);
            int is_hov = (tidx == win->theme_dd_hover);
            if (is_hov) up_win_fill_rect(hdc, ddx + 4, iy, ddw - 14, 25, up_rgb_to_cref(t->bg_active));
            else if (is_act) up_win_fill_rect(hdc, ddx + 4, iy, ddw - 14, 25, elev);
            up_win_fill_rect(hdc, ddx + 10, iy + 7, 10, 10, up_rgb_to_cref(ti->term_bg));
            up_win_fill_rect(hdc, ddx + 15, iy + 7, 5, 10, up_rgb_to_cref(ti->term_fg));
            SelectObject(hdc, g_font_ui_sm);
            SetTextColor(hdc, (is_act || is_hov) ? fg1 : fg2);
            wchar_t wn[64];
            MultiByteToWideChar(CP_UTF8, 0, ti->name, -1, wn, 64);
            RECT ir = { ddx + 28, iy, ddx + ddw - 26, iy + 25 };
            DrawTextW(hdc, wn, -1, &ir, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            if (is_act) {
                int cx = ddx + ddw - 20, cy = iy + 12;
                up_win_draw_line(hdc, cx - 3, cy, cx - 1, cy + 3, fg1, 1);
                up_win_draw_line(hdc, cx - 1, cy + 3, cx + 4, cy - 3, fg1, 1);
            }
        }
        if (g_app.theme_count > vis) {
            int track_h = ddh - 8;
            int thumb_h = (track_h * vis) / g_app.theme_count;
            if (thumb_h < 18) thumb_h = 18;
            int max_sc = g_app.theme_count - vis;
            int thumb_y = ddy + 4 + (max_sc > 0 ? ((track_h - thumb_h) * win->theme_dd_scroll) / max_sc : 0);
            up_win_fill_rect(hdc, ddx + ddw - 7, ddy + 4, 4, track_h, elev);
            up_win_fill_rect(hdc, ddx + ddw - 7, thumb_y, 4, thumb_h, fg2);
        }
    }
}

/* Cursor-anchored inline @ IntelliSense completion popup (replaces separate modal panel!) */
static void up_win_paint_at_bar(HDC hdc, UpWindow* win, int w) {
    UpPane* p = up_win_active_pane(win);
    if (!p || !p->inline_at_active) return;
    UpAtCompletion items[8];
    int n = up_at_build_completions(p->inline_at_buf, items, 8);
    if (n <= 0) return;

    const UpTheme* t = up_cur_theme();
    UpTab* tab = up_win_active_tab(win);
    int hdr_h = (tab && tab->pane_count > 1 && !win->zoomed_pane_active) ? UP_PANE_HDR_H : 0;
    int mw = 430;
    if (mw > w - 24) mw = w - 24;
    int mh = n * 28 + 8;
    int pcw = (p->cell_w > 0) ? p->cell_w : g_cell_w;
    int pch = (p->cell_h > 0) ? p->cell_h : g_cell_h;
    int bx = p->rect_x + 10 + p->vt.cur_col * pcw;
    int by = p->rect_y + hdr_h + 8 + (p->vt.cur_row + 1) * pch + 4;
    if (bx + mw > win->win_w - 12) bx = win->win_w - mw - 12;
    if (bx < 10) bx = 10;
    if (by + mh > win->win_h - 10) by = p->rect_y + hdr_h + 8 + p->vt.cur_row * pch - mh - 4;

    COLORREF border = t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208);
    up_win_fill_rect(hdc, bx, by, mw, mh, up_rgb_to_cref(t->bg_subtle));
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, bx, by, bx + mw, by + mh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    int sel = (p->inline_at_sel >= 0 && p->inline_at_sel < n) ? p->inline_at_sel : 0;
    for (int i = 0; i < n; i++) {
        int iy = by + 4 + i * 28;
        if (i == sel) up_win_fill_rect(hdc, bx + 4, iy, mw - 8, 25, up_rgb_to_cref(t->bg_elevated));
        wchar_t wc[96], wd[128];
        MultiByteToWideChar(CP_UTF8, 0, items[i].cmd, -1, wc, 96);
        MultiByteToWideChar(CP_UTF8, 0, items[i].desc, -1, wd, 128);
        SelectObject(hdc, g_font_mono);
        SetTextColor(hdc, i == sel ? RGB(96, 165, 250) : up_rgb_to_cref(t->text_primary));
        RECT cr = { bx + 12, iy, bx + 190, iy + 25 };
        DrawTextW(hdc, wc, -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, up_rgb_to_cref(t->text_secondary));
        RECT dr = { bx + 192, iy, bx + mw - 10, iy + 25 };
        DrawTextW(hdc, wd, -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

static void up_win_paint_shell_menu(HDC hdc, UpWindow* win) {
    if (!win || !win->shell_menu_open || g_app.shell_count <= 0) return;
    const UpTheme* t = up_cur_theme();
    int mw = 236;
    int hdr_h = 26;
    int mh = hdr_h + g_app.shell_count * 32 + 8;
    int mx = win->shell_menu_x;
    if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
    if (mx < 8) mx = 8;
    int my = UP_TITLEBAR_H + 3;

    COLORREF bg = up_rgb_to_cref(t->bg_subtle);
    COLORREF act = up_rgb_to_cref(t->bg_elevated);
    COLORREF hov = up_rgb_to_cref(t->bg_active);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(54, 54, 62) : RGB(212, 212, 218);

    up_win_fill_rect(hdc, mx, my, mw, mh, bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, mx, my, mx + mw, my + mh);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    RECT hr = { mx + 12, my + 4, mx + mw - 12, my + hdr_h };
    DrawTextW(hdc, L"DEFAULT SHELL", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    up_win_draw_line(hdc, mx + 6, my + hdr_h, mx + mw - 6, my + hdr_h, border, 1);

    SelectObject(hdc, g_font_ui);
    for (int i = 0; i < g_app.shell_count; i++) {
        int iy = my + hdr_h + 4 + i * 32;
        int is_def = (i == g_app.default_shell);
        int is_hov = (i == win->shell_menu_hover);
        if (is_hov) up_win_fill_rect(hdc, mx + 6, iy, mw - 12, 28, hov);
        else if (is_def) up_win_fill_rect(hdc, mx + 6, iy, mw - 12, 28, act);
        up_win_draw_shell_icon(hdc, g_app.shells[i].icon_kind, mx + 22, iy + 14, is_def ? fg1 : fg2);
        SetTextColor(hdc, (is_def || is_hov) ? fg1 : fg2);
        wchar_t wn[96];
        MultiByteToWideChar(CP_UTF8, 0, g_app.shells[i].name, -1, wn, 96);
        RECT tr = { mx + 38, iy, mx + mw - 30, iy + 28 };
        DrawTextW(hdc, wn, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        if (is_def) {
            int cx = mx + mw - 18, cy = iy + 14;
            up_win_draw_line(hdc, cx - 4, cy, cx - 1, cy + 3, fg1, 1);
            up_win_draw_line(hdc, cx - 1, cy + 3, cx + 4, cy - 3, fg1, 1);
        }
    }
}

static void up_win_search_bar_rect(UpWindow* win, int w, int* bx, int* by, int* bw, int* bh, int* ix, int* iy, int* iw, int* ih) {
    int obw = 380;
    if (obw > w - 32) obw = w - 32;
    int obh = 38;
    int obx = w - obw - (win && win->settings_open ? UP_DRAWER_W + 14 : 16);
    if (obx < 12) obx = 12;
    int oby = UP_TITLEBAR_H + 10;
    if (bx) *bx = obx;
    if (by) *by = oby;
    if (bw) *bw = obw;
    if (bh) *bh = obh;
    if (ix) *ix = obx + 4;
    if (iy) *iy = oby + 1;
    if (iw) *iw = obw - 134;
    if (ih) *ih = obh - 2;
}

/* Borderless modern text input: uses the bar surface directly (zero nested box, monochrome caret) */
static void up_win_paint_text_input(HDC hdc, int ix, int iy, int iw, int ih, const UpTextInput* ti, const char* placeholder, int show_ime) {
    const UpTheme* t = up_cur_theme();
    int cw = g_cell_w > 0 ? g_cell_w : 8;
    int ch = g_cell_h > 0 ? g_cell_h : 16;

    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, ix + 4, iy + 2, ix + iw - 4, iy + ih - 2);
    int tx = ix + 8;
    int ty = iy + (ih - ch) / 2;
    if (ty < iy + 2) ty = iy + 2;

    int ime_on = (show_ime && g_app.ime_active && g_app.ime_preedit_len > 0);
    int ime_cols = ime_on ? up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len) : 0;
    if (ime_on && ime_cols < 1) ime_cols = 1;
    int cur_cols = up_utf8_display_width(ti->buf, ti->cursor);
    int scroll_px = 0;
    int max_vis = iw - 20;
    int caret_rel = (cur_cols + ime_cols) * cw;
    if (caret_rel > max_vis && max_vis > 20) scroll_px = caret_rel - max_vis;

    COLORREF caret_col = up_rgb_to_cref(t->text_primary);
    if (ti->len == 0 && !ime_on) {
        SelectObject(hdc, g_font_mono);
        SetTextColor(hdc, up_rgb_to_cref(t->text_secondary));
        SetBkMode(hdc, TRANSPARENT);
        wchar_t wp[64];
        MultiByteToWideChar(CP_UTF8, 0, placeholder ? placeholder : "Find...", -1, wp, 64);
        TextOutW(hdc, tx, ty, wp, (int)wcslen(wp));
        if (up_cursor_is_visible()) up_win_fill_rect(hdc, tx, ty + 1, 1, ch - 2, caret_col);
    } else {
        int bx0 = tx - scroll_px;
        if (up_ti_has_sel(ti)) {
            int s0, s1;
            up_ti_sel_range(ti, &s0, &s1);
            int c0 = up_utf8_display_width(ti->buf, s0);
            int c1 = up_utf8_display_width(ti->buf, s1);
            up_win_fill_rect(hdc, bx0 + c0 * cw, ty, (c1 - c0) * cw, ch, t->is_dark ? RGB(52, 58, 70) : RGB(212, 218, 228));
        }
        up_win_draw_text_clusters(hdc, bx0, ty, cw, ch, ti->buf, ti->cursor, up_rgb_to_cref(t->text_primary), 0);
        int cx = bx0 + cur_cols * cw;
        if (ime_on) {
            up_win_fill_rect(hdc, cx, ty, ime_cols * cw, ch, t->is_dark ? RGB(37, 99, 235) : RGB(191, 219, 254));
            up_win_draw_text_clusters(hdc, cx, ty, cw, ch, g_app.ime_preedit, g_app.ime_preedit_len,
                t->is_dark ? RGB(255, 255, 255) : RGB(17, 17, 19), 0);
            up_win_fill_rect(hdc, cx, ty + ch - 2, ime_cols * cw, 2, t->is_dark ? RGB(147, 197, 253) : RGB(37, 99, 235));
            cx += ime_cols * cw;
        } else if (up_cursor_is_visible()) {
            up_win_fill_rect(hdc, cx, ty + 1, 1, ch - 2, caret_col);
        }
        if (ti->cursor < ti->len) {
            up_win_draw_text_clusters(hdc, cx, ty, cw, ch, ti->buf + ti->cursor, ti->len - ti->cursor,
                up_rgb_to_cref(t->text_primary), 0);
        }
    }
    RestoreDC(hdc, saved);
}

static void up_win_paint_search_bar(HDC hdc, UpWindow* win, int w) {
    if (!win || !win->search_open) return;
    const UpTheme* t = up_cur_theme();
    int bx, by, bw, bh, ix, iy, iw, ih;
    up_win_search_bar_rect(win, w, &bx, &by, &bw, &bh, &ix, &iy, &iw, &ih);
    COLORREF border = t->is_dark ? RGB(52, 52, 60) : RGB(208, 208, 214);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);

    /* Single flat bar: entire left area IS the text input directly (zero nested box) */
    up_win_fill_rect(hdc, bx, by, bw, bh, up_rgb_to_cref(t->bg_subtle));
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, bx, by, bx + bw, by + bh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    up_win_paint_text_input(hdc, ix, iy, iw, ih, &g_app.search_input, "Find...", 1);

    /* Match counter + symmetric borderless Prev (^), Next (v), Close (x) controls */
    SetBkMode(hdc, TRANSPARENT);
    char cnt[32];
    if (g_app.search_hit_count > 0) snprintf(cnt, sizeof(cnt), "%d/%d", g_app.search_active_idx + 1, g_app.search_hit_count);
    else snprintf(cnt, sizeof(cnt), "0/0");
    wchar_t wc[32];
    MultiByteToWideChar(CP_UTF8, 0, cnt, -1, wc, 32);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    RECT cr = { ix + iw + 2, by, bx + bw - 86, by + bh };
    DrawTextW(hdc, wc, -1, &cr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    int btn_y = by + (bh - 24) / 2; /* exact 7px top & 7px bottom symmetry */
    int px = bx + bw - 80, nx = bx + bw - 54, xx = bx + bw - 28;
    up_win_draw_btn_box(hdc, px, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 1, win->pressed_search_btn == 1);
    up_win_draw_btn_box(hdc, nx, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 2, win->pressed_search_btn == 2);
    up_win_draw_btn_box(hdc, xx, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 3, win->pressed_search_btn == 3);
    /* Symmetric centered chevrons & X */
    int pcx = px + 12, pcy = btn_y + 12;
    up_win_draw_line(hdc, pcx - 4, pcy + 2, pcx, pcy - 2, fg1, 1);
    up_win_draw_line(hdc, pcx, pcy - 2, pcx + 5, pcy + 3, fg1, 1);
    int ncx = nx + 12, ncy = btn_y + 12;
    up_win_draw_line(hdc, ncx - 4, ncy - 2, ncx, ncy + 2, fg1, 1);
    up_win_draw_line(hdc, ncx, ncy + 2, ncx + 5, ncy - 3, fg1, 1);
    COLORREF xfg = (win->hover_search_btn == 3 || win->pressed_search_btn == 3) ? fg1 : fg2;
    up_win_draw_x_sym(hdc, xx + 12, btn_y + 12, 4, xfg);
}

static void up_win_paint_clip_history(HDC hdc, UpWindow* win, int w) {
    if (!win || !win->clip_open) return;
    const UpTheme* t = up_cur_theme();
    int mw = 460;
    if (mw > w - 32) mw = w - 32;
    int show_n = g_app.clip_count > 8 ? 8 : g_app.clip_count;
    int mh = 34 + (show_n > 0 ? show_n : 1) * 36 + 10;
    int mx = (w - mw) / 2;
    int my = UP_TITLEBAR_H + 18;
    COLORREF border = t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208);

    up_win_fill_rect(hdc, mx, my, mw, mh, up_rgb_to_cref(t->bg_subtle));
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, mx, my, mx + mw, my + mh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, up_rgb_to_cref(t->text_secondary));
    RECT hr = { mx + 14, my + 4, mx + mw - 14, my + 30 };
    DrawTextW(hdc, L"CLIPBOARD HISTORY  (Alt+Shift+V   Newest first)", -1, &hr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    up_win_draw_line(hdc, mx + 8, my + 30, mx + mw - 8, my + 30, border, 1);

    if (show_n == 0) {
        SelectObject(hdc, g_font_ui);
        RECT er = { mx + 14, my + 38, mx + mw - 14, my + 68 };
        DrawTextW(hdc, L"Clipboard history is empty.", -1, &er, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    for (int i = 0; i < show_n; i++) {
        UpClipEntry* e = &g_app.clip_history[i];
        int iy = my + 36 + i * 36;
        if (i == win->clip_sel) up_win_fill_rect(hdc, mx + 6, iy, mw - 12, 32, up_rgb_to_cref(t->bg_elevated));
        char row[200];
        const char* tag = e->img_count > 1 ? "[MULTI-IMG]" : (e->img_count == 1 ? "[IMG]" : "[TXT]");
        if (e->text[0]) snprintf(row, sizeof(row), "%s  %.46s", tag, e->text);
        else snprintf(row, sizeof(row), "%s  %d image(s): %.34s", tag, e->img_count, e->imgs[0].caption);
        for (size_t k = 0; row[k]; k++) if (row[k] == '\n' || row[k] == '\r') row[k] = ' ';
        wchar_t wr[200];
        MultiByteToWideChar(CP_UTF8, 0, row, -1, wr, 200);
        SelectObject(hdc, g_font_mono);
        SetTextColor(hdc, up_rgb_to_cref(i == win->clip_sel ? t->text_primary : t->text_secondary));
        RECT tr = { mx + 14, iy, mx + mw - 74, iy + 32 };
        DrawTextW(hdc, wr, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        wchar_t wt[24];
        MultiByteToWideChar(CP_UTF8, 0, e->time_label, -1, wt, 24);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, up_rgb_to_cref(t->text_secondary));
        RECT tmr = { mx + mw - 72, iy, mx + mw - 14, iy + 32 };
        DrawTextW(hdc, wt, -1, &tmr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

/* Full-width bottom-docked command history search (Ctrl+Shift+F) - minimal, borderless input bar, zero blue accent bars */
static void up_win_paint_fzf_overlay(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !win->fzf_open) return;
    const UpTheme* t = up_cur_theme();
    int px, py, pw, ph, ix, iy, iw, ih, list_y, row_h, max_rows;
    up_fzf_panel_rect(w, h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                      &px, &py, &pw, &ph, &ix, &iy, &iw, &ih, &list_y, &row_h, &max_rows);
    COLORREF border = t->is_dark ? RGB(42, 42, 48) : RGB(218, 218, 224);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);

    up_win_fill_rect(hdc, px, py, pw, ph, up_rgb_to_cref(t->bg_subtle));
    up_win_draw_line(hdc, px, py, px + pw, py, border, 1);

    /* Top 44px strip IS the full-width input bar directly (no nested input box) */
    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_mono);
    SetTextColor(hdc, fg2);
    RECT pr = { px + 14, py, px + 30, py + 44 };
    DrawTextW(hdc, L">", 1, &pr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    up_win_paint_text_input(hdc, ix, iy, iw, ih, &g_app.fzf_input, "Search commands...", 1);

    char cnt[32];
    snprintf(cnt, sizeof(cnt), "%d/%d", g_app.fzf_match_count, g_app.cmd_hist_count);
    wchar_t wc[32];
    MultiByteToWideChar(CP_UTF8, 0, cnt, -1, wc, 32);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    RECT cr = { px + pw - 102, py, px + pw - 44, py + 44 };
    DrawTextW(hdc, wc, -1, &cr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    /* Symmetric centered borderless Close button (10px top/bottom, 12px right) */
    int xx = px + pw - 36, xy = py + 10;
    up_win_draw_btn_box(hdc, xx, xy, 24, 24, t, 0, 0, win->hover_fzf_row == -2, win->pressed_fzf_row == -2);
    COLORREF xfg = (win->hover_fzf_row == -2 || win->pressed_fzf_row == -2) ? fg1 : fg2;
    up_win_draw_x_sym(hdc, xx + 12, xy + 12, 4, xfg);

    up_win_draw_line(hdc, px, py + 44, px + pw, py + 44, border, 1);

    int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
    if (show_n == 0) {
        SelectObject(hdc, g_font_ui);
        SetTextColor(hdc, fg2);
        RECT er = { px + 16, list_y, px + pw - 16, list_y + row_h };
        DrawTextW(hdc, L"No matching commands.", -1, &er, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        return;
    }
    for (int i = 0; i < show_n; i++) {
        int ry = list_y + i * row_h;
        int is_sel = (i == g_app.fzf_sel);
        int is_hov = (i == win->hover_fzf_row);
        int is_prs = (i == win->pressed_fzf_row);
        if (is_prs) up_win_fill_rect(hdc, px + 12, ry, pw - 24, row_h - 2, up_rgb_to_cref(up_ui_press_bg(t)));
        else if (is_sel) up_win_fill_rect(hdc, px + 12, ry, pw - 24, row_h - 2, up_rgb_to_cref(t->bg_active));
        else if (is_hov) up_win_fill_rect(hdc, px + 12, ry, pw - 24, row_h - 2, up_rgb_to_cref(t->bg_elevated));

        const char* cmd = g_app.cmd_history[g_app.fzf_indices[i]];
        wchar_t wr[260];
        MultiByteToWideChar(CP_UTF8, 0, cmd, -1, wr, 260);
        SelectObject(hdc, g_font_mono);
        SetTextColor(hdc, (is_sel || is_hov || is_prs) ? fg1 : fg2);
        RECT tr = { px + 24, ry, px + pw - 24, ry + row_h - 2 };
        DrawTextW(hdc, wr, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
}

/* Dynamic GDI+ image file decoder (PNG / JPEG / BMP / GIF / ICO) with zero external build dependencies */
typedef struct {
    UINT32 GdiplusVersion;
    void* DebugEventCallback;
    BOOL SuppressBackgroundThread;
    BOOL SuppressExternalCodecs;
} UpGdipStartupInput;

typedef struct {
    INT X, Y, Width, Height;
} UpGdipRect;

typedef struct {
    UINT Width, Height;
    INT Stride;
    INT PixelFormat;
    void* Scan0;
    UINT_PTR Reserved;
} UpGdipBitmapData;

typedef struct {
    int attempted;
    int ready;
    ULONG_PTR token;
    int (WINAPI *Startup)(ULONG_PTR*, const UpGdipStartupInput*, void*);
    int (WINAPI *CreateBitmapFromFile)(const wchar_t*, void**);
    int (WINAPI *GetImageWidth)(void*, UINT*);
    int (WINAPI *GetImageHeight)(void*, UINT*);
    int (WINAPI *BitmapLockBits)(void*, const UpGdipRect*, UINT, INT, UpGdipBitmapData*);
    int (WINAPI *BitmapUnlockBits)(void*, UpGdipBitmapData*);
    int (WINAPI *DisposeImage)(void*);
} UpGdipApi;

static UpGdipApi g_win_gdip = {0};

static int up_win_ensure_gdip(void) {
    if (g_win_gdip.attempted) return g_win_gdip.ready;
    g_win_gdip.attempted = 1;
    HMODULE m = LoadLibraryA("gdiplus.dll");
    if (!m) return 0;
    g_win_gdip.Startup = (int (WINAPI *)(ULONG_PTR*, const UpGdipStartupInput*, void*))GetProcAddress(m, "GdiplusStartup");
    g_win_gdip.CreateBitmapFromFile = (int (WINAPI *)(const wchar_t*, void**))GetProcAddress(m, "GdipCreateBitmapFromFile");
    g_win_gdip.GetImageWidth = (int (WINAPI *)(void*, UINT*))GetProcAddress(m, "GdipGetImageWidth");
    g_win_gdip.GetImageHeight = (int (WINAPI *)(void*, UINT*))GetProcAddress(m, "GdipGetImageHeight");
    g_win_gdip.BitmapLockBits = (int (WINAPI *)(void*, const UpGdipRect*, UINT, INT, UpGdipBitmapData*))GetProcAddress(m, "GdipBitmapLockBits");
    g_win_gdip.BitmapUnlockBits = (int (WINAPI *)(void*, UpGdipBitmapData*))GetProcAddress(m, "GdipBitmapUnlockBits");
    g_win_gdip.DisposeImage = (int (WINAPI *)(void*))GetProcAddress(m, "GdipDisposeImage");
    if (!g_win_gdip.Startup || !g_win_gdip.CreateBitmapFromFile || !g_win_gdip.GetImageWidth ||
        !g_win_gdip.GetImageHeight || !g_win_gdip.BitmapLockBits || !g_win_gdip.BitmapUnlockBits ||
        !g_win_gdip.DisposeImage) {
        return 0;
    }
    UpGdipStartupInput si;
    memset(&si, 0, sizeof(si));
    si.GdiplusVersion = 1;
    if (g_win_gdip.Startup(&g_win_gdip.token, &si, NULL) == 0) {
        g_win_gdip.ready = 1;
    }
    return g_win_gdip.ready;
}

static int up_win_decode_image_file(const char* path, UpInlineImage* out_img) {
    if (!path || !path[0] || !out_img || !up_win_ensure_gdip()) return 0;
    wchar_t wpath[512];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, 512) <= 0) return 0;
    void* bmp = NULL;
    if (g_win_gdip.CreateBitmapFromFile(wpath, &bmp) != 0 || !bmp) return 0;
    UINT sw = 0, sh = 0;
    if (g_win_gdip.GetImageWidth(bmp, &sw) != 0 || g_win_gdip.GetImageHeight(bmp, &sh) != 0 ||
        sw == 0 || sh == 0 || sw > 16384 || sh > 16384) {
        g_win_gdip.DisposeImage(bmp);
        return 0;
    }
    UpGdipRect rc = { 0, 0, (INT)sw, (INT)sh };
    UpGdipBitmapData bd;
    memset(&bd, 0, sizeof(bd));
    /* ImageLockModeRead = 1, PixelFormat32bppARGB = 0x26200A (BGRA in little-endian memory) */
    if (g_win_gdip.BitmapLockBits(bmp, &rc, 1, 0x26200A, &bd) != 0 || !bd.Scan0) {
        g_win_gdip.DisposeImage(bmp);
        return 0;
    }
    int dw = (int)sw, dh = (int)sh;
    if (dw > 1024 || dh > 1024) {
        if (dw >= dh) { dh = (dh * 1024) / dw; dw = 1024; }
        else { dw = (dw * 1024) / dh; dh = 1024; }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
    }
    uint32_t* bgra = (uint32_t*)malloc((size_t)dw * (size_t)dh * 4);
    if (!bgra) {
        g_win_gdip.BitmapUnlockBits(bmp, &bd);
        g_win_gdip.DisposeImage(bmp);
        return 0;
    }
    const uint8_t* base = (const uint8_t*)bd.Scan0;
    for (int y = 0; y < dh; y++) {
        int sy = (int)(((int64_t)y * (int64_t)sh) / dh);
        const uint32_t* srow = (const uint32_t*)(base + (int64_t)sy * bd.Stride);
        for (int x = 0; x < dw; x++) {
            int sx = (int)(((int64_t)x * (int64_t)sw) / dw);
            bgra[y * dw + x] = srow[sx];
        }
    }
    g_win_gdip.BitmapUnlockBits(bmp, &bd);
    g_win_gdip.DisposeImage(bmp);
    out_img->width = dw;
    out_img->height = dh;
    out_img->bgra = bgra;
    out_img->active = 1;
    return 1;
}

static void up_win_paint_hover_img_preview(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !win->hover_img_active || win->lightbox_open || !win->hover_img_path[0]) return;
    const UpInlineImage* im = up_load_local_image_cached(win->hover_img_path);
    if (!im || !im->active || !im->bgra || im->width <= 0 || im->height <= 0) return;

    const UpTheme* t = up_cur_theme();
    int max_tw = 220, max_th = 136;
    int tw = im->width, th = im->height;
    if (tw > max_tw) { th = (th * max_tw) / tw; tw = max_tw; }
    if (th > max_th) { tw = (tw * max_th) / th; th = max_th; }
    if (tw < 48) tw = 48;
    if (th < 36) th = 36;

    int pad = 8;
    int cw = tw + pad * 2;
    int ch = th + pad * 2 + 20;
    int px = win->hover_img_x - cw / 2;
    int py = win->hover_img_y - ch - 14;
    if (px < 8) px = 8;
    if (px + cw > w - 8) px = w - cw - 8;
    if (py < UP_TITLEBAR_H + 6) py = win->hover_img_y + 18;
    if (py + ch > h - 8) py = h - ch - 8;

    COLORREF bg = up_rgb_to_cref(t->bg_elevated);
    COLORREF bdr = t->is_dark ? RGB(64, 64, 72) : RGB(204, 204, 212);
    up_win_fill_rect(hdc, px, py, cw, ch, bg);
    HPEN pen = CreatePen(PS_SOLID, 1, bdr);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, px, py, px + cw, py + ch);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = im->width;
    bmi.bmiHeader.biHeight = -im->height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    int old_sm = SetStretchBltMode(hdc, HALFTONE);
    StretchDIBits(hdc, px + pad, py + pad, tw, th, 0, 0, im->width, im->height, im->bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
    SetStretchBltMode(hdc, old_sm);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, up_rgb_to_cref(t->text_secondary));
    wchar_t wcap[160];
    MultiByteToWideChar(CP_UTF8, 0, im->caption, -1, wcap, 160);
    RECT cr = { px + pad, py + pad + th + 3, px + cw - pad, py + ch - 2 };
    DrawTextW(hdc, wcap, -1, &cr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

static void up_win_paint_lightbox(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !win->lightbox_open) return;
    UpInlineImage* im = NULL;
    if (win->lightbox_use_overlay && win->lightbox_overlay_img.active && win->lightbox_overlay_img.bgra) {
        im = &win->lightbox_overlay_img;
    } else {
        UpPane* p = up_win_active_pane(win);
        if (!p || p->img_count <= 0) { win->lightbox_open = 0; return; }
        int idx = (p->lightbox_img_idx >= 0 && p->lightbox_img_idx < p->img_count) ? p->lightbox_img_idx : 0;
        im = &p->imgs[idx];
    }
    if (!im || !im->active || !im->bgra) { win->lightbox_open = 0; return; }
    const UpTheme* t = up_cur_theme();
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF border = t->is_dark ? RGB(42, 42, 48) : RGB(220, 220, 224);

    up_win_fill_rect(hdc, 0, UP_TITLEBAR_H, w, h - UP_TITLEBAR_H, up_rgb_to_cref(t->bg_canvas));
    up_win_fill_rect(hdc, 0, UP_TITLEBAR_H, w, 34, up_rgb_to_cref(t->bg_subtle));
    up_win_draw_line(hdc, 0, UP_TITLEBAR_H + 34, w, UP_TITLEBAR_H + 34, border, 1);

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui);
    SetTextColor(hdc, fg1);
    char lbl[192];
    snprintf(lbl, sizeof(lbl), "%s   (%d%%)   [Click or Esc to close]", im->caption, win->lightbox_zoom);
    wchar_t wlbl[192];
    MultiByteToWideChar(CP_UTF8, 0, lbl, -1, wlbl, 192);
    RECT br = { 16, UP_TITLEBAR_H, w - 16, UP_TITLEBAR_H + 34 };
    DrawTextW(hdc, wlbl, -1, &br, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);

    int avail_w = w - 48, avail_h = h - UP_TITLEBAR_H - 72;
    if (avail_w < 80) avail_w = 80;
    if (avail_h < 80) avail_h = 80;
    int bw = im->width, bh = im->height;
    if (bw > avail_w) { bh = (bh * avail_w) / bw; bw = avail_w; }
    if (bh > avail_h) { bw = (bw * avail_h) / bh; bh = avail_h; }
    int zw = (bw * win->lightbox_zoom) / 100;
    int zh = (bh * win->lightbox_zoom) / 100;
    int ix = (w - zw) / 2;
    int iy = UP_TITLEBAR_H + 34 + (h - UP_TITLEBAR_H - 34 - zh) / 2;
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = im->width;
    bmi.bmiHeader.biHeight = -im->height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    int old_sm = SetStretchBltMode(hdc, HALFTONE);
    StretchDIBits(hdc, ix, iy, zw, zh, 0, 0, im->width, im->height, im->bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
    SetStretchBltMode(hdc, old_sm);
}

static void up_win_alpha_fill(HDC hdc, int x, int y, int w, int h, uint8_t r, uint8_t g, uint8_t b, uint8_t alpha) {
    if (w <= 0 || h <= 0) return;
    HDC mem = CreateCompatibleDC(hdc);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 1;
    bi.bmiHeader.biHeight = -1;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    uint32_t* px = NULL;
    HBITMAP bmp = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    if (bmp && px) {
        HGDIOBJ old = SelectObject(mem, bmp);
        uint8_t pr = (uint8_t)((r * alpha) / 255);
        uint8_t pg = (uint8_t)((g * alpha) / 255);
        uint8_t pb = (uint8_t)((b * alpha) / 255);
        px[0] = ((uint32_t)alpha << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | pb;
        BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
        AlphaBlend(hdc, x, y, w, h, mem, 0, 0, 1, 1, bf);
        SelectObject(mem, old);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
}

/* Live translucent drop-zone preview & floating drag pill during tab/split-pane drag */
static void up_win_paint_drag_overlay(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !g_app.drag.active) return;
    int widx = -1;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) if (&g_app.windows[i] == win) { widx = i; break; }
    const UpTheme* t = up_cur_theme();

    /* Draw drop zone preview inside the hovered target window */
    if (g_app.drag.dst_win_idx == widx) {
        int px = g_app.drag.preview_x, py = g_app.drag.preview_y;
        int pw = g_app.drag.preview_w, ph = g_app.drag.preview_h;
        if (g_app.drag.drop_zone == UP_DROP_TABBAR && pw > 0 && ph > 0) {
            up_win_fill_rect(hdc, px, py, pw, ph, RGB(59, 130, 246));
            up_win_fill_rect(hdc, px - 3, py, 9, 3, RGB(96, 165, 250));
        } else if (pw > 10 && ph > 10) {
            up_win_alpha_fill(hdc, px, py, pw, ph, 59, 130, 246, 54);
            HPEN pen = CreatePen(PS_SOLID, 2, RGB(59, 130, 246));
            HGDIOBJ op = SelectObject(hdc, pen);
            HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, px, py, px + pw, py + ph);
            SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

            /* Crisp centered drop-zone badge */
            const char* zlbl = up_drop_zone_label(g_app.drag.drop_zone);
            if (zlbl[0]) {
                int bw = 136, bh = 28;
                int bx = px + (pw - bw) / 2, by = py + (ph - bh) / 2;
                up_win_fill_rect(hdc, bx, by, bw, bh, up_rgb_to_cref(t->bg_subtle));
                HPEN bp = CreatePen(PS_SOLID, 1, RGB(59, 130, 246));
                HGDIOBJ bop = SelectObject(hdc, bp);
                HGDIOBJ bob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
                Rectangle(hdc, bx, by, bx + bw, by + bh);
                SelectObject(hdc, bob); SelectObject(hdc, bop); DeleteObject(bp);
                wchar_t wz[64];
                MultiByteToWideChar(CP_UTF8, 0, zlbl, -1, wz, 64);
                SetBkMode(hdc, TRANSPARENT);
                SelectObject(hdc, g_font_ui);
                SetTextColor(hdc, RGB(96, 165, 250));
                RECT zr = { bx, by, bx + bw, by + bh };
                DrawTextW(hdc, wz, -1, &zr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            }
        }
        /* Floating ghost pill near cursor */
        int gx = g_app.drag.cur_client_x + 14;
        int gy = g_app.drag.cur_client_y + 14;
        int gw = 164, gh = 26;
        if (gx + gw > w - 8) gx = w - gw - 8;
        if (gy + gh > h - 8) gy = h - gh - 8;
        up_win_fill_rect(hdc, gx, gy, gw, gh, up_rgb_to_cref(t->bg_elevated));
        HPEN gp = CreatePen(PS_SOLID, 1, RGB(59, 130, 246));
        HGDIOBJ gop = SelectObject(hdc, gp);
        HGDIOBJ gob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, gx, gy, gx + gw, gy + gh);
        SelectObject(hdc, gob); SelectObject(hdc, gop); DeleteObject(gp);
        up_win_draw_shell_icon(hdc, g_app.drag.icon_kind, gx + 14, gy + 13, up_rgb_to_cref(t->text_primary));
        wchar_t wl[128];
        MultiByteToWideChar(CP_UTF8, 0, g_app.drag.label, -1, wl, 128);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, up_rgb_to_cref(t->text_primary));
        RECT gr = { gx + 28, gy, gx + gw - 8, gy + gh };
        DrawTextW(hdc, wl, -1, &gr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    } else if (g_app.drag.drop_zone == UP_DROP_DETACH && g_app.drag.src_win_idx == widx) {
        /* Subtle banner in source window indicating release will open a new OS window */
        int bw = 240, bh = 28;
        int bx = (w - bw) / 2, by = UP_TITLEBAR_H + 12;
        up_win_fill_rect(hdc, bx, by, bw, bh, up_rgb_to_cref(t->bg_elevated));
        HPEN bp = CreatePen(PS_SOLID, 1, RGB(59, 130, 246));
        HGDIOBJ bop = SelectObject(hdc, bp);
        HGDIOBJ bob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, bx, by, bx + bw, by + bh);
        SelectObject(hdc, bob); SelectObject(hdc, bop); DeleteObject(bp);
        SetBkMode(hdc, TRANSPARENT);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, RGB(96, 165, 250));
        RECT br = { bx, by, bx + bw, by + bh };
        DrawTextW(hdc, L"Release to detach into New Window", -1, &br, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}

static void up_win_paint_agent_hud(HDC hdc, UpWindow* win, int w, int h) {
    if (!win || !g_app.agent_hud_open) return;
    const UpTheme* t = up_cur_theme();
    int hw = 540;
    if (hw > w - 28) hw = w - 28;
    int hh = 172;
    int hx = w - hw - (win->settings_open ? UP_DRAWER_W + 14 : 16);
    int hy = h - hh - 16;
    if (hx < 12) hx = 12;
    if (hy < UP_TITLEBAR_H + 12) hy = UP_TITLEBAR_H + 12;

    COLORREF bg = up_rgb_to_cref(t->bg_subtle);
    COLORREF hdr_bg = up_rgb_to_cref(t->bg_elevated);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = g_app.agent_streaming ? RGB(59, 130, 246) : (t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208));

    up_win_fill_rect(hdc, hx, hy, hw, hh, bg);
    up_win_fill_rect(hdc, hx, hy, hw, 28, hdr_bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, hx, hy, hx + hw, hy + hh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);
    up_win_draw_line(hdc, hx, hy + 28, hx + hw, hy + 28, border, 1);

    /* Status dot */
    up_win_fill_rect(hdc, hx + 10, hy + 10, 7, 7, g_app.agent_streaming ? RGB(96, 165, 250) : RGB(34, 197, 94));

    char title_copy[128], body_copy[4096];
    up_agent_lock_ensure();
    EnterCriticalSection(&g_app.agent_lock);
    snprintf(title_copy, sizeof(title_copy), "%s", g_app.agent_hud_title);
    snprintf(body_copy, sizeof(body_copy), "%s%s", g_app.agent_hud_text, g_app.agent_streaming ? " |" : "");
    LeaveCriticalSection(&g_app.agent_lock);

    SetBkMode(hdc, TRANSPARENT);
    wchar_t wt[160];
    MultiByteToWideChar(CP_UTF8, 0, title_copy, -1, wt, 160);
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg1);
    RECT tr = { hx + 24, hy, hx + hw - 88, hy + 28 };
    DrawTextW(hdc, wt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    /* [Config] and [x] buttons in HUD header with hover/pressed feedback */
    up_win_draw_btn_box(hdc, hx + hw - 82, hy + 4, 52, 20, t, 0, 0, win->hover_hud_btn == 1, win->pressed_hud_btn == 1);
    SetTextColor(hdc, (win->hover_hud_btn == 1 || win->pressed_hud_btn == 1) ? fg1 : fg2);
    RECT cr = { hx + hw - 82, hy + 4, hx + hw - 30, hy + 24 };
    DrawTextW(hdc, L"Config", -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    up_win_draw_btn_box(hdc, hx + hw - 24, hy + 4, 20, 20, t, 0, 0, win->hover_hud_btn == 2, win->pressed_hud_btn == 2);
    int cx = hx + hw - 14, cy = hy + 14;
    COLORREF xfg = (win->hover_hud_btn == 2 || win->pressed_hud_btn == 2) ? fg1 : fg2;
    up_win_draw_line(hdc, cx - 3, cy - 3, cx + 4, cy + 4, xfg, 1);
    up_win_draw_line(hdc, cx + 3, cy - 3, cx - 4, cy + 4, xfg, 1);

    /* Wrapped streaming output body */
    wchar_t wb[2048];
    MultiByteToWideChar(CP_UTF8, 0, body_copy, -1, wb, 2048);
    SelectObject(hdc, g_font_mono);
    SetTextColor(hdc, fg1);
    RECT br = { hx + 12, hy + 36, hx + hw - 12, hy + hh - 10 };
    DrawTextW(hdc, wb, -1, &br, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
}

static void up_win_paint_agent_consent(HDC hdc, int w, int h) {
    if (!g_app.agent_consent_open) return;
    const UpTheme* t = up_cur_theme();
    int mw = 620, mh = 474;
    if (mw > w - 32) mw = w - 32;
    if (mh > h - UP_TITLEBAR_H - 24) mh = h - UP_TITLEBAR_H - 24;
    int mx = (w - mw) / 2;
    int my = UP_TITLEBAR_H + (h - UP_TITLEBAR_H - mh) / 2;

    up_win_alpha_fill(hdc, 0, UP_TITLEBAR_H, w, h - UP_TITLEBAR_H, 0, 0, 0, 140);
    COLORREF bg = up_rgb_to_cref(t->bg_subtle);
    COLORREF elev = up_rgb_to_cref(t->bg_elevated);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208);

    up_win_fill_rect(hdc, mx, my, mw, mh, bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, mx, my, mx + mw, my + mh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    int y = my + 16;
    SelectObject(hdc, g_font_mono_b);
    SetTextColor(hdc, fg1);
    TextOutW(hdc, mx + 20, y, L"Activate Local LLM Agent", 24);
    y += 22;
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    TextOutW(hdc, mx + 20, y, L"Choose a lightweight open-weight local model and accept the terms before enabling.", 82);
    y += 24;

    /* Selectable lightweight model list */
    for (int i = 0; i < UP_AGENT_MODEL_COUNT; i++) {
        int is_sel = (i == g_app.agent_model_sel);
        up_win_fill_rect(hdc, mx + 20, y, mw - 40, 32, is_sel ? up_rgb_to_cref(t->bg_active) : elev);
        if (is_sel) {
            HPEN sp = CreatePen(PS_SOLID, 1, RGB(59, 130, 246));
            HGDIOBJ sop = SelectObject(hdc, sp);
            HGDIOBJ sob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
            Rectangle(hdc, mx + 20, y, mx + mw - 20, y + 32);
            SelectObject(hdc, sob); SelectObject(hdc, sop); DeleteObject(sp);
        }
        up_win_fill_rect(hdc, mx + 30, y + 12, 8, 8, is_sel ? RGB(96, 165, 250) : border);
        char mline[96];
        snprintf(mline, sizeof(mline), "%s  (%s)", g_agent_models[i].name, g_agent_models[i].size);
        wchar_t wm[96], wn[128];
        MultiByteToWideChar(CP_UTF8, 0, mline, -1, wm, 96);
        MultiByteToWideChar(CP_UTF8, 0, g_agent_models[i].note, -1, wn, 128);
        SelectObject(hdc, g_font_ui);
        SetTextColor(hdc, is_sel ? fg1 : fg2);
        RECT mr = { mx + 46, y, mx + 240, y + 32 };
        DrawTextW(hdc, wm, -1, &mr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, g_font_ui_sm);
        SetTextColor(hdc, fg2);
        RECT nr = { mx + 242, y, mx + mw - 28, y + 32 };
        DrawTextW(hdc, wn, -1, &nr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += 36;
    }
    y += 8;

    /* Terms & Responsibility Notice box */
    up_win_fill_rect(hdc, mx + 20, y, mw - 40, 134, elev);
    HPEN tp = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ top = SelectObject(hdc, tp);
    HGDIOBJ tob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, mx + 20, y, mx + mw - 20, y + 134);
    SelectObject(hdc, tob); SelectObject(hdc, top); DeleteObject(tp);

    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg1);
    TextOutW(hdc, mx + 30, y + 8, L"Terms of Use & Guardrail Notice", 31);
    SetTextColor(hdc, fg2);
    const wchar_t* terms =
        L"1. Model Accuracy & Liability: Local LLMs can make mistakes and propose unintended commands. "
        L"upterm and the model authors cannot accept liability for executed actions; you remain responsible.\r\n"
        L"2. Local-Only Data Processing: Terminal screen output and 5s in-memory session context are used "
        L"exclusively by the local model on this machine and are cleared when the terminal closes.\r\n"
        L"3. Network Access & Guardrails: Commands run by the local model (curl, wget, ssh, git) may reach "
        L"external networks. Define explicit allow/block rules in @agent config before automating tasks.";
    RECT tr = { mx + 30, y + 26, mx + mw - 30, y + 130 };
    DrawTextW(hdc, terms, -1, &tr, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
    y += 146;

    /* Interactive consent checkbox */
    int cbx = mx + 20, cby = y;
    up_win_fill_rect(hdc, cbx, cby + 2, 16, 16, g_app.agent_terms_accepted ? RGB(59, 130, 246) : elev);
    HPEN cp = CreatePen(PS_SOLID, 1, g_app.agent_terms_accepted ? RGB(96, 165, 250) : fg2);
    HGDIOBJ cop = SelectObject(hdc, cp);
    HGDIOBJ cob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, cbx, cby + 2, cbx + 16, cby + 18);
    SelectObject(hdc, cob); SelectObject(hdc, cop); DeleteObject(cp);
    if (g_app.agent_terms_accepted) {
        up_win_draw_line(hdc, cbx + 3, cby + 10, cbx + 7, cby + 14, RGB(255, 255, 255), 2);
        up_win_draw_line(hdc, cbx + 7, cby + 14, cbx + 13, cby + 6, RGB(255, 255, 255), 2);
    }
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg1);
    TextOutW(hdc, cbx + 24, cby + 3, L"[Space] I have read the terms and accept responsibility for local agent actions.", 80);
    y += 30;

    /* Cancel & Activate buttons */
    up_win_fill_rect(hdc, mx + mw - 270, y, 100, 30, elev);
    SetTextColor(hdc, fg2);
    RECT br1 = { mx + mw - 270, y, mx + mw - 170, y + 30 };
    DrawTextW(hdc, L"Cancel (Esc)", -1, &br1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    up_win_fill_rect(hdc, mx + mw - 160, y, 140, 30, g_app.agent_terms_accepted ? RGB(37, 99, 235) : elev);
    SetTextColor(hdc, g_app.agent_terms_accepted ? RGB(255, 255, 255) : fg2);
    RECT br2 = { mx + mw - 160, y, mx + mw - 20, y + 30 };
    DrawTextW(hdc, L"Activate (Enter)", -1, &br2, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void up_win_paint_agent_config(HDC hdc, int w, int h) {
    if (!g_app.agent_config_open) return;
    const UpTheme* t = up_cur_theme();
    int mw = 540, mh = 276;
    if (mw > w - 32) mw = w - 32;
    int mx = (w - mw) / 2;
    int my = UP_TITLEBAR_H + (h - UP_TITLEBAR_H - mh) / 2;

    up_win_alpha_fill(hdc, 0, UP_TITLEBAR_H, w, h - UP_TITLEBAR_H, 0, 0, 0, 120);
    COLORREF bg = up_rgb_to_cref(t->bg_subtle);
    COLORREF elev = up_rgb_to_cref(t->bg_elevated);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208);

    up_win_fill_rect(hdc, mx, my, mw, mh, bg);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, mx, my, mx + mw, my + mh);
    SelectObject(hdc, ob); SelectObject(hdc, op); DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    int y = my + 16;
    SelectObject(hdc, g_font_mono_b);
    SetTextColor(hdc, fg1);
    TextOutW(hdc, mx + 20, y, L"Agent Guardrail Config (@agent config)", 38);
    y += 28;

    const wchar_t* labels[4] = {
        L"Block destructive force / recursive commands (rm -rf, git push -f)",
        L"Block destructive database drop / truncate statements",
        L"Block external network access (curl, wget, ssh, scp, nc, iwr)",
        L"Allow direct terminal execution & cd (uncheck for dry-run only)"
    };
    int vals[4] = { g_app.guard_block_force, g_app.guard_block_drop, g_app.guard_block_network, g_app.guard_allow_exec };
    SelectObject(hdc, g_font_ui_sm);
    for (int i = 0; i < 4; i++) {
        up_win_fill_rect(hdc, mx + 20, y, mw - 40, 34, elev);
        up_win_fill_rect(hdc, mx + 30, y + 9, 16, 16, vals[i] ? RGB(59, 130, 246) : bg);
        HPEN bp = CreatePen(PS_SOLID, 1, vals[i] ? RGB(96, 165, 250) : fg2);
        HGDIOBJ bop = SelectObject(hdc, bp);
        HGDIOBJ bob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, mx + 30, y + 9, mx + 46, y + 25);
        SelectObject(hdc, bob); SelectObject(hdc, bop); DeleteObject(bp);
        SetTextColor(hdc, fg1);
        RECT lr = { mx + 54, y, mx + mw - 28, y + 34 };
        DrawTextW(hdc, labels[i], -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        y += 40;
    }

    y += 8;
    up_win_fill_rect(hdc, mx + mw - 120, y, 100, 28, elev);
    SetTextColor(hdc, fg1);
    RECT cr = { mx + mw - 120, y, mx + mw - 20, y + 28 };
    DrawTextW(hdc, L"Done (Esc)", -1, &cr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void up_win_render_frame(HDC mem, UpWindow* win, int w, int h) {
    if (!win) return;
    win->win_w = w;
    win->win_h = h;
    const UpTheme* t = up_cur_theme();
    up_win_fill_rect(mem, 0, 0, w, h, up_rgb_to_cref(t->bg_canvas));

    up_win_layout_panes(win, w, h);
    up_win_paint_titlebar(mem, win, w);

    UpTab* tab = up_win_active_tab(win);
    if (tab) {
        for (int i = 0; i < tab->pane_count; i++) {
            if (tab->panes[i] && tab->panes[i]->rect_w > 0 && tab->panes[i]->rect_h > 0) {
                up_win_paint_pane(mem, win, tab->panes[i], i == tab->active_pane_idx, tab->pane_count > 1 && !win->zoomed_pane_active);
            }
        }
    }

    up_win_paint_settings_drawer(mem, win, w, h);
    up_win_paint_shell_menu(mem, win);
    /* Custom Tab Right-Click Context Menu */
    if (win->tab_menu_open && win->tab_menu_idx >= 0 && win->tab_menu_idx < win->tab_count) {
        int mw = 216, mh = 6 * 30 + 10;
        int mx = win->tab_menu_x;
        if (mx + mw > w - 8) mx = w - mw - 8;
        if (mx < 8) mx = 8;
        int my = UP_TITLEBAR_H + 3;
        COLORREF mbg = up_rgb_to_cref(t->bg_subtle);
        COLORREF mhov = up_rgb_to_cref(t->bg_active);
        COLORREF mfg1 = up_rgb_to_cref(t->text_primary);
        COLORREF mfg2 = up_rgb_to_cref(t->text_secondary);
        COLORREF mdis = up_rgb_to_cref(up_blend_rgb(t->text_secondary, t->bg_subtle, 45));
        COLORREF mbdr = t->is_dark ? RGB(54, 54, 62) : RGB(212, 212, 218);
        up_win_fill_rect(mem, mx, my, mw, mh, mbg);
        HPEN pen = CreatePen(PS_SOLID, 1, mbdr);
        HGDIOBJ op = SelectObject(mem, pen);
        HGDIOBJ ob = SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, mx, my, mx + mw, my + mh);
        SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(pen);

        const wchar_t* labels[6] = {
            L"Rename Tab",
            L"Duplicate Tab",
            L"Close Tab",
            L"Close Other Tabs",
            L"Close Tabs to the Right",
            L"Close Tabs to the Left"
        };
        const wchar_t* hints[6] = { L"F2", L"", L"Ctrl+W", L"", L"", L"" };
        int en[6] = {
            1,
            win->tab_count < UP_MAX_TABS,
            1,
            win->tab_count > 1,
            win->tab_menu_idx < win->tab_count - 1,
            win->tab_menu_idx > 0
        };
        SetBkMode(mem, TRANSPARENT);
        for (int i = 0; i < 6; i++) {
            int iy = my + 5 + i * 30;
            if (en[i] && win->tab_menu_hover == i) up_win_fill_rect(mem, mx + 5, iy, mw - 10, 26, mhov);
            SelectObject(mem, g_font_ui);
            SetTextColor(mem, !en[i] ? mdis : (win->tab_menu_hover == i ? mfg1 : mfg2));
            RECT lr = { mx + 14, iy, mx + mw - 50, iy + 26 };
            DrawTextW(mem, labels[i], -1, &lr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            if (hints[i][0]) {
                SelectObject(mem, g_font_ui_sm);
                SetTextColor(mem, mfg2);
                RECT hr = { mx + mw - 56, iy, mx + mw - 12, iy + 26 };
                DrawTextW(mem, hints[i], -1, &hr, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
            }
        }
    }
    /* Overflow Tab Switcher Popup (200+ tabs fast navigation) */
    if (win->tab_list_open && win->tab_count > 0) {
        int mw = 280, vis = 10, rh = 28;
        int mh = 38 + vis * rh + 8;
        int mx = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (w - mw - 16);
        if (mx < 8) mx = 8;
        if (mx + mw > w - 8) mx = w - mw - 8;
        int my = UP_TITLEBAR_H + 3;
        COLORREF mbg = up_rgb_to_cref(t->bg_subtle);
        COLORREF mel = up_rgb_to_cref(t->bg_elevated);
        COLORREF mact = up_rgb_to_cref(t->bg_active);
        COLORREF mfg1 = up_rgb_to_cref(t->text_primary);
        COLORREF mfg2 = up_rgb_to_cref(t->text_secondary);
        COLORREF mbdr = t->is_dark ? RGB(54, 54, 62) : RGB(212, 212, 218);
        up_win_fill_rect(mem, mx, my, mw, mh, mbg);
        HPEN pen = CreatePen(PS_SOLID, 1, mbdr);
        HGDIOBJ op = SelectObject(mem, pen);
        HGDIOBJ ob = SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, mx, my, mx + mw, my + mh);
        SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(pen);

        up_win_paint_text_input(mem, mx + 4, my + 2, mw - 8, 32, &win->tab_list_filter, "Filter tabs...", 1);
        up_win_draw_line(mem, mx, my + 36, mx + mw, my + 36, mbdr, 1);

        int matches[UP_MAX_TABS], mc = 0;
        for (int i = 0; i < win->tab_count && mc < UP_MAX_TABS; i++) {
            if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) {
                matches[mc++] = i;
            }
        }
        int max_sc = mc > vis ? (mc - vis) : 0;
        if (win->tab_list_scroll > max_sc) win->tab_list_scroll = max_sc;
        if (win->tab_list_scroll < 0) win->tab_list_scroll = 0;

        SetBkMode(mem, TRANSPARENT);
        for (int r = 0; r < vis && (win->tab_list_scroll + r) < mc; r++) {
            int ti = matches[win->tab_list_scroll + r];
            int iy = my + 40 + r * rh;
            int is_act = (ti == win->active_tab);
            int is_hov = (r == win->tab_list_hover);
            if (is_hov) up_win_fill_rect(mem, mx + 5, iy, mw - 16, rh - 2, mact);
            else if (is_act) up_win_fill_rect(mem, mx + 5, iy, mw - 16, rh - 2, mel);
            up_win_draw_shell_icon(mem, win->tabs[ti].icon_kind, mx + 18, iy + 13, (is_act || is_hov) ? mfg1 : mfg2);
            wchar_t wt[144];
            char line[160];
            snprintf(line, sizeof(line), "%d. %s", ti + 1, win->tabs[ti].title);
            MultiByteToWideChar(CP_UTF8, 0, line, -1, wt, 144);
            SelectObject(mem, g_font_ui_sm);
            SetTextColor(mem, (is_act || is_hov) ? mfg1 : mfg2);
            RECT tr = { mx + 32, iy, mx + mw - 18, iy + rh - 2 };
            DrawTextW(mem, wt, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        }
        if (mc > vis) {
            int track_h = vis * rh;
            int thumb_h = (track_h * vis) / mc;
            if (thumb_h < 18) thumb_h = 18;
            int thumb_y = my + 40 + (max_sc > 0 ? ((track_h - thumb_h) * win->tab_list_scroll) / max_sc : 0);
            up_win_fill_rect(mem, mx + mw - 7, my + 40, 4, track_h, mel);
            up_win_fill_rect(mem, mx + mw - 7, thumb_y, 4, thumb_h, mfg2);
        }
    }
    up_win_paint_search_bar(mem, win, w);
    up_win_paint_clip_history(mem, win, w);
    up_win_paint_fzf_overlay(mem, win, w, h);
    up_win_paint_at_bar(mem, win, w);
    up_win_paint_agent_hud(mem, win, w, h);
    up_win_paint_hover_img_preview(mem, win, w, h);
    up_win_paint_lightbox(mem, win, w, h);
    up_win_paint_agent_consent(mem, w, h);
    up_win_paint_agent_config(mem, w, h);
    up_win_paint_drag_overlay(mem, win, w, h);
    /* Subtle monochrome toast banner (split limit / tab limit feedback) */
    if (win->toast_msg[0] && up_now_ms() < win->toast_until_ms) {
        int tw = 340, th = 30;
        if (tw > w - 32) tw = w - 32;
        int tx = (w - tw) / 2, ty = h - th - 16;
        up_win_fill_rect(mem, tx, ty, tw, th, up_rgb_to_cref(t->bg_elevated));
        HPEN pen = CreatePen(PS_SOLID, 1, t->is_dark ? RGB(64, 64, 72) : RGB(200, 200, 208));
        HGDIOBJ op = SelectObject(mem, pen);
        HGDIOBJ ob = SelectObject(mem, GetStockObject(NULL_BRUSH));
        Rectangle(mem, tx, ty, tx + tw, ty + th);
        SelectObject(mem, ob); SelectObject(mem, op); DeleteObject(pen);
        wchar_t wmsg[160];
        MultiByteToWideChar(CP_UTF8, 0, win->toast_msg, -1, wmsg, 160);
        SetBkMode(mem, TRANSPARENT);
        SelectObject(mem, g_font_ui_sm);
        SetTextColor(mem, up_rgb_to_cref(t->text_primary));
        RECT tr = { tx + 10, ty, tx + tw - 10, ty + th };
        DrawTextW(mem, wmsg, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    }
    up_win_draw_agent_aura(mem, w, h);
}

static void up_win_paint_all(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    int widx = up_win_find_by_os(hwnd);
    UpWindow* win = up_win_at(widx);
    if (!win) win = up_active_win();
    RECT cr;
    GetClientRect(hwnd, &cr);
    int w = cr.right - cr.left;
    int h = cr.bottom - cr.top;
    if (w <= 0 || h <= 0 || !win) { EndPaint(hwnd, &ps); return; }

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);

    up_win_render_frame(mem, win, w, h);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static int up_win_capture_png(HWND hwnd, const char* path) {
    int widx = up_win_find_by_os(hwnd);
    UpWindow* win = up_win_at(widx);
    if (!win) win = up_active_win();
    RECT cr;
    GetClientRect(hwnd, &cr);
    int w = cr.right - cr.left;
    int h = cr.bottom - cr.top;
    if (w <= 0 || h <= 0) { w = 1120; h = 720; }

    HDC scr = GetDC(hwnd);
    HDC mem = CreateCompatibleDC(scr);
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    uint32_t* px = NULL;
    HBITMAP dib = CreateDIBSection(scr, &bi, DIB_RGB_COLORS, (void**)&px, NULL, 0);
    if (!dib || !px) { DeleteDC(mem); ReleaseDC(hwnd, scr); return -1; }
    HGDIOBJ old = SelectObject(mem, dib);

    /* Render real window frame into DIB & blit to live window simultaneously */
    up_win_render_frame(mem, win, w, h);
    BitBlt(scr, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    GdiFlush();

    int rc = up_write_png_bgra(path, px, w, h);
    SelectObject(mem, old);
    DeleteObject(dib);
    DeleteDC(mem);
    ReleaseDC(hwnd, scr);
    return rc;
}

static void up_win_open_shell_popup(HWND hwnd, UpWindow* win, int cx) {
    if (!win) return;
    win->shell_menu_open = !win->shell_menu_open;
    win->shell_menu_x = cx;
    InvalidateRect(hwnd, NULL, FALSE);
}

static int up_win_open_clipboard_retry(HWND hwnd) {
    for (int attempt = 0; attempt < 6; attempt++) {
        if (OpenClipboard(hwnd)) return 1;
        Sleep(2);
    }
    return 0;
}

static void up_win_copy_selection(HWND hwnd) {
    UpPane* p = up_active_pane();
    if (!p) return;
    char text[2048];
    EnterCriticalSection(&p->lock);
    int copied = up_sel_copy(p, text, sizeof(text));
    LeaveCriticalSection(&p->lock);
    if (!copied) return;
    if (text[0] && up_win_open_clipboard_retry(hwnd)) {
        EmptyClipboard();
        int wlen = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
        if (wlen > 0) {
            HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (size_t)wlen * sizeof(wchar_t));
            if (hg) {
                wchar_t* dst = (wchar_t*)GlobalLock(hg);
                if (dst) { MultiByteToWideChar(CP_UTF8, 0, text, -1, dst, wlen); GlobalUnlock(hg); }
                SetClipboardData(CF_UNICODETEXT, hg);
            }
        }
        CloseClipboard();
    }
    if (g_app.clip_count > 0 && g_app.clip_history[0].img_count > 0) {
        g_win_clip_img_seq = GetClipboardSequenceNumber();
    }
    InvalidateRect(hwnd, NULL, FALSE);
}

static void up_win_paste_clipboard(HWND hwnd) {
    UpPane* p = up_active_pane();
    if (!p) return;

    /* 1. Try OS clipboard with brief retry (avoids missing rapid Ctrl+C -> Alt+V while source app unlocks clipboard) */
    if (up_win_open_clipboard_retry(hwnd)) {
        DWORD cur_seq = GetClipboardSequenceNumber();
        /* 1a. OS clipboard image (CF_DIB) -> insert cursor-anchored rounded-box cropped image */
        HANDLE hDib = GetClipboardData(CF_DIB);
        if (hDib) {
            BITMAPINFOHEADER* bih = (BITMAPINFOHEADER*)GlobalLock(hDib);
            if (bih && bih->biWidth > 0 && bih->biHeight != 0 && (bih->biBitCount == 24 || bih->biBitCount == 32)) {
                int iw = bih->biWidth;
                int ih = bih->biHeight > 0 ? bih->biHeight : -bih->biHeight;
                int bottom_up = bih->biHeight > 0;
                uint8_t* src = (uint8_t*)bih + bih->biSize;
                int stride = ((iw * (bih->biBitCount / 8) + 3) & ~3);
                uint32_t* bgra = (uint32_t*)malloc((size_t)iw * (size_t)ih * 4);
                if (bgra) {
                    for (int y = 0; y < ih; y++) {
                        int sy = bottom_up ? (ih - 1 - y) : y;
                        uint8_t* row = src + sy * stride;
                        for (int x = 0; x < iw; x++) {
                            uint8_t b = row[x * (bih->biBitCount / 8) + 0];
                            uint8_t g = row[x * (bih->biBitCount / 8) + 1];
                            uint8_t r = row[x * (bih->biBitCount / 8) + 2];
                            bgra[y * iw + x] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
                        }
                    }
                    UpInlineImage tmp;
                    memset(&tmp, 0, sizeof(tmp));
                    tmp.active = 1; tmp.width = iw; tmp.height = ih; tmp.bgra = bgra;
                    snprintf(tmp.caption, sizeof(tmp.caption), "clipboard-image (%dx%d)", iw, ih);
                    EnterCriticalSection(&p->lock);
                    up_pane_add_image_at_cursor(p, &tmp);
                    LeaveCriticalSection(&p->lock);
                    up_clip_push("", &tmp, 1);
                    free(bgra);
                    GlobalUnlock(hDib);
                    CloseClipboard();
                    InvalidateRect(hwnd, NULL, FALSE);
                    return;
                }
            }
            if (bih) GlobalUnlock(hDib);
        }

        /* 1b. If clipboard sequence matches our in-app multi-image copy, paste those images cleanly */
        if (g_app.clip_count > 0 && g_app.clip_history[0].img_count > 0 && cur_seq == g_win_clip_img_seq) {
            CloseClipboard();
            EnterCriticalSection(&p->lock);
            up_clip_paste_entry(p, 0);
            LeaveCriticalSection(&p->lock);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }

        /* 1c. OS clipboard UTF-16 text -> fast Bracketed-Paste-aware write to ConPTY */
        HANDLE hTxt = GetClipboardData(CF_UNICODETEXT);
        char* utf8 = NULL;
        if (hTxt) {
            const wchar_t* ws = (const wchar_t*)GlobalLock(hTxt);
            if (ws) {
                int need = WideCharToMultiByte(CP_UTF8, 0, ws, -1, NULL, 0, NULL, NULL);
                if (need > 1) {
                    utf8 = (char*)malloc((size_t)need);
                    if (utf8) WideCharToMultiByte(CP_UTF8, 0, ws, -1, utf8, need, NULL, NULL);
                }
                GlobalUnlock(hTxt);
            }
        }
        CloseClipboard();
        if (utf8) {
            /* Release OS clipboard BEFORE writing to PTY so copy/paste stays ultra-responsive */
            up_pane_paste_text(p, utf8);
            up_clip_push(utf8, NULL, 0);
            free(utf8);
            InvalidateRect(hwnd, NULL, FALSE);
            return;
        }
    } else if (g_app.clip_count > 0) {
        EnterCriticalSection(&p->lock);
        up_clip_paste_entry(p, 0);
        LeaveCriticalSection(&p->lock);
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static int up_win_hit_titlebar_zone(UpWindow* win, int x, int y) {
    if (!win || y < 0 || y >= UP_TITLEBAR_H) return 0;
    if (x >= win->close_x) return 6;
    if (x >= win->max_x) return 5;
    if (x >= win->min_x) return 4;
    if (x >= win->more_x && x < win->more_x + win->more_w) return 3;
    if (x >= win->plus_x && x < win->plus_x + win->plus_w) return 1;
    if (x >= win->shell_btn_x && x < win->shell_btn_x + win->shell_btn_w) return 2;
    if (win->tab_overflow) {
        if (x >= win->tab_left_x && x < win->tab_left_x + win->tab_left_w) return 7;
        if (x >= win->tab_right_x && x < win->tab_right_x + win->tab_right_w) return 8;
        if (x >= win->tab_list_x && x < win->tab_list_x + win->tab_list_w) return 9;
    }
    if (x >= win->tab_area_x && x < win->tab_area_x + win->tab_area_w) {
        for (int i = 0; i < win->tab_count; i++) {
            UpTab* tab = &win->tabs[i];
            if (tab->tab_x + tab->tab_w < win->tab_area_x || tab->tab_x > win->tab_area_x + win->tab_area_w) continue;
            if (x >= tab->tab_x && x < tab->tab_x + tab->tab_w) {
                if (win->rename_tab_idx != i && x >= tab->tab_x + tab->tab_w - 24) return 2000 + i;
                return 1000 + i;
            }
        }
    }
    return 0;
}

static void up_win_handle_drawer_click(HWND hwnd, UpWindow* win, int x, int y) {
    if (!win) return;
    int dx = win->win_w - UP_DRAWER_W;
    int bw = (UP_DRAWER_W - 38) / 2;
    int ty = UP_TITLEBAR_H + 66;
    /* Handle open Theme Dropdown selection first */
    if (win->theme_dd_open && g_app.theme_count > 0) {
        int ddx = dx + 16, ddy = UP_TITLEBAR_H + 96, ddw = UP_DRAWER_W - 32;
        int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
        int ddh = vis * 28 + 8;
        if (x >= ddx && x < ddx + ddw && y >= ddy + 4 && y < ddy + ddh) {
            int row = (y - (ddy + 4)) / 28;
            int tidx = win->theme_dd_scroll + row;
            if (tidx >= 0 && tidx < g_app.theme_count) {
                up_apply_theme_idx(tidx);
                up_win_sync_dwm(hwnd);
                up_win_invalidate_all();
            }
        }
        win->theme_dd_open = 0;
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    /* Theme Dropdown trigger button */
    if (y >= ty && y < ty + 28 && x >= dx + 16 && x < dx + UP_DRAWER_W - 16) {
        win->theme_dd_open = !win->theme_dd_open;
        if (win->theme_dd_open) {
            int sc = g_app.active_theme - 3;
            if (sc < 0) sc = 0;
            if (sc > g_app.theme_count - 9) sc = g_app.theme_count - 9;
            if (sc < 0) sc = 0;
            win->theme_dd_scroll = sc;
        }
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    /* Light/Dark & .colortheme row */
    int my = ty + 36;
    if (y >= my && y < my + 28) {
        if (x >= dx + 16 && x < dx + 16 + bw) {
            up_toggle_theme_mode();
            up_win_sync_dwm(hwnd);
            up_win_invalidate_all();
            return;
        }
        if (x >= dx + 22 + bw && x < dx + 22 + bw * 2) {
            char fpath[512] = {0};
            OPENFILENAMEA ofn;
            memset(&ofn, 0, sizeof(ofn));
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = "Color Themes (*.colortheme)\0*.colortheme\0All Files\0*.*\0";
            ofn.lpstrFile = fpath;
            ofn.nMaxFile = sizeof(fpath);
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
            if (GetOpenFileNameA(&ofn)) {
                up_load_colortheme_file(fpath);
                up_win_sync_dwm(hwnd);
                up_win_invalidate_all();
            }
            return;
        }
    }
    /* App Icon presets row */
    int iy = my + 62;
    int iw = (UP_DRAWER_W - 32 - 18) / 4;
    if (y >= iy && y < iy + 30) {
        for (int i = 0; i < 4; i++) {
            int ix = dx + 16 + i * (iw + 6);
            if (x >= ix && x < ix + iw) {
                up_win_apply_icon(hwnd, i, "");
                up_win_invalidate_all();
                return;
            }
        }
    }
    /* Custom .ico row */
    int cy = iy + 38;
    if (y >= cy && y < cy + 26 && x >= dx + 16 && x < dx + UP_DRAWER_W - 16) {
        char fpath[512] = {0};
        OPENFILENAMEA ofn;
        memset(&ofn, 0, sizeof(ofn));
        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hwnd;
        ofn.lpstrFilter = "Icons (*.ico)\0*.ico\0All Files\0*.*\0";
        ofn.lpstrFile = fpath;
        ofn.nMaxFile = sizeof(fpath);
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (GetOpenFileNameA(&ofn)) {
            up_win_apply_icon(hwnd, g_app.app_icon_preset, fpath);
            up_win_invalidate_all();
        }
        return;
    }
    /* Font size A- / A+ row (independent per active pane / window) */
    int fy = cy + 62;
    if (y >= fy && y < fy + 26) {
        UpPane* fp = up_win_active_pane(win);
        if (fp) {
            int cur_fs = fp->font_size >= 10 ? fp->font_size : g_app.font_size;
            if (x >= dx + 16 && x < dx + 16 + bw && cur_fs > 10) {
                fp->font_size = cur_fs - 1;
                up_win_layout_panes(win, win->win_w, win->win_h);
                InvalidateRect(hwnd, NULL, FALSE);
            } else if (x >= dx + 22 + bw && x < dx + 22 + bw * 2 && cur_fs < 28) {
                fp->font_size = cur_fs + 1;
                up_win_layout_panes(win, win->win_w, win->win_h);
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
    }
}

static LRESULT CALLBACK up_win_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

static int up_win_spawn_host_window(int widx, int sx, int sy, int w, int h) {
    UpWindow* nw = up_win_at(widx);
    if (!nw) return -1;
    HINSTANCE hInst = GetModuleHandleW(NULL);
    int x = sx > 0 ? sx : 140;
    int y = sy > 0 ? sy : 100;
    DWORD ex = g_win_capture_mode ? WS_EX_NOACTIVATE : WS_EX_APPWINDOW;
    HWND nhw = CreateWindowExW(
        ex, g_win_class_name, L"upterm",
        WS_OVERLAPPEDWINDOW,
        x, y, w > 400 ? w : 1040, h > 300 ? h : 680,
        NULL, NULL, hInst, NULL
    );
    if (!nhw) return -1;
    nw->os_win = nhw;
    nw->win_w = w > 400 ? w : 1040;
    nw->win_h = h > 300 ? h : 680;
    g_app.active_win_idx = widx;
    if (g_win_icon) {
        SendMessageW(nhw, WM_SETICON, ICON_SMALL, (LPARAM)g_win_icon);
        SendMessageW(nhw, WM_SETICON, ICON_BIG, (LPARAM)g_win_icon);
    }
    ShowWindow(nhw, g_win_capture_mode ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(nhw);
    up_win_layout_panes(nw, nw->win_w, nw->win_h);
    InvalidateRect(nhw, NULL, FALSE);
    return 0;
}

static void up_win_close_host_window(int widx) {
    UpWindow* w = up_win_at(widx);
    if (!w) return;
    HWND hw = (HWND)w->os_win;
    w->os_win = NULL;
    w->in_use = 0;
    if (hw && IsWindow(hw)) DestroyWindow(hw);
}

static void up_win_copy_utf8_to_clipboard(HWND hwnd, const char* utf8) {
    if (!utf8 || !utf8[0]) return;
    if (!OpenClipboard(hwnd)) return;
    EmptyClipboard();
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
    if (wlen > 0) {
        HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, (size_t)wlen * sizeof(wchar_t));
        if (hMem) {
            wchar_t* dst = (wchar_t*)GlobalLock(hMem);
            if (dst) {
                MultiByteToWideChar(CP_UTF8, 0, utf8, -1, dst, wlen);
                GlobalUnlock(hMem);
                SetClipboardData(CF_UNICODETEXT, hMem);
            } else GlobalFree(hMem);
        }
    }
    CloseClipboard();
    up_clip_push(utf8, NULL, 0);
}

static int up_win_read_clipboard_utf8(HWND hwnd, char* out, size_t cap) {
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    if (!OpenClipboard(hwnd)) return 0;
    int got = 0;
    HANDLE hTxt = GetClipboardData(CF_UNICODETEXT);
    if (hTxt) {
        const wchar_t* ws = (const wchar_t*)GlobalLock(hTxt);
        if (ws) {
            int n = WideCharToMultiByte(CP_UTF8, 0, ws, -1, out, (int)cap - 1, NULL, NULL);
            if (n > 1) { out[n - 1] = '\0'; got = n - 1; }
            GlobalUnlock(hTxt);
        }
    }
    CloseClipboard();
    return got;
}

static void up_win_update_ime_spot(HWND hwnd, UpWindow* win) {
    up_win_load_imm();
    if (!win || !g_win_imm.ImmGetContext || !g_win_imm.ImmReleaseContext) return;
    void* himc = g_win_imm.ImmGetContext(hwnd);
    if (!himc) return;
    int px = 16, py = UP_TITLEBAR_H + 16;
    if (win->rename_tab_idx >= 0 && win->rename_tab_idx < win->tab_count) {
        UpTab* rt = &win->tabs[win->rename_tab_idx];
        int cur_cols = up_utf8_display_width(win->rename_input.buf, win->rename_input.cursor);
        px = rt->tab_x + 30 + cur_cols * g_cell_w;
        if (px > rt->tab_x + rt->tab_w - 10) px = rt->tab_x + rt->tab_w - 10;
        py = UP_TITLEBAR_H + 2;
    } else if (win->tab_list_open) {
        int mw = 280;
        int mx = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (win->win_w - mw - 16);
        if (mx < 8) mx = 8;
        int cur_cols = up_utf8_display_width(win->tab_list_filter.buf, win->tab_list_filter.cursor);
        px = mx + 12 + cur_cols * g_cell_w;
        py = UP_TITLEBAR_H + 38;
    } else if (win->search_open) {
        int ix, iy, iw, ih;
        up_win_search_bar_rect(win, win->win_w, NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih);
        int cur_cols = up_utf8_display_width(g_app.search_input.buf, g_app.search_input.cursor);
        px = ix + 8 + cur_cols * g_cell_w;
        if (px > ix + iw - 12) px = ix + iw - 12;
        py = iy + ih + 2;
    } else if (win->fzf_open) {
        int ix, iy, iw, ih;
        up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                          NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih, NULL, NULL, NULL);
        int cur_cols = up_utf8_display_width(g_app.fzf_input.buf, g_app.fzf_input.cursor);
        px = ix + 8 + cur_cols * g_cell_w;
        if (px > ix + iw - 12) px = ix + iw - 12;
        py = iy + ih + 2;
    } else {
        UpTab* tab = up_win_active_tab(win);
        UpPane* p = up_win_active_pane(win);
        if (p) {
            int hdr_h = (tab && tab->pane_count > 1 && !win->zoomed_pane_active) ? UP_PANE_HDR_H : 0;
            int pcw = (p->cell_w > 0) ? p->cell_w : g_cell_w;
            int pch = (p->cell_h > 0) ? p->cell_h : g_cell_h;
            px = p->rect_x + 10 + p->vt.cur_col * pcw;
            py = p->rect_y + hdr_h + 8 + (p->vt.cur_row + 1) * pch;
        }
    }
    if (g_win_imm.ImmSetCompositionWindow) {
        UpWinCompForm cf;
        memset(&cf, 0, sizeof(cf));
        cf.dwStyle = CFS_POINT;
        cf.ptCurrentPos.x = px;
        cf.ptCurrentPos.y = py;
        g_win_imm.ImmSetCompositionWindow(himc, &cf);
    }
    if (g_win_imm.ImmSetCandidateWindow) {
        UpWinCandForm caf;
        memset(&caf, 0, sizeof(caf));
        caf.dwIndex = 0;
        caf.dwStyle = CFS_CANDIDATEPOS;
        caf.ptCurrentPos.x = px;
        caf.ptCurrentPos.y = py + 2;
        g_win_imm.ImmSetCandidateWindow(himc, &caf);
    }
    g_win_imm.ImmReleaseContext(hwnd, himc);
}

static void up_win_commit_utf8(HWND hwnd, UpWindow* win, const char* utf8) {
    if (!win || !utf8 || !utf8[0]) return;
    up_cursor_touch_activity();
    if (win->rename_tab_idx >= 0) {
        up_ti_insert_utf8(&win->rename_input, utf8);
        up_win_update_ime_spot(hwnd, win);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (win->tab_list_open) {
        up_ti_insert_utf8(&win->tab_list_filter, utf8);
        win->tab_list_scroll = 0;
        up_win_update_ime_spot(hwnd, win);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    UpPane* p = up_win_active_pane(win);
    if (win->fzf_open) {
        up_ti_insert_utf8(&g_app.fzf_input, utf8);
        up_fzf_recompute();
        up_win_update_ime_spot(hwnd, win);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (win->search_open) {
        up_ti_insert_utf8(&g_app.search_input, utf8);
        up_search_recompute(p);
        up_win_update_ime_spot(hwnd, win);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    if (g_app.agent_consent_open || g_app.agent_config_open || win->clip_open) return;
    if (!p || p->sid <= 0) return;
    if (p->inline_at_active) {
        int n = (int)strlen(utf8);
        if (p->inline_at_len + n < (int)sizeof(p->inline_at_buf) - 2) {
            memcpy(p->inline_at_buf + p->inline_at_len, utf8, (size_t)n);
            p->inline_at_len += n;
            p->inline_at_buf[p->inline_at_len] = '\0';
            p->inline_at_sel = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return;
    }
    p->sel_active = 0;
    p->vt.scroll_offset = 0;
    up_pane_track_char_input(p, utf8);
    upkit_pty_write(p->sid, utf8);
    up_win_update_ime_spot(hwnd, win);
    InvalidateRect(hwnd, NULL, FALSE);
}

static int up_win_handle_ti_key(HWND hwnd, UpTextInput* ti, WPARAM wParam, int ctrl, int shift, int alt, int* out_changed) {
    if (out_changed) *out_changed = 0;
    if (!ti) return 0;
    if (ctrl && !shift && !alt && wParam == 'A') { up_ti_select_all(ti); return 1; }
    if ((ctrl || alt) && !shift && wParam == 'C') {
        char sel[256];
        if (up_ti_copy_sel(ti, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
        return 1;
    }
    if (ctrl && !shift && !alt && wParam == 'X') {
        char sel[256];
        if (up_ti_copy_sel(ti, sel, sizeof(sel)) > 0) {
            up_win_copy_utf8_to_clipboard(hwnd, sel);
            up_ti_delete_sel(ti);
            if (out_changed) *out_changed = 1;
        }
        return 1;
    }
    if ((ctrl || alt) && !shift && wParam == 'V') {
        char clip[256];
        if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
            for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
            up_ti_insert_utf8(ti, clip);
            if (out_changed) *out_changed = 1;
        }
        return 1;
    }
    if (wParam == VK_LEFT)  { up_ti_move_left(ti, shift); return 1; }
    if (wParam == VK_RIGHT) { up_ti_move_right(ti, shift); return 1; }
    if (wParam == VK_HOME)  { up_ti_move_home(ti, shift); return 1; }
    if (wParam == VK_END)   { up_ti_move_end(ti, shift); return 1; }
    if (wParam == VK_BACK)  { if (up_ti_backspace(ti) && out_changed) *out_changed = 1; return 1; }
    if (wParam == VK_DELETE){ if (up_ti_delete(ti) && out_changed) *out_changed = 1; return 1; }
    return 0;
}

static LRESULT CALLBACK up_win_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    int widx = up_win_find_by_os(hwnd);
    UpWindow* win = up_win_at(widx);
    if (win && (msg == WM_ACTIVATE || msg == WM_SETFOCUS || msg == WM_LBUTTONDOWN || msg == WM_KEYDOWN)) {
        g_app.active_win_idx = widx;
    }

    switch (msg) {
        case WM_CREATE: {
            MARGINS m = { 0, 0, 1, 0 };
            DwmExtendFrameIntoClientArea(hwnd, &m);
            up_win_sync_dwm(hwnd);
            if (!g_font_mono) up_win_rebuild_fonts(hwnd);
            if (!g_win_icon) up_win_apply_icon(hwnd, g_app.app_icon_preset, g_app.custom_icon_path);
            else {
                SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_win_icon);
                SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_win_icon);
            }
            SetTimer(hwnd, UP_TIMER_AURA, 33, NULL);
            SetWindowPos(hwnd, NULL, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
            return 0;
        }

        /* Microsoft Terminal NonClientIslandWindow pattern: remove standard OS titlebar completely */
        case WM_NCCALCSIZE: {
            if (wParam == TRUE) {
                NCCALCSIZE_PARAMS* p = (NCCALCSIZE_PARAMS*)lParam;
                if (IsZoomed(hwnd)) {
                    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                    MONITORINFO mi;
                    mi.cbSize = sizeof(mi);
                    if (GetMonitorInfoW(mon, &mi)) {
                        p->rgrc[0] = mi.rcWork;
                    }
                } else {
                    int fx = GetSystemMetrics(SM_CXFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                    int fy = GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                    p->rgrc[0].left += fx;
                    p->rgrc[0].right -= fx;
                    p->rgrc[0].bottom -= fy;
                    /* p->rgrc[0].top intentionally untouched so tabs occupy the real OS titlebar! */
                }
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        /* Native Win10/11 drag, Aero Snap, double-click maximize, and edge resize */
        case WM_NCHITTEST: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            RECT wr;
            GetWindowRect(hwnd, &wr);
            if (!IsZoomed(hwnd)) {
                int left = pt.x < wr.left + UP_RESIZE_EDGE;
                int right = pt.x >= wr.right - UP_RESIZE_EDGE;
                int top = pt.y < wr.top + UP_RESIZE_EDGE;
                int bottom = pt.y >= wr.bottom - UP_RESIZE_EDGE;
                if (top && left) return HTTOPLEFT;
                if (top && right) return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right) return HTBOTTOMRIGHT;
                if (top) return HTTOP;
                if (bottom) return HTBOTTOM;
                if (left) return HTLEFT;
                if (right) return HTRIGHT;
            }
            POINT cpt = pt;
            ScreenToClient(hwnd, &cpt);
            if (cpt.y >= 0 && cpt.y < UP_TITLEBAR_H) {
                if (up_win_hit_titlebar_zone(win ? win : up_active_win(), cpt.x, cpt.y) != 0) return HTCLIENT;
                return HTCAPTION;
            }
            return HTCLIENT;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            up_win_paint_all(hwnd);
            return 0;

        case WM_SIZE:
            if (win) {
                win->win_w = LOWORD(lParam);
                win->win_h = HIWORD(lParam);
                up_win_layout_panes(win, win->win_w, win->win_h);
            }
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case UP_WM_PTY_DATA:
            InterlockedExchange(&g_win_pty_notify_pending, 0);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_TIMER:
            if (wParam == UP_TIMER_AURA) {
                int need_paint = 0;
                if (g_app.agent_operating) {
                    g_app.agent_pulse_phase++;
                    if (g_app.agent_aura_ticks > 0) {
                        g_app.agent_aura_ticks--;
                        if (g_app.agent_aura_ticks == 0) g_app.agent_operating = 0;
                    }
                    need_paint = 1;
                }
                int blink = up_cursor_is_visible();
                if (blink != g_app.cursor_blink_on) {
                    g_app.cursor_blink_on = blink;
                    need_paint = 1;
                }
                if (win && win->toast_msg[0] && up_now_ms() >= win->toast_until_ms) {
                    win->toast_msg[0] = '\0';
                    need_paint = 1;
                }
                if (need_paint) InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_IME_STARTCOMPOSITION:
            if (win) {
                g_app.ime_active = 1;
                up_cursor_touch_activity();
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_IME_COMPOSITION: {
            if (!win) return DefWindowProcW(hwnd, msg, wParam, lParam);
            up_win_load_imm();
            if (!g_win_imm.ImmGetContext || !g_win_imm.ImmGetCompositionStringW || !g_win_imm.ImmReleaseContext) {
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }
            void* himc = g_win_imm.ImmGetContext(hwnd);
            if (!himc) return 0;
            int handled = 0;
            if (lParam & GCS_RESULTSTR) {
                LONG bytes = g_win_imm.ImmGetCompositionStringW(himc, GCS_RESULTSTR, NULL, 0);
                if (bytes > 0 && bytes < 512) {
                    wchar_t wres[260];
                    memset(wres, 0, sizeof(wres));
                    g_win_imm.ImmGetCompositionStringW(himc, GCS_RESULTSTR, wres, (DWORD)bytes);
                    int wchars = (int)(bytes / (LONG)sizeof(wchar_t));
                    char u8[512] = {0};
                    int n = WideCharToMultiByte(CP_UTF8, 0, wres, wchars, u8, sizeof(u8) - 1, NULL, NULL);
                    if (n > 0) {
                        u8[n] = '\0';
                        g_app.ime_preedit[0] = '\0';
                        g_app.ime_preedit_len = 0;
                        g_app.ime_active = 0;
                        up_win_commit_utf8(hwnd, win, u8);
                    }
                }
                handled = 1;
            }
            if (lParam & GCS_COMPSTR) {
                LONG bytes = g_win_imm.ImmGetCompositionStringW(himc, GCS_COMPSTR, NULL, 0);
                if (bytes > 0 && bytes < 240) {
                    wchar_t wcomp[128];
                    memset(wcomp, 0, sizeof(wcomp));
                    g_win_imm.ImmGetCompositionStringW(himc, GCS_COMPSTR, wcomp, (DWORD)bytes);
                    int wchars = (int)(bytes / (LONG)sizeof(wchar_t));
                    int n = WideCharToMultiByte(CP_UTF8, 0, wcomp, wchars, g_app.ime_preedit, sizeof(g_app.ime_preedit) - 1, NULL, NULL);
                    if (n < 0) n = 0;
                    g_app.ime_preedit[n] = '\0';
                    g_app.ime_preedit_len = n;
                    g_app.ime_active = (n > 0);
                } else {
                    g_app.ime_preedit[0] = '\0';
                    g_app.ime_preedit_len = 0;
                    g_app.ime_active = 0;
                }
                up_cursor_touch_activity();
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
                handled = 1;
            }
            g_win_imm.ImmReleaseContext(hwnd, himc);
            return handled ? 0 : DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_IME_ENDCOMPOSITION:
            g_app.ime_preedit[0] = '\0';
            g_app.ime_preedit_len = 0;
            g_app.ime_active = 0;
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_MOUSELEAVE:
            if (win) {
                win->mouse_tracking = 0;
                win->hover_zone = 0;
                win->hover_drawer_btn = 0;
                win->hover_search_btn = 0;
                win->hover_hud_btn = 0;
                win->hover_fzf_row = -1;
                win->hover_pane_close = -1;
                win->hover_img_active = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_MOUSEMOVE: {
            if (!win) return 0;
            if (!win->mouse_tracking) {
                TRACKMOUSEEVENT tme;
                memset(&tme, 0, sizeof(tme));
                tme.cbSize = sizeof(tme);
                tme.dwFlags = TME_LEAVE;
                tme.hwndTrack = hwnd;
                TrackMouseEvent(&tme);
                win->mouse_tracking = 1;
            }
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);

            /* Drag text selection inside Ctrl+F / Ctrl+Shift+F text input box */
            if (win->search_open && g_app.search_input.dragging) {
                int ix, iy, iw, ih;
                up_win_search_bar_rect(win, win->win_w, NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih);
                int cw = g_cell_w > 0 ? g_cell_w : 8;
                int col = (x - (ix + 8) + cw / 2) / cw;
                if (col < 0) col = 0;
                g_app.search_input.cursor = up_utf8_col_to_byte(g_app.search_input.buf, g_app.search_input.len, col);
                up_cursor_touch_activity();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->fzf_open && g_app.fzf_input.dragging) {
                int ix, iy, iw, ih;
                up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                                  NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih, NULL, NULL, NULL);
                int cw = g_cell_w > 0 ? g_cell_w : 8;
                int col = (x - (ix + 8) + cw / 2) / cw;
                if (col < 0) col = 0;
                g_app.fzf_input.cursor = up_utf8_col_to_byte(g_app.fzf_input.buf, g_app.fzf_input.len, col);
                up_cursor_touch_activity();
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            /* Active Tab / Split-Pane Drag across ALL open windows */
            if (g_app.drag.pending) {
                POINT spt;
                GetCursorPos(&spt);
                int dst_widx = -1, dst_cx = x, dst_cy = y;
                for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
                    UpWindow* cand = up_win_at(wi);
                    if (!cand || !cand->os_win) continue;
                    RECT wr;
                    if (GetWindowRect((HWND)cand->os_win, &wr) && PtInRect(&wr, spt)) {
                        POINT cpt = spt;
                        ScreenToClient((HWND)cand->os_win, &cpt);
                        dst_widx = wi;
                        dst_cx = cpt.x;
                        dst_cy = cpt.y;
                        break;
                    }
                }
                up_drag_update(dst_widx, dst_cx, dst_cy, spt.x, spt.y, UP_TITLEBAR_H);
                up_win_invalidate_all();
                return 0;
            }

            if (win->settings_open && win->theme_dd_open && g_app.theme_count > 0) {
                int dx = win->win_w - UP_DRAWER_W;
                int ddx = dx + 16, ddy = UP_TITLEBAR_H + 96, ddw = UP_DRAWER_W - 32;
                int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
                int ddh = vis * 28 + 8;
                int nh = -1;
                if (x >= ddx && x < ddx + ddw && y >= ddy + 4 && y < ddy + ddh) {
                    int tidx = win->theme_dd_scroll + (y - (ddy + 4)) / 28;
                    if (tidx >= 0 && tidx < g_app.theme_count) nh = tidx;
                }
                if (nh != win->theme_dd_hover) {
                    win->theme_dd_hover = nh;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            if (win->shell_menu_open) {
                int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
                int mx = win->shell_menu_x;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                if (mx < 8) mx = 8;
                int my = UP_TITLEBAR_H + 3;
                int nh = -1;
                if (x >= mx && x < mx + mw && y >= my + hdr_h + 4 && y < my + mh) {
                    int idx = (y - (my + hdr_h + 4)) / 32;
                    if (idx >= 0 && idx < g_app.shell_count) nh = idx;
                }
                if (nh != win->shell_menu_hover) {
                    win->shell_menu_hover = nh;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            if (win->tab_menu_open) {
                int mw = 216, mh = 6 * 30 + 10;
                int mx = win->tab_menu_x;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                if (mx < 8) mx = 8;
                int my = UP_TITLEBAR_H + 3;
                int nh = -1;
                if (x >= mx && x < mx + mw && y >= my + 5 && y < my + mh - 5) {
                    int idx = (y - (my + 5)) / 30;
                    if (idx >= 0 && idx < 6) nh = idx;
                }
                if (nh != win->tab_menu_hover) {
                    win->tab_menu_hover = nh;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            if (win->tab_list_open) {
                int mw = 280, vis = 10, rh = 28;
                int mx = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (win->win_w - mw - 16);
                if (mx < 8) mx = 8;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                int my = UP_TITLEBAR_H + 3;
                int nh = -1;
                if (x >= mx && x < mx + mw && y >= my + 40 && y < my + 40 + vis * rh) {
                    nh = (y - (my + 40)) / rh;
                }
                if (nh != win->tab_list_hover) {
                    win->tab_list_hover = nh;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            /* Drag selection update & Ctrl+hover URL/path underline */
            UpTab* cur_tab = up_win_active_tab(win);
            UpPane* ap = up_win_active_pane(win);
            int hdr_h = (cur_tab && cur_tab->pane_count > 1 && !win->zoomed_pane_active) ? UP_PANE_HDR_H : 0;
            if (ap && y >= UP_TITLEBAR_H) {
                int pcw = (ap->cell_w > 0) ? ap->cell_w : (g_cell_w > 0 ? g_cell_w : 8);
                int pch = (ap->cell_h > 0) ? ap->cell_h : (g_cell_h > 0 ? g_cell_h : 16);
                int cell_c = (x - (ap->rect_x + 10)) / pcw;
                int cell_r = (y - (ap->rect_y + hdr_h + 8)) / pch;
                if (ap->sel_dragging) {
                    if (cell_r < 0) cell_r = 0; if (cell_r >= ap->vt.rows) cell_r = ap->vt.rows - 1;
                    if (cell_c < 0) cell_c = 0; if (cell_c >= ap->vt.cols) cell_c = ap->vt.cols - 1;
                    ap->sel_r1 = cell_r; ap->sel_c1 = cell_c;
                    ap->sel_active = 1;
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    int ctrl_held = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
                    int c0 = 0, c1 = -1;
                    char ubuf[512] = {0};
                    char resolved[512] = {0};
                    int is_img_link = 0;
                    EnterCriticalSection(&ap->lock);
                    int ok = up_detect_link_at_cell(&ap->vt, cell_r, cell_c, &c0, &c1, ubuf, sizeof(ubuf));
                    if (ok && up_resolve_local_image_path(ubuf, resolved, sizeof(resolved))) {
                        int rkind = up_classify_row_image_paths(&ap->vt, cell_r, NULL, NULL, 0, NULL);
                        if (rkind == UP_IMG_LINE_LINK) is_img_link = 1;
                    }
                    LeaveCriticalSection(&ap->lock);

                    if (is_img_link) {
                        int changed = (ap->hover_link_row != cell_r || ap->hover_link_c0 != c0 || ap->hover_link_c1 != c1 ||
                                       !win->hover_img_active || strcmp(win->hover_img_path, resolved) != 0 ||
                                       win->hover_img_x != x || win->hover_img_y != y);
                        ap->hover_link_row = cell_r; ap->hover_link_c0 = c0; ap->hover_link_c1 = c1;
                        ap->hover_link_is_img = 1;
                        snprintf(ap->hover_link_url, sizeof(ap->hover_link_url), "%s", resolved);
                        win->hover_img_active = 1;
                        win->hover_img_x = x;
                        win->hover_img_y = y;
                        snprintf(win->hover_img_path, sizeof(win->hover_img_path), "%s", resolved);
                        if (changed) InvalidateRect(hwnd, NULL, FALSE);
                    } else if (ctrl_held && ok) {
                        int changed = (ap->hover_link_row != cell_r || ap->hover_link_c0 != c0 || ap->hover_link_c1 != c1 || win->hover_img_active);
                        ap->hover_link_row = cell_r; ap->hover_link_c0 = c0; ap->hover_link_c1 = c1;
                        ap->hover_link_is_img = 0;
                        snprintf(ap->hover_link_url, sizeof(ap->hover_link_url), "%s", ubuf);
                        win->hover_img_active = 0;
                        if (changed) InvalidateRect(hwnd, NULL, FALSE);
                    } else if (ap->hover_link_row >= 0 || win->hover_img_active) {
                        ap->hover_link_row = -1;
                        ap->hover_link_is_img = 0;
                        win->hover_img_active = 0;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
            }
            int hover_changed = 0;
            int z = up_win_hit_titlebar_zone(win, x, y);
            if (z != win->hover_zone) { win->hover_zone = z; hover_changed = 1; }

            int db = up_win_hit_drawer_btn(win, x, y);
            if (db != win->hover_drawer_btn) { win->hover_drawer_btn = db; hover_changed = 1; }

            int sb = 0;
            if (win->search_open) {
                int bx, by, bw, bh;
                up_win_search_bar_rect(win, win->win_w, &bx, &by, &bw, &bh, NULL, NULL, NULL, NULL);
                int btn_y = by + (bh - 24) / 2;
                if (y >= btn_y && y < btn_y + 24) {
                    if (x >= bx + bw - 80 && x < bx + bw - 56) sb = 1;
                    else if (x >= bx + bw - 54 && x < bx + bw - 30) sb = 2;
                    else if (x >= bx + bw - 28 && x < bx + bw - 4) sb = 3;
                }
            }
            if (sb != win->hover_search_btn) { win->hover_search_btn = sb; hover_changed = 1; }

            int hb = 0;
            if (g_app.agent_hud_open) {
                int hw = 540; if (hw > win->win_w - 28) hw = win->win_w - 28;
                int hh = 172;
                int hx = win->win_w - hw - (win->settings_open ? UP_DRAWER_W + 14 : 16);
                int hy = win->win_h - hh - 16;
                if (hx < 12) hx = 12;
                if (y >= hy + 4 && y < hy + 24) {
                    if (x >= hx + hw - 82 && x < hx + hw - 30) hb = 1;
                    else if (x >= hx + hw - 24 && x < hx + hw - 4) hb = 2;
                }
            }
            if (hb != win->hover_hud_btn) { win->hover_hud_btn = hb; hover_changed = 1; }

            int fr = -1;
            if (win->fzf_open) {
                int px, py, pw, ph, list_y, row_h, max_rows;
                up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                                  &px, &py, &pw, &ph, NULL, NULL, NULL, NULL, &list_y, &row_h, &max_rows);
                int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
                if (x >= px + pw - 36 && x < px + pw - 12 && y >= py + 10 && y < py + 34) fr = -2;
                else if (x >= px + 12 && x < px + pw - 12 && y >= list_y && y < list_y + show_n * row_h) {
                    fr = (y - list_y) / row_h;
                }
            }
            if (fr != win->hover_fzf_row) { win->hover_fzf_row = fr; hover_changed = 1; }

            if (hover_changed) InvalidateRect(hwnd, NULL, FALSE);
            return 0;
        }

        case WM_LBUTTONUP: {
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            if (win) {
                int pz = win->pressed_zone;
                int pdb = win->pressed_drawer_btn;
                int psb = win->pressed_search_btn;
                int phb = win->pressed_hud_btn;
                int pfr = win->pressed_fzf_row;
                win->pressed_zone = 0;
                win->pressed_drawer_btn = 0;
                win->pressed_search_btn = 0;
                win->pressed_hud_btn = 0;
                win->pressed_fzf_row = -1;
                win->pressed_pane_close = -1;
                if (pz != 0 || pdb != 0 || psb != 0 || phb != 0 || pfr != -1) {
                    ReleaseCapture();
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                /* Dispatch pressed titlebar button on release if pointer stayed inside */
                if (pz > 0 && pz < 100 && up_win_hit_titlebar_zone(win, x, y) == pz) {
                    if (pz == 6) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
                    if (pz == 5) { ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
                    if (pz == 4) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
                    if (pz == 3) { win->settings_open = !win->settings_open; win->theme_dd_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                    if (pz == 1) { up_win_create_tab(win, g_app.default_shell, 100, 30); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                    if (pz == 2) { up_win_open_shell_popup(hwnd, win, win->shell_btn_x); return 0; }
                    if (pz == 7) { up_win_scroll_tabs(win, -160); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                    if (pz == 8) { up_win_scroll_tabs(win, 160); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                    if (pz == 9) {
                        win->tab_list_open = !win->tab_list_open;
                        win->tab_menu_open = 0;
                        win->shell_menu_open = 0;
                        if (win->tab_list_open) { up_ti_clear(&win->tab_list_filter); win->tab_list_scroll = 0; win->tab_list_hover = -1; }
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
                if (pz >= 2000 && pz < 2000 + win->tab_count && up_win_hit_titlebar_zone(win, x, y) == pz) {
                    up_win_close_tab_idx(win, pz - 2000);
                    if (win->tab_count == 0) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (pdb > 0 && up_win_hit_drawer_btn(win, x, y) == pdb) {
                    up_win_handle_drawer_click(hwnd, win, x, y);
                    return 0;
                }
                if (psb > 0 && win->search_open) {
                    int bx, by, bw, bh;
                    up_win_search_bar_rect(win, win->win_w, &bx, &by, &bw, &bh, NULL, NULL, NULL, NULL);
                    int btn_y = by + (bh - 24) / 2;
                    int hit = 0;
                    if (y >= btn_y && y < btn_y + 24) {
                        if (x >= bx + bw - 80 && x < bx + bw - 56) hit = 1;
                        else if (x >= bx + bw - 54 && x < bx + bw - 30) hit = 2;
                        else if (x >= bx + bw - 28 && x < bx + bw - 4) hit = 3;
                    }
                    if (hit == psb) {
                        if (hit == 1 && g_app.search_hit_count > 0) g_app.search_active_idx = (g_app.search_active_idx - 1 + g_app.search_hit_count) % g_app.search_hit_count;
                        else if (hit == 2 && g_app.search_hit_count > 0) g_app.search_active_idx = (g_app.search_active_idx + 1) % g_app.search_hit_count;
                        else if (hit == 3) win->search_open = 0;
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                    return 0;
                }
                if (phb > 0 && g_app.agent_hud_open) {
                    if (phb == 2) { g_app.agent_hud_open = 0; g_app.agent_cancel_req = 1; }
                    else if (phb == 1) { g_app.agent_config_open = 1; }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (pfr != -1 && win->fzf_open) {
                    if (pfr == -2) {
                        win->fzf_open = 0;
                    } else if (pfr >= 0 && pfr < g_app.fzf_match_count) {
                        UpPane* p = up_win_active_pane(win);
                        if (p && p->sid > 0) {
                            const char* cmd = g_app.cmd_history[g_app.fzf_indices[pfr]];
                            up_pane_insert_history_cmd(p, cmd);
                        }
                        win->fzf_open = 0;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            if (g_app.search_input.dragging) {
                g_app.search_input.dragging = 0;
                ReleaseCapture();
                return 0;
            }
            if (g_app.fzf_input.dragging) {
                g_app.fzf_input.dragging = 0;
                ReleaseCapture();
                return 0;
            }
            if (g_app.drag.pending) {
                ReleaseCapture();
                up_drag_finish();
                up_win_invalidate_all();
                return 0;
            }
            UpPane* ap = up_win_active_pane(win);
            if (ap && ap->sel_dragging) {
                ap->sel_dragging = 0;
                ReleaseCapture();
            }
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            if (!win) return 0;
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            if (y >= 0 && y < UP_TITLEBAR_H) {
                int z = up_win_hit_titlebar_zone(win, x, y);
                if (z >= 1000 && z < 1000 + win->tab_count) {
                    up_win_begin_rename_tab(win, z - 1000);
                    up_win_update_ime_spot(hwnd, win);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            if (win->search_open) {
                int ix, iy, iw, ih;
                up_win_search_bar_rect(win, win->win_w, NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih);
                if (x >= ix && x < ix + iw && y >= iy && y < iy + ih) {
                    up_ti_select_all(&g_app.search_input);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            if (win->fzf_open) {
                int ix, iy, iw, ih;
                up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                                  NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih, NULL, NULL, NULL);
                if (x >= ix && x < ix + iw && y >= iy && y < iy + ih) {
                    up_ti_select_all(&g_app.fzf_input);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_LBUTTONDOWN: {
            if (!win) return 0;
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            /* Interactive Local LLM Agent Consent Modal clicks */
            if (g_app.agent_consent_open) {
                int mw = 620, mh = 474;
                if (mw > win->win_w - 32) mw = win->win_w - 32;
                if (mh > win->win_h - UP_TITLEBAR_H - 24) mh = win->win_h - UP_TITLEBAR_H - 24;
                int mx = (win->win_w - mw) / 2;
                int my = UP_TITLEBAR_H + (win->win_h - UP_TITLEBAR_H - mh) / 2;
                int list_y = my + 62;
                for (int i = 0; i < UP_AGENT_MODEL_COUNT; i++) {
                    int ry = list_y + i * 36;
                    if (x >= mx + 20 && x < mx + mw - 20 && y >= ry && y < ry + 32) {
                        g_app.agent_model_sel = i;
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
                int cb_y = list_y + UP_AGENT_MODEL_COUNT * 36 + 154;
                if (x >= mx + 20 && x < mx + mw - 20 && y >= cb_y - 4 && y < cb_y + 24) {
                    g_app.agent_terms_accepted = !g_app.agent_terms_accepted;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                int btn_y = cb_y + 30;
                if (y >= btn_y && y < btn_y + 30) {
                    if (x >= mx + mw - 270 && x < mx + mw - 170) {
                        g_app.agent_consent_open = 0;
                        g_app.pending_question[0] = '\0';
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    if (x >= mx + mw - 160 && x < mx + mw - 20 && g_app.agent_terms_accepted) {
                        up_agent_activate_selected(1);
                        up_win_invalidate_all();
                        return 0;
                    }
                }
                return 0;
            }
            /* Agent Guardrail Config Modal clicks */
            if (g_app.agent_config_open) {
                int mw = 540, mh = 276;
                if (mw > win->win_w - 32) mw = win->win_w - 32;
                int mx = (win->win_w - mw) / 2;
                int my = UP_TITLEBAR_H + (win->win_h - UP_TITLEBAR_H - mh) / 2;
                int ry0 = my + 44;
                for (int i = 0; i < 4; i++) {
                    int ry = ry0 + i * 40;
                    if (x >= mx + 20 && x < mx + mw - 20 && y >= ry && y < ry + 34) {
                        if (i == 0) g_app.guard_block_force = !g_app.guard_block_force;
                        else if (i == 1) g_app.guard_block_drop = !g_app.guard_block_drop;
                        else if (i == 2) g_app.guard_block_network = !g_app.guard_block_network;
                        else if (i == 3) g_app.guard_allow_exec = !g_app.guard_allow_exec;
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                }
                if (x >= mx + mw - 120 && x < mx + mw - 20 && y >= ry0 + 168 && y < ry0 + 196) {
                    g_app.agent_config_open = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (x < mx || x >= mx + mw || y < my || y >= my + mh) {
                    g_app.agent_config_open = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            /* Click [Config] or [x] on Floating Streaming Agent HUD */
            if (g_app.agent_hud_open) {
                int hw = 540; if (hw > win->win_w - 28) hw = win->win_w - 28;
                int hh = 172;
                int hx = win->win_w - hw - (win->settings_open ? UP_DRAWER_W + 14 : 16);
                int hy = win->win_h - hh - 16;
                if (hx < 12) hx = 12;
                if (x >= hx && x < hx + hw && y >= hy && y < hy + 28) {
                    if (x >= hx + hw - 28) { win->pressed_hud_btn = 2; SetCapture(hwnd); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                    if (x >= hx + hw - 84) { win->pressed_hud_btn = 1; SetCapture(hwnd); InvalidateRect(hwnd, NULL, FALSE); return 0; }
                }
            }
            if (win->clip_open) {
                int mw = 460; if (mw > win->win_w - 32) mw = win->win_w - 32;
                int mx = (win->win_w - mw) / 2, my = UP_TITLEBAR_H + 18;
                int show_n = g_app.clip_count > 8 ? 8 : g_app.clip_count;
                if (x >= mx && x < mx + mw && y >= my + 36 && y < my + 36 + show_n * 36) {
                    int idx = (y - (my + 36)) / 36;
                    UpPane* p = up_win_active_pane(win);
                    if (p && idx >= 0 && idx < g_app.clip_count) {
                        EnterCriticalSection(&p->lock);
                        up_clip_paste_entry(p, idx);
                        LeaveCriticalSection(&p->lock);
                    }
                }
                win->clip_open = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->search_open) {
                int bx, by, bw, bh, ix, iy, iw, ih;
                up_win_search_bar_rect(win, win->win_w, &bx, &by, &bw, &bh, &ix, &iy, &iw, &ih);
                if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
                    if (x >= ix && x < ix + iw && y >= iy && y < iy + ih) {
                        int cw = g_cell_w > 0 ? g_cell_w : 8;
                        int col = (x - (ix + 8) + cw / 2) / cw;
                        if (col < 0) col = 0;
                        int bpos = up_utf8_col_to_byte(g_app.search_input.buf, g_app.search_input.len, col);
                        g_app.search_input.cursor = bpos;
                        if ((GetKeyState(VK_SHIFT) & 0x8000) == 0) g_app.search_input.sel_anchor = bpos;
                        g_app.search_input.dragging = 1;
                        up_cursor_touch_activity();
                        up_win_update_ime_spot(hwnd, win);
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    int btn_y = by + (bh - 24) / 2;
                    int px = bx + bw - 80, nx = bx + bw - 54, xx = bx + bw - 28;
                    if (y >= btn_y && y < btn_y + 24) {
                        if (x >= px && x < px + 24) win->pressed_search_btn = 1;
                        else if (x >= nx && x < nx + 24) win->pressed_search_btn = 2;
                        else if (x >= xx && x < xx + 24) win->pressed_search_btn = 3;
                        if (win->pressed_search_btn > 0) {
                            SetCapture(hwnd);
                            InvalidateRect(hwnd, NULL, FALSE);
                        }
                        return 0;
                    }
                    return 0;
                }
            }
            if (win->fzf_open) {
                int px, py, pw, ph, ix, iy, iw, ih, list_y, row_h, max_rows;
                up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_DRAWER_W, UP_TITLEBAR_H,
                                  &px, &py, &pw, &ph, &ix, &iy, &iw, &ih, &list_y, &row_h, &max_rows);
                if (x >= px && x < px + pw && y >= py && y < py + ph) {
                    if (x >= px + pw - 36 && x < px + pw - 12 && y >= py + 10 && y < py + 34) {
                        win->pressed_fzf_row = -2;
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    if (x >= px && x < px + pw - 44 && y >= py && y < py + 44) {
                        int cw = g_cell_w > 0 ? g_cell_w : 8;
                        int col = (x - (ix + 8) + cw / 2) / cw;
                        if (col < 0) col = 0;
                        int bpos = up_utf8_col_to_byte(g_app.fzf_input.buf, g_app.fzf_input.len, col);
                        g_app.fzf_input.cursor = bpos;
                        if ((GetKeyState(VK_SHIFT) & 0x8000) == 0) g_app.fzf_input.sel_anchor = bpos;
                        g_app.fzf_input.dragging = 1;
                        up_cursor_touch_activity();
                        up_win_update_ime_spot(hwnd, win);
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
                    if (x >= px + 12 && x < px + pw - 12 && y >= list_y && y < list_y + show_n * row_h) {
                        int idx = (y - list_y) / row_h;
                        g_app.fzf_sel = idx;
                        win->pressed_fzf_row = idx;
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, NULL, FALSE);
                        return 0;
                    }
                    return 0;
                }
                win->fzf_open = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->tab_menu_open) {
                int mw = 216, mh = 6 * 30 + 10;
                int mx = win->tab_menu_x;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                if (mx < 8) mx = 8;
                int my = UP_TITLEBAR_H + 3;
                int tidx = win->tab_menu_idx;
                win->tab_menu_open = 0;
                win->tab_menu_hover = -1;
                if (x >= mx && x < mx + mw && y >= my + 5 && y < my + mh - 5 && tidx >= 0 && tidx < win->tab_count) {
                    int row = (y - (my + 5)) / 30;
                    if (row == 0) { up_win_begin_rename_tab(win, tidx); up_win_update_ime_spot(hwnd, win); }
                    else if (row == 1) { up_win_duplicate_tab(win, tidx, 100, 30); }
                    else if (row == 2) { up_win_close_tab_idx(win, tidx); if (win->tab_count == 0) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; } }
                    else if (row == 3 && win->tab_count > 1) { up_win_close_other_tabs(win, tidx); }
                    else if (row == 4 && tidx < win->tab_count - 1) { up_win_close_tabs_right(win, tidx); }
                    else if (row == 5 && tidx > 0) { up_win_close_tabs_left(win, tidx); }
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->tab_list_open) {
                int mw = 280, vis = 10, rh = 28;
                int mh = 38 + vis * rh + 8;
                int mx = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (win->win_w - mw - 16);
                if (mx < 8) mx = 8;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                int my = UP_TITLEBAR_H + 3;
                if (x >= mx && x < mx + mw && y >= my && y < my + mh) {
                    if (y >= my + 40 && y < my + 40 + vis * rh) {
                        int matches[UP_MAX_TABS], mc = 0;
                        for (int i = 0; i < win->tab_count && mc < UP_MAX_TABS; i++) {
                            if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) matches[mc++] = i;
                        }
                        int row = (y - (my + 40)) / rh;
                        int mi = win->tab_list_scroll + row;
                        if (mi >= 0 && mi < mc) {
                            up_win_activate_tab(win, matches[mi]);
                            up_win_layout_panes(win, win->win_w, win->win_h);
                        }
                        win->tab_list_open = 0;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                win->tab_list_open = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->rename_tab_idx >= 0) {
                int rz = up_win_hit_titlebar_zone(win, x, y);
                if (rz != 1000 + win->rename_tab_idx) {
                    up_win_commit_rename_tab(win);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    return 0;
                }
            }
            if (win->shell_menu_open) {
                int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
                int mx = win->shell_menu_x;
                if (mx + mw > win->win_w - 8) mx = win->win_w - mw - 8;
                if (mx < 8) mx = 8;
                int my = UP_TITLEBAR_H + 3;
                if (x >= mx && x < mx + mw && y >= my + hdr_h + 4 && y < my + mh) {
                    int idx = (y - (my + hdr_h + 4)) / 32;
                    if (idx >= 0 && idx < g_app.shell_count) {
                        g_app.default_shell = idx;
                        up_app_persist_prefs();
                    }
                }
                win->shell_menu_open = 0;
                win->shell_menu_hover = -1;
                up_win_invalidate_all();
                return 0;
            }
            if (win->lightbox_open) {
                win->lightbox_open = 0;
                win->lightbox_use_overlay = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            /* Click row inside cursor-anchored inline @ IntelliSense popup */
            UpPane* atp = up_win_active_pane(win);
            if (atp && atp->inline_at_active) {
                UpAtCompletion items[8];
                int n = up_at_build_completions(atp->inline_at_buf, items, 8);
                if (n > 0) {
                    UpTab* tcur = up_win_active_tab(win);
                    int phdr = (tcur && tcur->pane_count > 1 && !win->zoomed_pane_active) ? UP_PANE_HDR_H : 0;
                    int mw = 430; if (mw > win->win_w - 24) mw = win->win_w - 24;
                    int mh = n * 28 + 8;
                    int pcw = (atp->cell_w > 0) ? atp->cell_w : g_cell_w;
                    int pch = (atp->cell_h > 0) ? atp->cell_h : g_cell_h;
                    int bx = atp->rect_x + 10 + atp->vt.cur_col * pcw;
                    int by = atp->rect_y + phdr + 8 + (atp->vt.cur_row + 1) * pch + 4;
                    if (bx + mw > win->win_w - 12) bx = win->win_w - mw - 12;
                    if (bx < 10) bx = 10;
                    if (by + mh > win->win_h - 10) by = atp->rect_y + phdr + 8 + atp->vt.cur_row * pch - mh - 4;
                    if (x >= bx && x < bx + mw && y >= by + 4 && y < by + mh) {
                        int idx = (y - (by + 4)) / 28;
                        if (idx >= 0 && idx < n) {
                            if (strcmp(items[idx].cmd, "@ ") == 0) {
                                snprintf(atp->inline_at_buf, sizeof(atp->inline_at_buf), "@ ");
                                atp->inline_at_len = 2;
                                atp->inline_at_sel = 0;
                            } else {
                                atp->inline_at_active = 0;
                                atp->inline_at_len = 0;
                                atp->inline_at_buf[0] = '\0';
                                up_handle_at_command(items[idx].cmd, atp->vt.cols, atp->vt.rows);
                                up_win_sync_dwm(hwnd);
                            }
                            up_win_invalidate_all();
                            return 0;
                        }
                    }
                }
                atp->inline_at_active = 0;
                atp->inline_at_len = 0;
                atp->inline_at_buf[0] = '\0';
                InvalidateRect(hwnd, NULL, FALSE);
            }
            int z = up_win_hit_titlebar_zone(win, x, y);
            if ((z >= 1 && z <= 9) || (z >= 2000 && z < 2000 + win->tab_count)) {
                win->pressed_zone = z;
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (z >= 1000 && z < 1000 + win->tab_count) {
                int tidx = z - 1000;
                win->pressed_zone = z;
                up_drag_begin_tab(widx, tidx, x, y);
                up_win_activate_tab(win, tidx);
                up_win_layout_panes(win, win->win_w, win->win_h);
                SetCapture(hwnd);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->settings_open && x >= win->win_w - UP_DRAWER_W && y >= UP_TITLEBAR_H) {
                int db = up_win_hit_drawer_btn(win, x, y);
                if (db > 0) {
                    win->pressed_drawer_btn = db;
                    SetCapture(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    up_win_handle_drawer_click(hwnd, win, x, y);
                }
                return 0;
            }
            /* Split-pane header drag/close, Ctrl+Click URL/path, click inline image -> lightbox, or drag selection */
            UpTab* tab = up_win_active_tab(win);
            if (tab) {
                int is_multi = (tab->pane_count > 1 && !win->zoomed_pane_active);
                int hdr_h = is_multi ? UP_PANE_HDR_H : 0;
                for (int i = 0; i < tab->pane_count; i++) {
                    UpPane* p = tab->panes[i];
                    if (p && p->rect_w > 0 && x >= p->rect_x && x < p->rect_x + p->rect_w && y >= p->rect_y && y < p->rect_y + p->rect_h) {
                        tab->active_pane_idx = i;
                        /* 0. Split-pane 20px top drag handle or close button */
                        if (is_multi && y < p->rect_y + hdr_h) {
                            if (x >= p->rect_x + p->rect_w - 24) {
                                if (up_win_close_pane_idx(win, win->active_tab, i) == 0) PostMessageW(hwnd, WM_CLOSE, 0, 0);
                                InvalidateRect(hwnd, NULL, FALSE);
                                return 0;
                            }
                            up_drag_begin_pane(widx, win->active_tab, i, x, y);
                            SetCapture(hwnd);
                            InvalidateRect(hwnd, NULL, FALSE);
                            return 0;
                        }

                        int pad_x = p->rect_x + 10, pad_y = p->rect_y + hdr_h + 8;
                        int pcw = (p->cell_w > 0) ? p->cell_w : (g_cell_w > 0 ? g_cell_w : 8);
                        int pch = (p->cell_h > 0) ? p->cell_h : (g_cell_h > 0 ? g_cell_h : 16);
                        int cell_c = (x - pad_x) / pcw;
                        int cell_r = (y - pad_y) / pch;

                        /* 1. Local image path link on mixed text line: normal click OR Ctrl+click opens Image Overlay Lightbox */
                        {
                            char url[512] = {0}, resolved[512] = {0};
                            int found = 0, is_img_link = 0;
                            EnterCriticalSection(&p->lock);
                            found = up_detect_link_at_cell(&p->vt, cell_r, cell_c, NULL, NULL, url, sizeof(url));
                            if (found && up_resolve_local_image_path(url, resolved, sizeof(resolved))) {
                                if (up_classify_row_image_paths(&p->vt, cell_r, NULL, NULL, 0, NULL) == UP_IMG_LINE_LINK) {
                                    is_img_link = 1;
                                }
                            }
                            LeaveCriticalSection(&p->lock);
                            if (is_img_link) {
                                up_win_open_overlay_image(win, resolved);
                                InvalidateRect(hwnd, NULL, FALSE);
                                return 0;
                            }
                            if (found && (GetKeyState(VK_CONTROL) & 0x8000) != 0) {
                                up_open_link_or_path(url, 0);
                                InvalidateRect(hwnd, NULL, FALSE);
                                return 0;
                            }
                        }

                        /* 2. Click any cursor-anchored inline rounded image -> zoomable Lightbox */
                        for (int mi = p->img_count - 1; mi >= 0; mi--) {
                            UpInlineImage* im = &p->imgs[mi];
                            if (!im->active) continue;
                            int ix = pad_x + im->anchor_col * pcw;
                            int iy = pad_y + im->anchor_row * pch - 4;
                            if (x >= ix && x < ix + UP_INLINE_THUMB_W && y >= iy && y < iy + UP_INLINE_THUMB_H) {
                                p->lightbox_img_idx = mi;
                                win->lightbox_use_overlay = 0;
                                win->lightbox_open = 1;
                                win->lightbox_zoom = 100;
                                InvalidateRect(hwnd, NULL, FALSE);
                                return 0;
                            }
                        }

                        /* 3. Start mouse drag text + multi-image selection */
                        if (cell_r < 0) cell_r = 0; if (cell_r >= p->vt.rows) cell_r = p->vt.rows - 1;
                        if (cell_c < 0) cell_c = 0; if (cell_c >= p->vt.cols) cell_c = p->vt.cols - 1;
                        p->sel_r0 = p->sel_r1 = cell_r;
                        p->sel_c0 = p->sel_c1 = cell_c;
                        p->sel_active = 0;
                        p->sel_dragging = 1;
                        SetCapture(hwnd);
                        InvalidateRect(hwnd, NULL, FALSE);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_RBUTTONDOWN: {
            if (!win) return 0;
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            int z = up_win_hit_titlebar_zone(win, x, y);
            if (z == 2 || z == 1) {
                win->tab_menu_open = 0;
                win->tab_list_open = 0;
                up_win_open_shell_popup(hwnd, win, win->shell_btn_x);
                return 0;
            }
            if ((z >= 1000 && z < 1000 + win->tab_count) || (z >= 2000 && z < 2000 + win->tab_count)) {
                int tidx = (z >= 2000) ? (z - 2000) : (z - 1000);
                win->shell_menu_open = 0;
                win->tab_list_open = 0;
                win->tab_menu_open = 1;
                win->tab_menu_idx = tidx;
                win->tab_menu_x = x;
                win->tab_menu_hover = -1;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            /* Right-click inside terminal pane: copy selection if active, otherwise paste */
            if (y >= UP_TITLEBAR_H) {
                UpPane* p = up_win_active_pane(win);
                if (p && p->sel_active) up_win_copy_selection(hwnd);
                else up_win_paste_clipboard(hwnd);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (!win) return 0;
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            ScreenToClient(hwnd, &pt);
            if (win->tab_list_open) {
                win->tab_list_scroll += (delta > 0 ? -2 : 2);
                if (win->tab_list_scroll < 0) win->tab_list_scroll = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (pt.y >= 0 && pt.y < UP_TITLEBAR_H && win->tab_overflow) {
                up_win_scroll_tabs(win, delta > 0 ? -130 : 130);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->settings_open && win->theme_dd_open && g_app.theme_count > 9) {
                win->theme_dd_scroll += (delta > 0 ? -2 : 2);
                if (win->theme_dd_scroll < 0) win->theme_dd_scroll = 0;
                if (win->theme_dd_scroll > g_app.theme_count - 9) win->theme_dd_scroll = g_app.theme_count - 9;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->lightbox_open) {
                win->lightbox_zoom += (delta > 0 ? 25 : -25);
                if (win->lightbox_zoom < 25) win->lightbox_zoom = 25;
                if (win->lightbox_zoom > 400) win->lightbox_zoom = 400;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            UpPane* p = up_win_active_pane(win);
            if (p) {
                EnterCriticalSection(&p->lock);
                p->vt.scroll_offset += (delta > 0 ? 3 : -3);
                if (p->vt.scroll_offset < 0) p->vt.scroll_offset = 0;
                if (p->vt.scroll_offset > p->vt.sb_count) p->vt.scroll_offset = p->vt.sb_count;
                LeaveCriticalSection(&p->lock);
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_ACTIVATE:
            if (win) {
                int active_now = (LOWORD(wParam) != WA_INACTIVE) ? 1 : 0;
                win->is_focused = active_now;
                if (!active_now && g_app.alt_hints_visible) {
                    g_app.alt_hints_visible = 0;
                    up_win_invalidate_all();
                } else {
                    InvalidateRect(hwnd, NULL, FALSE);
                }
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);

        case WM_SETFOCUS:
            if (win) {
                win->is_focused = 1;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_KILLFOCUS:
            if (win) {
                win->is_focused = 0;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            if (g_app.alt_hints_visible) {
                g_app.alt_hints_visible = 0;
                up_win_invalidate_all();
            }
            return 0;

        case WM_SYSKEYUP:
        case WM_KEYUP: {
            if (wParam == VK_MENU || (g_app.alt_hints_visible && (GetKeyState(VK_MENU) & 0x8000) == 0)) {
                g_app.alt_hints_visible = 0;
                up_win_invalidate_all();
                if (msg == WM_SYSKEYUP && wParam == VK_MENU) return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_SYSKEYDOWN: {
            if (!win) return DefWindowProcW(hwnd, msg, wParam, lParam);
            int alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if ((wParam == VK_MENU || alt) && !g_app.alt_hints_visible) {
                g_app.alt_hints_visible = 1;
                up_win_invalidate_all();
            }
            if (wParam == VK_MENU) return 0;
            /* Preserve native Windows Alt+F4 (close) and Alt+Space (window menu) */
            if (wParam == VK_F4 || wParam == VK_SPACE) {
                return DefWindowProcW(hwnd, msg, wParam, lParam);
            }
            if (alt && !ctrl && !shift && wParam >= '1' && wParam <= '9') {
                int idx = (int)(wParam - '1');
                if (idx >= 0 && idx < win->tab_count) {
                    up_win_activate_tab(win, idx);
                    up_win_layout_panes(win, win->win_w, win->win_h);
                    up_mem_record("keybind", "tab:switch");
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                win->swallow_next_syschar = 1;
                return 0;
            }
            if (alt && !ctrl && !shift && (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_UP || wParam == VK_DOWN)) {
                UpTab* tab = up_win_active_tab(win);
                if (tab && tab->pane_count > 1) {
                    int dx = (wParam == VK_LEFT) ? -1 : ((wParam == VK_RIGHT) ? 1 : 0);
                    int dy = (wParam == VK_UP) ? -1 : ((wParam == VK_DOWN) ? 1 : 0);
                    up_tab_focus_direction(tab, dx, dy);
                    up_mem_record("keybind", "pane:focus");
                    InvalidateRect(hwnd, NULL, FALSE);
                } else {
                    /* Single pane: forward standard xterm Alt+Arrow escape sequences to PTY */
                    UpPane* p = up_win_active_pane(win);
                    if (p && p->sid > 0) {
                        const char* seq = (wParam == VK_UP) ? "\x1b[1;3A"
                                        : (wParam == VK_DOWN) ? "\x1b[1;3B"
                                        : (wParam == VK_RIGHT) ? "\x1b[1;3C" : "\x1b[1;3D";
                        upkit_pty_write(p->sid, seq);
                    }
                }
                win->swallow_next_syschar = 1;
                return 0;
            }
            if (alt && !ctrl && !shift && wParam == 'C') {
                if (win->search_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.search_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else if (win->fzf_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.fzf_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else {
                    up_win_copy_selection(hwnd);
                }
                win->swallow_next_syschar = 1;
                return 0;
            }
            if (alt && !ctrl && !shift && wParam == 'V') {
                if (win->search_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.search_input, clip);
                        up_search_recompute(up_win_active_pane(win));
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else if (win->fzf_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.fzf_input, clip);
                        up_fzf_recompute();
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else {
                    up_win_paste_clipboard(hwnd);
                }
                win->swallow_next_syschar = 1;
                return 0;
            }
            if (alt && !ctrl && shift && wParam == 'V') {
                win->clip_open = !win->clip_open;
                win->clip_sel = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                win->swallow_next_syschar = 1;
                return 0;
            }
            /* Forward non-printable Alt+key combos directly to PTY (e.g., Alt+Enter, Alt+Backspace, Alt+Delete) */
            if (alt && !ctrl) {
                UpPane* p = up_win_active_pane(win);
                int modal = (win->rename_tab_idx >= 0 || win->tab_list_open || win->search_open || win->fzf_open ||
                             win->clip_open || g_app.agent_consent_open || g_app.agent_config_open);
                if (!modal && p && p->sid > 0) {
                    if (wParam == VK_RETURN) { upkit_pty_write(p->sid, "\x1b\r"); win->swallow_next_syschar = 1; return 0; }
                    if (wParam == VK_BACK)   { upkit_pty_write(p->sid, "\x1b\x7f"); win->swallow_next_syschar = 1; return 0; }
                    if (wParam == VK_DELETE) { upkit_pty_write(p->sid, "\x1b[3;3~"); win->swallow_next_syschar = 1; return 0; }
                    if (wParam == VK_HOME)   { upkit_pty_write(p->sid, "\x1b[1;3H"); win->swallow_next_syschar = 1; return 0; }
                    if (wParam == VK_END)    { upkit_pty_write(p->sid, "\x1b[1;3F"); win->swallow_next_syschar = 1; return 0; }
                }
                /* Return 0 so Windows does not activate system menu; WM_SYSCHAR will forward ESC + char (e.g. Alt+m -> \x1bm) */
                win->swallow_next_syschar = 0;
                return 0;
            }
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }

        case WM_SYSCHAR: {
            if (win && win->swallow_next_syschar) {
                win->swallow_next_syschar = 0;
                return 0;
            }
            /* Forward Alt+<printable> (e.g. Alt+m for agy, Alt+b/f/d for readline/zsh) as ESC + UTF-8 char */
            if (win && (lParam & (1 << 29)) != 0 && wParam >= 0x20) {
                int modal = (win->rename_tab_idx >= 0 || win->tab_list_open || win->search_open || win->fzf_open ||
                             win->clip_open || g_app.agent_consent_open || g_app.agent_config_open);
                UpPane* p = up_win_active_pane(win);
                if (!modal && p && p->sid > 0 && !p->inline_at_active) {
                    char seq[8];
                    seq[0] = 0x1B;
                    int n = up_utf8_encode((uint32_t)wParam, seq + 1);
                    seq[1 + n] = '\0';
                    up_cursor_touch_activity();
                    upkit_pty_write(p->sid, seq);
                }
            }
            return 0;
        }

        case WM_KEYDOWN: {
            if (!win) return 0;
            int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            int alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
            UpPane* curp = up_win_active_pane(win);
            if (wParam == VK_ESCAPE) {
                if (g_app.drag.pending) { ReleaseCapture(); up_drag_cancel(); up_win_invalidate_all(); return 0; }
                if (g_app.agent_consent_open) { g_app.agent_consent_open = 0; g_app.pending_question[0] = '\0'; if (curp) curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (g_app.agent_config_open) { g_app.agent_config_open = 0; if (curp) curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (curp && curp->inline_at_active) { curp->inline_at_active = 0; curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (g_app.agent_hud_open) { g_app.agent_hud_open = 0; g_app.agent_cancel_req = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->theme_dd_open) { win->theme_dd_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->clip_open) { win->clip_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->fzf_open) { win->fzf_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->search_open) { win->search_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->tab_menu_open) { win->tab_menu_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->tab_list_open) { win->tab_list_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->rename_tab_idx >= 0) { up_win_cancel_rename_tab(win); if (curp) curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->shell_menu_open) { win->shell_menu_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->lightbox_open) { win->lightbox_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (win->settings_open) { win->settings_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            }
            /* Keyboard controls for Interactive Local LLM Agent Consent Modal */
            if (g_app.agent_consent_open) {
                if (wParam == VK_UP) { g_app.agent_model_sel = (g_app.agent_model_sel - 1 + UP_AGENT_MODEL_COUNT) % UP_AGENT_MODEL_COUNT; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wParam == VK_DOWN) { g_app.agent_model_sel = (g_app.agent_model_sel + 1) % UP_AGENT_MODEL_COUNT; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wParam == VK_SPACE) { g_app.agent_terms_accepted = !g_app.agent_terms_accepted; if (curp) curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (wParam == VK_RETURN) {
                    if (curp) curp->swallow_next_cr = 1;
                    if (g_app.agent_terms_accepted) { up_agent_activate_selected(1); up_win_invalidate_all(); }
                    return 0;
                }
                return 0;
            }
            if (g_app.agent_config_open) {
                if (wParam == VK_RETURN) { g_app.agent_config_open = 0; if (curp) curp->swallow_next_cr = 1; InvalidateRect(hwnd, NULL, FALSE); }
                return 0;
            }
            /* Inline Tab Rename keyboard handling (Enter commits, arrows/select/paste work cleanly) */
            if (win->rename_tab_idx >= 0) {
                int chg = 0;
                if (wParam == VK_RETURN) {
                    if (curp) curp->swallow_next_cr = 1;
                    up_win_commit_rename_tab(win);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (up_win_handle_ti_key(hwnd, &win->rename_input, wParam, ctrl, shift, alt, &chg)) {
                    up_win_update_ime_spot(hwnd, win);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                return 0;
            }
            /* Overflow Tab List filter keyboard handling */
            if (win->tab_list_open) {
                int chg = 0;
                if (wParam == VK_RETURN) {
                    if (curp) curp->swallow_next_cr = 1;
                    for (int i = 0; i < win->tab_count; i++) {
                        if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) {
                            up_win_activate_tab(win, i);
                            up_win_layout_panes(win, win->win_w, win->win_h);
                            break;
                        }
                    }
                    win->tab_list_open = 0;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (up_win_handle_ti_key(hwnd, &win->tab_list_filter, wParam, ctrl, shift, alt, &chg)) {
                    if (chg) win->tab_list_scroll = 0;
                    up_win_update_ime_spot(hwnd, win);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                return 0;
            }
            if (wParam == VK_F2 && !ctrl && !alt && !shift) {
                up_win_begin_rename_tab(win, win->active_tab);
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (alt && !shift && wParam >= '1' && wParam <= '9') {
                int idx = (int)(wParam - '1');
                if (idx >= 0 && idx < win->tab_count) { up_win_activate_tab(win, idx); up_win_layout_panes(win, win->win_w, win->win_h); InvalidateRect(hwnd, NULL, FALSE); }
                return 0;
            }
            if (alt && !shift && wParam == 'C') {
                if (win->search_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.search_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else if (win->fzf_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.fzf_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else {
                    up_win_copy_selection(hwnd);
                }
                return 0;
            }
            if (alt && !shift && wParam == 'V') {
                if (win->search_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.search_input, clip);
                        up_search_recompute(up_win_active_pane(win));
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else if (win->fzf_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.fzf_input, clip);
                        up_fzf_recompute();
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else {
                    up_win_paste_clipboard(hwnd);
                }
                return 0;
            }
            if (alt && shift && wParam == 'V')  { win->clip_open = !win->clip_open; win->clip_sel = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == VK_INSERT) { up_win_copy_selection(hwnd); return 0; }
            if (shift && !ctrl && wParam == VK_INSERT) { up_win_paste_clipboard(hwnd); return 0; }
            if (ctrl && wParam == VK_TAB) {
                if (win->tab_count > 1) {
                    int nxt = (win->active_tab + (shift ? -1 : 1) + win->tab_count) % win->tab_count;
                    up_win_activate_tab(win, nxt);
                    up_win_layout_panes(win, win->win_w, win->win_h);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (ctrl && shift && wParam == VK_RETURN) {
                UpTab* tab = up_win_active_tab(win);
                if (tab && tab->pane_count > 1) {
                    win->zoomed_pane_active = !win->zoomed_pane_active;
                    up_win_layout_panes(win, win->win_w, win->win_h);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (ctrl && (wParam == VK_OEM_PLUS || wParam == VK_ADD)) {
                if (curp) {
                    int cfs = curp->font_size >= 10 ? curp->font_size : g_app.font_size;
                    if (cfs < 28) {
                        curp->font_size = cfs + 1;
                        up_win_layout_panes(win, win->win_w, win->win_h);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }
            if (ctrl && (wParam == VK_OEM_MINUS || wParam == VK_SUBTRACT)) {
                if (curp) {
                    int cfs = curp->font_size >= 10 ? curp->font_size : g_app.font_size;
                    if (cfs > 10) {
                        curp->font_size = cfs - 1;
                        up_win_layout_panes(win, win->win_w, win->win_h);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }
            if (ctrl && !shift && wParam == '0') {
                if (curp) {
                    curp->font_size = 13;
                    up_win_layout_panes(win, win->win_w, win->win_h);
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (ctrl && !shift && wParam == 'L') {
                if (curp && curp->sid > 0) upkit_pty_write(curp->sid, "\x0c");
                return 0;
            }
            if (ctrl && !shift && wParam == 'F') {
                win->search_open = !win->search_open;
                win->fzf_open = 0;
                if (win->search_open) {
                    up_ti_select_all(&g_app.search_input);
                    up_search_recompute(curp);
                    up_win_update_ime_spot(hwnd, win);
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && shift && wParam == 'F') {
                win->fzf_open = !win->fzf_open;
                win->search_open = 0;
                up_ti_clear(&g_app.fzf_input);
                g_app.fzf_sel = 0;
                if (win->fzf_open) {
                    up_fzf_recompute();
                    up_win_update_ime_spot(hwnd, win);
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && !shift && wParam == 'T') { up_mem_record("keybind", "tab:new"); up_win_create_tab(win, g_app.default_shell, 100, 30); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == 'W') { up_mem_record("keybind", "pane:close"); win->zoomed_pane_active = 0; if (up_win_close_active_pane(win) == 0) PostMessageW(hwnd, WM_CLOSE, 0, 0); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == 'D') { up_mem_record("keybind", "pane:splitRight"); win->zoomed_pane_active = 0; up_win_split_active_tab(win, 0, 60, 30); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && shift && wParam == 'D')  { up_mem_record("keybind", "pane:splitDown"); win->zoomed_pane_active = 0; up_win_split_active_tab(win, 1, 100, 15); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && wParam == VK_OEM_COMMA)  { win->settings_open = !win->settings_open; win->theme_dd_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && shift && wParam == 'L')  { up_toggle_theme_mode(); up_win_sync_dwm(hwnd); up_win_invalidate_all(); return 0; }
            if (ctrl && !shift && wParam == 'K') {
                if (curp) {
                    curp->inline_at_active = !curp->inline_at_active;
                    if (curp->inline_at_active) { snprintf(curp->inline_at_buf, sizeof(curp->inline_at_buf), "@"); curp->inline_at_len = 1; curp->inline_at_sel = 0; }
                    else { curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; }
                    InvalidateRect(hwnd, NULL, FALSE);
                }
                return 0;
            }
            if (ctrl && shift && wParam == 'C') {
                if (win->search_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.search_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else if (win->fzf_open) {
                    char sel[256];
                    if (up_ti_copy_sel(&g_app.fzf_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else if (win->rename_tab_idx >= 0) {
                    char sel[256];
                    if (up_ti_copy_sel(&win->rename_input, sel, sizeof(sel)) > 0) up_win_copy_utf8_to_clipboard(hwnd, sel);
                } else {
                    up_win_copy_selection(hwnd);
                }
                win->swallow_next_ctrl_char = 3; /* Guarantee paired WM_CHAR(0x03) NEVER sends SIGINT */
                return 0;
            }
            if (ctrl && (shift || (!win->search_open && !win->fzf_open && win->rename_tab_idx < 0)) && wParam == 'V') {
                if (win->search_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.search_input, clip);
                        up_search_recompute(up_win_active_pane(win));
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else if (win->fzf_open) {
                    char clip[256];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&g_app.fzf_input, clip);
                        up_fzf_recompute();
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else if (win->rename_tab_idx >= 0) {
                    char clip[128];
                    if (up_win_read_clipboard_utf8(hwnd, clip, sizeof(clip)) > 0) {
                        for (int i = 0; clip[i]; i++) if (clip[i] == '\r' || clip[i] == '\n') clip[i] = ' ';
                        up_ti_insert_utf8(&win->rename_input, clip);
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                } else {
                    up_win_paste_clipboard(hwnd);
                }
                win->swallow_next_ctrl_char = 22;
                return 0;
            }
            up_cursor_touch_activity();

            /* Inline @ cursor IntelliSense navigation & acceptance (directly on command line!) */
            if (curp && curp->inline_at_active) {
                UpAtCompletion items[8];
                int n = up_at_build_completions(curp->inline_at_buf, items, 8);
                if (wParam == VK_UP) {
                    if (n > 0) curp->inline_at_sel = (curp->inline_at_sel - 1 + n) % n;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == VK_DOWN) {
                    if (n > 0) curp->inline_at_sel = (curp->inline_at_sel + 1) % n;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == VK_TAB || wParam == VK_RIGHT) {
                    if (n > 0) {
                        int sel = (curp->inline_at_sel >= 0 && curp->inline_at_sel < n) ? curp->inline_at_sel : 0;
                        snprintf(curp->inline_at_buf, sizeof(curp->inline_at_buf), "%s", items[sel].cmd);
                        curp->inline_at_len = (int)strlen(curp->inline_at_buf);
                        curp->inline_at_sel = 0;
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == VK_BACK) {
                    if (curp->inline_at_len > 0) curp->inline_at_buf[--curp->inline_at_len] = '\0';
                    if (curp->inline_at_len <= 0) curp->inline_at_active = 0;
                    curp->inline_at_sel = 0;
                    curp->swallow_next_cr = 1;
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == VK_RETURN) {
                    char cmd[256];
                    snprintf(cmd, sizeof(cmd), "%s", curp->inline_at_buf);
                    curp->inline_at_active = 0;
                    curp->inline_at_len = 0;
                    curp->inline_at_buf[0] = '\0';
                    /* Swallow the paired WM_CHAR('\r') from TranslateMessage so underlying shell NEVER advances a line! */
                    curp->swallow_next_cr = 1;
                    up_handle_at_command(cmd, curp->vt.cols, curp->vt.rows);
                    up_win_sync_dwm(hwnd);
                    up_win_invalidate_all();
                    return 0;
                }
                return 0;
            }

            /* Modal overlay navigation: Clipboard History (Alt+Shift+V), fzf (Ctrl+Shift+F), Search (Ctrl+F) */
            if (win->clip_open) {
                if (wParam == VK_UP && win->clip_sel > 0) win->clip_sel--;
                else if (wParam == VK_DOWN && win->clip_sel + 1 < g_app.clip_count) win->clip_sel++;
                else if (wParam == VK_RETURN) {
                    if (curp && g_app.clip_count > 0) {
                        EnterCriticalSection(&curp->lock);
                        up_clip_paste_entry(curp, win->clip_sel);
                        LeaveCriticalSection(&curp->lock);
                    }
                    win->clip_open = 0;
                }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->fzf_open) {
                int chg = 0;
                if (wParam == VK_UP && g_app.fzf_sel > 0) g_app.fzf_sel--;
                else if (wParam == VK_DOWN && g_app.fzf_sel + 1 < g_app.fzf_match_count) g_app.fzf_sel++;
                else if (wParam == VK_RETURN) {
                    if (curp) curp->swallow_next_cr = 1;
                    if (curp && g_app.fzf_match_count > 0 && curp->sid > 0) {
                        const char* cmd = g_app.cmd_history[g_app.fzf_indices[g_app.fzf_sel]];
                        up_pane_insert_history_cmd(curp, cmd);
                    }
                    win->fzf_open = 0;
                } else if (up_win_handle_ti_key(hwnd, &g_app.fzf_input, wParam, ctrl, shift, alt, &chg)) {
                    if (chg) up_fzf_recompute();
                }
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (win->search_open) {
                int chg = 0;
                if (wParam == VK_RETURN && g_app.search_hit_count > 0) {
                    g_app.search_active_idx = shift
                        ? (g_app.search_active_idx - 1 + g_app.search_hit_count) % g_app.search_hit_count
                        : (g_app.search_active_idx + 1) % g_app.search_hit_count;
                } else if (up_win_handle_ti_key(hwnd, &g_app.search_input, wParam, ctrl, shift, alt, &chg)) {
                    if (chg) up_search_recompute(curp);
                }
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            /* Direct zero-overhead VT100 control keys, Shift+Arrow selection, WYSIWYG image delete, & Auto-Suggest accept */
            UpPane* p = curp;
            if (!p || p->sid <= 0) return 0;

            /* Shift+Arrow extends text + multi-image selection */
            if (shift && !ctrl && (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_UP || wParam == VK_DOWN)) {
                int dr = (wParam == VK_UP) ? -1 : ((wParam == VK_DOWN) ? 1 : 0);
                int dc = (wParam == VK_LEFT) ? -1 : ((wParam == VK_RIGHT) ? 1 : 0);
                up_sel_extend_shift_arrow(p, dr, dc);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }

            /* WYSIWYG Delete / Backspace removes inline image right next to cursor */
            if (wParam == VK_DELETE) {
                EnterCriticalSection(&p->lock);
                int removed = up_pane_remove_image_at_cursor(p, 1);
                LeaveCriticalSection(&p->lock);
                if (removed) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
            }

            /* Right-Arrow or End accepts active ghost Auto-Suggestion */
            if ((wParam == VK_RIGHT || wParam == VK_END) && !shift && !ctrl) {
                const char* ghost = up_pane_autosuggest(p);
                if (ghost && ghost[0]) {
                    upkit_pty_write(p->sid, ghost);
                    size_t gl = strlen(ghost);
                    if (p->cur_input_len + (int)gl < (int)sizeof(p->cur_input) - 1) {
                        memcpy(p->cur_input + p->cur_input_len, ghost, gl);
                        p->cur_input_len += (int)gl;
                        p->cur_input[p->cur_input_len] = '\0';
                    }
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
            }

            const char* seq = NULL;
            switch (wParam) {
                case VK_UP:     seq = "\x1b[A"; break;
                case VK_DOWN:   seq = "\x1b[B"; break;
                case VK_RIGHT:  seq = "\x1b[C"; break;
                case VK_LEFT:   seq = "\x1b[D"; break;
                case VK_HOME:   seq = "\x1b[H"; break;
                case VK_END:    seq = "\x1b[F"; break;
                case VK_DELETE: seq = "\x1b[3~"; break;
                case VK_PRIOR:  seq = "\x1b[5~"; break;
                case VK_NEXT:   seq = "\x1b[6~"; break;
                default: break;
            }
            if (seq) {
                p->sel_active = 0;
                upkit_pty_write(p->sid, seq);
                return 0;
            }
            return 0;
        }

        case WM_CHAR: {
            if (!win) return 0;
            wchar_t wc = (wchar_t)wParam;
            /* Combine UTF-16 surrogate pairs cleanly into 4-byte UTF-8 */
            if (wc >= 0xD800 && wc <= 0xDBFF) {
                g_win_high_surrogate = wc;
                return 0;
            }
            char utf8[12] = {0};
            int n = 0;
            if (wc >= 0xDC00 && wc <= 0xDFFF && g_win_high_surrogate != 0) {
                wchar_t pair[2] = { g_win_high_surrogate, wc };
                g_win_high_surrogate = 0;
                n = WideCharToMultiByte(CP_UTF8, 0, pair, 2, utf8, sizeof(utf8) - 1, NULL, NULL);
            } else {
                g_win_high_surrogate = 0;
                n = WideCharToMultiByte(CP_UTF8, 0, &wc, 1, utf8, sizeof(utf8) - 1, NULL, NULL);
            }
            if (n <= 0) return 0;
            utf8[n] = '\0';

            if (win->rename_tab_idx >= 0) {
                if (wc >= 32) up_win_commit_utf8(hwnd, win, utf8);
                return 0;
            }
            if (win->tab_list_open) {
                if (wc >= 32) up_win_commit_utf8(hwnd, win, utf8);
                return 0;
            }
            if (win->clip_open) return 0;
            if (win->fzf_open) {
                if (wc >= 32) up_win_commit_utf8(hwnd, win, utf8);
                return 0;
            }
            if (win->search_open) {
                if (wc >= 32) up_win_commit_utf8(hwnd, win, utf8);
                return 0;
            }
            /* Skip shortcut control chars already handled in WM_KEYDOWN */
            if (g_app.agent_consent_open || g_app.agent_config_open) return 0;
            if (win->swallow_next_ctrl_char && wc == (wchar_t)win->swallow_next_ctrl_char) {
                win->swallow_next_ctrl_char = 0;
                return 0;
            }
            if (wc == 3 && (GetKeyState(VK_SHIFT) & 0x8000)) return 0;
            if (wc == 20 || wc == 23 || wc == 4 || wc == 11 || wc == 12 || wc == 22 || wc == 6) return 0;
            UpPane* p = up_win_active_pane(win);
            if (!p || p->sid <= 0) return 0;
            /* Swallow paired WM_CHAR after @ Enter / Backspace / Esc so underlying shell line is untouched */
            if (p->swallow_next_cr) {
                p->swallow_next_cr = 0;
                if (wc == L'\r' || wc == L'\n' || wc == 8 || wc == 27 || wc == L' ') return 0;
            }
            /* Inline @ command directly at cursor when first non-whitespace char is '@' */
            if (p->inline_at_active) {
                if (wc >= 32) up_win_commit_utf8(hwnd, win, utf8);
                return 0;
            }
            if (wc == L'@' && up_is_whitespace_only(p->cur_input, p->cur_input_len)) {
                p->inline_at_active = 1;
                snprintf(p->inline_at_buf, sizeof(p->inline_at_buf), "@");
                p->inline_at_len = 1;
                p->inline_at_sel = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            p->sel_active = 0;
            if (wc == 8) {
                /* WYSIWYG Backspace removes inline image right before cursor first */
                EnterCriticalSection(&p->lock);
                int removed = up_pane_remove_image_at_cursor(p, 0);
                LeaveCriticalSection(&p->lock);
                if (removed) { InvalidateRect(hwnd, NULL, FALSE); return 0; }
                up_cursor_touch_activity();
                up_pane_track_char_input(p, "\x7f");
                upkit_pty_write(p->sid, "\x7f");
                up_win_update_ime_spot(hwnd, win);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            up_win_commit_utf8(hwnd, win, utf8);
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, UP_TIMER_AURA);
            if (win) up_win_destroy_tabs(win);
            if (up_open_window_count() == 0) {
                up_app_shutdown_all();
                if (g_win_icon) { DestroyIcon(g_win_icon); g_win_icon = NULL; }
                if (g_font_ui) { DeleteObject(g_font_ui); g_font_ui = NULL; }
                if (g_font_ui_sm) { DeleteObject(g_font_ui_sm); g_font_ui_sm = NULL; }
                up_win_free_font_cache();
                if (!g_win_capture_mode) PostQuitMessage(0);
            }
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void up_win_enable_dpi_and_hide_explorer_console(int hide_console) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    HMODULE u32 = GetModuleHandleA("user32.dll");
    if (u32) {
        typedef BOOL (WINAPI *fn_SetDpiCtx)(void*);
        fn_SetDpiCtx pDpi = (fn_SetDpiCtx)GetProcAddress(u32, "SetProcessDpiAwarenessContext");
        if (pDpi) pDpi((void*)(intptr_t)-4 /* DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 */);
    }
    if (hide_console) {
        DWORD pids[4];
        DWORD cnt = GetConsoleProcessList(pids, 4);
        if (cnt <= 1) {
            HWND cw = GetConsoleWindow();
            if (cw) ShowWindow(cw, SW_HIDE);
        }
    }
}

static int64_t upkit_win32_run(const char* title, int64_t width, int64_t height) {
    up_win_enable_dpi_and_hide_explorer_console(1);
    g_win_capture_mode = 0;
    g_win_class_name = L"UptermNonClientIslandWindow";
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = up_win_wndproc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wc.lpszClassName = g_win_class_name;
    RegisterClassExW(&wc);

    wchar_t wtitle[128];
    MultiByteToWideChar(CP_UTF8, 0, (title && title[0]) ? title : "upterm", -1, wtitle, 128);
    int w = (int)(width > 400 ? width : 1120);
    int h = (int)(height > 300 ? height : 720);

    int widx = up_win_alloc(w, h);
    if (widx < 0) return -1;
    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW, g_win_class_name, wtitle,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) return -1;
    g_app.windows[widx].os_win = hwnd;
    g_app.on_notify = up_win_notify;
    g_app.notify_userdata = NULL;
    g_app.on_spawn_window = up_win_spawn_host_window;
    g_app.on_close_window = up_win_close_host_window;
    g_app.on_decode_image_file = up_win_decode_image_file;

    up_win_create_tab(&g_app.windows[widx], g_app.default_shell, 110, 32);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}

/* Automated native Win32 NonClientIslandWindow + ConPTY direct I/O smoke test (zero HTTP) */
static int64_t upkit_win32_smoke_test(void) {
    up_win_enable_dpi_and_hide_explorer_console(0);
    int wsl_before = upkit_win_count_procs_by_name("wsl.exe");
    int err_dlg_before = upkit_win_count_error_dialogs();
    g_win_capture_mode = 1;
    g_win_class_name = L"UptermNonClientIslandSmoke";
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = up_win_wndproc;
    wc.hInstance = hInst;
    wc.lpszClassName = g_win_class_name;
    RegisterClassExW(&wc);

    int widx = up_win_alloc(1000, 640);
    if (widx < 0) return -1;
    UpWindow* win = &g_app.windows[widx];
    HWND hwnd = CreateWindowExW(
        0, g_win_class_name, L"upterm-smoke",
        WS_OVERLAPPEDWINDOW, 100, 100, 1000, 640,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) return -1;
    win->os_win = hwnd;
    g_app.on_notify = up_win_notify;
    g_app.notify_userdata = NULL;
    g_app.on_spawn_window = up_win_spawn_host_window;
    g_app.on_close_window = up_win_close_host_window;
    g_app.on_decode_image_file = up_win_decode_image_file;

    /* Create real tab + direct ConPTY */
    up_win_create_tab(win, g_app.default_shell, 100, 30);
    up_win_layout_panes(win, 1000, 640);

    /* Paint once so titlebar hit-test rects are populated */
    HDC hdc = GetDC(hwnd);
    if (hdc) {
        up_win_paint_titlebar(hdc, win, 1000);
        ReleaseDC(hwnd, hdc);
    }

    /* Verify Microsoft Terminal WM_NCHITTEST behavior: HTCAPTION on drag bar, HTCLIENT on controls */
    POINT drag_pt = { win->more_x - 30, 18 };
    ClientToScreen(hwnd, &drag_pt);
    LRESULT ht_drag = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(drag_pt.x, drag_pt.y));

    POINT plus_pt = { win->plus_x + 10, 18 };
    ClientToScreen(hwnd, &plus_pt);
    LRESULT ht_plus = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(plus_pt.x, plus_pt.y));

    POINT shell_pt = { win->shell_btn_x + 10, 18 };
    ClientToScreen(hwnd, &shell_pt);
    LRESULT ht_shell = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(shell_pt.x, shell_pt.y));

    POINT more_pt = { win->more_x + 10, 18 };
    ClientToScreen(hwnd, &more_pt);
    LRESULT ht_more = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(more_pt.x, more_pt.y));

    /* Verify direct in-process ConPTY write -> VT100 screen grid (zero HTTP!) */
    UpPane* p = up_win_active_pane(win);
    int echoed = 0;
    if (p && p->sid > 0) {
        upkit_pty_write(p->sid, "echo UPTERM_NATIVE_WIN32_OK\r\n");
        char snap[8192];
        for (int i = 0; i < 80; i++) {
            Sleep(50);
            EnterCriticalSection(&p->lock);
            up_vt_extract_text(&p->vt, snap, sizeof(snap));
            LeaveCriticalSection(&p->lock);
            if (strstr(snap, "UPTERM_NATIVE_WIN32_OK")) { echoed = 1; break; }
        }
    }

    int ok = (ht_drag == HTCAPTION && ht_plus == HTCLIENT && ht_shell == HTCLIENT && ht_more == HTCLIENT && echoed == 1);

    /* Regression test: VT100 DEC ?2004h/l (Bracketed Paste), CSI b (REP), procedural block/box/braille glyphs,
     * and Alt+m WM_SYSCHAR forwarding (must NOT swallow Alt+m; must swallow reserved Alt+C). */
    if (ok && p) {
        EnterCriticalSection(&p->lock);
        up_vt_feed(&p->vt, "\x1b[?2004h", 8);
        int bp_on = p->vt.bracketed_paste;
        up_vt_feed(&p->vt, "\x1b[?2004l", 8);
        int bp_off = p->vt.bracketed_paste;
        up_vt_feed(&p->vt, "\r\n\xE2\x94\x80\x1b[9b", 9); /* ─ repeated 10x via CSI 9 b */
        UpCell* rrow = up_vt_row(&p->vt, p->vt.cur_row);
        int rep_ok = (rrow != NULL);
        for (int ci = 0; ci < 10 && rep_ok; ci++) {
            if (rrow[ci].ch != 0x2500u) rep_ok = 0;
        }
        LeaveCriticalSection(&p->lock);

        UpCellRect gr[16];
        int g_ok = (up_decode_cell_glyph(0x2588u, gr, 16) == 1 && gr[0].x0 == 0 && gr[0].x1 == 1000 && gr[0].y1 == 1000 &&
                    up_decode_cell_glyph(0x2580u, gr, 16) == 1 && gr[0].y1 == 500 &&
                    up_decode_cell_glyph(0x2584u, gr, 16) == 1 && gr[0].y0 == 500 &&
                    up_decode_cell_glyph(0x259Bu, gr, 16) == 3 &&
                    up_decode_cell_glyph(0x259Fu, gr, 16) == 3 &&
                    up_decode_cell_glyph(0x256Du, gr, 16) == 2 &&
                    up_decode_cell_glyph(0x28FFu, gr, 16) == 8);

        /* Verify WM_SYSCHAR('m') with Alt-bit (bit 29) does NOT set swallow and executes cleanly */
        win->swallow_next_syschar = 0;
        SendMessageW(hwnd, WM_SYSCHAR, (WPARAM)L'm', (LPARAM)(1 << 29));
        /* Verify reserved Alt shortcut swallow flag & Ctrl+Shift+C SIGINT swallow guard reset cleanly */
        win->swallow_next_syschar = 1;
        SendMessageW(hwnd, WM_SYSCHAR, (WPARAM)L'c', (LPARAM)(1 << 29));
        win->swallow_next_ctrl_char = 3;
        SendMessageW(hwnd, WM_CHAR, (WPARAM)3, 0);
        int alt_ok = (win->swallow_next_syschar == 0 && win->swallow_next_ctrl_char == 0);

        /* Verify scrollback viewport stays pinned during live spinner animations and scrolling output */
        EnterCriticalSection(&p->lock);
        for (int li = 0; li < 40; li++) up_vt_feed(&p->vt, "scrollback_line\r\n", 17);
        p->vt.scroll_offset = 5;
        up_vt_feed(&p->vt, "\r\xE2\xA0\x8B Thinking...\x1b[K", 19);
        int pin_anim = (p->vt.scroll_offset == 5);
        up_vt_feed(&p->vt, "\r\nstream_a\r\nstream_b\r\n", 22);
        int pin_stream = (p->vt.scroll_offset >= 7);
        p->vt.scroll_offset = 0;
        LeaveCriticalSection(&p->lock);

        /* Verify smart local image path classification (pure single/multi -> inline; mixed text -> link + overlay) */
        char img_a[512], img_b[512], tmp_dir[320] = {0};
        GetTempPathA(sizeof(tmp_dir), tmp_dir);
        snprintf(img_a, sizeof(img_a), "%supkit_test_a.bmp", tmp_dir);
        snprintf(img_b, sizeof(img_b), "%supkit_test_b.bmp", tmp_dir);
        int img_ok = 0;
        if (up_write_test_bmp(img_a) && up_write_test_bmp(img_b)) {
            char line1[600], line2[1200], line3[700];
            snprintf(line1, sizeof(line1), "\x1b[2J\x1b[H%s\r\n", img_a);
            snprintf(line2, sizeof(line2), "%s, %s\r\n", img_a, img_b);
            snprintf(line3, sizeof(line3), "Saved screenshot to %s successfully\r\n", img_a);
            EnterCriticalSection(&p->lock);
            up_vt_feed(&p->vt, line1, strlen(line1));
            up_vt_feed(&p->vt, line2, strlen(line2));
            up_vt_feed(&p->vt, line3, strlen(line3));
            int c1 = 0, c2 = 0, c3 = 0;
            int k1 = up_classify_row_image_paths(&p->vt, 0, NULL, NULL, 4, &c1);
            int k2 = up_classify_row_image_paths(&p->vt, 1, NULL, NULL, 4, &c2);
            int k3 = up_classify_row_image_paths(&p->vt, 2, NULL, NULL, 4, &c3);
            up_scan_pane_inline_images(p);
            int auto_cnt = 0;
            for (int mi = 0; mi < p->img_count; mi++) if (p->imgs[mi].is_auto_path) auto_cnt++;
            LeaveCriticalSection(&p->lock);
            up_win_open_overlay_image(win, img_a);
            int ov_ok = (win->lightbox_open && win->lightbox_use_overlay && win->lightbox_overlay_img.width == 4);
            win->lightbox_open = 0; win->lightbox_use_overlay = 0;
            /* Verify Korean particle suffix (.bmp에서) on its own clean row (avoiding 100-col wrap) */
            char line_ko[700];
            snprintf(line_ko, sizeof(line_ko), "\x1b[2J\x1b[H\xEC\xA0\x80\xEC\x9E\xA5\xEB\x90\x9C \xED\x8C\x8C\xEC\x9D\xBC\xEC\x9D\x80 %s\xEC\x97\x90\xEC\x84\x9C \xED\x99\x95\xEC\x9D\xB8\r\n", img_a);
            EnterCriticalSection(&p->lock);
            up_vt_feed(&p->vt, line_ko, strlen(line_ko));
            int c5 = 0;
            int k5 = up_classify_row_image_paths(&p->vt, 0, NULL, NULL, 4, &c5);
            char det_url[512] = {0};
            int det_c0 = 0, det_c1 = 0;
            int det_ok = up_detect_link_at_cell(&p->vt, 0, 16, &det_c0, &det_c1, det_url, sizeof(det_url));
            LeaveCriticalSection(&p->lock);
            int ko_ok = (k5 == UP_IMG_LINE_LINK && c5 == 1 && det_ok && strcmp(det_url, img_a) == 0);

            /* Verify live WSL Linux paths (/tmp/upkit_wsl_test.bmp + comma-only multi-path) resolve via \\wsl.localhost & decode via GDI+ */
            int req_wsl = (GetEnvironmentVariableA("UPKIT_REQUIRE_WSL_IMG", NULL, 0) > 0);
            int wsl_img_ok = req_wsl ? 0 : 1;
            char wsl_res[512] = {0};
            if (up_resolve_local_image_path("/tmp/upkit_wsl_test.bmp", wsl_res, sizeof(wsl_res))) {
                const UpInlineImage* wim = up_load_local_image_cached(wsl_res);
                EnterCriticalSection(&p->lock);
                const char* wsl_comma = "\x1b[2J\x1b[H/tmp/upkit_wsl_test.bmp,/tmp/upkit_wsl_test.bmp\r\n";
                up_vt_feed(&p->vt, wsl_comma, strlen(wsl_comma));
                int wc = 0;
                int wk = up_classify_row_image_paths(&p->vt, 0, NULL, NULL, 4, &wc);
                LeaveCriticalSection(&p->lock);
                wsl_img_ok = (wim != NULL && wim->active && wim->width == 4 && wk == UP_IMG_LINE_INLINE && wc == 2);
            }

            if (!(k1 == UP_IMG_LINE_INLINE && c1 == 1)) ok = -11;
            else if (!(k2 == UP_IMG_LINE_INLINE && c2 == 2)) ok = -12;
            else if (!(k3 == UP_IMG_LINE_LINK && c3 == 1)) ok = -13;
            else if (!(auto_cnt == 3 && ov_ok)) ok = -14;
            else if (!ko_ok) ok = -15;
            else if (!wsl_img_ok) ok = -16;
            img_ok = (ok == 1);
            DeleteFileA(img_a); DeleteFileA(img_b);
        }

        /* Verify default shell & theme preference persistence across restarts */
        int pref_ok = 0;
        if (g_app.shell_count >= 2) {
            int saved_def = g_app.default_shell;
            int target_idx = g_app.shell_count - 1;
            char tmp_cfg[512];
            snprintf(tmp_cfg, sizeof(tmp_cfg), "%supkit_prefs_test\\config.json", tmp_dir);
            snprintf(g_app.config_path, sizeof(g_app.config_path), "%s", tmp_cfg);
            g_app.default_shell = target_idx;
            up_app_persist_prefs();
            FILE* cf = fopen(tmp_cfg, "rb");
            if (cf) {
                char cbuf[512] = {0};
                size_t rn = fread(cbuf, 1, sizeof(cbuf) - 1, cf);
                cbuf[rn] = '\0';
                fclose(cf);
                char expect_kv[160];
                snprintf(expect_kv, sizeof(expect_kv), "\"defaultShellId\":\"%s\"", g_app.shells[target_idx].id);
                if (strstr(cbuf, expect_kv) != NULL) pref_ok = 1;
            }
            g_app.config_path[0] = '\0';
            g_app.default_shell = saved_def;
            DeleteFileA(tmp_cfg);
        } else {
            pref_ok = 1;
        }

        if (ok == 1 && !(bp_on == 1 && bp_off == 0 && rep_ok && g_ok && alt_ok && pin_anim && pin_stream && img_ok && pref_ok)) ok = -17;
    }

    DestroyWindow(hwnd);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    UnregisterClassW(wc.lpszClassName, hInst);
    g_win_capture_mode = 0;
    if (ok != 1) return (ok < 0) ? ok : (echoed ? -2 : -3);

    /* Regression test: rapid ConPTY spawn + immediate close across the DllMain race window (0..120ms)
     * for both PowerShell and wsl.exe. Asserts zero 0xc0000142 exit codes, zero CSRSS error dialogs,
     * and zero leaked wsl.exe child processes. */
    int saw_dll_init_fail = 0;
    const int race_delays[4] = { 0, 15, 50, 120 };
    char home_dir[512];
    up_resolve_home_dir(home_dir, sizeof(home_dir));
    for (int d = 0; d < 4; d++) {
        int64_t ps_sid = upkit_pty_spawn("powershell.exe -NoLogo", home_dir);
        if (ps_sid > 0) {
            if (race_delays[d] > 0) Sleep((DWORD)race_delays[d]);
            if (upkit_pty_is_alive(ps_sid) == 0 && (uint32_t)upkit_pty_exit_code(ps_sid) == 0xC0000142u) {
                saw_dll_init_fail = 1;
            }
            if (upkit_pty_close(ps_sid) != 0) return -7;
        }
        int64_t wsl_sid = upkit_pty_spawn("wsl.exe ~", home_dir);
        if (wsl_sid > 0) {
            if (race_delays[d] > 0) Sleep((DWORD)race_delays[d]);
            if (upkit_pty_is_alive(wsl_sid) == 0 && (uint32_t)upkit_pty_exit_code(wsl_sid) == 0xC0000142u) {
                saw_dll_init_fail = 1;
            }
            if (upkit_pty_close(wsl_sid) != 0) return -7;
        }
    }
    Sleep(500);
    int wsl_after = upkit_win_count_procs_by_name("wsl.exe");
    int err_dlg_after = upkit_win_count_error_dialogs();
    if (wsl_after > wsl_before) return -4;
    if (saw_dll_init_fail) return -5;
    if (err_dlg_after > err_dlg_before) return -6;
    return 0;
}

static void up_win_pump_ms(int ms) {
    int64_t end = up_now_ms() + ms;
    while (up_now_ms() < end) {
        MSG msg;
        while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(15);
    }
}

/* Drive EVERY live Win32 UI/UX interaction and save pixel-exact PNG captures for visual audit */
static int64_t upkit_win32_capture_e2e(const char* out_dir) {
    if (!out_dir || !out_dir[0]) return -1;
    up_win_enable_dpi_and_hide_explorer_console(0);
    int wsl_before = upkit_win_count_procs_by_name("wsl.exe");
    int err_dlg_before = upkit_win_count_error_dialogs();
    g_win_capture_mode = 1;
    g_win_class_name = L"UptermVisualAuditWin32";
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = up_win_wndproc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.hIcon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, LR_DEFAULTCOLOR);
    wc.lpszClassName = g_win_class_name;
    RegisterClassExW(&wc);

    int widx = up_win_alloc(1120, 720);
    if (widx < 0) return -2;
    UpWindow* win = &g_app.windows[widx];
    HWND hwnd = CreateWindowExW(
        WS_EX_NOACTIVATE, g_win_class_name, L"upterm",
        WS_OVERLAPPEDWINDOW,
        80, 60, 1120, 720,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) return -2;
    win->os_win = hwnd;
    g_app.on_notify = up_win_notify;
    g_app.notify_userdata = NULL;
    g_app.on_spawn_window = up_win_spawn_host_window;
    g_app.on_close_window = up_win_close_host_window;
    g_app.on_decode_image_file = up_win_decode_image_file;

    char pbuf[640];
    int fails = 0;

    /* 1. Initial single-bar frameless window + live PowerShell ConPTY in HOME directory */
    up_win_create_tab(win, g_app.default_shell, 120, 32);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    UpdateWindow(hwnd);
    up_win_pump_ms(600);
    UpPane* p0 = up_win_active_pane(win);
    if (p0 && p0->sid > 0) {
        upkit_pty_write(p0->sid, "Write-Host 'UPTERM_WIN32_NATIVE_OK' -ForegroundColor Green; Write-Host 'Pure Win32 + DWM + ConPTY (Zero HTTP)' -ForegroundColor Cyan\r\n");
        char snap[8192];
        for (int i = 0; i < 80; i++) {
            up_win_pump_ms(50);
            EnterCriticalSection(&p0->lock);
            up_vt_extract_text(&p0->vt, snap, sizeof(snap));
            LeaveCriticalSection(&p0->lock);
            if (strstr(snap, "\nUPTERM_WIN32_NATIVE_OK")) break;
        }
    }
    up_win_pump_ms(150);
    snprintf(pbuf, sizeof(pbuf), "%s/win_01_main.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 2. Click [+] to open Tab 2, show Alt-held tab number hint badges (1, 2), and custom Shell Context Menu */
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(win->plus_x + 12, 20));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(win->plus_x + 12, 20));
    up_win_pump_ms(600);
    g_app.alt_hints_visible = 1;
    win->hover_zone = 1000; /* Show clear hover feedback on Tab 1 while Tab 2 is active */
    win->pressed_zone = 2; /* Show active/pressed feedback on shell switcher button */
    SendMessageW(hwnd, WM_RBUTTONDOWN, MK_RBUTTON, MAKELPARAM(win->shell_btn_x + 12, 20));
    up_win_pump_ms(120);
    snprintf(pbuf, sizeof(pbuf), "%s/win_02_tabs_shellmenu.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
    g_app.alt_hints_visible = 0;
    win->hover_zone = 0;
    win->pressed_zone = 0;

    /* Select last shell in menu (Ubuntu WSL) -> updates default shell OS icon right beside [+] */
    if (g_app.shell_count >= 2) {
        int pick_idx = g_app.shell_count - 1;
        SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(win->shell_btn_x + 24, UP_TITLEBAR_H + 3 + 30 + pick_idx * 32 + 10));
        SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(win->shell_btn_x + 24, UP_TITLEBAR_H + 3 + 30 + pick_idx * 32 + 10));
        up_win_pump_ms(100);
    }

    /* 3. Split View (Ctrl+D horizontal) on Tab 1 with two live ConPTY shells side-by-side + split pane drag headers */
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(win->tabs[0].tab_x + 40, 20));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(win->tabs[0].tab_x + 40, 20));
    up_win_pump_ms(100);
    up_win_split_active_tab(win, 0, 60, 30);
    up_win_layout_panes(win, win->win_w, win->win_h);
    up_win_pump_ms(900);
    UpPane* p1 = up_win_active_pane(win);
    if (p1 && p1->sid > 0) {
        upkit_pty_write(p1->sid, "echo SPLIT_PANE_RIGHT_OK && pwd\r");
        char snap[8192];
        for (int i = 0; i < 60; i++) {
            up_win_pump_ms(50);
            EnterCriticalSection(&p1->lock);
            up_vt_extract_text(&p1->vt, snap, sizeof(snap));
            LeaveCriticalSection(&p1->lock);
            if (strstr(snap, "\nSPLIT_PANE_RIGHT_OK")) break;
        }
    }
    snprintf(pbuf, sizeof(pbuf), "%s/win_03_split_view.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 4. Click [...] on far right -> Settings drawer + Brogrammer + OPEN scrollable Theme Dropdown with swatches */
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(win->more_x + 14, 20));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(win->more_x + 14, 20));
    up_select_theme_by_id("brogrammer");
    up_win_apply_icon(hwnd, 2, "");
    up_win_sync_dwm(hwnd);
    win->theme_dd_open = 1;
    win->theme_dd_scroll = g_app.active_theme > 2 ? g_app.active_theme - 2 : 0;
    win->theme_dd_hover = g_app.active_theme + 1 < g_app.theme_count ? g_app.active_theme + 1 : g_app.active_theme;
    up_win_pump_ms(150);
    snprintf(pbuf, sizeof(pbuf), "%s/win_04_settings_brogrammer.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 5. Close dropdown & toggle Light Theme (Mono Light #FFFFFF) with full Settings drawer + 12 shortcuts */
    win->theme_dd_open = 0;
    up_toggle_theme_mode();
    up_win_sync_dwm(hwnd);
    up_win_pump_ms(150);
    snprintf(pbuf, sizeof(pbuf), "%s/win_05_light_theme.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 6. Inline @ directly at cursor + Ghost Auto-Suggestion + Cursor-Anchored IntelliSense + Streaming Guardrail HUD + Blue Aura */
    SendMessageW(hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(win->more_x + 14, 20));
    SendMessageW(hwnd, WM_LBUTTONUP, 0, MAKELPARAM(win->more_x + 14, 20));
    up_select_theme_by_id("mono-dark");
    up_win_sync_dwm(hwnd);
    up_win_close_active_pane(win);
    /* First verify Interactive Agent Consent Screen when @agent runs before activation */
    g_app.agent_ready = 0;
    up_handle_at_command("@agent", 110, 30);
    g_app.agent_terms_accepted = 1;
    up_win_pump_ms(100);
    snprintf(pbuf, sizeof(pbuf), "%s/win_16_agent_consent_modal.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* Activate selected model -> run guarded streaming command -> capture live HUD + blue pulsing aura + inline @th IntelliSense */
    up_agent_activate_selected(0);
    up_handle_at_command("@ run rm -rf /tmp/danger", 110, 30);
    for (int i = 0; i < 40 && g_app.agent_streaming; i++) up_win_pump_ms(40);
    up_win_pump_ms(60);
    UpPane* pat = up_win_active_pane(win);
    if (pat) {
        pat->inline_at_active = 1;
        snprintf(pat->inline_at_buf, sizeof(pat->inline_at_buf), "@th");
        pat->inline_at_len = 3;
        pat->inline_at_sel = 0;
    }
    g_app.agent_operating = 1;
    g_app.agent_pulse_phase = 7;
    g_app.agent_aura_ticks = 90;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_06_agent_aura_guardrail.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 17. Live Streaming Agent HUD executing safe command & showing real-time context without mutating @ line */
    if (pat) { pat->inline_at_active = 0; pat->inline_at_len = 0; pat->inline_at_buf[0] = '\0'; }
    up_handle_at_command("@ pwd", 110, 30);
    for (int i = 0; i < 40 && g_app.agent_streaming; i++) up_win_pump_ms(40);
    up_win_pump_ms(220);
    g_app.agent_operating = 1;
    g_app.agent_pulse_phase = 7;
    snprintf(pbuf, sizeof(pbuf), "%s/win_17_agent_streaming_hud.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 7. Cursor-anchored rounded-box cropped multi-images + WYSIWYG Backspace/Delete + Auto-Suggestion */
    g_app.agent_hud_open = 0;
    g_app.agent_operating = 0;
    UpPane* pm = up_win_active_pane(win);
    if (pm) {
        UpInlineImage im1, im2;
        memset(&im1, 0, sizeof(im1)); memset(&im2, 0, sizeof(im2));
        up_make_sample_image_variant(&im1, "architecture-chart.png", 0);
        up_make_sample_image_variant(&im2, "system-topology.png", 1);
        EnterCriticalSection(&pm->lock);
        const char* demo_line = "\r\nhttps://github.com/microsoft/terminal   C:\\Users\\demo\\README.md\r\n> ";
        up_vt_feed(&pm->vt, demo_line, strlen(demo_line));
        up_pane_add_image_at_cursor(pm, &im1);
        up_pane_add_image_at_cursor(pm, &im2);
        up_clip_push("git status --short", NULL, 0);
        UpInlineImage pair[2] = { im1, im2 };
        up_clip_push("", pair, 2);
        up_cmd_history_seed_if_empty();
        up_cmd_history_add("git log --graph --oneline -n 12");
        snprintf(pm->cur_input, sizeof(pm->cur_input), "git lo");
        pm->cur_input_len = 6;
        up_vt_feed(&pm->vt, "git lo", 6);
        LeaveCriticalSection(&pm->lock);
        up_img_free(&im1); up_img_free(&im2);
    }
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_07_wysiwyg_images_autosuggest.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 8. Shift+Arrow / Drag Selection + Ctrl+Hover URL underline + Ctrl+F Terminal Search highlights */
    if (pm) {
        EnterCriticalSection(&pm->lock);
        pm->sel_active = 1;
        pm->sel_r0 = pm->vt.cur_row; pm->sel_c0 = 2;
        pm->sel_r1 = pm->vt.cur_row; pm->sel_c1 = 22;
        int link_row = pm->vt.cur_row > 0 ? pm->vt.cur_row - 1 : 0;
        up_detect_link_at_cell(&pm->vt, link_row, 5, &pm->hover_link_c0, &pm->hover_link_c1, pm->hover_link_url, sizeof(pm->hover_link_url));
        pm->hover_link_row = link_row;
        win->search_open = 1;
        up_ti_set(&g_app.search_input, "WIN32");
        g_app.search_input.sel_anchor = 0;
        g_app.search_input.cursor = 5;
        up_search_recompute(pm);
        LeaveCriticalSection(&pm->lock);
    }
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_08_selection_links_search.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 18. Korean/Unicode wide chars + NFD Jamo composition + Inline IME highlight + Real Ctrl+F Korean TextBox */
    if (pm) {
        EnterCriticalSection(&pm->lock);
        pm->sel_active = 0;
        pm->hover_link_row = -1;
        /* Feed NFC Korean + NFD Hangul Jamo (ㅎ+ㅏ+ㄴ+ㄱ+ㅡ+ㄹ -> 한글) + Backspace alignment test */
        const char* ko_demo = "\r\n\r\n\r\nUnicode/IME: \xED\x95\x9C\xEA\xB8\x80 \xED\x85\x8C\xEC\x8A\xA4\xED\x8A\xB8 (NFD: \xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB\xE1\x84\x80\xE1\x85\xB3\xE1\x86\xAF) / \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E OK\r\n> \xEC\x95\x88\xEB\x85\x95 ";
        up_vt_feed(&pm->vt, ko_demo, strlen(ko_demo));
        win->search_open = 1;
        up_ti_set(&g_app.search_input, "\xED\x95\x9C\xEA\xB8\x80");
        g_app.search_input.sel_anchor = 0;
        g_app.search_input.cursor = 3; /* select first syllable '한', caret right before '글' */
        up_search_recompute(pm);
        LeaveCriticalSection(&pm->lock);
        /* Show live IME preedit ('조') inside Ctrl+F box OR terminal; first capture with Korean Find selection & highlights */
        g_app.ime_active = 0;
        g_app.ime_preedit_len = 0;
        up_cursor_touch_activity();
    }
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_18_unicode_ime_find.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 19. In-Shell IME Composition (composing Hangul syllable highlighted like selection + bottom underline right at cursor!) */
    win->search_open = 0;
    snprintf(g_app.ime_preedit, sizeof(g_app.ime_preedit), "\xEC\xA1\xB0"); /* '조' composing in shell */
    g_app.ime_preedit_len = (int)strlen(g_app.ime_preedit);
    g_app.ime_active = 1;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_19_shell_ime_preedit.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
    g_app.ime_active = 0;
    g_app.ime_preedit_len = 0;

    /* 9. Alt+Shift+V Clipboard History (newest on top, multi-image + text entries) */
    win->search_open = 0;
    if (pm) { pm->sel_active = 0; pm->hover_link_row = -1; }
    win->clip_open = 1;
    win->clip_sel = 0;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_09_clipboard_history.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 10. Ctrl+Shift+F Full-Width Bottom-Docked Fuzzy Command History Search */
    win->clip_open = 0;
    win->fzf_open = 1;
    up_ti_set(&g_app.fzf_input, "git");
    g_app.fzf_sel = 0;
    win->hover_fzf_row = 1;
    win->hover_zone = 1; /* Hover feedback on [+] button */
    up_fzf_recompute();
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_10_fzf_cmd_search.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
    win->hover_fzf_row = -1;
    win->hover_zone = 0;

    /* 11. Click inline rounded image -> native zoomable Lightbox (125%) */
    win->fzf_open = 0;
    if (pm) pm->lightbox_img_idx = 0;
    win->lightbox_open = 1;
    win->lightbox_zoom = 125;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_11_inline_media_lightbox.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 12. Drag Tab 2 into Bottom Drop Zone of Tab 1 -> Live Vertical Split Drop-Zone Preview */
    win->lightbox_open = 0;
    up_win_layout_panes(win, win->win_w, win->win_h);
    if (win->tab_count >= 2) {
        win->active_tab = 0;
        up_drag_begin_tab(widx, 1, win->tabs[1].tab_x + 40, 20);
        up_drag_update(widx, win->win_w / 2, win->win_h - 80, 500, 620, UP_TITLEBAR_H);
        up_win_pump_ms(80);
        snprintf(pbuf, sizeof(pbuf), "%s/win_12_drag_tab_to_split_preview.png", out_dir);
        if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

        /* 13. Drop Tab 2 -> Live Vertical Split View (Top/Bottom with pane drag handles) */
        up_drag_finish();
        up_win_layout_panes(win, win->win_w, win->win_h);
        up_win_pump_ms(120);
        snprintf(pbuf, sizeof(pbuf), "%s/win_13_tab_dropped_vertical_split.png", out_dir);
        if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

        /* 14. Tear off bottom Split Pane outside Window 1 -> Brand-new native Window 2 with live PTY intact! */
        UpTab* vt = up_win_active_tab(win);
        if (vt && vt->pane_count >= 2) {
            up_drag_begin_pane(widx, win->active_tab, 1, 80, vt->panes[1]->rect_y + 10);
            up_drag_update(-1, -120, -40, 220, 140, UP_TITLEBAR_H);
            up_drag_finish();
            up_win_pump_ms(180);
            int w2_idx = -1;
            for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
                if (wi != widx && g_app.windows[wi].in_use && g_app.windows[wi].os_win) { w2_idx = wi; break; }
            }
            if (w2_idx >= 0) {
                HWND hw2 = (HWND)g_app.windows[w2_idx].os_win;
                snprintf(pbuf, sizeof(pbuf), "%s/win_14_tearoff_window2.png", out_dir);
                if (up_win_capture_png(hw2, pbuf) != 0) fails++;

                /* 15. Drag Window 2's tab onto Window 1's titlebar -> Merge back into Window 1 (Window 2 closes cleanly!) */
                up_drag_begin_tab(w2_idx, 0, 50, 20);
                up_drag_update(widx, win->tabs[0].tab_x + win->tabs[0].tab_w + 10, 20, 320, 80, UP_TITLEBAR_H);
                up_drag_finish();
                up_win_pump_ms(150);
                snprintf(pbuf, sizeof(pbuf), "%s/win_15_cross_window_merged.png", out_dir);
                if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
            } else {
                fails++;
            }
        }
    }

    /* 20. Nested Split Tree (4x Split Down + Split Right on Row 3) + Per-Pane Zoom + Inactive Pane Dimming */
    up_win_create_tab(win, g_app.default_shell, 110, 30);
    up_win_split_active_tab(win, 1, 110, 12); /* row 2 */
    up_win_split_active_tab(win, 1, 110, 12); /* row 3 */
    up_win_split_active_tab(win, 1, 110, 12); /* row 4 */
    UpTab* ntab = up_win_active_tab(win);
    if (ntab && ntab->pane_count == 4) {
        ntab->active_pane_idx = 2; /* focus row 3 */
        up_win_split_active_tab(win, 0, 55, 12); /* split row 3 right -> [row1]/[row2]/[row3: col1|col2]/[row4] */
        up_win_layout_panes(win, win->win_w, win->win_h);
        if (ntab->pane_count == 5) {
            /* Assert exact nested geometry: rows 1, 2, 4 span full width; row 3 panes share Y & height side-by-side */
            UpPane* r1 = ntab->panes[0];
            UpPane* r2 = ntab->panes[1];
            UpPane* r3a = ntab->panes[2];
            UpPane* r4 = ntab->panes[3];
            UpPane* r3b = ntab->panes[4];
            int geom_ok = (r1->rect_w == win->win_w && r2->rect_w == win->win_w && r4->rect_w == win->win_w &&
                           r3a->rect_y == r3b->rect_y && r3a->rect_h == r3b->rect_h &&
                           r3a->rect_x < r3b->rect_x && r3a->rect_w < win->win_w && r3b->rect_w < win->win_w);
            if (!geom_ok) fails++;

            /* Zoom ONLY active pane (row 3 right) to 18px while other 4 panes stay 13px */
            r3b->font_size = 18;
            up_win_layout_panes(win, win->win_w, win->win_h);
            up_win_pump_ms(120);
            const char* labels[5] = {
                "\r\n[Row 1] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 2] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 3 - Left] Nested column 1 (dimmed inactive, 13px)",
                "\r\n[Row 4] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 3 - Right] ACTIVE PANE (Zoomed 18px, Bright)"
            };
            for (int pi = 0; pi < 5; pi++) {
                UpPane* pp = ntab->panes[pi];
                EnterCriticalSection(&pp->lock);
                up_vt_feed(&pp->vt, labels[pi], strlen(labels[pi]));
                LeaveCriticalSection(&pp->lock);
            }
            /* Also verify Ctrl+Shift+F history insert puts command on current line without executing \r */
            up_pane_insert_history_cmd(r3b, "git log --oneline -n 5");
            if (strcmp(r3b->cur_input, "git log --oneline -n 5") != 0) fails++;
        } else {
            fails++;
        }
    } else {
        fails++;
    }
    win->is_focused = 1;
    up_win_pump_ms(100);
    snprintf(pbuf, sizeof(pbuf), "%s/win_20_nested_split_zoom_dim.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;

    /* 21. Tab Right-Click Context Menu + Inline Rename + Background LLM Auto-Naming */
    while (win->tab_count > 1) up_win_close_tab_idx(win, win->tab_count - 1);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    /* Manual inline rename on Tab 0 -> must NEVER be overwritten by LLM auto-namer */
    up_win_begin_rename_tab(win, 0);
    up_ti_set(&win->rename_input, "API Server");
    up_win_commit_rename_tab(win);
    /* Recent work on unnamed Tab 1 & Tab 2 -> background LLM auto-namer summarizes cleanly */
    g_app.agent_ready = 1;
    up_pane_record_recent_cmd(win->tabs[0].panes[0], "cargo test --workspace");
    up_pane_record_recent_cmd(win->tabs[1].panes[0], "git rebase -i main");
    up_pane_record_recent_cmd(win->tabs[2].panes[0], "docker compose up -d");
    up_tab_namer_run_once();
    if (strcmp(win->tabs[0].title, "API Server") != 0) fails++;
    if (strcmp(win->tabs[1].title, "git rebase") != 0) fails++;
    if (strcmp(win->tabs[2].title, "docker compose") != 0) fails++;
    /* Open Tab Right-Click Context Menu on Tab 1 + show hover on Close Tabs to the Right */
    up_win_layout_tabbar(win, win->win_w, 46);
    win->tab_menu_open = 1;
    win->tab_menu_idx = 1;
    win->tab_menu_x = win->tabs[1].tab_x + 24;
    win->tab_menu_hover = 4;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_21_tab_context_rename_llm.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
    win->tab_menu_open = 0;
    /* Verify Close Tabs to the Right & Close Other Tabs */
    up_win_close_tabs_right(win, 1); /* closes tab 2 and 3 -> 2 tabs left */
    if (win->tab_count != 2) fails++;
    up_win_close_other_tabs(win, 0); /* keeps only tab 0 ("API Server") */
    if (win->tab_count != 1 || strcmp(win->tabs[0].title, "API Server") != 0) fails++;

    /* 22. Extreme 200-Tab Stress Test (Memory Stability + Scrollable Tab Strip + Overflow Picker + Split Limit Guard) */
    for (int k = 1; k < 200; k++) {
        int ti = up_win_create_tab_ex(win, g_app.default_shell, 100, 28, 1, 0);
        if (ti < 0) { fails++; break; }
        snprintf(win->tabs[ti].title, sizeof(win->tabs[ti].title), "Worker #%03d", k + 1);
    }
    if (win->tab_count != 200) fails++;
    size_t mem_200 = up_app_estimate_vt_bytes();
    /* Verify 200 tabs stay well under 64 MB of VT cell memory (previously > 1.07 GB!) */
    if (mem_200 > 64u * 1024u * 1024u) fails++;
    up_win_activate_tab(win, 149);
    up_win_layout_panes(win, win->win_w, win->win_h);
    /* Hit Split View minimum-width constraint intentionally -> verify blocked + toast shown */
    int split_blocked = 0;
    for (int s = 0; s < 14; s++) {
        up_win_layout_panes(win, win->win_w, win->win_h);
        if (up_win_split_active_tab(win, 0, 40, 28) < 0) { split_blocked = 1; break; }
    }
    if (!split_blocked || !win->toast_msg[0]) fails++;
    win->tab_list_open = 1;
    up_ti_set(&win->tab_list_filter, "15");
    win->tab_list_scroll = 0;
    win->tab_list_hover = 0;
    up_win_pump_ms(80);
    snprintf(pbuf, sizeof(pbuf), "%s/win_22_200_tabs_and_split_limit.png", out_dir);
    if (up_win_capture_png(hwnd, pbuf) != 0) fails++;
    win->tab_list_open = 0;
    up_win_close_other_tabs(win, 0); /* verify clean teardown of 199 tabs with zero crash/leak */
    if (win->tab_count != 1) fails++;

    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        if (g_app.windows[wi].in_use && g_app.windows[wi].os_win) {
            HWND hw = (HWND)g_app.windows[wi].os_win;
            DestroyWindow(hw);
        }
    }
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    UnregisterClassW(wc.lpszClassName, hInst);
    g_win_capture_mode = 0;
    /* Assert zero orphaned wsl.exe processes and zero 0xc0000142 dialogs after full 22-screen E2E */
    Sleep(500);
    if (upkit_win_count_procs_by_name("wsl.exe") > wsl_before) fails++;
    if (upkit_win_count_error_dialogs() > err_dlg_before) fails++;
    return fails == 0 ? 0 : -fails;
}

#endif /* UPKIT_WINDOWS */
#endif /* UPKIT_WIN32_GUI_H */
