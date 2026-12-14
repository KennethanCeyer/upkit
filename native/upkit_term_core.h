/*
 * upkit_term_core.h - Zero-HTTP, in-process native VT100 terminal, workspace, theme,
 *                     @ command, local LLM agent + 5s session memory, and guardrail engine.
 *
 * Shared directly by Win32 (DWM + ConPTY), Linux (GTK3 + Cairo + forkpty), and macOS hosts.
 */
#ifndef UPKIT_TERM_CORE_H
#define UPKIT_TERM_CORE_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include <time.h>
#if !defined(UPKIT_WINDOWS)
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/time.h>
#endif

/* Forward declarations of PTY primitives implemented in upkit_native.c */
extern int64_t upkit_pty_spawn(const char* shell_cmd, const char* cwd);
extern int64_t upkit_pty_write(int64_t sid, const char* data);
extern const char* upkit_pty_read(int64_t sid);
extern int64_t upkit_pty_resize(int64_t sid, int64_t cols, int64_t rows);
extern int64_t upkit_pty_is_alive(int64_t sid);
extern int64_t upkit_pty_close(int64_t sid);

#define UP_MAX_THEMES    64
#define UP_MAX_SHELLS    16
#define UP_MAX_TABS      16
#define UP_MAX_PANES     8
#define UP_MAX_WINDOWS   12
#define UP_VT_MAX_COLS   240
#define UP_VT_MAX_ROWS   96
#define UP_VT_SCROLLBACK 600
#define UP_MEM_CAP       8192
#define UP_PANE_HDR_H    20

typedef struct {
    char id[64];
    char name[64];
    int is_dark;
    uint32_t bg_canvas;
    uint32_t bg_subtle;
    uint32_t bg_elevated;
    uint32_t bg_active;
    uint32_t text_primary;
    uint32_t text_secondary;
    uint32_t term_bg;
    uint32_t term_fg;
} UpTheme;

typedef struct {
    char id[64];
    char name[64];
    char command[512];
    int icon_kind; /* 0=terminal, 1=windows, 2=ubuntu, 3=zsh */
    int is_default;
} UpShell;

typedef struct {
    uint32_t ch;
    uint32_t fg;
    uint32_t bg;
    uint8_t bold;
} UpCell;

typedef struct {
    int cols;
    int rows;
    int cur_col;
    int cur_row;
    int show_cursor;
    uint32_t cur_fg;
    uint32_t cur_bg;
    uint32_t def_fg;
    uint32_t def_bg;
    uint8_t cur_bold;
    uint8_t cur_inv;

    /* VT parser state */
    int esc_state; /* 0=normal, 1=ESC, 2=CSI, 3=OSC, 4=OSC_ESC, 5=CHARSET */
    char csi_buf[64];
    int csi_len;
    char osc_buf[256];
    int osc_len;
    uint32_t utf8_cp;
    int utf8_rem;

    /* Screen cells & scrollback */
    UpCell* cells;       /* rows * cols */
    UpCell* scrollback;  /* UP_VT_SCROLLBACK * UP_VT_MAX_COLS */
    int sb_head;
    int sb_count;
    int scroll_offset;   /* 0 = bottom (live) */
    char title[128];
} UpVt;

#define UP_MAX_INLINE_IMGS 12
#define UP_MAX_CLIP_HIST   32
#define UP_MAX_CLIP_IMGS   4
#define UP_MAX_CMD_HIST    128
#define UP_MAX_SEARCH_HITS 256

typedef struct {
    int active;
    int width;
    int height;
    int anchor_row;
    int anchor_col;
    uint32_t* bgra;
    char caption[128];
} UpInlineImage;

typedef struct {
    int row;
    int col_start;
    int col_end;
} UpSearchHit;

typedef struct {
    int in_use;
    char text[2048];
    int img_count;
    UpInlineImage imgs[UP_MAX_CLIP_IMGS];
    char time_label[16];
} UpClipEntry;

typedef struct {
    int in_use;
    int id;
    char title[128];
    int icon_kind;
    int64_t sid;
    UpVt vt;
    UpInlineImage imgs[UP_MAX_INLINE_IMGS];
    int img_count;
    int lightbox_img_idx;
    /* Selection (drag or Shift+Arrows) */
    int sel_active;
    int sel_dragging;
    int sel_r0, sel_c0, sel_r1, sel_c1;
    /* Live typed line buffer for built-in autosuggestion, inline @ commands, & command history */
    char cur_input[256];
    int cur_input_len;
    int inline_at_active;
    char inline_at_buf[256];
    int inline_at_len;
    int inline_at_sel;
    int swallow_next_cr;
    /* Ctrl+hover URL / file path highlight */
    int hover_link_row;
    int hover_link_c0;
    int hover_link_c1;
    char hover_link_url[512];
    int rect_x, rect_y, rect_w, rect_h;
    int reader_stop;
#if defined(UPKIT_WINDOWS)
    HANDLE reader_thread;
    CRITICAL_SECTION lock;
#else
    pthread_t reader_thread;
    pthread_mutex_t lock;
#endif
} UpPane;

typedef struct {
    int in_use;
    int id;
    char title[128];
    int icon_kind;
    int split_vertical; /* 0 = horizontal (side-by-side), 1 = vertical (top-bottom) */
    int pane_count;
    int active_pane_idx;
    UpPane* panes[UP_MAX_PANES];
    int tab_x, tab_w;
} UpTab;

typedef enum {
    UP_DRAG_NONE = 0,
    UP_DRAG_TAB  = 1,
    UP_DRAG_PANE = 2
} UpDragKind;

typedef enum {
    UP_DROP_NONE    = 0,
    UP_DROP_TABBAR  = 1,
    UP_DROP_LEFT    = 2,
    UP_DROP_RIGHT   = 3,
    UP_DROP_TOP     = 4,
    UP_DROP_BOTTOM  = 5,
    UP_DROP_CENTER  = 6,
    UP_DROP_DETACH  = 7
} UpDropZone;

typedef struct {
    int pending;
    int active;
    UpDragKind kind;
    int src_win_idx;
    int src_tab_idx;
    int src_pane_idx;
    int prev_active_tab;
    int start_x, start_y;
    int cur_screen_x, cur_screen_y;
    int cur_client_x, cur_client_y;
    char label[128];
    int icon_kind;
    /* Live drop target */
    int dst_win_idx;
    int dst_pane_idx;
    int dst_tab_insert_idx;
    UpDropZone drop_zone;
    int preview_x, preview_y, preview_w, preview_h;
} UpDragState;

typedef struct {
    int in_use;
    int id;
    UpTab tabs[UP_MAX_TABS];
    int tab_count;
    int active_tab;
    int win_w;
    int win_h;
    int settings_open;
    int theme_dd_open;
    int theme_dd_scroll;
    int theme_dd_hover;
    int zoomed_pane_active;
    int shell_menu_open;
    int shell_menu_x;
    int shell_menu_hover;
    int lightbox_open;
    int lightbox_zoom;
    int clip_open;
    int clip_sel;
    int search_open;
    int fzf_open;
    /* Hit-test layout rects in titlebar (populated on paint) */
    int plus_x, plus_w;
    int shell_btn_x, shell_btn_w;
    int more_x, more_w;
    int min_x, max_x, close_x, cap_btn_w;
    int hover_zone;
    /* Native OS window handles */
    void* os_win;
    void* os_view;
} UpWindow;

#define UP_AGENT_MODEL_COUNT 5

typedef struct {
    const char* id;
    const char* name;
    const char* size;
    const char* note;
} UpAgentModel;

