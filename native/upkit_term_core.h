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

#define UP_MAX_THEMES      128
#define UP_MAX_SHELLS      16
#define UP_MAX_TABS        256
#define UP_MAX_PANES       12
#define UP_MAX_SPLIT_NODES 32
#define UP_MAX_SPLIT_DEPTH 6
#define UP_MIN_PANE_W      160
#define UP_MIN_PANE_H      84
#define UP_MAX_WINDOWS     12
#define UP_VT_MAX_COLS     240
#define UP_VT_MAX_ROWS     96
#define UP_VT_SCROLLBACK   400
#define UP_MEM_CAP         8192
#define UP_PANE_HDR_H      20
#define UP_TAB_W_MIN       126
#define UP_TAB_W_MAX       188
#define UP_LAZY_PTY_LIMIT  32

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
    uint32_t comb[3];
    uint8_t comb_len;
    uint8_t width; /* 1=normal, 2=wide lead, 0=wide continuation spacer */
    uint32_t fg;
    uint32_t bg;
    uint8_t bold;
} UpCell;

typedef struct {
    int cols;
    int rows;
    int cur_col;
    int cur_row;
    int saved_col;
    int saved_row;
    int wrap_pending;
    int show_cursor;
    int bracketed_paste; /* DEC private mode 2004 (?2004h / ?2004l) */
    uint32_t last_cp;    /* last printed codepoint for CSI b (REP) */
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

    /* Memory-efficient screen cells & sparse lazy scrollback (200+ tabs safe) */
    UpCell* cells;       /* cell_rows * cell_stride (allocated on exact size, grows only as needed) */
    int cell_stride;
    int cell_rows;
    UpCell** sb_rows;    /* lazy array of UP_VT_SCROLLBACK row pointers (allocated on first scroll) */
    int* sb_cols;        /* column count for each stored scrollback row */
    int sb_cap;
    int sb_head;
    int sb_count;
    int scroll_offset;   /* 0 = bottom (live) */
    uint64_t gen;        /* bumped on every feed/clear for lazy image-path line scanning */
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
    char source_path[512];
    int is_auto_path;
} UpInlineImage;

typedef struct {
    int row;
    int col_start;
    int col_end;
} UpSearchHit;

typedef struct {
    char buf[256];
    int len;        /* UTF-8 byte length */
    int cursor;     /* byte offset */
    int sel_anchor; /* byte offset; == cursor when no selection */
    int dragging;
} UpTextInput;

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
    int hover_link_is_img;
    char hover_link_url[512];
    uint64_t last_img_scan_gen;
    int rect_x, rect_y, rect_w, rect_h;
    int font_size;
    int cell_w, cell_h;
    double cell_w_f;
    int shell_idx;
    int pty_lazy;
    int reader_started;
    char recent_cmds[4][160];
    int recent_cmd_count;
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
    int is_split; /* 0 = leaf (pane), 1 = split container */
    int vertical; /* 0 = left|right, 1 = top/bottom */
    int left_idx;
    int right_idx;
    UpPane* pane;
} UpSplitNode;

typedef struct {
    int in_use;
    int id;
    char title[128];
    int icon_kind;
    int shell_idx;
    int custom_title;       /* 1 = explicitly named by user (never overwritten by LLM auto-namer) */
    int auto_titled;        /* 1 = background LLM/heuristic generated title */
    char last_auto_sig[160];
    int64_t last_auto_ms;
    int split_vertical;     /* legacy hint kept for compatibility */
    int pane_count;
    int active_pane_idx;
    UpPane* panes[UP_MAX_PANES];
    UpSplitNode nodes[UP_MAX_SPLIT_NODES];
    int root_node;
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
    UpTab* tabs;            /* dynamically grown up to UP_MAX_TABS (256) */
    int tab_cap;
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
    /* Tab Right-Click Context Menu */
    int tab_menu_open;
    int tab_menu_idx;
    int tab_menu_x;
    int tab_menu_hover;
    /* Inline Tab Rename (double-click or context menu) */
    int rename_tab_idx;
    UpTextInput rename_input;
    /* Scrollable Tab Strip & Overflow Quick-Switcher (200+ tabs UI) */
    int tab_scroll_x;
    int tab_area_x, tab_area_w;
    int tab_overflow;
    int tab_left_x, tab_left_w;
    int tab_right_x, tab_right_w;
    int tab_list_x, tab_list_w;
    int tab_list_open;
    int tab_list_scroll;
    int tab_list_hover;
    UpTextInput tab_list_filter;
    /* Subtle monochrome toast banner for split/tab limit feedback */
    char toast_msg[160];
    int64_t toast_until_ms;
    int lightbox_open;
    int lightbox_zoom;
    int lightbox_use_overlay;
    UpInlineImage lightbox_overlay_img;
    int hover_img_active;
    int hover_img_x, hover_img_y;
    char hover_img_path[512];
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
    int pressed_zone;
    int hover_drawer_btn;
    int pressed_drawer_btn;
    int hover_search_btn;
    int pressed_search_btn;
    int hover_fzf_row;
    int pressed_fzf_row;
    int hover_hud_btn;
    int pressed_hud_btn;
    int hover_pane_close;
    int pressed_pane_close;
    int mouse_tracking;
    int is_focused;
    int swallow_next_syschar;
    int swallow_next_ctrl_char;
    /* Native OS window handles */
    void* os_win;
    void* os_view;
    void* os_im;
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
    char config_path[512];

    int alt_hints_visible;
    int at_bar_open;
    char at_input[512];
    int at_input_len;

    /* Clipboard History (Alt+Shift+V, newest at index 0) */
    UpClipEntry clip_history[UP_MAX_CLIP_HIST];
    int clip_count;

    /* Terminal Search (Ctrl+F) */
    UpTextInput search_input;
    UpSearchHit search_hits[UP_MAX_SEARCH_HITS];
    int search_hit_count;
    int search_active_idx;

    /* fzf-style Fuzzy Command History Search (Ctrl+Shift+F) + Auto-suggestion */
    char cmd_history[UP_MAX_CMD_HIST][256];
    int cmd_hist_count;
    UpTextInput fzf_input;
    int fzf_indices[UP_MAX_CMD_HIST];
    int fzf_match_count;
    int fzf_sel;
    char last_opened_link[512];

    /* Native inline IME composition state (Hangul / CJK / dead keys) & cursor blink */
    char ime_preedit[256];
    int ime_preedit_len;
    int ime_preedit_cursor;
    int ime_active;
    int64_t last_activity_ms;
    int cursor_blink_on;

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

    /* Background lightweight tab auto-naming worker */
    int tab_namer_started;
    int tab_namer_stop;
    int tab_namer_dirty;
#if defined(UPKIT_WINDOWS)
    HANDLE tab_namer_thread;
#else
    pthread_t tab_namer_thread;
#endif

    /* Global cross-window tab / split-pane drag & docking state */
    UpDragState drag;

    /* Host callbacks */
    void (*on_notify)(void* userdata);
    void* notify_userdata;
    int (*on_spawn_window)(int win_idx, int screen_x, int screen_y, int w, int h);
    void (*on_close_window)(int win_idx);
    int (*on_decode_image_file)(const char* path, UpInlineImage* out_img);
} UpAppState;

static UpAppState g_app;

static int up_open_window_count(void) {
    int c = 0;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) if (g_app.windows[i].in_use) c++;
    return c;
}

