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

static HWND   g_win_hwnd = NULL;
static HICON  g_win_icon = NULL;
static HFONT  g_font_ui = NULL;
static HFONT  g_font_ui_sm = NULL;
static HFONT  g_font_mono = NULL;
static HFONT  g_font_mono_b = NULL;
static int    g_cell_w = 8;
static int    g_cell_h = 18;
static int    g_win_w = 1120;
static int    g_win_h = 720;
static int    g_drawer_scroll = 0;

static COLORREF up_rgb_to_cref(uint32_t rgb) {
    return RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
}

static void up_win_notify(void* userdata) {
    HWND hw = (HWND)userdata;
    if (hw && IsWindow(hw)) PostMessageW(hw, UP_WM_PTY_DATA, 0, 0);
}

static void up_win_rebuild_fonts(HWND hwnd) {
    if (g_font_ui) DeleteObject(g_font_ui);
    if (g_font_ui_sm) DeleteObject(g_font_ui_sm);
    if (g_font_mono) DeleteObject(g_font_mono);
    if (g_font_mono_b) DeleteObject(g_font_mono_b);

    int fs = g_app.font_size > 8 ? g_app.font_size : 14;
    g_font_ui = CreateFontW(-13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                            CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g_font_ui_sm = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    g_font_mono = CreateFontW(-(fs + 2), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");
    g_font_mono_b = CreateFontW(-(fs + 2), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                                DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

    HDC hdc = GetDC(hwnd);
    if (hdc) {
        HGDIOBJ old = SelectObject(hdc, g_font_mono);
        TEXTMETRICW tm;
        if (GetTextMetricsW(hdc, &tm)) {
            g_cell_w = tm.tmAveCharWidth > 4 ? tm.tmAveCharWidth : 8;
            g_cell_h = (tm.tmHeight + tm.tmExternalLeading + 2);
            if (g_cell_h < 12) g_cell_h = 16;
        }
        SelectObject(hdc, old);
        ReleaseDC(hwnd, hdc);
    }
}

/* Dynamically synthesize a crisp 32x32 ARGB native Windows HICON or load custom .ico */
static HICON up_win_build_app_icon(int preset, const char* custom_path) {
    if (custom_path && custom_path[0]) {
        HICON loaded = (HICON)LoadImageA(NULL, custom_path, IMAGE_ICON, 32, 32, LR_LOADFROMFILE);
        if (loaded) return loaded;
    }
    const int S = 32;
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

    const uint32_t bg = 0xFF0B0B0Cu;
    const uint32_t fg = 0xFFF4F4F5u;
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            int corner = (x < 4 && y < 4) || (x >= S - 4 && y < 4) || (x < 4 && y >= S - 4) || (x >= S - 4 && y >= S - 4);
            px[y * S + x] = corner ? 0x00000000u : bg;
        }
    }
    if (preset == 2) {
        /* Windows 4-square grid mark */
        for (int y = 7; y <= 24; y++) {
            for (int x = 7; x <= 24; x++) {
                if (x == 15 || x == 16 || y == 15 || y == 16) continue;
                px[y * S + x] = fg;
            }
        }
    } else if (preset == 3) {
        /* Ubuntu minimalist circle + 3 nodes */
        for (int y = 0; y < S; y++) {
            for (int x = 0; x < S; x++) {
                int dx = x - 16, dy = y - 16;
                int d2 = dx * dx + dy * dy;
                if (d2 >= 49 && d2 <= 81) px[y * S + x] = fg;
            }
        }
        int pts[3][2] = {{16, 8}, {9, 20}, {23, 20}};
        for (int i = 0; i < 3; i++) {
            for (int dy = -2; dy <= 2; dy++)
                for (int dx = -2; dx <= 2; dx++)
                    if (dx * dx + dy * dy <= 5) px[(pts[i][1] + dy) * S + (pts[i][0] + dx)] = fg;
        }
    } else {
        /* Crisp >_ prompt mark (preset 0: solid, preset 1: framed) */
        if (preset == 1) {
            for (int i = 4; i < S - 4; i++) {
                px[4 * S + i] = px[(S - 5) * S + i] = fg;
                px[i * S + 4] = px[i * S + (S - 5)] = fg;
            }
        }
        for (int i = 0; i < 6; i++) {
            int x = 9 + i;
            px[(10 + i) * S + x] = px[(10 + i) * S + x + 1] = fg;
            px[(20 - i) * S + x] = px[(20 - i) * S + x + 1] = fg;
        }
        for (int x = 17; x <= 24; x++) {
            px[20 * S + x] = px[21 * S + x] = fg;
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
    g_app.app_icon_preset = preset;
    if (custom_path) snprintf(g_app.custom_icon_path, sizeof(g_app.custom_icon_path), "%s", custom_path);
    HICON ni = up_win_build_app_icon(preset, custom_path);
    if (ni) {
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)ni);
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)ni);
        if (g_win_icon) DestroyIcon(g_win_icon);
        g_win_icon = ni;
    }
}

static void up_win_sync_dwm(HWND hwnd) {
    BOOL dark = up_cur_theme()->is_dark ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &dark, sizeof(dark));
    DWORD corner = 2 /* DWMWCP_ROUND */;
    DwmSetWindowAttribute(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &corner, sizeof(corner));
}