static const UpAgentModel g_agent_models[UP_AGENT_MODEL_COUNT] = {
    { "gemma3:1b",   "Gemma 3 1B",   "815 MB", "Google open-weight, fastest CLI response (Recommended)" },
    { "gemma3:4b",   "Gemma 3 4B",   "3.3 GB", "Google open-weight, stronger multi-step reasoning" },
    { "llama3.2:1b", "Llama 3.2 1B", "1.3 GB", "Meta lightweight local shell assistant" },
    { "llama3.2:3b", "Llama 3.2 3B", "2.0 GB", "Meta balanced scripting and diagnostics" },
    { "phi4-mini",   "Phi-4 Mini",   "2.5 GB", "Microsoft 3.8B structured command generation" }
};

typedef struct {
    UpTheme themes[UP_MAX_THEMES];
    int theme_count;
    int active_theme;

    UpShell shells[UP_MAX_SHELLS];
    int shell_count;
    int default_shell;

    UpWindow windows[UP_MAX_WINDOWS];
    int active_win_idx;
    int next_id;

    int font_size;
    int app_icon_preset; /* 0=up-mark, 1=terminal-box, 2=window, 3=ubuntu */
    char custom_icon_path[512];
    char initial_cwd[512];

    int alt_hints_visible;
    int at_bar_open;
    char at_input[512];
    int at_input_len;

    /* Clipboard History (Alt+Shift+V, newest at index 0) */
    UpClipEntry clip_history[UP_MAX_CLIP_HIST];
    int clip_count;

    /* Terminal Search (Ctrl+F) */
    char search_query[128];
    int search_len;
    UpSearchHit search_hits[UP_MAX_SEARCH_HITS];
    int search_hit_count;
    int search_active_idx;

    /* fzf-style Fuzzy Command History Search (Ctrl+Shift+F) + Auto-suggestion */
    char cmd_history[UP_MAX_CMD_HIST][256];
    int cmd_hist_count;
    char fzf_query[128];
    int fzf_len;
    int fzf_indices[UP_MAX_CMD_HIST];
    int fzf_match_count;
    int fzf_sel;
    char last_opened_link[512];

    /* Local LLM agent + interactive consent + guardrail config + live streaming HUD + 5s session context */
    int agent_ready;
    int agent_operating;
    int agent_streaming;
    int agent_cancel_req;
    int agent_ollama_connected;
    int agent_pulse_phase;
    int agent_aura_ticks;
    int agent_consent_open;
    int agent_model_sel;
    int agent_terms_accepted;
    int agent_config_open;
    int guard_block_force;
    int guard_block_drop;
    int guard_block_network;
    int guard_allow_exec;
    char agent_model_id[64];
    int agent_hud_open;
    char agent_hud_title[128];
    char agent_hud_text[4096];
    size_t agent_hud_len;
    char pending_question[512];
    char session_mem[UP_MEM_CAP];
    size_t session_mem_len;
    int64_t session_start_ms;
    int last_time_bucket;
#if defined(UPKIT_WINDOWS)
    CRITICAL_SECTION agent_lock;
    int agent_lock_init;
#else
    pthread_mutex_t agent_lock;
    int agent_lock_init;
#endif

    /* Global cross-window tab / split-pane drag & docking state */
    UpDragState drag;

    /* Host callbacks */
    void (*on_notify)(void* userdata);
    void* notify_userdata;
    int (*on_spawn_window)(int win_idx, int screen_x, int screen_y, int w, int h);
    void (*on_close_window)(int win_idx);
} UpAppState;

static UpAppState g_app;

static int up_open_window_count(void) {
    int c = 0;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) if (g_app.windows[i].in_use) c++;
    return c;
}

static int up_win_alloc(int w, int h) {
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (!g_app.windows[i].in_use) {
            memset(&g_app.windows[i], 0, sizeof(UpWindow));
            g_app.windows[i].in_use = 1;
            g_app.windows[i].id = ++g_app.next_id;
            g_app.windows[i].win_w = w > 400 ? w : 1120;
            g_app.windows[i].win_h = h > 300 ? h : 720;
            g_app.windows[i].lightbox_zoom = 100;
            g_app.windows[i].theme_dd_hover = -1;
            g_app.windows[i].shell_menu_hover = -1;
            g_app.active_win_idx = i;
            return i;
        }
    }
    return -1;
}

static UpWindow* up_win_at(int idx) {
    if (idx < 0 || idx >= UP_MAX_WINDOWS || !g_app.windows[idx].in_use) return NULL;
    return &g_app.windows[idx];
}

static UpWindow* up_active_win(void) {
    UpWindow* w = up_win_at(g_app.active_win_idx);
    if (w) return w;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use) { g_app.active_win_idx = i; return &g_app.windows[i]; }
    }
    int idx = up_win_alloc(1120, 720);
    return idx >= 0 ? &g_app.windows[idx] : NULL;
}

static int up_win_find_by_os(void* os_win) {
    if (!os_win) return -1;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use && g_app.windows[i].os_win == os_win) return i;
    }
    return -1;
}

static uint32_t up_parse_hex(const char* hex, uint32_t fallback) {
    if (!hex || !hex[0]) return fallback;
    if (hex[0] == '#') hex++;
    if (strlen(hex) < 6) return fallback;
    unsigned int v = 0;
    if (sscanf(hex, "%6x", &v) == 1) return (uint32_t)(v & 0xFFFFFFu);
    return fallback;
}

static int64_t up_now_ms(void) {
#if defined(UPKIT_WINDOWS)
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000LL);
#endif
}

static const UpTheme* up_cur_theme(void) {
    static const UpTheme fallback = {
        "sungmin-dark", "Sungmin Dark", 1,
        0x0B0B0C, 0x141416, 0x1D1D20, 0x27272B,
        0xF4F4F5, 0xA1A1AA, 0x0B0B0C, 0xF4F4F5
    };
    if (g_app.theme_count <= 0) return &fallback;
    if (g_app.active_theme < 0 || g_app.active_theme >= g_app.theme_count) return &g_app.themes[0];
    return &g_app.themes[g_app.active_theme];
}

static uint32_t up_ansi_color(int idx, int is_dark) {
    static const uint32_t dark16[16] = {
        0x18181B, 0xEF4444, 0x22C55E, 0xEAB308, 0x3B82F6, 0xA855F7, 0x06B6D4, 0xE4E4E7,
        0x71717A, 0xF87171, 0x4ADE80, 0xFACC15, 0x60A5FA, 0xC084FC, 0x22D3EE, 0xFFFFFF
    };
    static const uint32_t light16[16] = {
        0x18181B, 0xDC2626, 0x16A34A, 0xCA8A04, 0x2563EB, 0x9333EA, 0x0891B2, 0x52525B,
        0x71717A, 0xEF4444, 0x22C55E, 0xEAB308, 0x3B82F6, 0xA855F7, 0x06B6D4, 0x111113
    };
    if (idx < 0) idx = 0;
    if (idx < 16) return is_dark ? dark16[idx] : light16[idx];
    if (idx < 232) {
        int c = idx - 16;
        int r = (c / 36) ? ((c / 36) * 40 + 55) : 0;
        int g = ((c / 6) % 6) ? (((c / 6) % 6) * 40 + 55) : 0;
        int b = (c % 6) ? ((c % 6) * 40 + 55) : 0;
        return (uint32_t)((r << 16) | (g << 8) | b);
    }
    int g = (idx - 232) * 10 + 8;
    return (uint32_t)((g << 16) | (g << 8) | g);
}

static void up_vt_clear_cell(UpCell* c, uint32_t fg, uint32_t bg) {
    c->ch = ' ';
    c->fg = fg;
    c->bg = bg;
    c->bold = 0;
}