static int up_win_ensure_tab_cap(UpWindow* w, int need) {
    if (!w || need <= 0 || need > UP_MAX_TABS) return 0;
    if (w->tabs && w->tab_cap >= need) return 1;
    int ncap = w->tab_cap > 0 ? w->tab_cap : 16;
    while (ncap < need) ncap *= 2;
    if (ncap > UP_MAX_TABS) ncap = UP_MAX_TABS;
    UpTab* nt = (UpTab*)realloc(w->tabs, (size_t)ncap * sizeof(UpTab));
    if (!nt) return 0;
    if (ncap > w->tab_cap) {
        memset(nt + w->tab_cap, 0, (size_t)(ncap - w->tab_cap) * sizeof(UpTab));
    }
    w->tabs = nt;
    w->tab_cap = ncap;
    return 1;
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
            g_app.windows[i].tab_menu_hover = -1;
            g_app.windows[i].tab_menu_idx = -1;
            g_app.windows[i].rename_tab_idx = -1;
            g_app.windows[i].tab_list_hover = -1;
            g_app.windows[i].hover_fzf_row = -1;
            g_app.windows[i].pressed_fzf_row = -1;
            g_app.windows[i].hover_pane_close = -1;
            g_app.windows[i].pressed_pane_close = -1;
            g_app.windows[i].is_focused = 1;
            up_win_ensure_tab_cap(&g_app.windows[i], 16);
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

static uint32_t up_blend_rgb(uint32_t fg, uint32_t bg, int fg_pct) {
    if (fg_pct >= 100) return fg;
    if (fg_pct <= 0) return bg;
    int bg_pct = 100 - fg_pct;
    int r = (int)(((fg >> 16) & 0xFF) * fg_pct + ((bg >> 16) & 0xFF) * bg_pct) / 100;
    int g = (int)(((fg >> 8) & 0xFF) * fg_pct + ((bg >> 8) & 0xFF) * bg_pct) / 100;
    int b = (int)((fg & 0xFF) * fg_pct + (bg & 0xFF) * bg_pct) / 100;
    return (uint32_t)(((r & 0xFF) << 16) | ((g & 0xFF) << 8) | (b & 0xFF));
}

static uint32_t up_ui_press_bg(const UpTheme* t) {
    return (t && t->is_dark) ? 0x2F3748u : 0xCBD5E1u;
}

static uint32_t up_ui_hover_border(const UpTheme* t) {
    return (t && t->is_dark) ? 0x4E4E5Au : 0xA1A1AAu;
}

static uint32_t up_ui_press_border(const UpTheme* t) {
    return (t && t->is_dark) ? 0x60A5FAu : 0x3B82F6u;
}

/* Full-width bottom-docked command history search bar (Ctrl+Shift+F) - single clean bar, zero nested boxes */
static void up_fzf_panel_rect(int win_w, int win_h, int settings_open, int drawer_w, int titlebar_h,
                              int* ox, int* oy, int* ow, int* oh,
                              int* ix, int* iy, int* iw, int* ih,
                              int* list_y, int* row_h, int* max_rows) {
    int pw = win_w - (settings_open ? drawer_w : 0);
    if (pw < 260) pw = win_w;
    int avail_h = win_h - titlebar_h;
    int ph = (avail_h * 46) / 100;
    if (ph < 252) ph = 252;
    if (ph > avail_h - 48) ph = avail_h - 48;
    if (ph < 140) ph = avail_h;
    int px = 0;
    int py = win_h - ph;
    int in_x = px + 28;
    int in_y = py + 2;
    int in_w = pw - 132;
    int in_h = 40;
    int ly = py + 52;
    int rh = 30;
    int mr = (win_h - ly - 10) / rh;
    if (mr < 1) mr = 1;
    if (ox) *ox = px;
    if (oy) *oy = py;
    if (ow) *ow = pw;
    if (oh) *oh = ph;
    if (ix) *ix = in_x;
    if (iy) *iy = in_y;
    if (iw) *iw = in_w;
    if (ih) *ih = in_h;
    if (list_y) *list_y = ly;
    if (row_h) *row_h = rh;
    if (max_rows) *max_rows = mr;
}

static const UpTheme* up_cur_theme(void) {
    static const UpTheme fallback = {
        "mono-dark", "Mono Dark", 1,
        0x0B0B0C, 0x141416, 0x1D1D20, 0x27272B,
        0xF4F4F5, 0xA1A1AA, 0x0B0B0C, 0xF4F4F5
    };
    if (g_app.theme_count <= 0) return &fallback;
    if (g_app.active_theme < 0 || g_app.active_theme >= g_app.theme_count) return &g_app.themes[0];
    return &g_app.themes[g_app.active_theme];
}

/* --- Cursor Blink & Unicode / UTF-8 / East Asian Width Engine --- */
static void up_cursor_touch_activity(void) {
    g_app.last_activity_ms = up_now_ms();
    g_app.cursor_blink_on = 1;
}

static int up_cursor_is_visible(void) {
    int64_t now = up_now_ms();
    int64_t dt = now - g_app.last_activity_ms;
    if (dt < 550) return 1;
    return (((dt - 550) / 530) % 2) == 0 ? 0 : 1;
}

static int up_wcwidth(uint32_t cp) {
    if (cp == 0) return 0;
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return 0;
    /* Combining marks, zero-width formatters, Hangul Jungseong/Jongseong Jamo */
    if ((cp >= 0x0300 && cp <= 0x036F) ||
        (cp >= 0x0483 && cp <= 0x0489) ||
        (cp >= 0x0591 && cp <= 0x05BD) ||
        (cp >= 0x0610 && cp <= 0x061A) ||
        (cp >= 0x064B && cp <= 0x065F) ||
        (cp >= 0x1160 && cp <= 0x11FF) ||
        (cp >= 0x1AB0 && cp <= 0x1AFF) ||
        (cp >= 0x1DC0 && cp <= 0x1DFF) ||
        (cp >= 0x200B && cp <= 0x200F) ||
        (cp >= 0x202A && cp <= 0x202E) ||
        (cp >= 0x20D0 && cp <= 0x20FF) ||
        (cp >= 0xD7B0 && cp <= 0xD7FF) ||
        (cp >= 0xFE00 && cp <= 0xFE0F) ||
        (cp >= 0xFE20 && cp <= 0xFE2F) ||
        (cp == 0xFEFF)) return 0;
    /* East Asian Wide / Fullwidth: Hangul, CJK, Kana, Fullwidth ASCII, Emoji */
    if ((cp >= 0x1100 && cp <= 0x115F) ||
        (cp == 0x2329 || cp == 0x232A) ||
        (cp >= 0x2E80 && cp <= 0xA4CF && cp != 0x303F) ||
        (cp >= 0xA960 && cp <= 0xA97F) ||
        (cp >= 0xAC00 && cp <= 0xD7A3) ||
        (cp >= 0xF900 && cp <= 0xFAFF) ||
        (cp >= 0xFE10 && cp <= 0xFE19) ||
        (cp >= 0xFE30 && cp <= 0xFE6F) ||
        (cp >= 0xFF00 && cp <= 0xFF60) ||
        (cp >= 0xFFE0 && cp <= 0xFFE6) ||
        (cp >= 0x1F300 && cp <= 0x1FAFF) ||
        (cp >= 0x20000 && cp <= 0x3FFFD)) return 2;
    return 1;
}

static int up_utf8_encode(uint32_t cp, char* out) {
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    } else if (cp < 0x800) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp < 0x10000) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    } else if (cp <= 0x10FFFF) {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        return 4;
    }
    out[0] = '?';
    return 1;
}

static uint32_t up_utf8_decode_next(const char* s, int len, int* pos) {
    if (!s || !pos || *pos >= len) return 0;
    unsigned char b0 = (unsigned char)s[*pos];
    if (b0 < 0x80) { (*pos)++; return (uint32_t)b0; }
    if ((b0 & 0xE0) == 0xC0 && *pos + 1 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x1F) << 6) | (uint32_t)((unsigned char)s[*pos + 1] & 0x3F);
        *pos += 2; return cp;
    }
    if ((b0 & 0xF0) == 0xE0 && *pos + 2 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x0F) << 12) |
                      ((uint32_t)((unsigned char)s[*pos + 1] & 0x3F) << 6) |
                      (uint32_t)((unsigned char)s[*pos + 2] & 0x3F);
        *pos += 3; return cp;
    }
    if ((b0 & 0xF8) == 0xF0 && *pos + 3 < len) {
        uint32_t cp = ((uint32_t)(b0 & 0x07) << 18) |
                      ((uint32_t)((unsigned char)s[*pos + 1] & 0x3F) << 12) |
                      ((uint32_t)((unsigned char)s[*pos + 2] & 0x3F) << 6) |
                      (uint32_t)((unsigned char)s[*pos + 3] & 0x3F);
        *pos += 4; return cp;
    }
    (*pos)++;
    return (uint32_t)b0;
}

static int up_utf8_prev_char(const char* s, int pos) {
    if (!s || pos <= 0) return 0;
    pos--;
    while (pos > 0 && (((unsigned char)s[pos]) & 0xC0) == 0x80) pos--;
    return pos;
}

static int up_utf8_next_char(const char* s, int len, int pos) {
    if (!s || pos >= len) return len;
    pos++;
    while (pos < len && (((unsigned char)s[pos]) & 0xC0) == 0x80) pos++;
    return pos;
}

static int up_utf8_display_width(const char* s, int byte_len) {
    int cols = 0, pos = 0;
    if (!s || byte_len <= 0) return 0;
    while (pos < byte_len) {
        uint32_t cp = up_utf8_decode_next(s, byte_len, &pos);
        cols += up_wcwidth(cp);
    }
    return cols;
}

static int up_utf8_col_to_byte(const char* s, int byte_len, int target_col) {
    if (!s || byte_len <= 0 || target_col <= 0) return 0;
    int col = 0, pos = 0;
    while (pos < byte_len) {
        int prev = pos;
        uint32_t cp = up_utf8_decode_next(s, byte_len, &pos);
        int w = up_wcwidth(cp);
        if (w <= 0) w = 1;
        if (target_col < col + (w > 1 ? 1 : 1)) return prev;
        col += w;
        if (target_col < col) return (target_col - (col - w) >= w / 2) ? pos : prev;
    }
    return byte_len;
}

static int up_cell_to_utf8(const UpCell* cell, char* out, size_t cap) {
    if (!cell || !out || cap < 8) return 0;
    if (cell->width == 0 || cell->ch == 0) { out[0] = '\0'; return 0; }
    int n = up_utf8_encode(cell->ch, out);
    for (int i = 0; i < cell->comb_len && i < 3 && (size_t)(n + 5) < cap; i++) {
        n += up_utf8_encode(cell->comb[i], out + n);
    }
    out[n] = '\0';
    return n;
}

/* --- UTF-8 & IME-aware Text Input Controller (used by Ctrl+F & Ctrl+Shift+F) --- */
static void up_ti_clear(UpTextInput* ti) {
    if (!ti) return;
    ti->buf[0] = '\0';
    ti->len = 0;
    ti->cursor = 0;
    ti->sel_anchor = 0;
    ti->dragging = 0;
}

static void up_ti_set(UpTextInput* ti, const char* utf8) {
    if (!ti) return;
    snprintf(ti->buf, sizeof(ti->buf), "%s", utf8 ? utf8 : "");
    ti->len = (int)strlen(ti->buf);
    ti->cursor = ti->len;
    ti->sel_anchor = ti->len;
    ti->dragging = 0;
}

static int up_ti_has_sel(const UpTextInput* ti) {
    return ti && ti->cursor != ti->sel_anchor;
}

static void up_ti_sel_range(const UpTextInput* ti, int* s0, int* s1) {
    int a = ti ? ti->sel_anchor : 0;
    int b = ti ? ti->cursor : 0;
    if (a > b) { int tmp = a; a = b; b = tmp; }
    if (s0) *s0 = a;
    if (s1) *s1 = b;
}

static int up_ti_delete_sel(UpTextInput* ti) {
    if (!up_ti_has_sel(ti)) return 0;
    int s0, s1;
    up_ti_sel_range(ti, &s0, &s1);
    memmove(ti->buf + s0, ti->buf + s1, (size_t)(ti->len - s1 + 1));
    ti->len -= (s1 - s0);
    ti->cursor = ti->sel_anchor = s0;
    return 1;
}

static void up_ti_insert_utf8(UpTextInput* ti, const char* utf8) {
    if (!ti || !utf8 || !utf8[0]) return;
    up_ti_delete_sel(ti);
    int n = (int)strlen(utf8);
    if (ti->len + n >= (int)sizeof(ti->buf) - 1) return;
    memmove(ti->buf + ti->cursor + n, ti->buf + ti->cursor, (size_t)(ti->len - ti->cursor + 1));
    memcpy(ti->buf + ti->cursor, utf8, (size_t)n);
    ti->len += n;
    ti->cursor += n;
    ti->sel_anchor = ti->cursor;
    up_cursor_touch_activity();
}