static void up_win_layout_panes(int w, int h) {
    UpTab* tab = up_active_tab();
    if (!tab || tab->pane_count <= 0) return;
    int top = UP_TITLEBAR_H;
    int usable_w = w - (g_app.settings_open ? UP_DRAWER_W : 0);
    if (usable_w < 120) usable_w = w;
    int usable_h = h - top;
    if (usable_h < 60) usable_h = 60;

    int n = tab->pane_count;
    for (int i = 0; i < n; i++) {
        UpPane* p = tab->panes[i];
        if (!p) continue;
        if (tab->split_vertical) {
            int ph = usable_h / n;
            p->rect_x = 0;
            p->rect_y = top + i * ph;
            p->rect_w = usable_w;
            p->rect_h = (i == n - 1) ? (usable_h - i * ph) : (ph - 1);
        } else {
            int pw = usable_w / n;
            p->rect_x = i * pw;
            p->rect_y = top;
            p->rect_w = (i == n - 1) ? (usable_w - i * pw) : (pw - 1);
            p->rect_h = usable_h;
        }
        int cols = (p->rect_w - 20) / (g_cell_w > 0 ? g_cell_w : 8);
        int rows = (p->rect_h - 14) / (g_cell_h > 0 ? g_cell_h : 16);
        if (cols < 20) cols = 20;
        if (rows < 4) rows = 4;
        if (cols != p->vt.cols || rows != p->vt.rows) {
            EnterCriticalSection(&p->lock);
            up_vt_resize(&p->vt, cols, rows);
            LeaveCriticalSection(&p->lock);
            if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
        }
    }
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

/* Draw crisp vector OS icons (Windows 4-pane logo, Ubuntu 3-node ring, or >_ terminal mark) */
static void up_win_draw_shell_icon(HDC hdc, int kind, int cx, int cy, COLORREF c) {
    if (kind == 1) {
        /* Windows 4-pane logo */
        up_win_fill_rect(hdc, cx - 5, cy - 5, 4, 4, c);
        up_win_fill_rect(hdc, cx + 1, cy - 5, 4, 4, c);
        up_win_fill_rect(hdc, cx - 5, cy + 1, 4, 4, c);
        up_win_fill_rect(hdc, cx + 1, cy + 1, 4, 4, c);
    } else if (kind == 2) {
        /* Ubuntu circle-of-friends minimalist mark */
        HPEN pen = CreatePen(PS_SOLID, 1, c);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Ellipse(hdc, cx - 5, cy - 5, cx + 6, cy + 6);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
        up_win_fill_rect(hdc, cx - 1, cy - 6, 3, 3, c);
        up_win_fill_rect(hdc, cx - 6, cy + 2, 3, 3, c);
        up_win_fill_rect(hdc, cx + 4, cy + 2, 3, 3, c);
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

static void up_win_paint_titlebar(HDC hdc, int w) {
    const UpTheme* t = up_cur_theme();
    COLORREF bg_bar = up_rgb_to_cref(t->bg_subtle);
    COLORREF bg_elev = up_rgb_to_cref(t->bg_elevated);
    COLORREF bg_term = up_rgb_to_cref(t->term_bg);
    COLORREF fg1 = up_rgb_to_cref(t->text_primary);
    COLORREF fg2 = up_rgb_to_cref(t->text_secondary);
    COLORREF border = t->is_dark ? RGB(38, 38, 43) : RGB(224, 224, 228);

    up_win_fill_rect(hdc, 0, 0, w, UP_TITLEBAR_H, bg_bar);
    up_win_draw_line(hdc, 0, UP_TITLEBAR_H - 1, w, UP_TITLEBAR_H - 1, border, 1);

    /* Far-right native window caption buttons: Minimize, Maximize/Restore, Close */
    int cw = 46;
    g_app.cap_btn_w = cw;
    g_app.close_x = w - cw;
    g_app.max_x = w - cw * 2;
    g_app.min_x = w - cw * 3;
    /* Single ... button directly left of caption buttons */
    g_app.more_w = 34;
    g_app.more_x = g_app.min_x - g_app.more_w - 4;

    /* Tabs on the left directly inside the window titlebar */
    int max_tabs_right = g_app.more_x - 80;
    int x = 8;
    int avail_w = max_tabs_right - x;
    int tab_w = (g_app.tab_count > 0) ? (avail_w / g_app.tab_count) : 180;
    if (tab_w > 196) tab_w = 196;
    if (tab_w < 104) tab_w = 104;

    SetBkMode(hdc, TRANSPARENT);
    SelectObject(hdc, g_font_ui);

    for (int i = 0; i < g_app.tab_count; i++) {
        UpTab* tab = &g_app.tabs[i];
        tab->tab_x = x;
        tab->tab_w = tab_w;
        int is_act = (i == g_app.active_tab);
        int is_hov = (g_app.hover_zone == 100 + i || g_app.hover_zone == 200 + i);
        if (is_act) {
            up_win_fill_rect(hdc, x, 6, tab_w, UP_TITLEBAR_H - 5, bg_term);
            up_win_draw_line(hdc, x, 6, x + tab_w, 6, border, 1);
            up_win_draw_line(hdc, x, 6, x, UP_TITLEBAR_H, border, 1);
            up_win_draw_line(hdc, x + tab_w - 1, 6, x + tab_w - 1, UP_TITLEBAR_H, border, 1);
        } else if (is_hov) {
            up_win_fill_rect(hdc, x, 6, tab_w, UP_TITLEBAR_H - 7, bg_elev);
        }

        COLORREF ic_col = is_act ? fg1 : fg2;
        up_win_draw_shell_icon(hdc, tab->icon_kind, x + 16, 22, ic_col);

        SetTextColor(hdc, is_act ? fg1 : fg2);
        RECT tr = { x + 28, 10, x + tab_w - 24, UP_TITLEBAR_H - 2 };
        wchar_t wtitle[128];
        MultiByteToWideChar(CP_UTF8, 0, tab->title, -1, wtitle, 128);
        DrawTextW(hdc, wtitle, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

        /* Subtle tab close x */
        if (is_act || is_hov) {
            int cx = x + tab_w - 14, cy = 22;
            if (g_app.hover_zone == 200 + i) up_win_fill_rect(hdc, cx - 8, cy - 8, 16, 16, bg_elev);
            up_win_draw_line(hdc, cx - 3, cy - 3, cx + 4, cy + 4, ic_col, 1);
            up_win_draw_line(hdc, cx + 3, cy - 3, cx - 4, cy + 4, ic_col, 1);
        }
        x += tab_w + 2;
    }

    /* [+] New Tab button right after tabs */
    g_app.plus_x = x + 2;
    g_app.plus_w = 28;
    if (g_app.hover_zone == 1) up_win_fill_rect(hdc, g_app.plus_x, 8, g_app.plus_w, 24, bg_elev);
    int pcx = g_app.plus_x + 14, pcy = 20;
    up_win_draw_line(hdc, pcx - 4, pcy, pcx + 5, pcy, fg1, 1);
    up_win_draw_line(hdc, pcx, pcy - 4, pcx, pcy + 5, fg1, 1);

    /* Immediately right of [+]: Default Shell OS icon (Windows logo / Ubuntu logo / Terminal) */
    g_app.shell_btn_x = g_app.plus_x + g_app.plus_w + 2;
    g_app.shell_btn_w = 28;
    if (g_app.hover_zone == 2) up_win_fill_rect(hdc, g_app.shell_btn_x, 8, g_app.shell_btn_w, 24, bg_elev);
    int def_icon = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count)
        ? g_app.shells[g_app.default_shell].icon_kind : 1;
    up_win_draw_shell_icon(hdc, def_icon, g_app.shell_btn_x + 14, 20, fg1);

    /* Single [...] button at far right before window caption buttons */
    if (g_app.hover_zone == 3 || g_app.settings_open) up_win_fill_rect(hdc, g_app.more_x, 6, g_app.more_w, 26, bg_elev);
    int mcx = g_app.more_x + g_app.more_w / 2, mcy = 19;
    up_win_fill_rect(hdc, mcx - 6, mcy - 1, 2, 2, fg1);
    up_win_fill_rect(hdc, mcx - 1, mcy - 1, 2, 2, fg1);
    up_win_fill_rect(hdc, mcx + 4, mcy - 1, 2, 2, fg1);

    /* Minimize button */
    if (g_app.hover_zone == 4) up_win_fill_rect(hdc, g_app.min_x, 0, cw, UP_TITLEBAR_H - 1, bg_elev);
    up_win_draw_line(hdc, g_app.min_x + 18, 19, g_app.min_x + 28, 19, fg1, 1);

    /* Maximize / Restore button */
    if (g_app.hover_zone == 5) up_win_fill_rect(hdc, g_app.max_x, 0, cw, UP_TITLEBAR_H - 1, bg_elev);
    HPEN cpen = CreatePen(PS_SOLID, 1, fg1);
    HGDIOBJ op = SelectObject(hdc, cpen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, g_app.max_x + 18, 14, g_app.max_x + 28, 24);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(cpen);

    /* Close button */
    COLORREF close_fg = fg1;
    if (g_app.hover_zone == 6) {
        up_win_fill_rect(hdc, g_app.close_x, 0, cw, UP_TITLEBAR_H - 1, RGB(232, 17, 35));
        close_fg = RGB(255, 255, 255);
    }
    int clx = g_app.close_x + 23, cly = 19;
    up_win_draw_line(hdc, clx - 4, cly - 4, clx + 5, cly + 5, close_fg, 1);
    up_win_draw_line(hdc, clx + 4, cly - 4, clx - 5, cly + 5, close_fg, 1);
}

static void up_win_paint_pane(HDC hdc, UpPane* p, int is_active, int is_multi) {
    const UpTheme* t = up_cur_theme();
    COLORREF tbg = up_rgb_to_cref(t->term_bg);
    COLORREF border = t->is_dark ? RGB(64, 64, 72) : RGB(180, 180, 188);
    up_win_fill_rect(hdc, p->rect_x, p->rect_y, p->rect_w, p->rect_h, tbg);

    EnterCriticalSection(&p->lock);
    int pad_x = p->rect_x + 10;
    int pad_y = p->rect_y + 8;
    int cols = p->vt.cols;
    int rows = p->vt.rows;

    for (int r = 0; r < rows; r++) {
        int y = pad_y + r * g_cell_h;
        if (y + g_cell_h > p->rect_y + p->rect_h) break;

        UpCell* row_cells = NULL;
        int eff = r - p->vt.scroll_offset;
        if (eff < 0) {
            int sb_idx = p->vt.sb_count + eff;
            if (sb_idx >= 0 && sb_idx < p->vt.sb_count) {
                int ring = (p->vt.sb_head - p->vt.sb_count + sb_idx + UP_VT_SCROLLBACK * 2) % UP_VT_SCROLLBACK;
                row_cells = &p->vt.scrollback[ring * UP_VT_MAX_COLS];
            }
        } else if (eff < rows) {
            row_cells = &p->vt.cells[eff * UP_VT_MAX_COLS];
        }
        if (!row_cells) continue;

        /* Batch adjacent cells with identical attributes for ultra-fast GDI rendering */
        int c = 0;
        while (c < cols) {
            uint32_t fg = row_cells[c].fg;
            uint32_t bg = row_cells[c].bg;
            uint8_t bold = row_cells[c].bold;
            wchar_t run[UP_VT_MAX_COLS + 1];
            int rlen = 0;
            int start_c = c;
            while (c < cols && row_cells[c].fg == fg && row_cells[c].bg == bg && row_cells[c].bold == bold) {
                uint32_t cp = row_cells[c].ch;
                run[rlen++] = (cp >= 32 && cp <= 0xFFFF) ? (wchar_t)cp : L' ';
                c++;
            }
            int rx = pad_x + start_c * g_cell_w;
            if (bg != t->term_bg) {
                up_win_fill_rect(hdc, rx, y, rlen * g_cell_w, g_cell_h, up_rgb_to_cref(bg));
            }
            /* Skip drawing pure-space runs with default background */
            int has_ink = 0;
            for (int k = 0; k < rlen; k++) { if (run[k] != L' ') { has_ink = 1; break; } }
            if (has_ink) {
                SelectObject(hdc, bold ? g_font_mono_b : g_font_mono);
                SetTextColor(hdc, up_rgb_to_cref(fg));
                SetBkMode(hdc, TRANSPARENT);
                TextOutW(hdc, rx, y, run, rlen);
            }
        }
    }

    /* Crisp native vertical bar cursor when at live bottom */
    if (is_active && p->vt.show_cursor && p->vt.scroll_offset == 0 && !g_app.at_bar_open) {
        int cx = pad_x + p->vt.cur_col * g_cell_w;
        int cy = pad_y + p->vt.cur_row * g_cell_h;
        up_win_fill_rect(hdc, cx, cy + 1, 2, g_cell_h - 2, up_rgb_to_cref(t->term_fg));
    }

    /* Inline pasted clipboard image thumbnail (click to zoom in native lightbox) */
    if (p->img.active && p->img.bgra) {
        int iw = p->img.width > 320 ? 320 : p->img.width;
        int ih = (int)((double)p->img.height * ((double)iw / (double)(p->img.width > 0 ? p->img.width : 1)));
        if (ih > 180) { ih = 180; iw = (int)((double)p->img.width * ((double)ih / (double)(p->img.height > 0 ? p->img.height : 1))); }
        int ix = p->rect_x + p->rect_w - iw - 18;
        int iy = p->rect_y + p->rect_h - ih - 18;
        up_win_fill_rect(hdc, ix - 4, iy - 4, iw + 8, ih + 8, up_rgb_to_cref(t->bg_subtle));
        BITMAPINFO bmi;
        memset(&bmi, 0, sizeof(bmi));
        bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bmi.bmiHeader.biWidth = p->img.width;
        bmi.bmiHeader.biHeight = -p->img.height;
        bmi.bmiHeader.biPlanes = 1;
        bmi.bmiHeader.biBitCount = 32;
        StretchDIBits(hdc, ix, iy, iw, ih, 0, 0, p->img.width, p->img.height, p->img.bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
    }
    LeaveCriticalSection(&p->lock);

    if (is_multi && is_active) {
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HGDIOBJ op = SelectObject(hdc, pen);
        HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, p->rect_x, p->rect_y, p->rect_x + p->rect_w, p->rect_y + p->rect_h);
        SelectObject(hdc, ob);
        SelectObject(hdc, op);
        DeleteObject(pen);
    }
}

static void up_win_paint_settings_drawer(HDC hdc, int w, int h) {
    if (!g_app.settings_open) return;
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

    /* Theme section */
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    TextOutW(hdc, dx + 16, y, L"Color Theme (click to switch)", 29);
    y += 20;

    /* Prev / Current / Next theme row */
    up_win_fill_rect(hdc, dx + 16, y, UP_DRAWER_W - 32, 28, elev);
    SelectObject(hdc, g_font_ui);
    SetTextColor(hdc, fg1);
    wchar_t tname[96];
    char tlbl[96];
    snprintf(tlbl, sizeof(tlbl), "<  %s (%d/%d)  >", t->name, g_app.active_theme + 1, g_app.theme_count);
    MultiByteToWideChar(CP_UTF8, 0, tlbl, -1, tname, 96);
    RECT tr = { dx + 22, y, dx + UP_DRAWER_W - 22, y + 28 };
    DrawTextW(hdc, tname, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 36;

    /* Light/Dark + Load .colortheme buttons */
    int bw = (UP_DRAWER_W - 38) / 2;
    up_win_fill_rect(hdc, dx + 16, y, bw, 28, elev);
    RECT r1 = { dx + 16, y, dx + 16 + bw, y + 28 };
    DrawTextW(hdc, L"Light / Dark", -1, &r1, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    up_win_fill_rect(hdc, dx + 22 + bw, y, bw, 28, elev);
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
        up_win_fill_rect(hdc, ix, y, iw, 30, i == g_app.app_icon_preset ? up_rgb_to_cref(t->bg_active) : elev);
        SetTextColor(hdc, i == g_app.app_icon_preset ? fg1 : fg2);
        RECT ir = { ix, y, ix + iw, y + 30 };
        DrawTextW(hdc, iconLabels[i], -1, &ir, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    y += 38;
    up_win_fill_rect(hdc, dx + 16, y, UP_DRAWER_W - 32, 26, elev);
    SetTextColor(hdc, fg1);
    RECT icf = { dx + 16, y, dx + UP_DRAWER_W - 16, y + 26 };
    DrawTextW(hdc, L"Load Custom .ico", -1, &icf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 42;

    /* Font size */
    SetTextColor(hdc, fg2);
    char flbl[64];
    snprintf(flbl, sizeof(flbl), "Font Size: %d px", g_app.font_size);
    wchar_t wfl[64];
    MultiByteToWideChar(CP_UTF8, 0, flbl, -1, wfl, 64);
    TextOutW(hdc, dx + 16, y, wfl, (int)wcslen(wfl));
    y += 20;
    up_win_fill_rect(hdc, dx + 16, y, bw, 26, elev);
    SetTextColor(hdc, fg1);
    RECT fm = { dx + 16, y, dx + 16 + bw, y + 26 };
    DrawTextW(hdc, L"A-", -1, &fm, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    up_win_fill_rect(hdc, dx + 22 + bw, y, bw, 26, elev);
    RECT fp = { dx + 22 + bw, y, dx + 22 + bw * 2, y + 26 };
    DrawTextW(hdc, L"A+", -1, &fp, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    y += 42;

    /* Shortcuts reference */
    SetTextColor(hdc, fg2);
    TextOutW(hdc, dx + 16, y, L"Shortcuts", 9);
    y += 22;
    const wchar_t* krows[7] = {
        L"New Tab                Ctrl+T",
        L"Close Pane             Ctrl+W",
        L"Split Right            Ctrl+D",
        L"Split Down       Ctrl+Shift+D",
        L"Command (@)            Ctrl+K",
        L"Light / Dark     Ctrl+Shift+L",
        L"Settings               Ctrl+,"
    };
    SelectObject(hdc, g_font_ui_sm);
    SetTextColor(hdc, fg2);
    for (int i = 0; i < 7; i++) {
        TextOutW(hdc, dx + 16, y, krows[i], (int)wcslen(krows[i]));
        y += 20;
    }
}

static void up_win_paint_at_bar(HDC hdc, int w) {
    if (!g_app.at_bar_open) return;
    const UpTheme* t = up_cur_theme();
    int bw = 460;
    if (bw > w - 40) bw = w - 40;
    int bx = (w - bw) / 2;
    int by = UP_TITLEBAR_H + 14;
    up_win_fill_rect(hdc, bx, by, bw, 36, up_rgb_to_cref(t->bg_elevated));
    HPEN pen = CreatePen(PS_SOLID, 1, up_rgb_to_cref(t->text_secondary));
    HGDIOBJ op = SelectObject(hdc, pen);
    HGDIOBJ ob = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, bx, by, bx + bw, by + 36);
    SelectObject(hdc, ob);
    SelectObject(hdc, op);
    DeleteObject(pen);

    SelectObject(hdc, g_font_mono);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, up_rgb_to_cref(t->text_primary));
    wchar_t wbuf[520];
    MultiByteToWideChar(CP_UTF8, 0, g_app.at_input[0] ? g_app.at_input : "@config  @theme brogrammer  @ <question>", -1, wbuf, 520);
    RECT r = { bx + 12, by, bx + bw - 12, by + 36 };
    DrawTextW(hdc, wbuf, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

static void up_win_paint_lightbox(HDC hdc, int w, int h) {
    if (!g_app.lightbox_open) return;
    UpPane* p = up_active_pane();
    if (!p || !p->img.active || !p->img.bgra) { g_app.lightbox_open = 0; return; }
    const UpTheme* t = up_cur_theme();
    up_win_fill_rect(hdc, 0, UP_TITLEBAR_H, w, h - UP_TITLEBAR_H, up_rgb_to_cref(t->bg_canvas));
    int zw = (p->img.width * g_app.lightbox_zoom) / 100;
    int zh = (p->img.height * g_app.lightbox_zoom) / 100;
    int ix = (w - zw) / 2;
    int iy = UP_TITLEBAR_H + (h - UP_TITLEBAR_H - zh) / 2;
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = p->img.width;
    bmi.bmiHeader.biHeight = -p->img.height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    StretchDIBits(hdc, ix, iy, zw, zh, 0, 0, p->img.width, p->img.height, p->img.bgra, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

static void up_win_paint_all(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT cr;
    GetClientRect(hwnd, &cr);
    int w = cr.right - cr.left;
    int h = cr.bottom - cr.top;
    if (w <= 0 || h <= 0) { EndPaint(hwnd, &ps); return; }
    g_win_w = w;
    g_win_h = h;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);

    const UpTheme* t = up_cur_theme();
    up_win_fill_rect(mem, 0, 0, w, h, up_rgb_to_cref(t->bg_canvas));

    up_win_layout_panes(w, h);
    up_win_paint_titlebar(mem, w);

    UpTab* tab = up_active_tab();
    if (tab) {
        for (int i = 0; i < tab->pane_count; i++) {
            if (tab->panes[i]) up_win_paint_pane(mem, tab->panes[i], i == tab->active_pane_idx, tab->pane_count > 1);
        }
    }

    up_win_paint_settings_drawer(mem, w, h);
    up_win_paint_at_bar(mem, w);
    up_win_paint_lightbox(mem, w, h);
    up_win_draw_agent_aura(mem, w, h);

    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

static void up_win_open_shell_popup(HWND hwnd, int sx, int sy) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    for (int i = 0; i < g_app.shell_count; i++) {
        wchar_t wn[96];
        MultiByteToWideChar(CP_UTF8, 0, g_app.shells[i].name, -1, wn, 96);
        UINT flags = MF_STRING | (i == g_app.default_shell ? MF_CHECKED : 0);
        AppendMenuW(menu, flags, (UINT_PTR)(1000 + i), wn);
    }
    SetForegroundWindow(hwnd);
    int sel = (int)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_LEFTALIGN | TPM_TOPALIGN, sx, sy, 0, hwnd, NULL);
    DestroyMenu(menu);
    if (sel >= 1000 && sel < 1000 + g_app.shell_count) {
        g_app.default_shell = sel - 1000;
        InvalidateRect(hwnd, NULL, FALSE);
    }
}

static void up_win_paste_clipboard(HWND hwnd) {
    UpPane* p = up_active_pane();
    if (!p || !OpenClipboard(hwnd)) return;

    /* 1. Clipboard image (CF_DIB) -> render inline inside terminal pane */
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
                EnterCriticalSection(&p->lock);
                if (p->img.bgra) free(p->img.bgra);
                p->img.bgra = bgra;
                p->img.width = iw;
                p->img.height = ih;
                p->img.active = 1;
                snprintf(p->img.caption, sizeof(p->img.caption), "clipboard-image (%dx%d)", iw, ih);
                LeaveCriticalSection(&p->lock);
                GlobalUnlock(hDib);
                CloseClipboard();
                InvalidateRect(hwnd, NULL, FALSE);
                return;
            }
        }
        if (bih) GlobalUnlock(hDib);
    }

    /* 2. Clipboard UTF-16 text -> write directly to ConPTY */
    HANDLE hTxt = GetClipboardData(CF_UNICODETEXT);
    if (hTxt) {
        const wchar_t* ws = (const wchar_t*)GlobalLock(hTxt);
        if (ws) {
            int need = WideCharToMultiByte(CP_UTF8, 0, ws, -1, NULL, 0, NULL, NULL);
            if (need > 1) {
                char* utf8 = (char*)malloc((size_t)need);
                if (utf8) {
                    WideCharToMultiByte(CP_UTF8, 0, ws, -1, utf8, need, NULL, NULL);
                    if (p->sid > 0) upkit_pty_write(p->sid, utf8);
                    free(utf8);
                }
            }
            GlobalUnlock(hTxt);
        }
    }
    CloseClipboard();
}

static int up_win_hit_titlebar_zone(int x, int y) {
    if (y < 0 || y >= UP_TITLEBAR_H) return 0;
    if (x >= g_app.close_x) return 6;
    if (x >= g_app.max_x) return 5;
    if (x >= g_app.min_x) return 4;
    if (x >= g_app.more_x && x < g_app.more_x + g_app.more_w) return 3;
    if (x >= g_app.plus_x && x < g_app.plus_x + g_app.plus_w) return 1;
    if (x >= g_app.shell_btn_x && x < g_app.shell_btn_x + g_app.shell_btn_w) return 2;
    for (int i = 0; i < g_app.tab_count; i++) {
        UpTab* tab = &g_app.tabs[i];
        if (x >= tab->tab_x && x < tab->tab_x + tab->tab_w) {
            if (x >= tab->tab_x + tab->tab_w - 24) return 200 + i;
            return 100 + i;
        }
    }
    return 0;
}

static void up_win_handle_drawer_click(HWND hwnd, int x, int y) {
    int dx = g_win_w - UP_DRAWER_W;
    int bw = (UP_DRAWER_W - 38) / 2;
    int ty = UP_TITLEBAR_H + 66;
    /* Theme prev/next row */
    if (y >= ty && y < ty + 28 && x >= dx + 16 && x < dx + UP_DRAWER_W - 16) {
        int next = (x < dx + UP_DRAWER_W / 2)
            ? (g_app.active_theme - 1 + g_app.theme_count) % g_app.theme_count
            : (g_app.active_theme + 1) % g_app.theme_count;
        up_apply_theme_idx(next);
        up_win_sync_dwm(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return;
    }
    /* Light/Dark & .colortheme row */
    int my = ty + 36;
    if (y >= my && y < my + 28) {
        if (x >= dx + 16 && x < dx + 16 + bw) {
            up_toggle_theme_mode();
            up_win_sync_dwm(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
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
                InvalidateRect(hwnd, NULL, FALSE);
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
                InvalidateRect(hwnd, NULL, FALSE);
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
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return;
    }
    /* Font size A- / A+ row */
    int fy = cy + 62;
    if (y >= fy && y < fy + 26) {
        if (x >= dx + 16 && x < dx + 16 + bw && g_app.font_size > 10) {
            g_app.font_size--;
            up_win_rebuild_fonts(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        } else if (x >= dx + 22 + bw && x < dx + 22 + bw * 2 && g_app.font_size < 28) {
            g_app.font_size++;
            up_win_rebuild_fonts(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
    }
}

static LRESULT CALLBACK up_win_wndproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            MARGINS m = { 0, 0, 1, 0 };
            DwmExtendFrameIntoClientArea(hwnd, &m);
            up_win_sync_dwm(hwnd);
            up_win_rebuild_fonts(hwnd);
            up_win_apply_icon(hwnd, g_app.app_icon_preset, g_app.custom_icon_path);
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
                if (up_win_hit_titlebar_zone(cpt.x, cpt.y) != 0) return HTCLIENT;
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
            g_win_w = LOWORD(lParam);
            g_win_h = HIWORD(lParam);
            up_win_layout_panes(g_win_w, g_win_h);
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case UP_WM_PTY_DATA:
            InvalidateRect(hwnd, NULL, FALSE);
            return 0;

        case WM_TIMER:
            if (wParam == UP_TIMER_AURA && g_app.agent_operating) {
                g_app.agent_pulse_phase++;
                if (g_app.agent_aura_ticks > 0) {
                    g_app.agent_aura_ticks--;
                    if (g_app.agent_aura_ticks == 0) g_app.agent_operating = 0;
                }
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;

        case WM_MOUSEMOVE: {
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            int z = up_win_hit_titlebar_zone(x, y);
            if (z != g_app.hover_zone) {
                g_app.hover_zone = z;
                InvalidateRect(hwnd, NULL, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            if (g_app.lightbox_open) {
                g_app.lightbox_open = 0;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            int z = up_win_hit_titlebar_zone(x, y);
            if (z == 6) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
            if (z == 5) { ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE); return 0; }
            if (z == 4) { ShowWindow(hwnd, SW_MINIMIZE); return 0; }
            if (z == 3) { g_app.settings_open = !g_app.settings_open; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (z == 1) {
                up_create_tab(g_app.default_shell, 100, 30);
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (z == 2) {
                POINT pt = { g_app.shell_btn_x, UP_TITLEBAR_H };
                ClientToScreen(hwnd, &pt);
                up_win_open_shell_popup(hwnd, pt.x, pt.y);
                return 0;
            }
            if (z >= 200 && z < 200 + g_app.tab_count) {
                up_close_tab_idx(z - 200);
                if (g_app.tab_count == 0) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (z >= 100 && z < 100 + g_app.tab_count) {
                g_app.active_tab = z - 100;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (g_app.settings_open && x >= g_win_w - UP_DRAWER_W && y >= UP_TITLEBAR_H) {
                up_win_handle_drawer_click(hwnd, x, y);
                return 0;
            }
            /* Focus clicked split pane or open inline image lightbox */
            UpTab* tab = up_active_tab();
            if (tab) {
                for (int i = 0; i < tab->pane_count; i++) {
                    UpPane* p = tab->panes[i];
                    if (p && x >= p->rect_x && x < p->rect_x + p->rect_w && y >= p->rect_y && y < p->rect_y + p->rect_h) {
                        tab->active_pane_idx = i;
                        if (p->img.active && x >= p->rect_x + p->rect_w - 340 && y >= p->rect_y + p->rect_h - 200) {
                            g_app.lightbox_open = 1;
                            g_app.lightbox_zoom = 100;
                        }
                        InvalidateRect(hwnd, NULL, FALSE);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_RBUTTONDOWN: {
            int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            int z = up_win_hit_titlebar_zone(x, y);
            if (z == 2 || z == 1) {
                POINT pt = { x, UP_TITLEBAR_H };
                ClientToScreen(hwnd, &pt);
                up_win_open_shell_popup(hwnd, pt.x, pt.y);
                return 0;
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (g_app.lightbox_open) {
                g_app.lightbox_zoom += (delta > 0 ? 25 : -25);
                if (g_app.lightbox_zoom < 25) g_app.lightbox_zoom = 25;
                if (g_app.lightbox_zoom > 400) g_app.lightbox_zoom = 400;
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            UpPane* p = up_active_pane();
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

        case WM_KEYDOWN: {
            int ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            int shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (wParam == VK_ESCAPE) {
                if (g_app.lightbox_open) { g_app.lightbox_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (g_app.at_bar_open) { g_app.at_bar_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
                if (g_app.settings_open) { g_app.settings_open = 0; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            }
            if (ctrl && !shift && wParam == 'T') { up_mem_record("keybind", "tab:new"); up_create_tab(g_app.default_shell, 100, 30); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == 'W') { up_mem_record("keybind", "pane:close"); if (up_close_active_pane() == 0) PostMessageW(hwnd, WM_CLOSE, 0, 0); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == 'D') { up_mem_record("keybind", "pane:splitRight"); up_split_active_tab(0, 60, 30); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && shift && wParam == 'D')  { up_mem_record("keybind", "pane:splitDown"); up_split_active_tab(1, 100, 15); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && wParam == VK_OEM_COMMA)  { g_app.settings_open = !g_app.settings_open; InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && shift && wParam == 'L')  { up_toggle_theme_mode(); up_win_sync_dwm(hwnd); InvalidateRect(hwnd, NULL, FALSE); return 0; }
            if (ctrl && !shift && wParam == 'K') {
                g_app.at_bar_open = !g_app.at_bar_open;
                if (g_app.at_bar_open) { g_app.at_input[0] = '@'; g_app.at_input[1] = '\0'; g_app.at_input_len = 1; }
                InvalidateRect(hwnd, NULL, FALSE);
                return 0;
            }
            if (ctrl && wParam == 'V') { up_win_paste_clipboard(hwnd); return 0; }

            if (g_app.at_bar_open) {
                if (wParam == VK_RETURN) {
                    g_app.at_bar_open = 0;
                    up_handle_at_command(g_app.at_input, 100, 30);
                    up_win_sync_dwm(hwnd);
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                if (wParam == VK_BACK && g_app.at_input_len > 0) {
                    g_app.at_input[--g_app.at_input_len] = '\0';
                    InvalidateRect(hwnd, NULL, FALSE);
                    return 0;
                }
                return 0;
            }

            /* Direct zero-overhead VT100 control keys to active ConPTY */
            UpPane* p = up_active_pane();
            if (!p || p->sid <= 0) return 0;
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
                upkit_pty_write(p->sid, seq);
                return 0;
            }
            return 0;
        }

        case WM_CHAR: {
            wchar_t wc = (wchar_t)wParam;
            if (g_app.at_bar_open) {
                if (wc >= 32 && g_app.at_input_len < (int)sizeof(g_app.at_input) - 4) {
                    char utf8[8] = {0};
                    int n = WideCharToMultiByte(CP_UTF8, 0, &wc, 1, utf8, sizeof(utf8) - 1, NULL, NULL);
                    if (n > 0) {
                        memcpy(g_app.at_input + g_app.at_input_len, utf8, (size_t)n);
                        g_app.at_input_len += n;
                        g_app.at_input[g_app.at_input_len] = '\0';
                        InvalidateRect(hwnd, NULL, FALSE);
                    }
                }
                return 0;
            }
            /* Skip shortcut control chars already handled in WM_KEYDOWN */
            if (wc == 20 || wc == 23 || wc == 4 || wc == 11 || wc == 22) return 0;
            UpPane* p = up_active_pane();
            if (!p || p->sid <= 0) return 0;
            if (wc == 8) { upkit_pty_write(p->sid, "\x7f"); return 0; }
            char utf8[8] = {0};
            int n = WideCharToMultiByte(CP_UTF8, 0, &wc, 1, utf8, sizeof(utf8) - 1, NULL, NULL);
            if (n > 0) {
                utf8[n] = '\0';
                upkit_pty_write(p->sid, utf8);
            }
            return 0;
        }

        case WM_DESTROY:
            KillTimer(hwnd, UP_TIMER_AURA);
            up_app_shutdown_all();
            if (g_win_icon) { DestroyIcon(g_win_icon); g_win_icon = NULL; }
            if (g_font_ui) { DeleteObject(g_font_ui); g_font_ui = NULL; }
            if (g_font_ui_sm) { DeleteObject(g_font_ui_sm); g_font_ui_sm = NULL; }
            if (g_font_mono) { DeleteObject(g_font_mono); g_font_mono = NULL; }
            if (g_font_mono_b) { DeleteObject(g_font_mono_b); g_font_mono_b = NULL; }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void up_win_enable_dpi_and_hide_explorer_console(int hide_console) {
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
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = up_win_wndproc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"UptermNonClientIslandWindow";
    RegisterClassExW(&wc);

    wchar_t wtitle[128];
    MultiByteToWideChar(CP_UTF8, 0, (title && title[0]) ? title : "upterm", -1, wtitle, 128);
    int w = (int)(width > 400 ? width : 1120);
    int h = (int)(height > 300 ? height : 720);

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW, wc.lpszClassName, wtitle,
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) return -1;
    g_win_hwnd = hwnd;
    g_app.on_notify = up_win_notify;
    g_app.notify_userdata = hwnd;

    up_create_tab(g_app.default_shell, 110, 32);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
    InvalidateRect(hwnd, NULL, FALSE);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    g_win_hwnd = NULL;
    return 0;
}

/* Automated native Win32 NonClientIslandWindow + ConPTY direct I/O smoke test (zero HTTP) */
static int64_t upkit_win32_smoke_test(void) {
    up_win_enable_dpi_and_hide_explorer_console(0);
    HINSTANCE hInst = GetModuleHandleW(NULL);
    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = up_win_wndproc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"UptermNonClientIslandSmoke";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"upterm-smoke",
        WS_OVERLAPPEDWINDOW, 100, 100, 1000, 640,
        NULL, NULL, hInst, NULL
    );
    if (!hwnd) return -1;
    g_win_hwnd = hwnd;
    g_app.on_notify = up_win_notify;
    g_app.notify_userdata = hwnd;

    /* Create real tab + direct ConPTY */
    up_create_tab(g_app.default_shell, 100, 30);
    up_win_layout_panes(1000, 640);

    /* Paint once so titlebar hit-test rects are populated */
    HDC hdc = GetDC(hwnd);
    if (hdc) {
        up_win_paint_titlebar(hdc, 1000);
        ReleaseDC(hwnd, hdc);
    }

    /* Verify Microsoft Terminal WM_NCHITTEST behavior: HTCAPTION on drag bar, HTCLIENT on controls */
    RECT wr;
    GetWindowRect(hwnd, &wr);
    POINT drag_pt = { g_app.more_x - 30, 18 };
    ClientToScreen(hwnd, &drag_pt);
    LRESULT ht_drag = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(drag_pt.x, drag_pt.y));

    POINT plus_pt = { g_app.plus_x + 10, 18 };
    ClientToScreen(hwnd, &plus_pt);
    LRESULT ht_plus = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(plus_pt.x, plus_pt.y));

    POINT shell_pt = { g_app.shell_btn_x + 10, 18 };
    ClientToScreen(hwnd, &shell_pt);
    LRESULT ht_shell = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(shell_pt.x, shell_pt.y));

    POINT more_pt = { g_app.more_x + 10, 18 };
    ClientToScreen(hwnd, &more_pt);
    LRESULT ht_more = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(more_pt.x, more_pt.y));

    /* Verify direct in-process ConPTY write -> VT100 screen grid (zero HTTP!) */
    UpPane* p = up_active_pane();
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
    DestroyWindow(hwnd);
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    UnregisterClassW(wc.lpszClassName, hInst);
    g_win_hwnd = NULL;
    return ok ? 0 : (echoed ? -2 : -3);
}

#endif /* UPKIT_WINDOWS */
#endif /* UPKIT_WIN32_GUI_H */