static void up_vt_init(UpVt* vt, int cols, int rows, uint32_t fg, uint32_t bg) {
    memset(vt, 0, sizeof(*vt));
    vt->cols = cols > 20 ? (cols < UP_VT_MAX_COLS ? cols : UP_VT_MAX_COLS) : 80;
    vt->rows = rows > 4 ? (rows < UP_VT_MAX_ROWS ? rows : UP_VT_MAX_ROWS) : 24;
    vt->show_cursor = 1;
    vt->def_fg = vt->cur_fg = fg;
    vt->def_bg = vt->cur_bg = bg;
    vt->cells = (UpCell*)calloc((size_t)(UP_VT_MAX_ROWS * UP_VT_MAX_COLS), sizeof(UpCell));
    vt->scrollback = (UpCell*)calloc((size_t)(UP_VT_SCROLLBACK * UP_VT_MAX_COLS), sizeof(UpCell));
    for (int i = 0; i < UP_VT_MAX_ROWS * UP_VT_MAX_COLS; i++) {
        up_vt_clear_cell(&vt->cells[i], fg, bg);
    }
}

static void up_vt_free(UpVt* vt) {
    if (vt->cells) { free(vt->cells); vt->cells = NULL; }
    if (vt->scrollback) { free(vt->scrollback); vt->scrollback = NULL; }
}

static void up_vt_apply_theme_defaults(UpVt* vt, uint32_t old_fg, uint32_t old_bg, uint32_t new_fg, uint32_t new_bg) {
    if (!vt->cells) return;
    for (int i = 0; i < UP_VT_MAX_ROWS * UP_VT_MAX_COLS; i++) {
        if (vt->cells[i].fg == old_fg) vt->cells[i].fg = new_fg;
        if (vt->cells[i].bg == old_bg) vt->cells[i].bg = new_bg;
    }
    if (vt->scrollback) {
        for (int i = 0; i < UP_VT_SCROLLBACK * UP_VT_MAX_COLS; i++) {
            if (vt->scrollback[i].fg == old_fg) vt->scrollback[i].fg = new_fg;
            if (vt->scrollback[i].bg == old_bg) vt->scrollback[i].bg = new_bg;
        }
    }
    if (vt->cur_fg == old_fg) vt->cur_fg = new_fg;
    if (vt->cur_bg == old_bg) vt->cur_bg = new_bg;
    vt->def_fg = new_fg;
    vt->def_bg = new_bg;
}

static void up_vt_scroll_up(UpVt* vt) {
    if (!vt->cells || !vt->scrollback) return;
    int dst_row = vt->sb_head;
    UpCell* dst = &vt->scrollback[dst_row * UP_VT_MAX_COLS];
    for (int c = 0; c < UP_VT_MAX_COLS; c++) {
        if (c < vt->cols) dst[c] = vt->cells[c];
        else up_vt_clear_cell(&dst[c], vt->def_fg, vt->def_bg);
    }
    vt->sb_head = (vt->sb_head + 1) % UP_VT_SCROLLBACK;
    if (vt->sb_count < UP_VT_SCROLLBACK) vt->sb_count++;

    for (int r = 0; r < vt->rows - 1; r++) {
        memcpy(&vt->cells[r * UP_VT_MAX_COLS], &vt->cells[(r + 1) * UP_VT_MAX_COLS],
               (size_t)UP_VT_MAX_COLS * sizeof(UpCell));
    }
    UpCell* last = &vt->cells[(vt->rows - 1) * UP_VT_MAX_COLS];
    for (int c = 0; c < UP_VT_MAX_COLS; c++) up_vt_clear_cell(&last[c], vt->def_fg, vt->def_bg);
}

static void up_vt_newline(UpVt* vt) {
    vt->cur_row++;
    if (vt->cur_row >= vt->rows) {
        vt->cur_row = vt->rows - 1;
        up_vt_scroll_up(vt);
    }
}

static void up_vt_put_cp(UpVt* vt, uint32_t cp) {
    if (!vt->cells) return;
    if (vt->cur_col >= vt->cols) {
        vt->cur_col = 0;
        up_vt_newline(vt);
    }
    UpCell* cell = &vt->cells[vt->cur_row * UP_VT_MAX_COLS + vt->cur_col];
    cell->ch = cp;
    cell->fg = vt->cur_inv ? vt->cur_bg : vt->cur_fg;
    cell->bg = vt->cur_inv ? vt->cur_fg : vt->cur_bg;
    cell->bold = vt->cur_bold;
    vt->cur_col++;
}

static void up_vt_handle_sgr(UpVt* vt, const int* p, int np) {
    int is_dark = up_cur_theme()->is_dark;
    if (np == 0) {
        vt->cur_fg = vt->def_fg; vt->cur_bg = vt->def_bg; vt->cur_bold = 0; vt->cur_inv = 0;
        return;
    }
    for (int i = 0; i < np; i++) {
        int v = p[i];
        if (v == 0) { vt->cur_fg = vt->def_fg; vt->cur_bg = vt->def_bg; vt->cur_bold = 0; vt->cur_inv = 0; }
        else if (v == 1) vt->cur_bold = 1;
        else if (v == 22) vt->cur_bold = 0;
        else if (v == 7) vt->cur_inv = 1;
        else if (v == 27) vt->cur_inv = 0;
        else if (v >= 30 && v <= 37) vt->cur_fg = up_ansi_color(v - 30 + (vt->cur_bold ? 8 : 0), is_dark);
        else if (v == 39) vt->cur_fg = vt->def_fg;
        else if (v >= 40 && v <= 47) vt->cur_bg = up_ansi_color(v - 40, is_dark);
        else if (v == 49) vt->cur_bg = vt->def_bg;
        else if (v >= 90 && v <= 97) vt->cur_fg = up_ansi_color(v - 90 + 8, is_dark);
        else if (v >= 100 && v <= 107) vt->cur_bg = up_ansi_color(v - 100 + 8, is_dark);
        else if ((v == 38 || v == 48) && i + 2 < np && p[i + 1] == 5) {
            uint32_t col = up_ansi_color(p[i + 2], is_dark);
            if (v == 38) vt->cur_fg = col; else vt->cur_bg = col;
            i += 2;
        } else if ((v == 38 || v == 48) && i + 4 < np && p[i + 1] == 2) {
            uint32_t col = (uint32_t)(((p[i + 2] & 0xFF) << 16) | ((p[i + 3] & 0xFF) << 8) | (p[i + 4] & 0xFF));
            if (v == 38) vt->cur_fg = col; else vt->cur_bg = col;
            i += 4;
        }
    }
}