static int up_ti_backspace(UpTextInput* ti) {
    if (!ti) return 0;
    up_cursor_touch_activity();
    if (up_ti_delete_sel(ti)) return 1;
    if (ti->cursor <= 0) return 0;
    int prev = up_utf8_prev_char(ti->buf, ti->cursor);
    memmove(ti->buf + prev, ti->buf + ti->cursor, (size_t)(ti->len - ti->cursor + 1));
    ti->len -= (ti->cursor - prev);
    ti->cursor = ti->sel_anchor = prev;
    return 1;
}

static int up_ti_delete(UpTextInput* ti) {
    if (!ti) return 0;
    up_cursor_touch_activity();
    if (up_ti_delete_sel(ti)) return 1;
    if (ti->cursor >= ti->len) return 0;
    int next = up_utf8_next_char(ti->buf, ti->len, ti->cursor);
    memmove(ti->buf + ti->cursor, ti->buf + next, (size_t)(ti->len - next + 1));
    ti->len -= (next - ti->cursor);
    ti->sel_anchor = ti->cursor;
    return 1;
}

static void up_ti_move_left(UpTextInput* ti, int extend_sel) {
    if (!ti) return;
    up_cursor_touch_activity();
    if (!extend_sel && up_ti_has_sel(ti)) {
        int s0, s1; up_ti_sel_range(ti, &s0, &s1);
        ti->cursor = ti->sel_anchor = s0;
        return;
    }
    ti->cursor = up_utf8_prev_char(ti->buf, ti->cursor);
    if (!extend_sel) ti->sel_anchor = ti->cursor;
}

static void up_ti_move_right(UpTextInput* ti, int extend_sel) {
    if (!ti) return;
    up_cursor_touch_activity();
    if (!extend_sel && up_ti_has_sel(ti)) {
        int s0, s1; up_ti_sel_range(ti, &s0, &s1);
        ti->cursor = ti->sel_anchor = s1;
        return;
    }
    ti->cursor = up_utf8_next_char(ti->buf, ti->len, ti->cursor);
    if (!extend_sel) ti->sel_anchor = ti->cursor;
}

static void up_ti_move_home(UpTextInput* ti, int extend_sel) {
    if (!ti) return;
    up_cursor_touch_activity();
    ti->cursor = 0;
    if (!extend_sel) ti->sel_anchor = 0;
}

static void up_ti_move_end(UpTextInput* ti, int extend_sel) {
    if (!ti) return;
    up_cursor_touch_activity();
    ti->cursor = ti->len;
    if (!extend_sel) ti->sel_anchor = ti->len;
}

static void up_ti_select_all(UpTextInput* ti) {
    if (!ti) return;
    ti->sel_anchor = 0;
    ti->cursor = ti->len;
    up_cursor_touch_activity();
}

static int up_ti_copy_sel(const UpTextInput* ti, char* out, size_t cap) {
    if (!ti || !out || cap == 0) return 0;
    out[0] = '\0';
    if (!up_ti_has_sel(ti)) return 0;
    int s0, s1;
    up_ti_sel_range(ti, &s0, &s1);
    int n = s1 - s0;
    if (n >= (int)cap) n = (int)cap - 1;
    memcpy(out, ti->buf + s0, (size_t)n);
    out[n] = '\0';
    return n;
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
    c->comb_len = 0;
    c->width = 1;
    c->fg = fg;
    c->bg = bg;
    c->bold = 0;
}

static inline UpCell* up_vt_row(const UpVt* vt, int r) {
    if (!vt || !vt->cells || r < 0 || r >= vt->cell_rows) return NULL;
    return &vt->cells[(size_t)r * (size_t)vt->cell_stride];
}

static inline UpCell* up_vt_sb_row(const UpVt* vt, int sb_idx, int* out_cols) {
    if (out_cols) *out_cols = 0;
    if (!vt || !vt->sb_rows || vt->sb_cap <= 0 || sb_idx < 0 || sb_idx >= vt->sb_count) return NULL;
    int ring = (vt->sb_head - vt->sb_count + sb_idx + vt->sb_cap * 2) % vt->sb_cap;
    if (out_cols) *out_cols = vt->sb_cols ? vt->sb_cols[ring] : 0;
    return vt->sb_rows[ring];
}

static void up_vt_clear_wide_pair(UpVt* vt, int r, int c) {
    UpCell* row = up_vt_row(vt, r);
    if (!row || c < 0 || c >= vt->cols) return;
    if (row[c].width == 2 && c + 1 < vt->cols && row[c + 1].width == 0) {
        up_vt_clear_cell(&row[c + 1], vt->def_fg, vt->def_bg);
    } else if (row[c].width == 0 && c > 0 && row[c - 1].width == 2) {
        up_vt_clear_cell(&row[c - 1], vt->def_fg, vt->def_bg);
    }
}

static void up_vt_init(UpVt* vt, int cols, int rows, uint32_t fg, uint32_t bg) {
    memset(vt, 0, sizeof(*vt));
    vt->cols = cols > 20 ? (cols < UP_VT_MAX_COLS ? cols : UP_VT_MAX_COLS) : 80;
    vt->rows = rows > 4 ? (rows < UP_VT_MAX_ROWS ? rows : UP_VT_MAX_ROWS) : 24;
    vt->show_cursor = 1;
    vt->def_fg = vt->cur_fg = fg;
    vt->def_bg = vt->cur_bg = bg;
    vt->cell_stride = vt->cols;
    vt->cell_rows = vt->rows;
    vt->sb_cap = UP_VT_SCROLLBACK;
    size_t total = (size_t)vt->cell_rows * (size_t)vt->cell_stride;
    vt->cells = (UpCell*)calloc(total, sizeof(UpCell));
    if (vt->cells) {
        for (size_t i = 0; i < total; i++) up_vt_clear_cell(&vt->cells[i], fg, bg);
    }
    /* sb_rows & sb_cols allocated lazily on first scroll-up for minimal RAM with 200+ tabs */
    vt->sb_rows = NULL;
    vt->sb_cols = NULL;
}

static void up_vt_free(UpVt* vt) {
    if (!vt) return;
    if (vt->cells) { free(vt->cells); vt->cells = NULL; }
    if (vt->sb_rows) {
        for (int i = 0; i < vt->sb_cap; i++) {
            if (vt->sb_rows[i]) { free(vt->sb_rows[i]); vt->sb_rows[i] = NULL; }
        }
        free(vt->sb_rows);
        vt->sb_rows = NULL;
    }
    if (vt->sb_cols) { free(vt->sb_cols); vt->sb_cols = NULL; }
    vt->sb_count = 0;
    vt->sb_head = 0;
}

static void up_vt_trim_scrollback(UpVt* vt, int max_keep) {
    if (!vt || !vt->sb_rows || vt->sb_cap <= 0 || max_keep < 0) return;
    while (vt->sb_count > max_keep) {
        int oldest = (vt->sb_head - vt->sb_count + vt->sb_cap * 2) % vt->sb_cap;
        if (vt->sb_rows[oldest]) {
            free(vt->sb_rows[oldest]);
            vt->sb_rows[oldest] = NULL;
        }
        if (vt->sb_cols) vt->sb_cols[oldest] = 0;
        vt->sb_count--;
    }
    if (vt->scroll_offset > vt->sb_count) vt->scroll_offset = vt->sb_count;
}

static size_t up_vt_bytes(const UpVt* vt) {
    if (!vt) return 0;
    size_t bytes = vt->cells ? ((size_t)vt->cell_rows * (size_t)vt->cell_stride * sizeof(UpCell)) : 0;
    if (vt->sb_rows && vt->sb_cols) {
        bytes += (size_t)vt->sb_cap * (sizeof(UpCell*) + sizeof(int));
        for (int i = 0; i < vt->sb_cap; i++) {
            if (vt->sb_rows[i] && vt->sb_cols[i] > 0) {
                bytes += (size_t)vt->sb_cols[i] * sizeof(UpCell);
            }
        }
    }
    return bytes;
}

static void up_vt_apply_theme_defaults(UpVt* vt, uint32_t old_fg, uint32_t old_bg, uint32_t new_fg, uint32_t new_bg) {
    if (!vt || !vt->cells) return;
    size_t total = (size_t)vt->cell_rows * (size_t)vt->cell_stride;
    for (size_t i = 0; i < total; i++) {
        if (vt->cells[i].fg == old_fg) vt->cells[i].fg = new_fg;
        if (vt->cells[i].bg == old_bg) vt->cells[i].bg = new_bg;
    }
    if (vt->sb_rows && vt->sb_cols) {
        for (int r = 0; r < vt->sb_cap; r++) {
            UpCell* sr = vt->sb_rows[r];
            int sc = vt->sb_cols[r];
            if (!sr || sc <= 0) continue;
            for (int c = 0; c < sc; c++) {
                if (sr[c].fg == old_fg) sr[c].fg = new_fg;
                if (sr[c].bg == old_bg) sr[c].bg = new_bg;
            }
        }
    }
    if (vt->cur_fg == old_fg) vt->cur_fg = new_fg;
    if (vt->cur_bg == old_bg) vt->cur_bg = new_bg;
    vt->def_fg = new_fg;
    vt->def_bg = new_bg;
}

