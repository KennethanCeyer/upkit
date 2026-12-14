/*
 * upkit_linux_gui.h - True native Linux GTK3 + Cairo + CSD frameless titlebar + direct forkpty
 *                     Zero HTTP server, zero WebKit browser, zero polling.
 */
#ifndef UPKIT_LINUX_GUI_H
#define UPKIT_LINUX_GUI_H

#if defined(UPKIT_LINUX)

#include <dlfcn.h>
#include <math.h>
#include "upkit_term_core.h"

#define UP_LX_TITLEBAR_H 38
#define UP_LX_DRAWER_W   308

typedef struct {
    void* gtk;
    void* gdk;
    void* cairo;
    int (*gtk_init_check)(int*, char***);
    void* (*gtk_window_new)(int);
    void (*gtk_window_set_title)(void*, const char*);
    void (*gtk_window_set_default_size)(void*, int, int);
    void (*gtk_window_set_decorated)(void*, int);
    void (*gtk_window_iconify)(void*);
    void (*gtk_window_maximize)(void*);
    void (*gtk_window_unmaximize)(void*);
    int (*gtk_window_is_maximized)(void*);
    void (*gtk_window_begin_move_drag)(void*, int, int, int, uint32_t);
    void (*gtk_window_close)(void*);
    void* (*gtk_drawing_area_new)(void);
    void (*gtk_container_add)(void*, void*);
    void (*gtk_widget_set_can_focus)(void*, int);
    void (*gtk_widget_grab_focus)(void*);
    void (*gtk_widget_add_events)(void*, int);
    void (*gtk_widget_queue_draw)(void*);
    int (*gtk_widget_get_allocated_width)(void*);
    int (*gtk_widget_get_allocated_height)(void*);
    void (*gtk_widget_show_all)(void*);
    void (*gtk_main)(void);
    void (*gtk_main_quit)(void);
    unsigned long (*g_signal_connect_data)(void*, const char*, void*, void*, void*, int);
    unsigned int (*g_idle_add)(int (*)(void*), void*);
    unsigned int (*g_timeout_add)(unsigned int, int (*)(void*), void*);
    void (*cairo_set_source_rgb)(void*, double, double, double);
    void (*cairo_set_source_rgba)(void*, double, double, double, double);
    void (*cairo_rectangle)(void*, double, double, double, double);
    void (*cairo_fill)(void*);
    void (*cairo_stroke)(void*);
    void (*cairo_set_line_width)(void*, double);
    void (*cairo_move_to)(void*, double, double);
    void (*cairo_line_to)(void*, double, double);
    void (*cairo_arc)(void*, double, double, double, double, double);
    void (*cairo_select_font_face)(void*, const char*, int, int);
    void (*cairo_set_font_size)(void*, double);
    void (*cairo_show_text)(void*, const char*);
} UpLxApi;

typedef struct {
    int type;
    void* window;
    int8_t send_event;
    uint32_t time;
    double x;
    double y;
    double* axes;
    unsigned int state;
    unsigned int button;
    void* device;
    double x_root;
    double y_root;
} UpGdkEventButton;

typedef struct {
    int type;
    void* window;
    int8_t send_event;
    uint32_t time;
    unsigned int state;
    unsigned int keyval;
    int length;
    char* string;
    uint16_t hardware_keycode;
    uint8_t group;
} UpGdkEventKey;

static UpLxApi g_lx = {0};
static void* g_lx_win = NULL;
static void* g_lx_da = NULL;
static int g_lx_cell_w = 8;
static int g_lx_cell_h = 18;
static int g_lx_shell_menu_open = 0;

static void up_lx_set_rgb(void* cr, uint32_t rgb) {
    g_lx.cairo_set_source_rgb(cr,
        ((rgb >> 16) & 0xFF) / 255.0,
        ((rgb >> 8) & 0xFF) / 255.0,
        (rgb & 0xFF) / 255.0);
}

static int up_lx_idle_redraw(void* data) {
    (void)data;
    if (g_lx_da && g_lx.gtk_widget_queue_draw) g_lx.gtk_widget_queue_draw(g_lx_da);
    return 0; /* run once */
}