static void up_vt_handle_csi(UpVt* vt, char final_ch) {
    int params[16];
    int np = 0;
    int priv = (vt->csi_len > 0 && vt->csi_buf[0] == '?');
    int i = priv ? 1 : 0;
    int cur = -1;
    for (; i < vt->csi_len && np < 16; i++) {
        char c = vt->csi_buf[i];
        if (c >= '0' && c <= '9') {
            if (cur < 0) cur = 0;
            cur = cur * 10 + (c - '0');
        } else if (c == ';') {
            params[np++] = (cur < 0) ? 0 : cur;
            cur = -1;
        }
    }
    if (cur >= 0 && np < 16) params[np++] = cur;
    int p0 = (np > 0 && params[0] > 0) ? params[0] : 1;
    int p1 = (np > 1 && params[1] > 0) ? params[1] : 1;

    if (priv) {
        if (final_ch == 'h' || final_ch == 'l') {
            int on = (final_ch == 'h');
            for (int k = 0; k < np; k++) {
                if (params[k] == 25) vt->show_cursor = on;
            }
        }
        return;
    }

    switch (final_ch) {
        case 'm': up_vt_handle_sgr(vt, params, np); break;
        case 'A': vt->cur_row -= p0; if (vt->cur_row < 0) vt->cur_row = 0; break;
        case 'B': vt->cur_row += p0; if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1; break;
        case 'C': vt->cur_col += p0; if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1; break;
        case 'D': vt->cur_col -= p0; if (vt->cur_col < 0) vt->cur_col = 0; break;
        case 'G': vt->cur_col = p0 - 1; if (vt->cur_col < 0) vt->cur_col = 0; if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1; break;
        case 'H':
        case 'f':
            vt->cur_row = p0 - 1;
            vt->cur_col = p1 - 1;
            if (vt->cur_row < 0) vt->cur_row = 0;
            if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1;
            if (vt->cur_col < 0) vt->cur_col = 0;
            if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1;
            break;
        case 'J': {
            int mode = (np > 0) ? params[0] : 0;
            if (mode == 2 || mode == 3) {
                for (int r = 0; r < vt->rows; r++)
                    for (int c = 0; c < vt->cols; c++)
                        up_vt_clear_cell(&vt->cells[r * UP_VT_MAX_COLS + c], vt->def_fg, vt->def_bg);
                if (mode == 2) { vt->cur_row = 0; vt->cur_col = 0; }
            } else if (mode == 0) {
                for (int c = vt->cur_col; c < vt->cols; c++)
                    up_vt_clear_cell(&vt->cells[vt->cur_row * UP_VT_MAX_COLS + c], vt->def_fg, vt->def_bg);
                for (int r = vt->cur_row + 1; r < vt->rows; r++)
                    for (int c = 0; c < vt->cols; c++)
                        up_vt_clear_cell(&vt->cells[r * UP_VT_MAX_COLS + c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'K': {
            int mode = (np > 0) ? params[0] : 0;
            int start = (mode == 0) ? vt->cur_col : 0;
            int end = (mode == 1) ? (vt->cur_col + 1) : vt->cols;
            if (end > vt->cols) end = vt->cols;
            for (int c = start; c < end; c++)
                up_vt_clear_cell(&vt->cells[vt->cur_row * UP_VT_MAX_COLS + c], vt->def_fg, vt->def_bg);
            break;
        }
        case 'X': {
            for (int c = vt->cur_col; c < vt->cur_col + p0 && c < vt->cols; c++)
                up_vt_clear_cell(&vt->cells[vt->cur_row * UP_VT_MAX_COLS + c], vt->def_fg, vt->def_bg);
            break;
        }
        default: break;
    }
}

static void up_vt_feed(UpVt* vt, const char* data, size_t len) {
    if (!vt || !vt->cells || !data) return;
    vt->scroll_offset = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char b = (unsigned char)data[i];
        if (vt->esc_state == 1) {
            if (b == '[') { vt->esc_state = 2; vt->csi_len = 0; }
            else if (b == ']') { vt->esc_state = 3; vt->osc_len = 0; }
            else if (b == '(' || b == ')') { vt->esc_state = 5; }
            else { vt->esc_state = 0; }
            continue;
        }
        if (vt->esc_state == 5) { vt->esc_state = 0; continue; }
        if (vt->esc_state == 2) {
            if (b >= 0x40 && b <= 0x7E) {
                vt->csi_buf[vt->csi_len] = '\0';
                up_vt_handle_csi(vt, (char)b);
                vt->esc_state = 0;
            } else if (vt->csi_len < (int)sizeof(vt->csi_buf) - 1) {
                vt->csi_buf[vt->csi_len++] = (char)b;
            }
            continue;
        }
        if (vt->esc_state == 3) {
            if (b == 0x07) {
                vt->osc_buf[vt->osc_len] = '\0';
                if ((vt->osc_buf[0] == '0' || vt->osc_buf[0] == '2') && vt->osc_buf[1] == ';') {
                    snprintf(vt->title, sizeof(vt->title), "%s", vt->osc_buf + 2);
                }
                vt->esc_state = 0;
            } else if (b == 0x1B) {
                vt->esc_state = 4;
            } else if (vt->osc_len < (int)sizeof(vt->osc_buf) - 1) {
                vt->osc_buf[vt->osc_len++] = (char)b;
            }
            continue;
        }
        if (vt->esc_state == 4) {
            vt->osc_buf[vt->osc_len] = '\0';
            if ((vt->osc_buf[0] == '0' || vt->osc_buf[0] == '2') && vt->osc_buf[1] == ';') {
                snprintf(vt->title, sizeof(vt->title), "%s", vt->osc_buf + 2);
            }
            vt->esc_state = 0;
            continue;
        }

        if (b == 0x1B) { vt->esc_state = 1; vt->utf8_rem = 0; continue; }
        if (b == '\r') { vt->cur_col = 0; continue; }
        if (b == '\n') { up_vt_newline(vt); continue; }
        if (b == '\b') { if (vt->cur_col > 0) vt->cur_col--; continue; }
        if (b == '\t') { int next = (vt->cur_col + 8) & ~7; vt->cur_col = next < vt->cols ? next : vt->cols - 1; continue; }
        if (b < 0x20) continue;

        if (vt->utf8_rem > 0) {
            if ((b & 0xC0) == 0x80) {
                vt->utf8_cp = (vt->utf8_cp << 6) | (b & 0x3F);
                vt->utf8_rem--;
                if (vt->utf8_rem == 0) up_vt_put_cp(vt, vt->utf8_cp);
            } else {
                vt->utf8_rem = 0;
            }
            continue;
        }
        if (b < 0x80) {
            up_vt_put_cp(vt, (uint32_t)b);
        } else if ((b & 0xE0) == 0xC0) {
            vt->utf8_cp = b & 0x1F; vt->utf8_rem = 1;
        } else if ((b & 0xF0) == 0xE0) {
            vt->utf8_cp = b & 0x0F; vt->utf8_rem = 2;
        } else if ((b & 0xF8) == 0xF0) {
            vt->utf8_cp = b & 0x07; vt->utf8_rem = 3;
        }
    }
}

static void up_vt_resize(UpVt* vt, int new_cols, int new_rows) {
    if (new_cols < 20) new_cols = 20;
    if (new_cols > UP_VT_MAX_COLS) new_cols = UP_VT_MAX_COLS;
    if (new_rows < 4) new_rows = 4;
    if (new_rows > UP_VT_MAX_ROWS) new_rows = UP_VT_MAX_ROWS;
    vt->cols = new_cols;
    vt->rows = new_rows;
    if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1;
    if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1;
}

static void up_vt_print_local(UpVt* vt, const char* msg) {
    if (!vt || !msg) return;
    up_vt_feed(vt, "\r\n", 2);
    up_vt_feed(vt, msg, strlen(msg));
    up_vt_feed(vt, "\r\n", 2);
}

static void up_vt_extract_text(UpVt* vt, char* out, size_t cap) {
    size_t pos = 0;
    if (!vt || !vt->cells || cap == 0) return;
    for (int r = 0; r < vt->rows && pos + 2 < cap; r++) {
        int last_non_space = -1;
        for (int c = 0; c < vt->cols; c++) {
            uint32_t ch = vt->cells[r * UP_VT_MAX_COLS + c].ch;
            if (ch != ' ' && ch != 0) last_non_space = c;
        }
        for (int c = 0; c <= last_non_space && pos + 2 < cap; c++) {
            uint32_t ch = vt->cells[r * UP_VT_MAX_COLS + c].ch;
            out[pos++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
        }
        out[pos++] = '\n';
    }
    out[pos] = '\0';
}

/* --- Ephemeral 5s time-hinted session memory & context-aware guardrail --- */
static void up_mem_record(const char* kind, const char* text) {
    if (!g_app.agent_ready || !text || !text[0]) return;
    int64_t now = up_now_ms();
    int bucket = (int)((now - g_app.session_start_ms) / 5000);
    if (bucket > g_app.last_time_bucket) {
        g_app.last_time_bucket = bucket;
        int sec = bucket * 5;
        char stamp[32];
        snprintf(stamp, sizeof(stamp), "[TIME +%02d:%02d]\n", sec / 60, sec % 60);
        size_t sl = strlen(stamp);
        if (g_app.session_mem_len + sl >= UP_MEM_CAP - 1) {
            size_t drop = UP_MEM_CAP / 3;
            memmove(g_app.session_mem, g_app.session_mem + drop, g_app.session_mem_len - drop);
            g_app.session_mem_len -= drop;
        }
        memcpy(g_app.session_mem + g_app.session_mem_len, stamp, sl);
        g_app.session_mem_len += sl;
        g_app.session_mem[g_app.session_mem_len] = '\0';
    }
    char line[320];
    snprintf(line, sizeof(line), "[%s] %.260s\n", kind, text);
    size_t ll = strlen(line);
    if (g_app.session_mem_len + ll >= UP_MEM_CAP - 1) {
        size_t drop = UP_MEM_CAP / 3;
        if (drop > g_app.session_mem_len) drop = g_app.session_mem_len;
        memmove(g_app.session_mem, g_app.session_mem + drop, g_app.session_mem_len - drop);
        g_app.session_mem_len -= drop;
    }
    memcpy(g_app.session_mem + g_app.session_mem_len, line, ll);
    g_app.session_mem_len += ll;
    g_app.session_mem[g_app.session_mem_len] = '\0';
}

static int up_guardrail_check(const char* cmd, char* reason, size_t rcap) {
    char low[512];
    size_t i = 0;
    for (; cmd && cmd[i] && i < sizeof(low) - 1; i++) low[i] = (char)tolower((unsigned char)cmd[i]);
    low[i] = '\0';
    const char* p = low;
    while (*p == ' ') p++;

    /* Network egress guardrail when enabled in Agent Config */
    if (g_app.guard_block_network) {
        if (strncmp(p, "curl ", 5) == 0 || strncmp(p, "wget ", 5) == 0 ||
            strncmp(p, "ssh ", 4) == 0 || strncmp(p, "scp ", 4) == 0 ||
            strncmp(p, "nc ", 3) == 0 || strncmp(p, "iwr ", 4) == 0 ||
            strstr(p, "invoke-webrequest") != NULL || strstr(p, "invoke-restmethod") != NULL) {
            snprintf(reason, rcap, "blocked external network access by Agent Config rule");
            return 0;
        }
    }

    /* Safe -f contexts: follow stream or file argument */
    if (strncmp(p, "tail ", 5) == 0 || strncmp(p, "journalctl ", 11) == 0 ||
        strncmp(p, "docker logs", 11) == 0 || strncmp(p, "kubectl logs", 12) == 0) {
        snprintf(reason, rcap, "follow-stream (-f means follow)");
        return 1;
    }
    if (strncmp(p, "tar ", 4) == 0 || strncmp(p, "awk ", 4) == 0 ||
        strncmp(p, "grep ", 5) == 0 || strncmp(p, "make ", 5) == 0 ||
        strncmp(p, "docker compose", 14) == 0) {
        snprintf(reason, rcap, "file-argument (-f means file)");
        return 1;
    }
    /* Destructive force/recursive patterns */
    if (g_app.guard_block_force) {
        if ((strncmp(p, "rm ", 3) == 0 && (strstr(p, " -f") || strstr(p, " -rf") || strstr(p, " -fr") || strstr(p, "--force") || strstr(p, " -r"))) ||
            (strncmp(p, "git ", 4) == 0 && (strstr(p, "push -f") || strstr(p, "--force") || strstr(p, "reset --hard") || strstr(p, "clean -f"))) ||
            (strstr(p, "remove-item") && (strstr(p, "-force") || strstr(p, "-recurse")))) {
            snprintf(reason, rcap, "blocked destructive force/recursive command");
            return 0;
        }
    }
    /* Database drop patterns */
    if (g_app.guard_block_drop) {
        if (strstr(p, "drop table") || strstr(p, "drop database") || strstr(p, "truncate table")) {
            snprintf(reason, rcap, "blocked destructive database drop command");
            return 0;
        }
    }
    snprintf(reason, rcap, "safe");
    return 1;
}

static void up_agent_lock_ensure(void) {
    if (g_app.agent_lock_init) return;
#if defined(UPKIT_WINDOWS)
    InitializeCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_init(&g_app.agent_lock, NULL);
#endif
    g_app.agent_lock_init = 1;
}

static void up_hud_set(const char* title, const char* body) {
    up_agent_lock_ensure();
#if defined(UPKIT_WINDOWS)
    EnterCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_lock(&g_app.agent_lock);
#endif
    snprintf(g_app.agent_hud_title, sizeof(g_app.agent_hud_title), "%s", title ? title : "upterm");
    snprintf(g_app.agent_hud_text, sizeof(g_app.agent_hud_text), "%s", body ? body : "");
    g_app.agent_hud_len = strlen(g_app.agent_hud_text);
    g_app.agent_hud_open = 1;
#if defined(UPKIT_WINDOWS)
    LeaveCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_unlock(&g_app.agent_lock);
#endif
    if (g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
}

static void up_hud_append(const char* chunk) {
    if (!chunk || !chunk[0]) return;
    up_agent_lock_ensure();
#if defined(UPKIT_WINDOWS)
    EnterCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_lock(&g_app.agent_lock);
#endif
    size_t cl = strlen(chunk);
    size_t avail = sizeof(g_app.agent_hud_text) - 1 - g_app.agent_hud_len;
    if (cl > avail) cl = avail;
    if (cl > 0) {
        memcpy(g_app.agent_hud_text + g_app.agent_hud_len, chunk, cl);
        g_app.agent_hud_len += cl;
        g_app.agent_hud_text[g_app.agent_hud_len] = '\0';
    }
    g_app.agent_hud_open = 1;
#if defined(UPKIT_WINDOWS)
    LeaveCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_unlock(&g_app.agent_lock);
#endif
    if (g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
}

static void up_agent_start_stream(const char* question);
static void up_agent_activate_selected(int run_pending);

/* --- Direct PTY reader thread (zero HTTP, zero polling) --- */
#if defined(UPKIT_WINDOWS)
static DWORD WINAPI up_pane_reader(LPVOID arg) {
    UpPane* pane = (UpPane*)arg;
    while (!pane->reader_stop && pane->sid > 0) {
        const char* chunk = upkit_pty_read(pane->sid);
        if (chunk && chunk[0] != '\0') {
            EnterCriticalSection(&pane->lock);
            up_vt_feed(&pane->vt, chunk, strlen(chunk));
            LeaveCriticalSection(&pane->lock);
            up_mem_record("output", chunk);
            if (g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
        } else {
            Sleep(8);
        }
    }
    return 0;
}
#else
static void* up_pane_reader(void* arg) {
    UpPane* pane = (UpPane*)arg;
    while (!pane->reader_stop && pane->sid > 0) {
        const char* chunk = upkit_pty_read(pane->sid);
        if (chunk && chunk[0] != '\0') {
            pthread_mutex_lock(&pane->lock);
            up_vt_feed(&pane->vt, chunk, strlen(chunk));
            pthread_mutex_unlock(&pane->lock);
            up_mem_record("output", chunk);
            if (g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
        } else {
            usleep(8000);
        }
    }
    return NULL;
}
#endif

static void up_resolve_home_dir(char* out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
#if defined(UPKIT_WINDOWS)
    DWORD n = GetEnvironmentVariableA("USERPROFILE", out, (DWORD)cap);
    if (n > 0 && n < cap) return;
    char drv[16] = {0}, hp[480] = {0};
    if (GetEnvironmentVariableA("HOMEDRIVE", drv, sizeof(drv)) > 0 &&
        GetEnvironmentVariableA("HOMEPATH", hp, sizeof(hp)) > 0) {
        snprintf(out, cap, "%s%s", drv, hp);
        return;
    }
    snprintf(out, cap, "C:\\");
#else
    const char* h = getenv("HOME");
    if (h && h[0]) { snprintf(out, cap, "%s", h); return; }
    snprintf(out, cap, "/");
#endif
}

static UpPane* up_pane_create(int shell_idx, int cols, int rows) {
    UpPane* p = (UpPane*)calloc(1, sizeof(UpPane));
    if (!p) return NULL;
    p->in_use = 1;
    p->id = ++g_app.next_id;
    const UpTheme* t = up_cur_theme();
    const char* cmd = "";
    const char* title = "Shell";
    int icon = 0;
    if (shell_idx >= 0 && shell_idx < g_app.shell_count) {
        cmd = g_app.shells[shell_idx].command;
        title = g_app.shells[shell_idx].name;
        icon = g_app.shells[shell_idx].icon_kind;
    }
    snprintf(p->title, sizeof(p->title), "%s", title);
    p->icon_kind = icon;
    up_vt_init(&p->vt, cols, rows, t->term_fg, t->term_bg);
    snprintf(p->vt.title, sizeof(p->vt.title), "%s", title);

    char start_cwd[512];
    if (g_app.initial_cwd[0]) snprintf(start_cwd, sizeof(start_cwd), "%s", g_app.initial_cwd);
    else up_resolve_home_dir(start_cwd, sizeof(start_cwd));

    char launch_cmd[600];
    snprintf(launch_cmd, sizeof(launch_cmd), "%s", cmd);
#if defined(UPKIT_WINDOWS)
    /* When launching WSL without an explicit custom CWD, start in Linux home (~) */
    if (!g_app.initial_cwd[0] && (strcmp(launch_cmd, "wsl.exe") == 0 || strstr(launch_cmd, "wsl.exe") != NULL) && !strstr(launch_cmd, " ~")) {
        snprintf(launch_cmd, sizeof(launch_cmd), "%s ~", cmd);
    }
#endif
    p->sid = upkit_pty_spawn(launch_cmd, start_cwd);
    if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
#if defined(UPKIT_WINDOWS)
    InitializeCriticalSection(&p->lock);
    p->reader_thread = CreateThread(NULL, 0, up_pane_reader, p, 0, NULL);
#else
    pthread_mutex_init(&p->lock, NULL);
    pthread_create(&p->reader_thread, NULL, up_pane_reader, p);
#endif
    return p;
}

static void up_pane_destroy(UpPane* p) {
    if (!p) return;
    p->reader_stop = 1;
    if (p->sid > 0) {
        upkit_pty_close(p->sid);
        p->sid = -1;
    }
#if defined(UPKIT_WINDOWS)
    if (p->reader_thread) {
        WaitForSingleObject(p->reader_thread, 300);
        CloseHandle(p->reader_thread);
        p->reader_thread = NULL;
    }
    DeleteCriticalSection(&p->lock);
#else
    pthread_join(p->reader_thread, NULL);
    pthread_mutex_destroy(&p->lock);
#endif
    for (int i = 0; i < p->img_count; i++) {
        if (p->imgs[i].bgra) { free(p->imgs[i].bgra); p->imgs[i].bgra = NULL; }
    }
    p->img_count = 0;
    up_vt_free(&p->vt);
    free(p);
}

static UpTab* up_win_active_tab(UpWindow* w) {
    if (!w || w->tab_count <= 0) return NULL;
    if (w->active_tab < 0 || w->active_tab >= w->tab_count) w->active_tab = 0;
    return &w->tabs[w->active_tab];
}

static UpPane* up_win_active_pane(UpWindow* w) {
    UpTab* t = up_win_active_tab(w);
    if (!t || t->pane_count <= 0) return NULL;
    if (t->active_pane_idx < 0 || t->active_pane_idx >= t->pane_count) t->active_pane_idx = 0;
    return t->panes[t->active_pane_idx];
}

static UpTab* up_active_tab(void) { return up_win_active_tab(up_active_win()); }
static UpPane* up_active_pane(void) { return up_win_active_pane(up_active_win()); }

static int up_win_create_tab(UpWindow* w, int shell_idx, int cols, int rows) {
    if (!w || w->tab_count >= UP_MAX_TABS) return -1;
    if (shell_idx < 0 || shell_idx >= g_app.shell_count) shell_idx = g_app.default_shell;
    UpPane* p = up_pane_create(shell_idx, cols, rows);
    if (!p) return -1;
    UpTab* t = &w->tabs[w->tab_count];
    memset(t, 0, sizeof(*t));
    t->in_use = 1;
    t->id = ++g_app.next_id;
    snprintf(t->title, sizeof(t->title), "%s", p->title);
    t->icon_kind = p->icon_kind;
    t->panes[0] = p;
    t->pane_count = 1;
    t->active_pane_idx = 0;
    w->active_tab = w->tab_count;
    w->tab_count++;
    return w->active_tab;
}

static int up_create_tab(int shell_idx, int cols, int rows) {
    return up_win_create_tab(up_active_win(), shell_idx, cols, rows);
}

static int up_win_split_active_tab(UpWindow* w, int vertical, int cols, int rows) {
    UpTab* t = up_win_active_tab(w);
    if (!t || t->pane_count >= UP_MAX_PANES) return -1;
    t->split_vertical = vertical;
    UpPane* p = up_pane_create(g_app.default_shell, cols, rows);
    if (!p) return -1;
    t->panes[t->pane_count] = p;
    t->active_pane_idx = t->pane_count;
    t->pane_count++;
    return t->active_pane_idx;
}

static int up_split_active_tab(int vertical, int cols, int rows) {
    return up_win_split_active_tab(up_active_win(), vertical, cols, rows);
}

static void up_win_close_tab_idx(UpWindow* w, int idx) {
    if (!w || idx < 0 || idx >= w->tab_count) return;
    UpTab* t = &w->tabs[idx];
    for (int i = 0; i < t->pane_count; i++) {
        up_pane_destroy(t->panes[i]);
        t->panes[i] = NULL;
    }
    for (int i = idx; i < w->tab_count - 1; i++) w->tabs[i] = w->tabs[i + 1];
    w->tab_count--;
    if (w->active_tab >= w->tab_count) w->active_tab = w->tab_count - 1;
}

static void up_close_tab_idx(int idx) {
    up_win_close_tab_idx(up_active_win(), idx);
}

static int up_win_close_pane_idx(UpWindow* w, int tab_idx, int pane_idx) {
    if (!w || tab_idx < 0 || tab_idx >= w->tab_count) return 0;
    UpTab* t = &w->tabs[tab_idx];
    if (pane_idx < 0 || pane_idx >= t->pane_count) return w->tab_count;
    up_pane_destroy(t->panes[pane_idx]);
    for (int i = pane_idx; i < t->pane_count - 1; i++) t->panes[i] = t->panes[i + 1];
    t->pane_count--;
    if (t->pane_count == 0) {
        up_win_close_tab_idx(w, tab_idx);
    } else if (t->active_pane_idx >= t->pane_count) {
        t->active_pane_idx = t->pane_count - 1;
    }
    return w->tab_count;
}

static int up_win_close_active_pane(UpWindow* w) {
    if (!w) return 0;
    UpTab* t = up_win_active_tab(w);
    if (!t || t->pane_count <= 0) return 0;
    return up_win_close_pane_idx(w, w->active_tab, t->active_pane_idx);
}

static int up_close_active_pane(void) {
    return up_win_close_active_pane(up_active_win());
}

static void up_apply_theme_idx(int idx) {
    if (idx < 0 || idx >= g_app.theme_count) return;
    const UpTheme* old_t = up_cur_theme();
    uint32_t ofg = old_t->term_fg, obg = old_t->term_bg;
    g_app.active_theme = idx;
    const UpTheme* nt = up_cur_theme();
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use) continue;
        for (int ti = 0; ti < w->tab_count; ti++) {
            for (int pi = 0; pi < w->tabs[ti].pane_count; pi++) {
                UpPane* p = w->tabs[ti].panes[pi];
                if (!p) continue;
#if defined(UPKIT_WINDOWS)
                EnterCriticalSection(&p->lock);
                up_vt_apply_theme_defaults(&p->vt, ofg, obg, nt->term_fg, nt->term_bg);
                LeaveCriticalSection(&p->lock);
#else
                pthread_mutex_lock(&p->lock);
                up_vt_apply_theme_defaults(&p->vt, ofg, obg, nt->term_fg, nt->term_bg);
                pthread_mutex_unlock(&p->lock);
#endif
            }
        }
    }
}

static int up_select_theme_by_id(const char* id) {
    if (!id || !id[0]) return 0;
    for (int i = 0; i < g_app.theme_count; i++) {
        if (strcmp(g_app.themes[i].id, id) == 0) {
            up_apply_theme_idx(i);
            return 1;
        }
    }
    return 0;
}

static void up_toggle_theme_mode(void) {
    int want_dark = up_cur_theme()->is_dark ? 0 : 1;
    if (up_select_theme_by_id(want_dark ? "sungmin-dark" : "sungmin-light")) return;
    for (int i = 0; i < g_app.theme_count; i++) {
        if (g_app.themes[i].is_dark == want_dark) { up_apply_theme_idx(i); return; }
    }
}

static int up_load_colortheme_file(const char* path) {
    FILE* fp = fopen(path, "r");
    if (!fp || g_app.theme_count >= UP_MAX_THEMES) { if (fp) fclose(fp); return 0; }
    UpTheme t = *up_cur_theme();
    snprintf(t.id, sizeof(t.id), "custom-%d", g_app.theme_count + 1);
    snprintf(t.name, sizeof(t.name), "Custom Theme");
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        char* eq = strchr(line, '=');
        if (!eq || line[0] == '#') continue;
        *eq = '\0';
        char* k = line;
        char* v = eq + 1;
        while (*k == ' ' || *k == '\t') k++;
        while (*v == ' ' || *v == '\t') v++;
        char* ve = v + strlen(v);
        while (ve > v && (ve[-1] == '\r' || ve[-1] == '\n' || ve[-1] == ' ')) *(--ve) = '\0';
        if (strcmp(k, "id") == 0) snprintf(t.id, sizeof(t.id), "%s", v);
        else if (strcmp(k, "name") == 0) snprintf(t.name, sizeof(t.name), "%s", v);
        else if (strcmp(k, "mode") == 0) t.is_dark = (strcmp(v, "light") != 0);
        else if (strcmp(k, "bgCanvas") == 0 || strcmp(k, "background") == 0) t.bg_canvas = t.term_bg = up_parse_hex(v, t.bg_canvas);
        else if (strcmp(k, "bgSubtle") == 0) t.bg_subtle = up_parse_hex(v, t.bg_subtle);
        else if (strcmp(k, "bgElevated") == 0) t.bg_elevated = up_parse_hex(v, t.bg_elevated);
        else if (strcmp(k, "bgActive") == 0) t.bg_active = up_parse_hex(v, t.bg_active);
        else if (strcmp(k, "textPrimary") == 0 || strcmp(k, "foreground") == 0) t.text_primary = t.term_fg = up_parse_hex(v, t.text_primary);
        else if (strcmp(k, "textSecondary") == 0) t.text_secondary = up_parse_hex(v, t.text_secondary);
        else if (strcmp(k, "termBg") == 0) t.term_bg = up_parse_hex(v, t.term_bg);
        else if (strcmp(k, "termFg") == 0) t.term_fg = up_parse_hex(v, t.term_fg);
    }
    fclose(fp);
    g_app.themes[g_app.theme_count] = t;
    up_apply_theme_idx(g_app.theme_count);
    g_app.theme_count++;
    return 1;
}

static void up_handle_at_command(const char* raw, int cols, int rows) {
    UpPane* p = up_active_pane();
    if (!p || !raw) return;
    while (*raw == ' ') raw++;
    if (*raw != '@') return;
    const char* rest = raw + 1;

    /* @ is an overlay layer ABOVE the shell: NEVER mutate p->vt lines unless executing a real shell command! */
    if (strncmp(rest, "config", 6) == 0 && (rest[6] == '\0' || rest[6] == ' ')) {
        UpWindow* aw = up_active_win();
        if (aw) aw->settings_open = !aw->settings_open;
        return;
    }
    if (strncmp(rest, "theme ", 6) == 0) {
        const char* arg = rest + 6;
        while (*arg == ' ') arg++;
        int ok = up_select_theme_by_id(arg);
        char msg[160];
        snprintf(msg, sizeof(msg), ok ? "Applied color theme: %s" : "Unknown color theme: %s", arg);
        up_hud_set("@theme", msg);
        return;
    }
    if (strncmp(rest, "themes", 6) == 0 && (rest[6] == '\0' || rest[6] == ' ')) {
        char buf[1024] = "";
        for (int i = 0; i < g_app.theme_count && strlen(buf) < 920; i++) {
            if (i > 0) strcat(buf, ", ");
            strcat(buf, g_app.themes[i].id);
        }
        up_hud_set("@themes (45 built-in)", buf);
        return;
    }
    if (strncmp(rest, "split", 5) == 0) {
        int vert = (strstr(rest, "v") != NULL || strstr(rest, "down") != NULL);
        up_split_active_tab(vert, cols / (vert ? 1 : 2), rows / (vert ? 2 : 1));
        return;
    }
    if (strncmp(rest, "tab", 3) == 0) {
        up_create_tab(g_app.default_shell, cols, rows);
        return;
    }
    if (strncmp(rest, "agent", 5) == 0 && (rest[5] == '\0' || rest[5] == ' ')) {
        const char* sub = rest + 5;
        while (*sub == ' ') sub++;
        if (strcmp(sub, "config") == 0) {
            g_app.agent_config_open = !g_app.agent_config_open;
            g_app.agent_consent_open = 0;
            return;
        }
        if (strcmp(sub, "approve") == 0) {
            up_agent_activate_selected(1);
            return;
        }
        if (strcmp(sub, "decline") == 0) {
            g_app.pending_question[0] = '\0';
            g_app.agent_consent_open = 0;
            g_app.agent_operating = 0;
            g_app.agent_cancel_req = 1;
            up_hud_set("@agent", "Local LLM agent activation cancelled.");
            return;
        }
        if (strcmp(sub, "stop") == 0) {
            g_app.agent_cancel_req = 1;
            g_app.agent_operating = 0;
            g_app.agent_streaming = 0;
            up_hud_set("@agent", "Stopped active agent stream.");
            return;
        }
        /* Bare "@agent" or "@agent <question>" when not yet activated -> open Interactive Consent & Model Selector! */
        if (!g_app.agent_ready) {
            if (sub[0]) snprintf(g_app.pending_question, sizeof(g_app.pending_question), "%s", sub);
            g_app.agent_consent_open = 1;
            g_app.agent_terms_accepted = 0;
            return;
        }
        if (!sub[0]) {
            g_app.agent_config_open = 1;
            return;
        }
        up_agent_start_stream(sub);
        return;
    }

    /* @ <question> -> If agent not activated yet, open Interactive Consent & Model Selector first! */
    while (*rest == ' ') rest++;
    if (!g_app.agent_ready) {
        snprintf(g_app.pending_question, sizeof(g_app.pending_question), "%s", rest);
        g_app.agent_consent_open = 1;
        g_app.agent_terms_accepted = 0;
        return;
    }
    up_agent_start_stream(rest);
}

static void up_win_destroy_tabs(UpWindow* w) {
    if (!w) return;
    while (w->tab_count > 0) up_win_close_tab_idx(w, w->tab_count - 1);
    w->in_use = 0;
    w->os_win = NULL;
    w->os_view = NULL;
}

static void up_app_shutdown_all(void) {
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        if (g_app.windows[wi].in_use) up_win_destroy_tabs(&g_app.windows[wi]);
    }
    memset(&g_app.drag, 0, sizeof(g_app.drag));
    for (int i = 0; i < g_app.clip_count; i++) {
        for (int j = 0; j < g_app.clip_history[i].img_count; j++) {
            if (g_app.clip_history[i].imgs[j].bgra) {
                free(g_app.clip_history[i].imgs[j].bgra);
                g_app.clip_history[i].imgs[j].bgra = NULL;
            }
        }
    }
    g_app.clip_count = 0;
    g_app.session_mem_len = 0;
    g_app.session_mem[0] = '\0';
}

/* --- Zero-dependency valid PNG writer (24-bit RGB from BGRA pixels) --- */
static void up_png_put_be32(uint8_t* p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);  p[3] = (uint8_t)(v & 0xFF);
}

static uint32_t up_png_crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)(-(int32_t)(crc & 1u)));
    }
    return crc ^ 0xFFFFFFFFu;
}