static void up_vt_scroll_up(UpVt* vt) {
    if (!vt || !vt->cells || vt->rows <= 0 || vt->cols <= 0) return;
    if (vt->sb_cap <= 0) vt->sb_cap = UP_VT_SCROLLBACK;
    if (!vt->sb_rows) {
        vt->sb_rows = (UpCell**)calloc((size_t)vt->sb_cap, sizeof(UpCell*));
        vt->sb_cols = (int*)calloc((size_t)vt->sb_cap, sizeof(int));
    }
    if (vt->sb_rows && vt->sb_cols) {
        int dst_row = vt->sb_head;
        UpCell* top = up_vt_row(vt, 0);
        /* Trim trailing default spaces to minimize per-row scrollback RAM */
        int save_cols = vt->cols;
        while (save_cols > 1 && top[save_cols - 1].width == 1 && top[save_cols - 1].ch == ' ' &&
               top[save_cols - 1].bg == vt->def_bg && top[save_cols - 1].comb_len == 0) {
            save_cols--;
        }
        if (vt->sb_rows[dst_row]) free(vt->sb_rows[dst_row]);
        vt->sb_rows[dst_row] = (UpCell*)malloc((size_t)save_cols * sizeof(UpCell));
        if (vt->sb_rows[dst_row]) {
            memcpy(vt->sb_rows[dst_row], top, (size_t)save_cols * sizeof(UpCell));
            vt->sb_cols[dst_row] = save_cols;
        } else {
            vt->sb_cols[dst_row] = 0;
        }
        vt->sb_head = (vt->sb_head + 1) % vt->sb_cap;
        if (vt->sb_count < vt->sb_cap) vt->sb_count++;
        /* Pin scrolled-up viewport to the exact lines the user is reading while new output streams */
        if (vt->scroll_offset > 0 && vt->scroll_offset < vt->sb_count) {
            vt->scroll_offset++;
        }
    }

    for (int r = 0; r < vt->rows - 1; r++) {
        memcpy(up_vt_row(vt, r), up_vt_row(vt, r + 1), (size_t)vt->cols * sizeof(UpCell));
    }
    UpCell* last = up_vt_row(vt, vt->rows - 1);
    for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&last[c], vt->def_fg, vt->def_bg);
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
    int w = up_wcwidth(cp);

    /* Zero-width combining mark or Hangul Jamo composition (NFD -> NFC syllable on the fly!) */
    if (w == 0) {
        int pr = vt->cur_row;
        int pc = vt->wrap_pending ? (vt->cols - 1) : (vt->cur_col - 1);
        if (pc >= 0 && pr >= 0 && pr < vt->rows) {
            UpCell* row = up_vt_row(vt, pr);
            if (!row) return;
            if (row[pc].width == 0 && pc > 0) pc--;
            UpCell* prev = &row[pc];
            /* Hangul NFD L + V -> LV syllable */
            if (prev->ch >= 0x1100 && prev->ch <= 0x1112 && cp >= 0x1161 && cp <= 0x1175) {
                uint32_t L = prev->ch - 0x1100;
                uint32_t V = cp - 0x1161;
                prev->ch = 0xAC00 + (L * 21 + V) * 28;
                return;
            }
            /* Hangul NFD LV + T -> LVT syllable */
            if (prev->ch >= 0xAC00 && prev->ch <= 0xD7A3 && ((prev->ch - 0xAC00) % 28) == 0 &&
                cp >= 0x11A8 && cp <= 0x11C2) {
                prev->ch += (cp - 0x11A7);
                return;
            }
            if (prev->comb_len < 3 && prev->ch != ' ') {
                prev->comb[prev->comb_len++] = cp;
            }
        }
        return;
    }

    if (vt->wrap_pending || vt->cur_col >= vt->cols) {
        vt->wrap_pending = 0;
        vt->cur_col = 0;
        up_vt_newline(vt);
    }
    /* Wide 2-column glyph at last column wraps cleanly to next row */
    if (w == 2 && vt->cur_col == vt->cols - 1) {
        up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
        up_vt_clear_cell(&up_vt_row(vt, vt->cur_row)[vt->cur_col], vt->cur_fg, vt->cur_bg);
        vt->cur_col = 0;
        up_vt_newline(vt);
    }

    up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
    UpCell* cur_r = up_vt_row(vt, vt->cur_row);
    if (!cur_r) return;
    UpCell* cell = &cur_r[vt->cur_col];
    cell->ch = cp;
    cell->comb_len = 0;
    cell->width = (uint8_t)w;
    cell->fg = vt->cur_inv ? vt->cur_bg : vt->cur_fg;
    cell->bg = vt->cur_inv ? vt->cur_fg : vt->cur_bg;
    cell->bold = vt->cur_bold;
    vt->last_cp = cp;

    if (w == 2 && vt->cur_col + 1 < vt->cols) {
        up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col + 1);
        UpCell* sp = &cur_r[vt->cur_col + 1];
        sp->ch = 0;
        sp->comb_len = 0;
        sp->width = 0;
        sp->fg = cell->fg;
        sp->bg = cell->bg;
        sp->bold = cell->bold;
    }

    if (vt->cur_col + w >= vt->cols) {
        vt->cur_col = vt->cols - 1;
        vt->wrap_pending = 1;
    } else {
        vt->cur_col += w;
        vt->wrap_pending = 0;
    }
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
                else if (params[k] == 2004) vt->bracketed_paste = on;
            }
        }
        return;
    }

    switch (final_ch) {
        case 'm': up_vt_handle_sgr(vt, params, np); break;
        case 'A': vt->wrap_pending = 0; vt->cur_row -= p0; if (vt->cur_row < 0) vt->cur_row = 0; break;
        case 'B': vt->wrap_pending = 0; vt->cur_row += p0; if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1; break;
        case 'C': vt->wrap_pending = 0; vt->cur_col += p0; if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1; break;
        case 'D': vt->wrap_pending = 0; vt->cur_col -= p0; if (vt->cur_col < 0) vt->cur_col = 0; break;
        case 'E': vt->wrap_pending = 0; vt->cur_col = 0; vt->cur_row += p0; if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1; break;
        case 'F': vt->wrap_pending = 0; vt->cur_col = 0; vt->cur_row -= p0; if (vt->cur_row < 0) vt->cur_row = 0; break;
        case 'G': vt->wrap_pending = 0; vt->cur_col = p0 - 1; if (vt->cur_col < 0) vt->cur_col = 0; if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1; break;
        case 'd': vt->wrap_pending = 0; vt->cur_row = p0 - 1; if (vt->cur_row < 0) vt->cur_row = 0; if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1; break;
        case 's': vt->saved_col = vt->cur_col; vt->saved_row = vt->cur_row; break;
        case 'u': vt->wrap_pending = 0; vt->cur_col = vt->saved_col; vt->cur_row = vt->saved_row; break;
        case 'H':
        case 'f':
            vt->wrap_pending = 0;
            vt->cur_row = p0 - 1;
            vt->cur_col = p1 - 1;
            if (vt->cur_row < 0) vt->cur_row = 0;
            if (vt->cur_row >= vt->rows) vt->cur_row = vt->rows - 1;
            if (vt->cur_col < 0) vt->cur_col = 0;
            if (vt->cur_col >= vt->cols) vt->cur_col = vt->cols - 1;
            break;
        case 'J': {
            vt->wrap_pending = 0;
            int mode = (np > 0) ? params[0] : 0;
            if (mode == 2 || mode == 3) {
                for (int r = 0; r < vt->rows; r++) {
                    UpCell* row = up_vt_row(vt, r);
                    for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
                }
                if (mode == 2) { vt->cur_row = 0; vt->cur_col = 0; }
            } else if (mode == 0) {
                up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
                UpCell* crow = up_vt_row(vt, vt->cur_row);
                for (int c = vt->cur_col; c < vt->cols; c++) up_vt_clear_cell(&crow[c], vt->def_fg, vt->def_bg);
                for (int r = vt->cur_row + 1; r < vt->rows; r++) {
                    UpCell* row = up_vt_row(vt, r);
                    for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
                }
            } else if (mode == 1) {
                for (int r = 0; r < vt->cur_row; r++) {
                    UpCell* row = up_vt_row(vt, r);
                    for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
                }
                up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
                UpCell* crow = up_vt_row(vt, vt->cur_row);
                for (int c = 0; c <= vt->cur_col && c < vt->cols; c++) up_vt_clear_cell(&crow[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'K': {
            vt->wrap_pending = 0;
            int mode = (np > 0) ? params[0] : 0;
            int start = (mode == 0) ? vt->cur_col : 0;
            int end = (mode == 1) ? (vt->cur_col + 1) : vt->cols;
            if (end > vt->cols) end = vt->cols;
            if (start > 0 && start < vt->cols) up_vt_clear_wide_pair(vt, vt->cur_row, start);
            if (end > 0 && end < vt->cols) up_vt_clear_wide_pair(vt, vt->cur_row, end - 1);
            UpCell* crow = up_vt_row(vt, vt->cur_row);
            for (int c = start; c < end; c++) up_vt_clear_cell(&crow[c], vt->def_fg, vt->def_bg);
            break;
        }
        case 'P': { /* DCH: Delete p0 characters at cursor, shifting rest of line left */
            vt->wrap_pending = 0;
            int n = p0;
            if (n > vt->cols - vt->cur_col) n = vt->cols - vt->cur_col;
            if (n > 0) {
                UpCell* row = up_vt_row(vt, vt->cur_row);
                up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
                if (vt->cur_col + n < vt->cols) up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col + n);
                int move = vt->cols - (vt->cur_col + n);
                if (move > 0) memmove(&row[vt->cur_col], &row[vt->cur_col + n], (size_t)move * sizeof(UpCell));
                for (int c = vt->cols - n; c < vt->cols; c++)
                    up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case '@': { /* ICH: Insert p0 blank characters at cursor, shifting rest of line right */
            vt->wrap_pending = 0;
            int n = p0;
            if (n > vt->cols - vt->cur_col) n = vt->cols - vt->cur_col;
            if (n > 0) {
                UpCell* row = up_vt_row(vt, vt->cur_row);
                up_vt_clear_wide_pair(vt, vt->cur_row, vt->cur_col);
                int move = vt->cols - (vt->cur_col + n);
                if (move > 0) memmove(&row[vt->cur_col + n], &row[vt->cur_col], (size_t)move * sizeof(UpCell));
                for (int c = vt->cur_col; c < vt->cur_col + n; c++)
                    up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
                if (vt->cols > 0 && row[vt->cols - 1].width == 2)
                    up_vt_clear_cell(&row[vt->cols - 1], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'L': { /* IL: Insert p0 lines */
            vt->wrap_pending = 0;
            int n = p0;
            if (n > vt->rows - vt->cur_row) n = vt->rows - vt->cur_row;
            for (int r = vt->rows - 1; r >= vt->cur_row + n; r--) {
                memcpy(up_vt_row(vt, r), up_vt_row(vt, r - n), (size_t)vt->cols * sizeof(UpCell));
            }
            for (int r = vt->cur_row; r < vt->cur_row + n; r++) {
                UpCell* row = up_vt_row(vt, r);
                for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'M': { /* DL: Delete p0 lines */
            vt->wrap_pending = 0;
            int n = p0;
            if (n > vt->rows - vt->cur_row) n = vt->rows - vt->cur_row;
            for (int r = vt->cur_row; r < vt->rows - n; r++) {
                memcpy(up_vt_row(vt, r), up_vt_row(vt, r + n), (size_t)vt->cols * sizeof(UpCell));
            }
            for (int r = vt->rows - n; r < vt->rows; r++) {
                UpCell* row = up_vt_row(vt, r);
                for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'X': {
            vt->wrap_pending = 0;
            UpCell* crow = up_vt_row(vt, vt->cur_row);
            for (int c = vt->cur_col; c < vt->cur_col + p0 && c < vt->cols; c++) {
                up_vt_clear_wide_pair(vt, vt->cur_row, c);
                up_vt_clear_cell(&crow[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        case 'b': { /* REP: Repeat preceding graphic character p0 times (used by xterm-256color TUIs) */
            if (vt->last_cp >= 0x20) {
                int n = p0;
                int max_rep = vt->cols * 4;
                if (n > max_rep) n = max_rep;
                uint32_t rep_cp = vt->last_cp;
                for (int k = 0; k < n; k++) up_vt_put_cp(vt, rep_cp);
            }
            break;
        }
        case 'S': { /* SU: Scroll up p0 lines */
            int n = p0 > vt->rows ? vt->rows : p0;
            for (int k = 0; k < n; k++) up_vt_scroll_up(vt);
            break;
        }
        case 'T': { /* SD: Scroll down p0 lines */
            int n = p0 > vt->rows ? vt->rows : p0;
            for (int r = vt->rows - 1; r >= n; r--) {
                memcpy(up_vt_row(vt, r), up_vt_row(vt, r - n), (size_t)vt->cols * sizeof(UpCell));
            }
            for (int r = 0; r < n; r++) {
                UpCell* row = up_vt_row(vt, r);
                for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&row[c], vt->def_fg, vt->def_bg);
            }
            break;
        }
        default: break;
    }
}

static void up_vt_feed(UpVt* vt, const char* data, size_t len) {
    if (!vt || !vt->cells || !data) return;
    if (len > 0) vt->gen++;
    /* Preserve user's scroll_offset during live spinner animations & streaming output */
    for (size_t i = 0; i < len; i++) {
        unsigned char b = (unsigned char)data[i];
        if (vt->esc_state == 1) {
            if (b == '[') { vt->esc_state = 2; vt->csi_len = 0; }
            else if (b == ']') { vt->esc_state = 3; vt->osc_len = 0; }
            else if (b == '(' || b == ')') { vt->esc_state = 5; }
            else if (b == '7') { vt->saved_col = vt->cur_col; vt->saved_row = vt->cur_row; vt->esc_state = 0; }
            else if (b == '8') { vt->cur_col = vt->saved_col; vt->cur_row = vt->saved_row; vt->wrap_pending = 0; vt->esc_state = 0; }
            else if (b == 'M') { /* RI: Reverse Index */
                vt->wrap_pending = 0;
                if (vt->cur_row > 0) {
                    vt->cur_row--;
                } else {
                    for (int r = vt->rows - 1; r >= 1; r--) {
                        memcpy(up_vt_row(vt, r), up_vt_row(vt, r - 1), (size_t)vt->cols * sizeof(UpCell));
                    }
                    UpCell* top = up_vt_row(vt, 0);
                    for (int c = 0; c < vt->cols; c++) up_vt_clear_cell(&top[c], vt->def_fg, vt->def_bg);
                }
                vt->esc_state = 0;
            }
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
        if (b == '\r') { vt->cur_col = 0; vt->wrap_pending = 0; continue; }
        if (b == '\n') { vt->wrap_pending = 0; up_vt_newline(vt); continue; }
        if (b == '\b') {
            if (vt->wrap_pending) { vt->wrap_pending = 0; }
            else if (vt->cur_col > 0) { vt->cur_col--; }
            continue;
        }
        if (b == '\t') { vt->wrap_pending = 0; int next = (vt->cur_col + 8) & ~7; vt->cur_col = next < vt->cols ? next : vt->cols - 1; continue; }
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
    if (!vt) return;
    if (new_cols < 20) new_cols = 20;
    if (new_cols > UP_VT_MAX_COLS) new_cols = UP_VT_MAX_COLS;
    if (new_rows < 4) new_rows = 4;
    if (new_rows > UP_VT_MAX_ROWS) new_rows = UP_VT_MAX_ROWS;
    if (new_cols > vt->cell_stride || new_rows > vt->cell_rows || !vt->cells) {
        int ns = new_cols > vt->cell_stride ? new_cols : vt->cell_stride;
        int nr = new_rows > vt->cell_rows ? new_rows : vt->cell_rows;
        UpCell* nc = (UpCell*)calloc((size_t)nr * (size_t)ns, sizeof(UpCell));
        if (nc) {
            for (size_t i = 0; i < (size_t)nr * (size_t)ns; i++) up_vt_clear_cell(&nc[i], vt->def_fg, vt->def_bg);
            if (vt->cells) {
                int copy_r = vt->rows < nr ? vt->rows : nr;
                int copy_c = vt->cols < ns ? vt->cols : ns;
                for (int r = 0; r < copy_r; r++) {
                    memcpy(&nc[(size_t)r * (size_t)ns], up_vt_row(vt, r), (size_t)copy_c * sizeof(UpCell));
                }
                free(vt->cells);
            }
            vt->cells = nc;
            vt->cell_stride = ns;
            vt->cell_rows = nr;
        }
    }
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
    for (int r = 0; r < vt->rows && pos + 8 < cap; r++) {
        const UpCell* row = up_vt_row(vt, r);
        int last_non_space = -1;
        for (int c = 0; c < vt->cols; c++) {
            const UpCell* cell = &row[c];
            if (cell->width > 0 && cell->ch != ' ' && cell->ch != 0) last_non_space = c;
        }
        for (int c = 0; c <= last_non_space && pos + 16 < cap; c++) {
            const UpCell* cell = &row[c];
            if (cell->width == 0) continue;
            char u8[20];
            int n = up_cell_to_utf8(cell, u8, sizeof(u8));
            if (n > 0) { memcpy(out + pos, u8, (size_t)n); pos += (size_t)n; }
            else out[pos++] = ' ';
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

static int up_app_total_panes(void) {
    int total = 0;
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use || !w->tabs) continue;
        for (int ti = 0; ti < w->tab_count; ti++) total += w->tabs[ti].pane_count;
    }
    return total;
}

static int up_app_live_ptys(void) {
    int live = 0;
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use || !w->tabs) continue;
        for (int ti = 0; ti < w->tab_count; ti++) {
            for (int pi = 0; pi < w->tabs[ti].pane_count; pi++) {
                if (w->tabs[ti].panes[pi] && w->tabs[ti].panes[pi]->sid > 0) live++;
            }
        }
    }
    return live;
}

static size_t up_app_estimate_vt_bytes(void) {
    size_t total = 0;
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use || !w->tabs) continue;
        for (int ti = 0; ti < w->tab_count; ti++) {
            for (int pi = 0; pi < w->tabs[ti].pane_count; pi++) {
                UpPane* p = w->tabs[ti].panes[pi];
                if (p) total += up_vt_bytes(&p->vt);
            }
        }
    }
    return total;
}

/* Automatic scrollback memory budget trimmer for extreme multi-tab stability (200+ tabs) */
static void up_app_trim_inactive_memory(void) {
    int total = up_app_total_panes();
    if (total <= 32) return;
    int keep = (total > 120) ? 40 : ((total > 64) ? 80 : 160);
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use || !w->tabs) continue;
        for (int ti = 0; ti < w->tab_count; ti++) {
            if (ti == w->active_tab) continue;
            for (int pi = 0; pi < w->tabs[ti].pane_count; pi++) {
                UpPane* p = w->tabs[ti].panes[pi];
                if (!p) continue;
#if defined(UPKIT_WINDOWS)
                EnterCriticalSection(&p->lock);
                up_vt_trim_scrollback(&p->vt, keep);
                LeaveCriticalSection(&p->lock);
#else
                pthread_mutex_lock(&p->lock);
                up_vt_trim_scrollback(&p->vt, keep);
                pthread_mutex_unlock(&p->lock);
#endif
            }
        }
    }
}

static void up_win_show_toast(UpWindow* w, const char* msg) {
    if (!w || !msg || !msg[0]) return;
    snprintf(w->toast_msg, sizeof(w->toast_msg), "%s", msg);
    w->toast_until_ms = up_now_ms() + 2400;
}

static void up_pane_ensure_pty(UpPane* p) {
    if (!p || p->sid > 0) return;
    const char* cmd = "";
    if (p->shell_idx >= 0 && p->shell_idx < g_app.shell_count) {
        cmd = g_app.shells[p->shell_idx].command;
    }
    char start_cwd[512];
    if (g_app.initial_cwd[0]) snprintf(start_cwd, sizeof(start_cwd), "%s", g_app.initial_cwd);
    else up_resolve_home_dir(start_cwd, sizeof(start_cwd));

    char launch_cmd[600];
    snprintf(launch_cmd, sizeof(launch_cmd), "%s", cmd);
#if defined(UPKIT_WINDOWS)
    if (!g_app.initial_cwd[0] && (strcmp(launch_cmd, "wsl.exe") == 0 || strstr(launch_cmd, "wsl.exe") != NULL) && !strstr(launch_cmd, " ~")) {
        snprintf(launch_cmd, sizeof(launch_cmd), "%s ~", cmd);
    }
#endif
    p->sid = upkit_pty_spawn(launch_cmd, start_cwd);
    p->pty_lazy = 0;
    if (p->sid > 0) {
        upkit_pty_resize(p->sid, p->vt.cols, p->vt.rows);
        if (!p->reader_started) {
            p->reader_stop = 0;
            p->reader_started = 1;
#if defined(UPKIT_WINDOWS)
            p->reader_thread = CreateThread(NULL, 0, up_pane_reader, p, 0, NULL);
#else
            pthread_create(&p->reader_thread, NULL, up_pane_reader, p);
#endif
        }
    }
}

static UpPane* up_pane_create_ex(int shell_idx, int cols, int rows, int lazy) {
    UpPane* p = (UpPane*)calloc(1, sizeof(UpPane));
    if (!p) return NULL;
    p->in_use = 1;
    p->id = ++g_app.next_id;
    const UpTheme* t = up_cur_theme();
    const char* title = "Shell";
    int icon = 0;
    if (shell_idx < 0 || shell_idx >= g_app.shell_count) shell_idx = g_app.default_shell;
    if (shell_idx >= 0 && shell_idx < g_app.shell_count) {
        title = g_app.shells[shell_idx].name;
        icon = g_app.shells[shell_idx].icon_kind;
    }
    p->shell_idx = shell_idx;
    snprintf(p->title, sizeof(p->title), "%s", title);
    p->icon_kind = icon;
    p->font_size = g_app.font_size > 8 ? g_app.font_size : 13;
    p->cell_w = 8;
    p->cell_h = p->font_size + 5;
    p->cell_w_f = p->font_size * 0.60;
    up_vt_init(&p->vt, cols, rows, t->term_fg, t->term_bg);
    snprintf(p->vt.title, sizeof(p->vt.title), "%s", title);
#if defined(UPKIT_WINDOWS)
    InitializeCriticalSection(&p->lock);
#else
    pthread_mutex_init(&p->lock, NULL);
#endif
    if (lazy) {
        p->sid = 0;
        p->pty_lazy = 1;
        p->reader_started = 0;
    } else {
        up_pane_ensure_pty(p);
    }
    up_app_trim_inactive_memory();
    return p;
}

static UpPane* up_pane_create(int shell_idx, int cols, int rows) {
    return up_pane_create_ex(shell_idx, cols, rows, 0);
}

static void up_pane_destroy(UpPane* p) {
    if (!p) return;
    /* Stop and join reader thread BEFORE closing PTY handles so no thread races on closed pipe FDs/HANDLEs */
    p->reader_stop = 1;
#if defined(UPKIT_WINDOWS)
    if (p->reader_started && p->reader_thread) {
        WaitForSingleObject(p->reader_thread, 400);
        CloseHandle(p->reader_thread);
        p->reader_thread = NULL;
    }
    p->reader_started = 0;
    if (p->sid > 0) {
        upkit_pty_close(p->sid);
        p->sid = -1;
    }
    DeleteCriticalSection(&p->lock);
#else
    if (p->reader_started) {
        pthread_join(p->reader_thread, NULL);
        p->reader_started = 0;
    }
    if (p->sid > 0) {
        upkit_pty_close(p->sid);
        p->sid = -1;
    }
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
    if (!w || !w->tabs || w->tab_count <= 0) return NULL;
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

static int up_split_alloc_node(UpTab* t) {
    if (!t) return -1;
    for (int i = 0; i < UP_MAX_SPLIT_NODES; i++) {
        if (!t->nodes[i].in_use) {
            memset(&t->nodes[i], 0, sizeof(UpSplitNode));
            t->nodes[i].in_use = 1;
            t->nodes[i].left_idx = -1;
            t->nodes[i].right_idx = -1;
            return i;
        }
    }
    return -1;
}

static void up_tab_init_root_pane(UpTab* t, UpPane* p) {
    if (!t) return;
    memset(t->nodes, 0, sizeof(t->nodes));
    t->root_node = -1;
    if (!p) return;
    int n = up_split_alloc_node(t);
    if (n >= 0) {
        t->nodes[n].is_split = 0;
        t->nodes[n].pane = p;
        t->root_node = n;
    }
}

static int up_tab_find_pane_node(const UpTab* t, const UpPane* p) {
    if (!t || !p) return -1;
    for (int i = 0; i < UP_MAX_SPLIT_NODES; i++) {
        if (t->nodes[i].in_use && !t->nodes[i].is_split && t->nodes[i].pane == p) return i;
    }
    return -1;
}

static int up_tab_split_leaf(UpTab* t, UpPane* target, UpPane* new_pane, int vertical, int before) {
    if (!t || !new_pane || t->pane_count >= UP_MAX_PANES) return -1;
    if (t->root_node < 0 || !target) {
        up_tab_init_root_pane(t, new_pane);
        t->panes[0] = new_pane;
        t->pane_count = 1;
        t->active_pane_idx = 0;
        return 0;
    }
    int leaf = up_tab_find_pane_node(t, target);
    if (leaf < 0) {
        up_tab_init_root_pane(t, t->panes[0]);
        leaf = up_tab_find_pane_node(t, target);
        if (leaf < 0) leaf = t->root_node;
    }
    int old_child = up_split_alloc_node(t);
    int new_child = up_split_alloc_node(t);
    if (old_child < 0 || new_child < 0) {
        if (old_child >= 0) t->nodes[old_child].in_use = 0;
        if (new_child >= 0) t->nodes[new_child].in_use = 0;
        return -1;
    }
    t->nodes[old_child].is_split = 0;
    t->nodes[old_child].pane = t->nodes[leaf].pane;
    t->nodes[new_child].is_split = 0;
    t->nodes[new_child].pane = new_pane;

    t->nodes[leaf].is_split = 1;
    t->nodes[leaf].vertical = vertical;
    t->nodes[leaf].pane = NULL;
    t->nodes[leaf].left_idx = before ? new_child : old_child;
    t->nodes[leaf].right_idx = before ? old_child : new_child;

    t->panes[t->pane_count] = new_pane;
    t->active_pane_idx = t->pane_count;
    t->pane_count++;
    t->split_vertical = vertical;
    return t->active_pane_idx;
}

static int up_tab_remove_node_rec(UpTab* t, int nidx, const UpPane* target) {
    if (!t || nidx < 0 || nidx >= UP_MAX_SPLIT_NODES || !t->nodes[nidx].in_use) return nidx;
    UpSplitNode* n = &t->nodes[nidx];
    if (!n->is_split) {
        if (n->pane == target) {
            n->in_use = 0;
            n->pane = NULL;
            return -1;
        }
        return nidx;
    }
    n->left_idx = up_tab_remove_node_rec(t, n->left_idx, target);
    n->right_idx = up_tab_remove_node_rec(t, n->right_idx, target);
    if (n->left_idx < 0 && n->right_idx < 0) {
        n->in_use = 0;
        return -1;
    }
    if (n->left_idx < 0) {
        int keep = n->right_idx;
        n->in_use = 0;
        return keep;
    }
    if (n->right_idx < 0) {
        int keep = n->left_idx;
        n->in_use = 0;
        return keep;
    }
    return nidx;
}

static void up_tab_remove_pane_tree(UpTab* t, const UpPane* target) {
    if (!t || !target) return;
    t->root_node = up_tab_remove_node_rec(t, t->root_node, target);
}

static void up_tab_swap_panes_tree(UpTab* t, UpPane* a, UpPane* b) {
    if (!t || !a || !b || a == b) return;
    int na = up_tab_find_pane_node(t, a);
    int nb = up_tab_find_pane_node(t, b);
    if (na >= 0 && nb >= 0) {
        t->nodes[na].pane = b;
        t->nodes[nb].pane = a;
    }
}

static int up_split_axis_weight(const UpTab* t, int nidx, int vertical) {
    if (!t || nidx < 0 || nidx >= UP_MAX_SPLIT_NODES || !t->nodes[nidx].in_use) return 1;
    const UpSplitNode* n = &t->nodes[nidx];
    if (!n->is_split || n->vertical != vertical) return 1;
    return up_split_axis_weight(t, n->left_idx, vertical) + up_split_axis_weight(t, n->right_idx, vertical);
}

static void up_tab_layout_node(UpTab* t, int nidx, int x, int y, int w, int h) {
    if (!t || nidx < 0 || nidx >= UP_MAX_SPLIT_NODES || !t->nodes[nidx].in_use) return;
    UpSplitNode* n = &t->nodes[nidx];
    if (!n->is_split) {
        if (n->pane) {
            n->pane->rect_x = x;
            n->pane->rect_y = y;
            n->pane->rect_w = w > 1 ? w : 1;
            n->pane->rect_h = h > 1 ? h : 1;
        }
        return;
    }
    int wl = up_split_axis_weight(t, n->left_idx, n->vertical);
    int wr = up_split_axis_weight(t, n->right_idx, n->vertical);
    if (wl < 1) wl = 1;
    if (wr < 1) wr = 1;
    if (n->vertical) {
        int h1 = (h * wl) / (wl + wr);
        if (h1 < 24) h1 = 24;
        if (h1 > h - 24) h1 = h - 24;
        up_tab_layout_node(t, n->left_idx, x, y, w, h1 - 1);
        up_tab_layout_node(t, n->right_idx, x, y + h1, w, h - h1);
    } else {
        int w1 = (w * wl) / (wl + wr);
        if (w1 < 40) w1 = 40;
        if (w1 > w - 40) w1 = w - 40;
        up_tab_layout_node(t, n->left_idx, x, y, w1 - 1, h);
        up_tab_layout_node(t, n->right_idx, x + w1, y, w - w1, h);
    }
}

static void up_tab_layout_panes(UpTab* t, int zoomed, int x, int y, int w, int h) {
    if (!t || t->pane_count <= 0) return;
    if (zoomed && t->pane_count > 1) {
        for (int i = 0; i < t->pane_count; i++) {
            UpPane* p = t->panes[i];
            if (!p) continue;
            if (i == t->active_pane_idx) {
                p->rect_x = x; p->rect_y = y; p->rect_w = w; p->rect_h = h;
            } else {
                p->rect_x = x; p->rect_y = y; p->rect_w = 0; p->rect_h = 0;
            }
        }
        return;
    }
    if (t->root_node < 0 || !t->nodes[t->root_node].in_use) {
        up_tab_init_root_pane(t, t->panes[0]);
        for (int i = 1; i < t->pane_count; i++) {
            UpPane* prev = t->panes[i - 1];
            int leaf = up_tab_find_pane_node(t, prev);
            int c1 = up_split_alloc_node(t), c2 = up_split_alloc_node(t);
            if (leaf >= 0 && c1 >= 0 && c2 >= 0) {
                t->nodes[c1].pane = t->nodes[leaf].pane;
                t->nodes[c2].pane = t->panes[i];
                t->nodes[leaf].is_split = 1;
                t->nodes[leaf].vertical = t->split_vertical;
                t->nodes[leaf].pane = NULL;
                t->nodes[leaf].left_idx = c1;
                t->nodes[leaf].right_idx = c2;
            }
        }
    }
    up_tab_layout_node(t, t->root_node, x, y, w, h);
}

/* Geometric directional pane focus for nested 2D split trees (Alt+Arrow) */
static void up_tab_focus_direction(UpTab* t, int dx, int dy) {
    if (!t || t->pane_count <= 1) return;
    UpPane* cur = t->panes[t->active_pane_idx];
    if (!cur) return;
    int cx = cur->rect_x + cur->rect_w / 2;
    int cy = cur->rect_y + cur->rect_h / 2;
    int best = -1;
    long best_score = 1000000000L;
    for (int i = 0; i < t->pane_count; i++) {
        if (i == t->active_pane_idx || !t->panes[i] || t->panes[i]->rect_w <= 0) continue;
        int tx = t->panes[i]->rect_x + t->panes[i]->rect_w / 2;
        int ty = t->panes[i]->rect_y + t->panes[i]->rect_h / 2;
        int ddx = tx - cx, ddy = ty - cy;
        if (dx < 0 && ddx >= -4) continue;
        if (dx > 0 && ddx <= 4) continue;
        if (dy < 0 && ddy >= -4) continue;
        if (dy > 0 && ddy <= 4) continue;
        long primary = dx != 0 ? labs(ddx) : labs(ddy);
        long cross = dx != 0 ? labs(ddy) : labs(ddx);
        long score = primary + cross * 3;
        if (score < best_score) { best_score = score; best = i; }
    }
    if (best >= 0) {
        t->active_pane_idx = best;
    } else {
        int step = (dx < 0 || dy < 0) ? -1 : 1;
        t->active_pane_idx = (t->active_pane_idx + step + t->pane_count) % t->pane_count;
    }
}

/* Insert selected history command onto current prompt line WITHOUT executing (user can edit then press Enter) */
static void up_pane_insert_history_cmd(UpPane* p, const char* cmd) {
    if (!p || !cmd || !cmd[0] || p->sid <= 0) return;
    upkit_pty_write(p->sid, cmd);
    size_t cl = strlen(cmd);
    if (p->cur_input_len + (int)cl < (int)sizeof(p->cur_input) - 1) {
        memcpy(p->cur_input + p->cur_input_len, cmd, cl);
        p->cur_input_len += (int)cl;
        p->cur_input[p->cur_input_len] = '\0';
    }
    up_cursor_touch_activity();
}

static int up_tab_node_depth(const UpTab* t, int nidx, const UpPane* target, int depth) {
    if (!t || nidx < 0 || nidx >= UP_MAX_SPLIT_NODES || !t->nodes[nidx].in_use) return -1;
    const UpSplitNode* n = &t->nodes[nidx];
    if (!n->is_split) return (n->pane == target) ? depth : -1;
    int dl = up_tab_node_depth(t, n->left_idx, target, depth + 1);
    if (dl >= 0) return dl;
    return up_tab_node_depth(t, n->right_idx, target, depth + 1);
}

static int up_tab_can_split_pane(const UpWindow* w, const UpTab* t, const UpPane* cur, int vertical, char* err, size_t ecap) {
    if (!t) return 0;
    if (t->pane_count >= UP_MAX_PANES) {
        if (err && ecap) snprintf(err, ecap, "Split limit reached (max %d panes per tab)", UP_MAX_PANES);
        return 0;
    }
    if (cur) {
        int depth = up_tab_node_depth(t, t->root_node, cur, 0);
        if (depth >= UP_MAX_SPLIT_DEPTH) {
            if (err && ecap) snprintf(err, ecap, "Split depth limit reached (max %d levels)", UP_MAX_SPLIT_DEPTH);
            return 0;
        }
        int cur_w = cur->rect_w > 0 ? cur->rect_w : (w ? w->win_w : 1120);
        int cur_h = cur->rect_h > 0 ? cur->rect_h : (w ? (w->win_h - 38) : 680);
        if (!vertical && cur_w < UP_MIN_PANE_W * 2) {
            if (err && ecap) snprintf(err, ecap, "Split blocked: minimum pane width is %dpx", UP_MIN_PANE_W);
            return 0;
        }
        if (vertical && cur_h < UP_MIN_PANE_H * 2) {
            if (err && ecap) snprintf(err, ecap, "Split blocked: minimum pane height is %dpx", UP_MIN_PANE_H);
            return 0;
        }
    }
    return 1;
}

static void up_win_layout_tabbar(UpWindow* w, int win_w, int cap_btn_w) {
    if (!w) return;
    w->cap_btn_w = cap_btn_w;
    w->close_x = win_w - cap_btn_w;
    w->max_x = win_w - cap_btn_w * 2;
    w->min_x = win_w - cap_btn_w * 3;
    w->more_w = 34;
    w->more_x = w->min_x - w->more_w - 4;

    int left_x = 8;
    int ctrl_reserve = 68; /* [+] (28) + shell (28) + gaps */
    int max_right = w->more_x - ctrl_reserve - 12;
    if (max_right < left_x + 120) max_right = left_x + 120;
    int avail_w = max_right - left_x;

    int tab_w = UP_TAB_W_MAX;
    if (w->tab_count > 0) {
        int fit_w = (avail_w - (w->tab_count - 1) * 2) / w->tab_count;
        if (fit_w < UP_TAB_W_MIN) tab_w = UP_TAB_W_MIN;
        else if (fit_w > UP_TAB_W_MAX) tab_w = UP_TAB_W_MAX;
        else tab_w = fit_w;
    }

    int total_w = w->tab_count * (tab_w + 2);
    w->tab_overflow = (total_w > avail_w) ? 1 : 0;

    if (w->tab_overflow) {
        int nav_w = 22 * 2 + 46 + 10; /* [<] [>] [v 200] */
        w->tab_area_x = left_x;
        w->tab_area_w = avail_w - nav_w;
        if (w->tab_area_w < UP_TAB_W_MIN) w->tab_area_w = UP_TAB_W_MIN;
        int max_scroll = total_w - w->tab_area_w;
        if (max_scroll < 0) max_scroll = 0;
        if (w->tab_scroll_x < 0) w->tab_scroll_x = 0;
        if (w->tab_scroll_x > max_scroll) w->tab_scroll_x = max_scroll;

        w->tab_left_x = w->tab_area_x + w->tab_area_w + 4;
        w->tab_left_w = 22;
        w->tab_right_x = w->tab_left_x + w->tab_left_w + 2;
        w->tab_right_w = 22;
        w->tab_list_x = w->tab_right_x + w->tab_right_w + 2;
        w->tab_list_w = 46;
        w->plus_x = w->tab_list_x + w->tab_list_w + 4;
    } else {
        w->tab_scroll_x = 0;
        w->tab_area_x = left_x;
        w->tab_area_w = avail_w;
        w->tab_left_x = w->tab_left_w = 0;
        w->tab_right_x = w->tab_right_w = 0;
        w->tab_list_x = w->tab_list_w = 0;
        w->plus_x = left_x + total_w + 2;
    }
    w->plus_w = 28;
    w->shell_btn_x = w->plus_x + w->plus_w + 2;
    w->shell_btn_w = 28;

    int x = w->tab_area_x - w->tab_scroll_x;
    for (int i = 0; i < w->tab_count; i++) {
        w->tabs[i].tab_x = x;
        w->tabs[i].tab_w = tab_w;
        x += tab_w + 2;
    }
}

static void up_win_ensure_active_tab_visible(UpWindow* w) {
    if (!w || !w->tabs || w->tab_count <= 0) return;
    up_win_layout_tabbar(w, w->win_w > 400 ? w->win_w : 1120, w->cap_btn_w > 0 ? w->cap_btn_w : 44);
    if (!w->tab_overflow) { w->tab_scroll_x = 0; return; }
    int idx = w->active_tab;
    if (idx < 0 || idx >= w->tab_count) return;
    int tw = w->tabs[idx].tab_w;
    int rel_l = idx * (tw + 2);
    int rel_r = rel_l + tw;
    if (rel_l < w->tab_scroll_x) w->tab_scroll_x = rel_l;
    else if (rel_r > w->tab_scroll_x + w->tab_area_w) w->tab_scroll_x = rel_r - w->tab_area_w;
    if (w->tab_scroll_x < 0) w->tab_scroll_x = 0;
}

static void up_win_scroll_tabs(UpWindow* w, int delta_px) {
    if (!w || !w->tab_overflow) return;
    w->tab_scroll_x += delta_px;
    up_win_layout_tabbar(w, w->win_w > 400 ? w->win_w : 1120, w->cap_btn_w > 0 ? w->cap_btn_w : 44);
}

static void up_win_activate_tab(UpWindow* w, int idx) {
    if (!w || !w->tabs || idx < 0 || idx >= w->tab_count) return;
    w->active_tab = idx;
    w->zoomed_pane_active = 0;
    w->tab_menu_open = 0;
    w->tab_list_open = 0;
    UpTab* t = &w->tabs[idx];
    for (int i = 0; i < t->pane_count; i++) {
        if (t->panes[i] && t->panes[i]->pty_lazy) up_pane_ensure_pty(t->panes[i]);
    }
    up_win_ensure_active_tab_visible(w);
}

static void up_win_begin_rename_tab(UpWindow* w, int idx) {
    if (!w || !w->tabs || idx < 0 || idx >= w->tab_count) return;
    w->tab_menu_open = 0;
    w->tab_list_open = 0;
    w->rename_tab_idx = idx;
    up_ti_set(&w->rename_input, w->tabs[idx].title);
    up_ti_select_all(&w->rename_input);
    up_cursor_touch_activity();
}

static void up_win_commit_rename_tab(UpWindow* w) {
    if (!w || !w->tabs || w->rename_tab_idx < 0 || w->rename_tab_idx >= w->tab_count) {
        if (w) w->rename_tab_idx = -1;
        return;
    }
    UpTab* t = &w->tabs[w->rename_tab_idx];
    const char* s = w->rename_input.buf;
    while (*s == ' ' || *s == '\t') s++;
    char clean[128];
    snprintf(clean, sizeof(clean), "%s", s);
    int len = (int)strlen(clean);
    while (len > 0 && (clean[len - 1] == ' ' || clean[len - 1] == '\t')) clean[--len] = '\0';
    if (len > 0) {
        snprintf(t->title, sizeof(t->title), "%s", clean);
        t->custom_title = 1;
        t->auto_titled = 0;
    } else {
        /* Cleared name reverts to shell name & re-enables LLM auto-naming */
        t->custom_title = 0;
        t->auto_titled = 0;
        t->last_auto_sig[0] = '\0';
        const char* fallback = (t->pane_count > 0 && t->panes[0]) ? t->panes[0]->title : "Shell";
        snprintf(t->title, sizeof(t->title), "%s", fallback);
    }
    w->rename_tab_idx = -1;
}

static void up_win_cancel_rename_tab(UpWindow* w) {
    if (!w) return;
    w->rename_tab_idx = -1;
}

static int up_win_create_tab_ex(UpWindow* w, int shell_idx, int cols, int rows, int lazy, int activate) {
    if (!w) return -1;
    if (w->tab_count >= UP_MAX_TABS) {
        up_win_show_toast(w, "Tab limit reached (max 256 tabs per window)");
        return -1;
    }
    if (!up_win_ensure_tab_cap(w, w->tab_count + 1)) return -1;
    if (shell_idx < 0 || shell_idx >= g_app.shell_count) shell_idx = g_app.default_shell;
    /* Keep live PTY count safe under extreme 200-tab creation: inactive tabs beyond threshold stay lazy until focused */
    int use_lazy = lazy || (!activate && up_app_live_ptys() >= UP_LAZY_PTY_LIMIT);
    UpPane* p = up_pane_create_ex(shell_idx, cols, rows, use_lazy);
    if (!p) return -1;
    UpTab* t = &w->tabs[w->tab_count];
    memset(t, 0, sizeof(*t));
    t->in_use = 1;
    t->id = ++g_app.next_id;
    t->shell_idx = shell_idx;
    snprintf(t->title, sizeof(t->title), "%s", p->title);
    t->icon_kind = p->icon_kind;
    t->panes[0] = p;
    t->pane_count = 1;
    t->active_pane_idx = 0;
    up_tab_init_root_pane(t, p);
    int new_idx = w->tab_count;
    w->tab_count++;
    if (activate) {
        up_win_activate_tab(w, new_idx);
    } else {
        up_win_layout_tabbar(w, w->win_w > 400 ? w->win_w : 1120, w->cap_btn_w > 0 ? w->cap_btn_w : 44);
    }
    return new_idx;
}

static int up_win_create_tab(UpWindow* w, int shell_idx, int cols, int rows) {
    return up_win_create_tab_ex(w, shell_idx, cols, rows, 0, 1);
}

static int up_create_tab(int shell_idx, int cols, int rows) {
    return up_win_create_tab(up_active_win(), shell_idx, cols, rows);
}

static int up_win_duplicate_tab(UpWindow* w, int idx, int cols, int rows) {
    if (!w || !w->tabs || idx < 0 || idx >= w->tab_count) return -1;
    int sidx = w->tabs[idx].shell_idx;
    int ni = up_win_create_tab_ex(w, sidx, cols, rows, 0, 1);
    if (ni >= 0 && w->tabs[idx].custom_title) {
        snprintf(w->tabs[ni].title, sizeof(w->tabs[ni].title), "%s", w->tabs[idx].title);
        w->tabs[ni].custom_title = 1;
    }
    return ni;
}

static int up_win_split_active_tab(UpWindow* w, int vertical, int cols, int rows) {
    UpTab* t = up_win_active_tab(w);
    if (!t) return -1;
    UpPane* cur = (t->active_pane_idx >= 0 && t->active_pane_idx < t->pane_count) ? t->panes[t->active_pane_idx] : NULL;
    char err[160] = {0};
    if (!up_tab_can_split_pane(w, t, cur, vertical, err, sizeof(err))) {
        up_win_show_toast(w, err);
        return -1;
    }
    UpPane* p = up_pane_create(g_app.default_shell, cols, rows);
    if (!p) return -1;
    if (cur && cur->font_size > 8) p->font_size = cur->font_size;
    int idx = up_tab_split_leaf(t, cur, p, vertical, 0);
    if (idx < 0) {
        up_pane_destroy(p);
        up_win_show_toast(w, "Split limit reached");
        return -1;
    }
    return idx;
}

static int up_split_active_tab(int vertical, int cols, int rows) {
    return up_win_split_active_tab(up_active_win(), vertical, cols, rows);
}

static void up_win_close_tab_idx(UpWindow* w, int idx) {
    if (!w || !w->tabs || idx < 0 || idx >= w->tab_count) return;
    if (w->rename_tab_idx == idx) w->rename_tab_idx = -1;
    else if (w->rename_tab_idx > idx) w->rename_tab_idx--;
    UpTab* t = &w->tabs[idx];
    for (int i = 0; i < t->pane_count; i++) {
        up_pane_destroy(t->panes[i]);
        t->panes[i] = NULL;
    }
    for (int i = idx; i < w->tab_count - 1; i++) w->tabs[i] = w->tabs[i + 1];
    w->tab_count--;
    if (w->active_tab > idx) w->active_tab--;
    if (w->active_tab >= w->tab_count) w->active_tab = w->tab_count - 1;
    if (w->active_tab >= 0 && w->tab_count > 0) {
        UpTab* at = &w->tabs[w->active_tab];
        for (int i = 0; i < at->pane_count; i++) {
            if (at->panes[i] && at->panes[i]->pty_lazy) up_pane_ensure_pty(at->panes[i]);
        }
        up_win_ensure_active_tab_visible(w);
    }
}

static void up_win_close_other_tabs(UpWindow* w, int keep_idx) {
    if (!w || !w->tabs || keep_idx < 0 || keep_idx >= w->tab_count || w->tab_count <= 1) return;
    w->rename_tab_idx = -1;
    for (int i = w->tab_count - 1; i >= 0; i--) {
        if (i != keep_idx) {
            if (i < keep_idx) keep_idx--;
            up_win_close_tab_idx(w, i);
        }
    }
    up_win_activate_tab(w, 0);
}

static void up_win_close_tabs_right(UpWindow* w, int from_idx) {
    if (!w || !w->tabs || from_idx < 0 || from_idx >= w->tab_count - 1) return;
    for (int i = w->tab_count - 1; i > from_idx; i--) {
        up_win_close_tab_idx(w, i);
    }
    up_win_ensure_active_tab_visible(w);
}

static void up_win_close_tabs_left(UpWindow* w, int from_idx) {
    if (!w || !w->tabs || from_idx <= 0 || from_idx >= w->tab_count) return;
    for (int i = from_idx - 1; i >= 0; i--) {
        up_win_close_tab_idx(w, i);
    }
    up_win_ensure_active_tab_visible(w);
}

static void up_close_tab_idx(int idx) {
    up_win_close_tab_idx(up_active_win(), idx);
}

static int up_win_close_pane_idx(UpWindow* w, int tab_idx, int pane_idx) {
    if (!w || tab_idx < 0 || tab_idx >= w->tab_count) return 0;
    UpTab* t = &w->tabs[tab_idx];
    if (pane_idx < 0 || pane_idx >= t->pane_count) return w->tab_count;
    UpPane* dead = t->panes[pane_idx];
    up_tab_remove_pane_tree(t, dead);
    up_pane_destroy(dead);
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

static const char* up_app_icon_name(int preset) {
    if (preset == 1) return "terminal-box";
    if (preset == 2) return "window";
    if (preset == 3) return "ubuntu";
    return "up-mark";
}

/* Persist user preferences (defaultShellId, themeId, appIcon, fontSize) immediately to config.json */
static void up_app_persist_prefs(void) {
    if (!g_app.config_path[0]) return;
    char dir[512];
    snprintf(dir, sizeof(dir), "%s", g_app.config_path);
    for (size_t i = 0; dir[i]; i++) {
        if ((dir[i] == '/' || dir[i] == '\\') && i > 0) {
            char saved = dir[i];
            dir[i] = '\0';
#if defined(UPKIT_WINDOWS)
            if (!(i == 2 && dir[1] == ':')) CreateDirectoryA(dir, NULL);
#else
            (void)mkdir(dir, 0755);
#endif
            dir[i] = saved;
        }
    }
    const char* sh_id = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count)
                        ? g_app.shells[g_app.default_shell].id : "";
    const char* th_id = (g_app.active_theme >= 0 && g_app.active_theme < g_app.theme_count)
                        ? g_app.themes[g_app.active_theme].id : "mono-dark";
    const char* ic_id = up_app_icon_name(g_app.app_icon_preset);
    int fs = g_app.font_size >= 9 ? g_app.font_size : 13;

    FILE* f = fopen(g_app.config_path, "wb");
    if (!f) return;
    fprintf(f, "{\"defaultShellId\":\"%s\",\"themeId\":\"%s\",\"appIcon\":\"%s\",\"fontSize\":%d}\n",
            sh_id, th_id, ic_id, fs);
    fclose(f);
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
    up_app_persist_prefs();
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
    if (up_select_theme_by_id(want_dark ? "mono-dark" : "mono-light")) return;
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
        char hdr[64];
        snprintf(hdr, sizeof(hdr), "@themes (%d built-in)", g_app.theme_count);
        up_hud_set(hdr, buf);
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

static void up_tab_namer_stop_worker(void);

static void up_win_destroy_tabs(UpWindow* w) {
    if (!w) return;
    while (w->tab_count > 0) up_win_close_tab_idx(w, w->tab_count - 1);
    if (w->tabs) { free(w->tabs); w->tabs = NULL; }
    w->tab_cap = 0;
    w->in_use = 0;
    w->os_win = NULL;
    w->os_view = NULL;
}

static void up_app_shutdown_all(void) {
    up_tab_namer_stop_worker();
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