static void up_lx_notify(void* userdata) {
    (void)userdata;
    if (g_lx.g_idle_add) g_lx.g_idle_add(up_lx_idle_redraw, NULL);
}

static int up_lx_timer_tick(void* data) {
    (void)data;
    if (g_app.agent_operating) {
        g_app.agent_pulse_phase++;
        if (g_app.agent_aura_ticks > 0) {
            g_app.agent_aura_ticks--;
            if (g_app.agent_aura_ticks == 0) g_app.agent_operating = 0;
        }
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
    }
    return 1;
}

static void up_lx_draw_icon(void* cr, int kind, double cx, double cy, uint32_t rgb) {
    up_lx_set_rgb(cr, rgb);
    if (kind == 1) {
        g_lx.cairo_rectangle(cr, cx - 5, cy - 5, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx + 1, cy - 5, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx - 5, cy + 1, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx + 1, cy + 1, 4, 4); g_lx.cairo_fill(cr);
    } else if (kind == 2) {
        g_lx.cairo_set_line_width(cr, 1.4);
        g_lx.cairo_arc(cr, cx, cy, 5.0, 0, 6.28318); g_lx.cairo_stroke(cr);
        g_lx.cairo_arc(cr, cx, cy - 5.0, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
        g_lx.cairo_arc(cr, cx - 4.3, cy + 2.5, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
        g_lx.cairo_arc(cr, cx + 4.3, cy + 2.5, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
    } else {
        g_lx.cairo_set_line_width(cr, 1.5);
        g_lx.cairo_move_to(cr, cx - 5, cy - 3);
        g_lx.cairo_line_to(cr, cx - 1, cy);
        g_lx.cairo_line_to(cr, cx - 5, cy + 3);
        g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, cx + 1, cy + 3);
        g_lx.cairo_line_to(cr, cx + 5, cy + 3);
        g_lx.cairo_stroke(cr);
    }
}

static int up_lx_on_draw(void* widget, void* cr, void* data) {
    (void)data;
    int w = g_lx.gtk_widget_get_allocated_width(widget);
    int h = g_lx.gtk_widget_get_allocated_height(widget);
    const UpTheme* t = up_cur_theme();

    /* Background */
    up_lx_set_rgb(cr, t->bg_canvas);
    g_lx.cairo_rectangle(cr, 0, 0, w, h);
    g_lx.cairo_fill(cr);

    /* Unified CSD top titlebar (zero double bar) */
    up_lx_set_rgb(cr, t->bg_subtle);
    g_lx.cairo_rectangle(cr, 0, 0, w, UP_LX_TITLEBAR_H);
    g_lx.cairo_fill(cr);

    int cw = 42;
    g_app.cap_btn_w = cw;
    g_app.close_x = w - cw;
    g_app.max_x = w - cw * 2;
    g_app.min_x = w - cw * 3;
    g_app.more_w = 34;
    g_app.more_x = g_app.min_x - g_app.more_w - 4;

    int x = 8;
    int tab_w = 160;
    g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
    g_lx.cairo_set_font_size(cr, 12.0);
    for (int i = 0; i < g_app.tab_count; i++) {
        UpTab* tab = &g_app.tabs[i];
        tab->tab_x = x;
        tab->tab_w = tab_w;
        if (i == g_app.active_tab) {
            up_lx_set_rgb(cr, t->term_bg);
            g_lx.cairo_rectangle(cr, x, 6, tab_w, UP_LX_TITLEBAR_H - 6);
            g_lx.cairo_fill(cr);
        }
        up_lx_draw_icon(cr, tab->icon_kind, x + 16, 22, i == g_app.active_tab ? t->text_primary : t->text_secondary);
        up_lx_set_rgb(cr, i == g_app.active_tab ? t->text_primary : t->text_secondary);
        g_lx.cairo_move_to(cr, x + 28, 25);
        g_lx.cairo_show_text(cr, tab->title);
        x += tab_w + 2;
    }

    /* [+] and default shell OS icon right beside it */
    g_app.plus_x = x + 2;
    g_app.plus_w = 28;
    up_lx_set_rgb(cr, t->text_primary);
    g_lx.cairo_set_line_width(cr, 1.4);
    g_lx.cairo_move_to(cr, g_app.plus_x + 10, 20); g_lx.cairo_line_to(cr, g_app.plus_x + 18, 20); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.plus_x + 14, 16); g_lx.cairo_line_to(cr, g_app.plus_x + 14, 24); g_lx.cairo_stroke(cr);

    g_app.shell_btn_x = g_app.plus_x + g_app.plus_w + 2;
    g_app.shell_btn_w = 28;
    int def_ic = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count) ? g_app.shells[g_app.default_shell].icon_kind : 0;
    up_lx_draw_icon(cr, def_ic, g_app.shell_btn_x + 14, 20, t->text_primary);

    /* Single [...] button at far right */
    up_lx_set_rgb(cr, t->text_primary);
    double mx = g_app.more_x + g_app.more_w / 2.0;
    g_lx.cairo_rectangle(cr, mx - 6, 19, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx - 1, 19, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx + 4, 19, 2, 2); g_lx.cairo_fill(cr);

    /* Caption controls (_, [], x) */
    g_lx.cairo_move_to(cr, g_app.min_x + 16, 20); g_lx.cairo_line_to(cr, g_app.min_x + 26, 20); g_lx.cairo_stroke(cr);
    g_lx.cairo_rectangle(cr, g_app.max_x + 16, 15, 10, 10); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.close_x + 17, 15); g_lx.cairo_line_to(cr, g_app.close_x + 25, 23); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.close_x + 25, 15); g_lx.cairo_line_to(cr, g_app.close_x + 17, 23); g_lx.cairo_stroke(cr);

    /* Active tab split panes */
    UpTab* tab = up_active_tab();
    if (tab && tab->pane_count > 0) {
        int uw = w - (g_app.settings_open ? UP_LX_DRAWER_W : 0);
        int uh = h - UP_LX_TITLEBAR_H;
        g_lx.cairo_select_font_face(cr, "monospace", 0, 0);
        g_lx.cairo_set_font_size(cr, (double)(g_app.font_size > 8 ? g_app.font_size : 13));
        for (int pi = 0; pi < tab->pane_count; pi++) {
            UpPane* p = tab->panes[pi];
            if (!p) continue;
            if (tab->split_vertical) {
                int ph = uh / tab->pane_count;
                p->rect_x = 0; p->rect_y = UP_LX_TITLEBAR_H + pi * ph; p->rect_w = uw; p->rect_h = ph;
            } else {
                int pw = uw / tab->pane_count;
                p->rect_x = pi * pw; p->rect_y = UP_LX_TITLEBAR_H; p->rect_w = pw; p->rect_h = uh;
            }
            up_lx_set_rgb(cr, t->term_bg);
            g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y, p->rect_w, p->rect_h);
            g_lx.cairo_fill(cr);

            pthread_mutex_lock(&p->lock);
            int cols = (p->rect_w - 20) / g_lx_cell_w;
            int rows = (p->rect_h - 16) / g_lx_cell_h;
            if (cols >= 20 && rows >= 4 && (cols != p->vt.cols || rows != p->vt.rows)) {
                up_vt_resize(&p->vt, cols, rows);
                if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
            }
            for (int r = 0; r < p->vt.rows; r++) {
                char line[UP_VT_MAX_COLS + 1];
                int len = 0;
                for (int c = 0; c < p->vt.cols; c++) {
                    uint32_t ch = p->vt.cells[r * UP_VT_MAX_COLS + c].ch;
                    line[len++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
                }
                while (len > 0 && line[len - 1] == ' ') len--;
                line[len] = '\0';
                if (len > 0) {
                    up_lx_set_rgb(cr, t->term_fg);
                    g_lx.cairo_move_to(cr, p->rect_x + 10, p->rect_y + 18 + r * g_lx_cell_h);
                    g_lx.cairo_show_text(cr, line);
                }
            }
            pthread_mutex_unlock(&p->lock);
        }
    }

    /* Shell context menu popover */
    if (g_lx_shell_menu_open) {
        int mx0 = g_app.shell_btn_x;
        int my0 = UP_LX_TITLEBAR_H + 2;
        int mh = g_app.shell_count * 28 + 8;
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, mx0, my0, 190, mh);
        g_lx.cairo_fill(cr);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 12.0);
        for (int i = 0; i < g_app.shell_count; i++) {
            up_lx_draw_icon(cr, g_app.shells[i].icon_kind, mx0 + 16, my0 + 18 + i * 28, t->text_primary);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, mx0 + 30, my0 + 22 + i * 28);
            g_lx.cairo_show_text(cr, g_app.shells[i].name);
        }
    }

    /* Blue translucent pulsing gradient aura while agent operates */
    if (g_app.agent_operating) {
        double pulse = 0.35 + 0.50 * (0.5 + 0.5 * sin((double)g_app.agent_pulse_phase * 0.22));
        for (int i = 0; i < 18; i++) {
            double a = (1.0 - i / 18.0) * 0.42 * pulse;
            g_lx.cairo_set_source_rgba(cr, 59 / 255.0, 130 / 255.0, 246 / 255.0, a);
            g_lx.cairo_rectangle(cr, i, i, w - 2 * i, 1); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, i, h - 1 - i, w - 2 * i, 1); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, i, i, 1, h - 2 * i); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, w - 1 - i, i, 1, h - 2 * i); g_lx.cairo_fill(cr);
        }
    }
    return 0;
}