static void up_png_write_chunk(FILE* fp, const char tag[4], const uint8_t* data, uint32_t len) {
    uint8_t hdr[8];
    up_png_put_be32(hdr, len);
    memcpy(hdr + 4, tag, 4);
    fwrite(hdr, 1, 8, fp);
    if (len > 0 && data) fwrite(data, 1, len, fp);
    uint8_t* crc_buf = (uint8_t*)malloc(len + 4);
    if (crc_buf) {
        memcpy(crc_buf, tag, 4);
        if (len > 0 && data) memcpy(crc_buf + 4, data, len);
        uint8_t cbe[4];
        up_png_put_be32(cbe, up_png_crc32(crc_buf, len + 4));
        fwrite(cbe, 1, 4, fp);
        free(crc_buf);
    }
}

static int up_write_png_bgra(const char* path, const uint32_t* bgra, int w, int h) {
    if (!path || !bgra || w <= 0 || h <= 0) return -1;
    FILE* fp = fopen(path, "wb");
    if (!fp) return -2;
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, fp);

    uint8_t ihdr[13];
    up_png_put_be32(ihdr, (uint32_t)w);
    up_png_put_be32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    up_png_write_chunk(fp, "IHDR", ihdr, 13);

    size_t row_raw = (size_t)w * 3 + 1;
    size_t total_raw = row_raw * (size_t)h;
    uint8_t* raw = (uint8_t*)malloc(total_raw);
    if (!raw) { fclose(fp); return -3; }
    uint32_t s1 = 1, s2 = 0;
    for (int y = 0; y < h; y++) {
        uint8_t* dst = raw + (size_t)y * row_raw;
        dst[0] = 0; /* filter: None */
        s1 = (s1 + 0) % 65521u; s2 = (s2 + s1) % 65521u;
        for (int x = 0; x < w; x++) {
            uint32_t px = bgra[y * w + x];
            uint8_t r = (uint8_t)((px >> 16) & 0xFF);
            uint8_t g = (uint8_t)((px >> 8) & 0xFF);
            uint8_t b = (uint8_t)(px & 0xFF);
            dst[1 + x * 3 + 0] = r;
            dst[1 + x * 3 + 1] = g;
            dst[1 + x * 3 + 2] = b;
            s1 = (s1 + r) % 65521u; s2 = (s2 + s1) % 65521u;
            s1 = (s1 + g) % 65521u; s2 = (s2 + s1) % 65521u;
            s1 = (s1 + b) % 65521u; s2 = (s2 + s1) % 65521u;
        }
    }

    /* Wrap in valid uncompressed zlib stream (stored deflate blocks of <= 65535 bytes) */
    size_t num_blocks = (total_raw + 65534) / 65535;
    size_t zcap = 2 + total_raw + num_blocks * 5 + 4;
    uint8_t* zbuf = (uint8_t*)malloc(zcap);
    if (!zbuf) { free(raw); fclose(fp); return -4; }
    size_t zp = 0;
    zbuf[zp++] = 0x78; zbuf[zp++] = 0x01;
    size_t off = 0;
    while (off < total_raw) {
        size_t rem = total_raw - off;
        uint16_t blen = (rem > 65535) ? 65535 : (uint16_t)rem;
        uint8_t is_last = (off + blen >= total_raw) ? 1 : 0;
        uint16_t nlen = (uint16_t)(~blen);
        zbuf[zp++] = is_last;
        zbuf[zp++] = (uint8_t)(blen & 0xFF); zbuf[zp++] = (uint8_t)(blen >> 8);
        zbuf[zp++] = (uint8_t)(nlen & 0xFF); zbuf[zp++] = (uint8_t)(nlen >> 8);
        memcpy(zbuf + zp, raw + off, blen);
        zp += blen;
        off += blen;
    }
    up_png_put_be32(zbuf + zp, (s2 << 16) | s1);
    zp += 4;
    up_png_write_chunk(fp, "IDAT", zbuf, (uint32_t)zp);
    up_png_write_chunk(fp, "IEND", NULL, 0);

    free(zbuf);
    free(raw);
    fclose(fp);
    return 0;
}