static int up_lx_on_button(void* widget, UpGdkEventButton* ev, void* data) {
    (void)widget; (void)data;
    int x = (int)ev->x, y = (int)ev->y;
    if (g_lx_shell_menu_open) {
        int mx0 = g_app.shell_btn_x, my0 = UP_LX_TITLEBAR_H + 2;
        if (x >= mx0 && x < mx0 + 190 && y >= my0 && y < my0 + g_app.shell_count * 28 + 8) {
            int idx = (y - my0 - 4) / 28;
            if (idx >= 0 && idx < g_app.shell_count) g_app.default_shell = idx;
        }
        g_lx_shell_menu_open = 0;
        g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (y < UP_LX_TITLEBAR_H) {
        if (x >= g_app.close_x) { g_lx.gtk_window_close(g_lx_win); return 1; }
        if (x >= g_app.max_x) {
            if (g_lx.gtk_window_is_maximized(g_lx_win)) g_lx.gtk_window_unmaximize(g_lx_win);
            else g_lx.gtk_window_maximize(g_lx_win);
            return 1;
        }
        if (x >= g_app.min_x) { g_lx.gtk_window_iconify(g_lx_win); return 1; }
        if (x >= g_app.more_x && x < g_app.more_x + g_app.more_w) {
            g_app.settings_open = !g_app.settings_open;
            g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (x >= g_app.shell_btn_x && x < g_app.shell_btn_x + g_app.shell_btn_w) {
            g_lx_shell_menu_open = 1;
            g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (x >= g_app.plus_x && x < g_app.plus_x + g_app.plus_w) {
            if (ev->button == 3) { g_lx_shell_menu_open = 1; }
            else { up_create_tab(g_app.default_shell, 100, 30); }
            g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        for (int i = 0; i < g_app.tab_count; i++) {
            if (x >= g_app.tabs[i].tab_x && x < g_app.tabs[i].tab_x + g_app.tabs[i].tab_w) {
                g_app.active_tab = i;
                g_lx.gtk_widget_queue_draw(g_lx_da);
                return 1;
            }
        }
        /* Native window drag on empty titlebar space */
        if (ev->button == 1 && g_lx.gtk_window_begin_move_drag) {
            g_lx.gtk_window_begin_move_drag(g_lx_win, 1, (int)ev->x_root, (int)ev->y_root, ev->time);
        }
    }
    return 1;
}

static int up_lx_on_key(void* widget, UpGdkEventKey* ev, void* data) {
    (void)widget; (void)data;
    int ctrl = (ev->state & 4) != 0;
    int shift = (ev->state & 1) != 0;
    unsigned int kv = ev->keyval;
    if (ctrl && !shift && (kv == 't' || kv == 'T')) { up_create_tab(g_app.default_shell, 100, 30); g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'w' || kv == 'W')) { if (up_close_active_pane() == 0) g_lx.gtk_window_close(g_lx_win); g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'd' || kv == 'D')) { up_split_active_tab(0, 60, 30); g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && shift && (kv == 'd' || kv == 'D')) { up_split_active_tab(1, 100, 15); g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && kv == ',') { g_app.settings_open = !g_app.settings_open; g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && shift && (kv == 'l' || kv == 'L')) { up_toggle_theme_mode(); g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }

    UpPane* p = up_active_pane();
    if (!p || p->sid <= 0) return 0;
    if (kv == 0xFF0D) { upkit_pty_write(p->sid, "\r"); return 1; }
    if (kv == 0xFF08) { upkit_pty_write(p->sid, "\x7f"); return 1; }
    if (kv == 0xFF09) { upkit_pty_write(p->sid, "\t"); return 1; }
    if (kv == 0xFF52) { upkit_pty_write(p->sid, "\x1b[A"); return 1; }
    if (kv == 0xFF54) { upkit_pty_write(p->sid, "\x1b[B"); return 1; }
    if (kv == 0xFF53) { upkit_pty_write(p->sid, "\x1b[C"); return 1; }
    if (kv == 0xFF51) { upkit_pty_write(p->sid, "\x1b[D"); return 1; }
    if (ev->string && ev->length > 0) {
        upkit_pty_write(p->sid, ev->string);
        return 1;
    }
    return 0;
}

static int64_t upkit_linux_run(const char* title, int64_t width, int64_t height) {
    g_lx.gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_lx.cairo = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_GLOBAL);
    if (!g_lx.gtk || !g_lx.cairo) return -1;

    g_lx.gtk_init_check = dlsym(g_lx.gtk, "gtk_init_check");
    g_lx.gtk_window_new = dlsym(g_lx.gtk, "gtk_window_new");
    g_lx.gtk_window_set_title = dlsym(g_lx.gtk, "gtk_window_set_title");
    g_lx.gtk_window_set_default_size = dlsym(g_lx.gtk, "gtk_window_set_default_size");
    g_lx.gtk_window_set_decorated = dlsym(g_lx.gtk, "gtk_window_set_decorated");
    g_lx.gtk_window_iconify = dlsym(g_lx.gtk, "gtk_window_iconify");
    g_lx.gtk_window_maximize = dlsym(g_lx.gtk, "gtk_window_maximize");
    g_lx.gtk_window_unmaximize = dlsym(g_lx.gtk, "gtk_window_unmaximize");
    g_lx.gtk_window_is_maximized = dlsym(g_lx.gtk, "gtk_window_is_maximized");
    g_lx.gtk_window_begin_move_drag = dlsym(g_lx.gtk, "gtk_window_begin_move_drag");
    g_lx.gtk_window_close = dlsym(g_lx.gtk, "gtk_window_close");
    g_lx.gtk_drawing_area_new = dlsym(g_lx.gtk, "gtk_drawing_area_new");
    g_lx.gtk_container_add = dlsym(g_lx.gtk, "gtk_container_add");
    g_lx.gtk_widget_set_can_focus = dlsym(g_lx.gtk, "gtk_widget_set_can_focus");
    g_lx.gtk_widget_grab_focus = dlsym(g_lx.gtk, "gtk_widget_grab_focus");
    g_lx.gtk_widget_add_events = dlsym(g_lx.gtk, "gtk_widget_add_events");
    g_lx.gtk_widget_queue_draw = dlsym(g_lx.gtk, "gtk_widget_queue_draw");
    g_lx.gtk_widget_get_allocated_width = dlsym(g_lx.gtk, "gtk_widget_get_allocated_width");
    g_lx.gtk_widget_get_allocated_height = dlsym(g_lx.gtk, "gtk_widget_get_allocated_height");
    g_lx.gtk_widget_show_all = dlsym(g_lx.gtk, "gtk_widget_show_all");
    g_lx.gtk_main = dlsym(g_lx.gtk, "gtk_main");
    g_lx.gtk_main_quit = dlsym(g_lx.gtk, "gtk_main_quit");
    g_lx.g_signal_connect_data = dlsym(g_lx.gtk, "g_signal_connect_data");
    g_lx.g_idle_add = dlsym(g_lx.gtk, "g_idle_add");
    g_lx.g_timeout_add = dlsym(g_lx.gtk, "g_timeout_add");
    g_lx.cairo_set_source_rgb = dlsym(g_lx.cairo, "cairo_set_source_rgb");
    g_lx.cairo_set_source_rgba = dlsym(g_lx.cairo, "cairo_set_source_rgba");
    g_lx.cairo_rectangle = dlsym(g_lx.cairo, "cairo_rectangle");
    g_lx.cairo_fill = dlsym(g_lx.cairo, "cairo_fill");
    g_lx.cairo_stroke = dlsym(g_lx.cairo, "cairo_stroke");
    g_lx.cairo_set_line_width = dlsym(g_lx.cairo, "cairo_set_line_width");
    g_lx.cairo_move_to = dlsym(g_lx.cairo, "cairo_move_to");
    g_lx.cairo_line_to = dlsym(g_lx.cairo, "cairo_line_to");
    g_lx.cairo_arc = dlsym(g_lx.cairo, "cairo_arc");
    g_lx.cairo_select_font_face = dlsym(g_lx.cairo, "cairo_select_font_face");
    g_lx.cairo_set_font_size = dlsym(g_lx.cairo, "cairo_set_font_size");
    g_lx.cairo_show_text = dlsym(g_lx.cairo, "cairo_show_text");

    int argc = 0; char** argv = NULL;
    if (!g_lx.gtk_init_check || !g_lx.gtk_init_check(&argc, &argv)) return -2;

    g_lx_win = g_lx.gtk_window_new(0);
    g_lx.gtk_window_set_title(g_lx_win, title ? title : "upterm");
    g_lx.gtk_window_set_default_size(g_lx_win, (int)(width > 400 ? width : 1120), (int)(height > 300 ? height : 720));
    g_lx.gtk_window_set_decorated(g_lx_win, 0); /* CSD frameless window: single unified top tab bar */

    g_lx_da = g_lx.gtk_drawing_area_new();
    g_lx.gtk_widget_set_can_focus(g_lx_da, 1);
    g_lx.gtk_widget_add_events(g_lx_da, 0x3FFFF);
    g_lx.gtk_container_add(g_lx_win, g_lx_da);

    g_lx.g_signal_connect_data(g_lx_win, "destroy", (void*)g_lx.gtk_main_quit, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "draw", (void*)up_lx_on_draw, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "button-press-event", (void*)up_lx_on_button, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "key-press-event", (void*)up_lx_on_key, NULL, NULL, 0);

    g_app.on_notify = up_lx_notify;
    g_app.notify_userdata = NULL;
    up_create_tab(g_app.default_shell, 110, 32);
    if (g_lx.g_timeout_add) g_lx.g_timeout_add(33, up_lx_timer_tick, NULL);

    g_lx.gtk_widget_show_all(g_lx_win);
    g_lx.gtk_widget_grab_focus(g_lx_da);
    g_lx.gtk_main();
    up_app_shutdown_all();
    return 0;
}

/* Automated Linux direct in-process PTY -> VT100 cell grid smoke test (zero HTTP) */
static int64_t upkit_linux_smoke_test(void) {
    g_app.on_notify = NULL;
    up_create_tab(g_app.default_shell, 100, 30);
    UpPane* p = up_active_pane();
    int echoed = 0;
    if (p && p->sid > 0) {
        upkit_pty_write(p->sid, "echo UPTERM_NATIVE_LINUX_OK\r");
        char snap[8192];
        for (int i = 0; i < 60; i++) {
            usleep(25000);
            pthread_mutex_lock(&p->lock);
            up_vt_extract_text(&p->vt, snap, sizeof(snap));
            pthread_mutex_unlock(&p->lock);
            if (strstr(snap, "UPTERM_NATIVE_LINUX_OK")) { echoed = 1; break; }
        }
    }
    up_app_shutdown_all();
    return echoed ? 0 : -1;
}

#endif /* UPKIT_LINUX */
#endif /* UPKIT_LINUX_GUI_H */