static void up_make_sample_image(UpInlineImage* img, const char* caption) {
    int iw = 320, ih = 180;
    if (img->bgra) free(img->bgra);
    img->bgra = (uint32_t*)malloc((size_t)iw * (size_t)ih * 4);
    if (!img->bgra) return;
    img->width = iw;
    img->height = ih;
    img->active = 1;
    snprintf(img->caption, sizeof(img->caption), "%s", caption ? caption : "clipboard-image.png");
    /* Crisp monochrome minimalist geometric preview card (zero noise, clean visual test chart) */
    for (int y = 0; y < ih; y++) {
        for (int x = 0; x < iw; x++) {
            uint32_t col = 0xFF141416u;
            if (x == 0 || x == iw - 1 || y == 0 || y == ih - 1) col = 0xFF3F3F46u;
            else if (y >= 24 && y < 38 && x >= 24 && x < 140) col = 0xFFF4F4F5u;
            else if (y >= 54 && y < 156) {
                int bar = (x - 24) / 34;
                int bx = (x - 24) % 34;
                int heights[8] = {42, 76, 58, 94, 68, 86, 52, 98};
                if (x >= 24 && bar >= 0 && bar < 8 && bx < 22 && (156 - y) <= heights[bar]) {
                    col = (bar == 3 || bar == 7) ? 0xFFF4F4F5u : 0xFF52525Bu;
                }
            }
            img->bgra[y * iw + x] = col;
        }
    }
}

#include "upkit_term_ux.h"

#endif /* UPKIT_TERM_CORE_H */
