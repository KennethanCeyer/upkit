/*
 * upkit_linux_gui.h - True native Linux GTK3 + Cairo + CSD frameless titlebar + direct forkpty
 *                     100% visual & interactive parity with Win32 NonClientIslandWindow:
 *                     - Single unified top window bar (zero double titlebar)
 *                     - Full ANSI SGR 16/256/TrueColor cell rendering, split panes, Settings drawer
 *                     - Right-click default shell OS icon switcher, App Icon setting, @ bar, agent aura, lightbox
 *                     - Zero HTTP server, zero WebKit browser, zero polling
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
    void* cairo;
    int (*gtk_init_check)(int*, char***);
    int (*gtk_events_pending)(void);
    int (*gtk_main_iteration_do)(int);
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
    void (*gtk_widget_destroy)(void*);
    int (*gtk_widget_get_allocated_width)(void*);
    int (*gtk_widget_get_allocated_height)(void*);
    void (*gtk_widget_show_all)(void*);
    void (*gtk_main)(void);
    void (*gtk_main_quit)(void);
    unsigned long (*g_signal_connect_data)(void*, const char*, void*, void*, void*, int);
    unsigned int (*g_idle_add)(int (*)(void*), void*);
    unsigned int (*g_timeout_add)(unsigned int, int (*)(void*), void*);
    void* (*cairo_image_surface_create)(int, int, int);
    void* (*cairo_image_surface_create_for_data)(unsigned char*, int, int, int, int);
    void* (*cairo_create)(void*);
    void (*cairo_destroy)(void*);
    void (*cairo_surface_destroy)(void*);
    int (*cairo_surface_write_to_png)(void*, const char*);
    void (*cairo_set_source_surface)(void*, void*, double, double);
    void (*cairo_save)(void*);
    void (*cairo_restore)(void*);
    void (*cairo_translate)(void*, double, double);
    void (*cairo_scale)(void*, double, double);
    void (*cairo_paint)(void*);
    void (*cairo_set_source_rgb)(void*, double, double, double);
    void (*cairo_set_source_rgba)(void*, double, double, double, double);
    void (*cairo_rectangle)(void*, double, double, double, double);
    void (*cairo_fill)(void*);
    void (*cairo_stroke)(void*);
    void (*cairo_set_line_width)(void*, double);
    void (*cairo_move_to)(void*, double, double);
    void (*cairo_line_to)(void*, double, double);
    void (*cairo_arc)(void*, double, double, double, double, double);
    void (*cairo_new_path)(void*);
    void (*cairo_new_sub_path)(void*);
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

typedef struct {
    int type;
    void* window;
    int8_t send_event;
    uint32_t time;
    double x;
    double y;
    unsigned int state;
    int direction;
} UpGdkEventScroll;

static UpLxApi g_lx = {0};
static void* g_lx_win = NULL;
static void* g_lx_da = NULL;
static int g_lx_w = 1120;
static int g_lx_h = 720;

static int up_lx_load_api(void) {
    if (g_lx.gtk && g_lx.cairo) return 1;
    g_lx.gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_lx.cairo = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_GLOBAL);
    if (!g_lx.gtk || !g_lx.cairo) return 0;

    g_lx.gtk_init_check = dlsym(g_lx.gtk, "gtk_init_check");
    g_lx.gtk_events_pending = dlsym(g_lx.gtk, "gtk_events_pending");
    g_lx.gtk_main_iteration_do = dlsym(g_lx.gtk, "gtk_main_iteration_do");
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
    g_lx.gtk_widget_destroy = dlsym(g_lx.gtk, "gtk_widget_destroy");
    g_lx.gtk_widget_get_allocated_width = dlsym(g_lx.gtk, "gtk_widget_get_allocated_width");
    g_lx.gtk_widget_get_allocated_height = dlsym(g_lx.gtk, "gtk_widget_get_allocated_height");
    g_lx.gtk_widget_show_all = dlsym(g_lx.gtk, "gtk_widget_show_all");
    g_lx.gtk_main = dlsym(g_lx.gtk, "gtk_main");
    g_lx.gtk_main_quit = dlsym(g_lx.gtk, "gtk_main_quit");
    g_lx.g_signal_connect_data = dlsym(g_lx.gtk, "g_signal_connect_data");
    g_lx.g_idle_add = dlsym(g_lx.gtk, "g_idle_add");
    g_lx.g_timeout_add = dlsym(g_lx.gtk, "g_timeout_add");
    g_lx.cairo_image_surface_create = dlsym(g_lx.cairo, "cairo_image_surface_create");
    g_lx.cairo_image_surface_create_for_data = dlsym(g_lx.cairo, "cairo_image_surface_create_for_data");
    g_lx.cairo_create = dlsym(g_lx.cairo, "cairo_create");
    g_lx.cairo_destroy = dlsym(g_lx.cairo, "cairo_destroy");
    g_lx.cairo_surface_destroy = dlsym(g_lx.cairo, "cairo_surface_destroy");
    g_lx.cairo_surface_write_to_png = dlsym(g_lx.cairo, "cairo_surface_write_to_png");
    g_lx.cairo_set_source_surface = dlsym(g_lx.cairo, "cairo_set_source_surface");
    g_lx.cairo_save = dlsym(g_lx.cairo, "cairo_save");
    g_lx.cairo_restore = dlsym(g_lx.cairo, "cairo_restore");
    g_lx.cairo_translate = dlsym(g_lx.cairo, "cairo_translate");
    g_lx.cairo_scale = dlsym(g_lx.cairo, "cairo_scale");
    g_lx.cairo_paint = dlsym(g_lx.cairo, "cairo_paint");
    g_lx.cairo_set_source_rgb = dlsym(g_lx.cairo, "cairo_set_source_rgb");
    g_lx.cairo_set_source_rgba = dlsym(g_lx.cairo, "cairo_set_source_rgba");
    g_lx.cairo_rectangle = dlsym(g_lx.cairo, "cairo_rectangle");
    g_lx.cairo_fill = dlsym(g_lx.cairo, "cairo_fill");
    g_lx.cairo_stroke = dlsym(g_lx.cairo, "cairo_stroke");
    g_lx.cairo_set_line_width = dlsym(g_lx.cairo, "cairo_set_line_width");
    g_lx.cairo_move_to = dlsym(g_lx.cairo, "cairo_move_to");
    g_lx.cairo_line_to = dlsym(g_lx.cairo, "cairo_line_to");
    g_lx.cairo_arc = dlsym(g_lx.cairo, "cairo_arc");
    g_lx.cairo_new_path = dlsym(g_lx.cairo, "cairo_new_path");
    g_lx.cairo_new_sub_path = dlsym(g_lx.cairo, "cairo_new_sub_path");
    g_lx.cairo_select_font_face = dlsym(g_lx.cairo, "cairo_select_font_face");
    g_lx.cairo_set_font_size = dlsym(g_lx.cairo, "cairo_set_font_size");
    g_lx.cairo_show_text = dlsym(g_lx.cairo, "cairo_show_text");
    return g_lx.gtk_init_check && g_lx.cairo_create && g_lx.cairo_surface_write_to_png;
}

static void up_lx_set_rgb(void* cr, uint32_t rgb) {
    g_lx.cairo_set_source_rgb(cr,
        ((rgb >> 16) & 0xFF) / 255.0,
        ((rgb >> 8) & 0xFF) / 255.0,
        (rgb & 0xFF) / 255.0);
}

static int up_lx_idle_redraw(void* data) {
    (void)data;
    if (g_lx_da && g_lx.gtk_widget_queue_draw) g_lx.gtk_widget_queue_draw(g_lx_da);
    return 0;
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
    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
    if (kind == 1) {
        up_lx_set_rgb(cr, 0x3898F8u);
        g_lx.cairo_rectangle(cr, cx - 5, cy - 5, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx + 1, cy - 5, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx - 5, cy + 1, 4, 4); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, cx + 1, cy + 1, 4, 4); g_lx.cairo_fill(cr);
    } else if (kind == 2) {
        up_lx_set_rgb(cr, 0xE95420u);
        g_lx.cairo_set_line_width(cr, 1.3);
        if (g_lx.cairo_new_sub_path) g_lx.cairo_new_sub_path(cr);
        g_lx.cairo_arc(cr, cx, cy, 4.8, 0, 6.28318); g_lx.cairo_stroke(cr);
        if (g_lx.cairo_new_sub_path) g_lx.cairo_new_sub_path(cr);
        g_lx.cairo_arc(cr, cx, cy - 4.8, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
        if (g_lx.cairo_new_sub_path) g_lx.cairo_new_sub_path(cr);
        g_lx.cairo_arc(cr, cx - 4.2, cy + 2.4, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
        if (g_lx.cairo_new_sub_path) g_lx.cairo_new_sub_path(cr);
        g_lx.cairo_arc(cr, cx + 4.2, cy + 2.4, 1.5, 0, 6.28318); g_lx.cairo_fill(cr);
    } else if (kind == 3) {
        up_lx_set_rgb(cr, rgb);
        g_lx.cairo_set_line_width(cr, 1.1);
        g_lx.cairo_rectangle(cr, cx - 6, cy - 5, 12, 10); g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, cx - 3, cy - 2); g_lx.cairo_line_to(cr, cx - 1, cy); g_lx.cairo_line_to(cr, cx - 3, cy + 2); g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, cx + 1, cy + 2); g_lx.cairo_line_to(cr, cx + 4, cy + 2); g_lx.cairo_stroke(cr);
    } else if (kind == 4) {
        up_lx_set_rgb(cr, rgb);
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 1);
        g_lx.cairo_set_font_size(cr, 11.0);
        g_lx.cairo_move_to(cr, cx - 3.5, cy + 4);
        g_lx.cairo_show_text(cr, "$");
    } else {
        up_lx_set_rgb(cr, rgb);
        g_lx.cairo_set_line_width(cr, 1.4);
        g_lx.cairo_move_to(cr, cx - 5, cy - 3);
        g_lx.cairo_line_to(cr, cx - 1, cy);
        g_lx.cairo_line_to(cr, cx - 5, cy + 3);
        g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, cx + 1, cy + 3);
        g_lx.cairo_line_to(cr, cx + 5, cy + 3);
        g_lx.cairo_stroke(cr);
    }
    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
}

static void up_lx_render_cairo(void* cr, int w, int h) {
    g_lx_w = w;
    g_lx_h = h;
    const UpTheme* t = up_cur_theme();
    uint32_t border = t->is_dark ? 0x26262Bu : 0xE0E0E4u;
    uint32_t focus_border = t->is_dark ? 0x46464Fu : 0xB4B4BCu;

    int fs = g_app.font_size > 8 ? g_app.font_size : 13;
    int cell_w = (int)(fs * 0.62 + 0.5);
    if (cell_w < 7) cell_w = 7;
    int cell_h = fs + 5;

    /* Canvas background */
    up_lx_set_rgb(cr, t->bg_canvas);
    g_lx.cairo_rectangle(cr, 0, 0, w, h);
    g_lx.cairo_fill(cr);

    /* Unified CSD top titlebar (38px, zero double bar) */
    up_lx_set_rgb(cr, t->bg_subtle);
    g_lx.cairo_rectangle(cr, 0, 0, w, UP_LX_TITLEBAR_H);
    g_lx.cairo_fill(cr);
    up_lx_set_rgb(cr, border);
    g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H - 1, w, 1);
    g_lx.cairo_fill(cr);

    int cw = 44;
    g_app.cap_btn_w = cw;
    g_app.close_x = w - cw;
    g_app.max_x = w - cw * 2;
    g_app.min_x = w - cw * 3;
    g_app.more_w = 34;
    g_app.more_x = g_app.min_x - g_app.more_w - 4;

    int max_tabs_right = g_app.more_x - 80;
    int x = 8;
    int tab_w = (g_app.tab_count > 0) ? ((max_tabs_right - x) / g_app.tab_count) : 180;
    if (tab_w > 192) tab_w = 192;
    if (tab_w < 108) tab_w = 108;

    g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
    g_lx.cairo_set_font_size(cr, 12.0);
    for (int i = 0; i < g_app.tab_count; i++) {
        UpTab* tab = &g_app.tabs[i];
        tab->tab_x = x;
        tab->tab_w = tab_w;
        int is_act = (i == g_app.active_tab);
        if (is_act) {
            up_lx_set_rgb(cr, t->term_bg);
            g_lx.cairo_rectangle(cr, x, 6, tab_w, UP_LX_TITLEBAR_H - 5);
            g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, border);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_move_to(cr, x + 0.5, UP_LX_TITLEBAR_H);
            g_lx.cairo_line_to(cr, x + 0.5, 6.5);
            g_lx.cairo_line_to(cr, x + tab_w - 0.5, 6.5);
            g_lx.cairo_line_to(cr, x + tab_w - 0.5, UP_LX_TITLEBAR_H);
            g_lx.cairo_stroke(cr);
        }
        if (g_app.alt_hints_visible && i < 9) {
            up_lx_set_rgb(cr, t->bg_active);
            g_lx.cairo_rectangle(cr, x + 9, 14, 15, 16);
            g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, x + 9.5, 14.5, 14, 15);
            g_lx.cairo_stroke(cr);
            char dig[2] = { (char)('1' + i), '\0' };
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
            g_lx.cairo_set_font_size(cr, 10.5);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, x + 13.5, 25.5);
            g_lx.cairo_show_text(cr, dig);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
        } else {
            up_lx_draw_icon(cr, tab->icon_kind, x + 16, 22, is_act ? t->text_primary : t->text_secondary);
        }
        up_lx_set_rgb(cr, is_act ? t->text_primary : t->text_secondary);
        g_lx.cairo_move_to(cr, x + 28, 25);
        g_lx.cairo_show_text(cr, tab->title);
        if (is_act) {
            int cx = x + tab_w - 14, cy = 22;
            g_lx.cairo_set_line_width(cr, 1.1);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_move_to(cr, cx - 3, cy - 3); g_lx.cairo_line_to(cr, cx + 3, cy + 3); g_lx.cairo_stroke(cr);
            g_lx.cairo_move_to(cr, cx + 3, cy - 3); g_lx.cairo_line_to(cr, cx - 3, cy + 3); g_lx.cairo_stroke(cr);
        }
        x += tab_w + 2;
    }

    /* [+] and default shell OS icon right beside it */
    g_app.plus_x = x + 2;
    g_app.plus_w = 28;
    up_lx_set_rgb(cr, t->text_primary);
    g_lx.cairo_set_line_width(cr, 1.3);
    g_lx.cairo_move_to(cr, g_app.plus_x + 10, 20); g_lx.cairo_line_to(cr, g_app.plus_x + 18, 20); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.plus_x + 14, 16); g_lx.cairo_line_to(cr, g_app.plus_x + 14, 24); g_lx.cairo_stroke(cr);

    g_app.shell_btn_x = g_app.plus_x + g_app.plus_w + 2;
    g_app.shell_btn_w = 28;
    int def_ic = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count) ? g_app.shells[g_app.default_shell].icon_kind : 0;
    up_lx_draw_icon(cr, def_ic, g_app.shell_btn_x + 14, 20, t->text_primary);

    /* Single [...] button at far right before window caption controls */
    if (g_app.settings_open) {
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, g_app.more_x, 6, g_app.more_w, 26);
        g_lx.cairo_fill(cr);
    }
    up_lx_set_rgb(cr, t->text_primary);
    double mx = g_app.more_x + g_app.more_w / 2.0;
    g_lx.cairo_rectangle(cr, mx - 6, 18.5, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx - 1, 18.5, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx + 4, 18.5, 2, 2); g_lx.cairo_fill(cr);

    /* Window caption buttons (_, [], x) */
    g_lx.cairo_set_line_width(cr, 1.1);
    g_lx.cairo_move_to(cr, g_app.min_x + 17, 19.5); g_lx.cairo_line_to(cr, g_app.min_x + 27, 19.5); g_lx.cairo_stroke(cr);
    g_lx.cairo_rectangle(cr, g_app.max_x + 17.5, 14.5, 9, 9); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.close_x + 18, 15); g_lx.cairo_line_to(cr, g_app.close_x + 26, 23); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, g_app.close_x + 26, 15); g_lx.cairo_line_to(cr, g_app.close_x + 18, 23); g_lx.cairo_stroke(cr);

    /* Active tab split panes */
    UpTab* tab = up_active_tab();
    if (tab && tab->pane_count > 0) {
        int uw = w - (g_app.settings_open ? UP_LX_DRAWER_W : 0);
        int uh = h - UP_LX_TITLEBAR_H;
        g_lx.cairo_set_font_size(cr, (double)fs);
        for (int pi = 0; pi < tab->pane_count; pi++) {
            UpPane* p = tab->panes[pi];
            if (!p) continue;
            if (g_app.zoomed_pane_active && tab->pane_count > 1) {
                if (pi == tab->active_pane_idx) {
                    p->rect_x = 0; p->rect_y = UP_LX_TITLEBAR_H; p->rect_w = uw; p->rect_h = uh;
                } else {
                    p->rect_x = 0; p->rect_y = UP_LX_TITLEBAR_H; p->rect_w = 0; p->rect_h = 0;
                    continue;
                }
            } else if (tab->split_vertical) {
                int ph = uh / tab->pane_count;
                p->rect_x = 0; p->rect_y = UP_LX_TITLEBAR_H + pi * ph; p->rect_w = uw;
                p->rect_h = (pi == tab->pane_count - 1) ? (uh - pi * ph) : (ph - 1);
            } else {
                int pw = uw / tab->pane_count;
                p->rect_x = pi * pw; p->rect_y = UP_LX_TITLEBAR_H;
                p->rect_w = (pi == tab->pane_count - 1) ? (uw - pi * pw) : (pw - 1);
                p->rect_h = uh;
            }
            up_lx_set_rgb(cr, t->term_bg);
            g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y, p->rect_w, p->rect_h);
            g_lx.cairo_fill(cr);

            pthread_mutex_lock(&p->lock);
            int cols = (p->rect_w - 20) / cell_w;
            int rows = (p->rect_h - 14) / cell_h;
            if (cols >= 20 && rows >= 4 && (cols != p->vt.cols || rows != p->vt.rows)) {
                up_vt_resize(&p->vt, cols, rows);
                if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
            }

            int pad_x = p->rect_x + 10;
            int pad_y = p->rect_y + 8;
            for (int r = 0; r < p->vt.rows; r++) {
                int y = pad_y + r * cell_h;
                if (y + cell_h > p->rect_y + p->rect_h) break;
                UpCell* row_cells = &p->vt.cells[r * UP_VT_MAX_COLS];
                int c = 0;
                while (c < p->vt.cols) {
                    uint32_t fg = row_cells[c].fg;
                    uint32_t bg = row_cells[c].bg;
                    uint8_t bold = row_cells[c].bold;
                    char run[UP_VT_MAX_COLS + 1];
                    int rlen = 0, start_c = c;
                    while (c < p->vt.cols && row_cells[c].fg == fg && row_cells[c].bg == bg && row_cells[c].bold == bold) {
                        uint32_t cp = row_cells[c].ch;
                        run[rlen++] = (cp >= 32 && cp < 127) ? (char)cp : ' ';
                        c++;
                    }
                    run[rlen] = '\0';
                    int rx = pad_x + start_c * cell_w;
                    if (bg != t->term_bg) {
                        up_lx_set_rgb(cr, bg);
                        g_lx.cairo_rectangle(cr, rx, y, rlen * cell_w, cell_h);
                        g_lx.cairo_fill(cr);
                    }
                    /* Selection & Search highlights per cell */
                    for (int k = 0; k < rlen; k++) {
                        int cc = start_c + k;
                        int sm = up_cell_search_match(r, cc);
                        int sel = up_cell_in_selection(p, r, cc);
                        if (sm == 2) { up_lx_set_rgb(cr, 0xEAB308u); g_lx.cairo_rectangle(cr, pad_x + cc * cell_w, y, cell_w, cell_h); g_lx.cairo_fill(cr); }
                        else if (sm == 1) { up_lx_set_rgb(cr, t->is_dark ? 0x5C4A18u : 0xFEF08Au); g_lx.cairo_rectangle(cr, pad_x + cc * cell_w, y, cell_w, cell_h); g_lx.cairo_fill(cr); }
                        else if (sel) { up_lx_set_rgb(cr, t->is_dark ? 0x264F78u : 0xBFDBFEu); g_lx.cairo_rectangle(cr, pad_x + cc * cell_w, y, cell_w, cell_h); g_lx.cairo_fill(cr); }
                    }
                    int has_ink = 0;
                    for (int k = 0; k < rlen; k++) if (run[k] != ' ') { has_ink = 1; break; }
                    if (has_ink) {
                        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, bold ? 1 : 0);
                        g_lx.cairo_set_font_size(cr, (double)fs);
                        up_lx_set_rgb(cr, fg);
                        g_lx.cairo_move_to(cr, rx, y + fs);
                        g_lx.cairo_show_text(cr, run);
                    }
                }
                /* Ctrl+hover URL / path underline */
                if (r == p->hover_link_row && p->hover_link_c1 >= p->hover_link_c0) {
                    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                    up_lx_set_rgb(cr, 0x60A5FAu);
                    g_lx.cairo_set_line_width(cr, 1.0);
                    g_lx.cairo_move_to(cr, pad_x + p->hover_link_c0 * cell_w, y + cell_h - 2);
                    g_lx.cairo_line_to(cr, pad_x + (p->hover_link_c1 + 1) * cell_w, y + cell_h - 2);
                    g_lx.cairo_stroke(cr);
                }
            }
            /* Inline @ command text + ghost Auto-Suggestion directly at cursor (no modal panel!) */
            if (pi == tab->active_pane_idx && p->inline_at_active) {
                int gx = pad_x + p->vt.cur_col * cell_w;
                int gy = pad_y + p->vt.cur_row * cell_h;
                if (p->inline_at_len > 0) {
                    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 1);
                    g_lx.cairo_set_font_size(cr, (double)fs);
                    up_lx_set_rgb(cr, t->is_dark ? 0x60A5FAu : 0x2563EBu);
                    g_lx.cairo_move_to(cr, gx, gy + fs);
                    g_lx.cairo_show_text(cr, p->inline_at_buf);
                    gx += p->inline_at_len * cell_w;
                }
                up_lx_set_rgb(cr, 0x60A5FAu);
                g_lx.cairo_rectangle(cr, gx, gy + 1, 2, cell_h - 2);
                g_lx.cairo_fill(cr);
                char gbuf[128] = {0};
                const char* ghost = up_at_inline_ghost(p, gbuf, sizeof(gbuf));
                if (ghost && ghost[0]) {
                    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
                    g_lx.cairo_set_font_size(cr, (double)fs);
                    up_lx_set_rgb(cr, t->is_dark ? 0x6A6A74u : 0xA1A1AAu);
                    g_lx.cairo_move_to(cr, gx + 2, gy + fs);
                    g_lx.cairo_show_text(cr, ghost);
                }
            } else if (pi == tab->active_pane_idx && !g_app.search_open && !g_app.fzf_open && !g_app.clip_open) {
                const char* ghost = up_pane_autosuggest(p);
                if (ghost && ghost[0]) {
                    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
                    g_lx.cairo_set_font_size(cr, (double)fs);
                    up_lx_set_rgb(cr, t->is_dark ? 0x6A6A74u : 0xA1A1AAu);
                    g_lx.cairo_move_to(cr, pad_x + p->vt.cur_col * cell_w, pad_y + p->vt.cur_row * cell_h + fs);
                    g_lx.cairo_show_text(cr, ghost);
                }
            }
            /* Crisp vertical bar cursor */
            if (pi == tab->active_pane_idx && p->vt.show_cursor && !p->inline_at_active) {
                up_lx_set_rgb(cr, t->term_fg);
                g_lx.cairo_rectangle(cr, pad_x + p->vt.cur_col * cell_w, pad_y + p->vt.cur_row * cell_h + 1, 2, cell_h - 2);
                g_lx.cairo_fill(cr);
            }
            /* Cursor-anchored WYSIWYG rounded-box cropped inline multi-images */
            for (int mi = 0; mi < p->img_count; mi++) {
                UpInlineImage* im = &p->imgs[mi];
                if (!im->active || !im->bgra || !g_lx.cairo_image_surface_create_for_data) continue;
                int ix = pad_x + im->anchor_col * cell_w;
                int iy = pad_y + im->anchor_row * cell_h - 4;
                if (ix + UP_INLINE_THUMB_W > p->rect_x + p->rect_w - 8) ix = p->rect_x + p->rect_w - UP_INLINE_THUMB_W - 8;
                if (iy < p->rect_y + 4) iy = p->rect_y + 4;
                int is_sel = up_img_in_selection(p, im);
                uint32_t bcol = is_sel ? 0x3B82F6u : (t->is_dark ? 0x3F3F46u : 0xD4D4D8u);
                uint32_t* thumb = up_make_rounded_thumb(im, UP_INLINE_THUMB_W, UP_INLINE_THUMB_H, UP_INLINE_THUMB_R, bcol);
                if (thumb) {
                    void* surf = g_lx.cairo_image_surface_create_for_data((unsigned char*)thumb, 0, UP_INLINE_THUMB_W, UP_INLINE_THUMB_H, UP_INLINE_THUMB_W * 4);
                    if (surf) {
                        g_lx.cairo_save(cr);
                        g_lx.cairo_set_source_surface(cr, surf, ix, iy);
                        g_lx.cairo_paint(cr);
                        g_lx.cairo_restore(cr);
                        g_lx.cairo_surface_destroy(surf);
                    }
                    free(thumb);
                }
            }
            pthread_mutex_unlock(&p->lock);

            if (tab->pane_count > 1 && pi == tab->active_pane_idx) {
                up_lx_set_rgb(cr, focus_border);
                g_lx.cairo_set_line_width(cr, 1.0);
                g_lx.cairo_rectangle(cr, p->rect_x + 0.5, p->rect_y + 0.5, p->rect_w - 1, p->rect_h - 1);
                g_lx.cairo_stroke(cr);
            }
        }
    }

    /* Flat Settings Drawer */
    if (g_app.settings_open) {
        int dx = w - UP_LX_DRAWER_W;
        int dy = UP_LX_TITLEBAR_H;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, dx, dy, UP_LX_DRAWER_W, h - dy);
        g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, dx, dy, 1, h - dy);
        g_lx.cairo_fill(cr);

        int y = dy + 28;
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
        g_lx.cairo_set_font_size(cr, 14.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, "Settings");
        y += 28;

        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, "Color Theme");
        y += 10;

        /* Theme Dropdown trigger button with live color swatch + chevron */
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, dx + 16, y, UP_LX_DRAWER_W - 32, 28);
        g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, g_app.theme_dd_open ? t->text_secondary : border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, dx + 16.5, y + 0.5, UP_LX_DRAWER_W - 33, 27);
        g_lx.cairo_stroke(cr);
        up_lx_set_rgb(cr, t->term_bg);
        g_lx.cairo_rectangle(cr, dx + 24, y + 8, 12, 12); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->term_fg);
        g_lx.cairo_rectangle(cr, dx + 30, y + 8, 6, 12); g_lx.cairo_fill(cr);
        g_lx.cairo_set_font_size(cr, 12.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, dx + 44, y + 18); g_lx.cairo_show_text(cr, t->name);
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_set_line_width(cr, 1.2);
        int chx = dx + UP_LX_DRAWER_W - 28, chy = y + 13;
        g_lx.cairo_move_to(cr, chx - 4, chy - 2); g_lx.cairo_line_to(cr, chx, chy + 2); g_lx.cairo_line_to(cr, chx + 4, chy - 2);
        g_lx.cairo_stroke(cr);
        y += 36;

        int bw = (UP_LX_DRAWER_W - 38) / 2;
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, dx + 16, y, bw, 28); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, dx + 22 + bw, y, bw, 28); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, dx + 44, y + 18); g_lx.cairo_show_text(cr, "Light / Dark");
        g_lx.cairo_move_to(cr, dx + 44 + bw, y + 18); g_lx.cairo_show_text(cr, ".colortheme");
        y += 48;

        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, "App Icon");
        y += 10;
        const char* ilbls[4] = { "Up", "Box", "Win", "Linux" };
        int iw = (UP_LX_DRAWER_W - 32 - 18) / 4;
        for (int i = 0; i < 4; i++) {
            int ix = dx + 16 + i * (iw + 6);
            up_lx_set_rgb(cr, i == g_app.app_icon_preset ? t->bg_active : t->bg_elevated);
            g_lx.cairo_rectangle(cr, ix, y, iw, 28); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, i == g_app.app_icon_preset ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, ix + 16, y + 18); g_lx.cairo_show_text(cr, ilbls[i]);
        }
        y += 48;

        char flbl[64];
        snprintf(flbl, sizeof(flbl), "Font Size: %d px", fs);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, flbl);
        y += 10;
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, dx + 16, y, bw, 26); g_lx.cairo_fill(cr);
        g_lx.cairo_rectangle(cr, dx + 22 + bw, y, bw, 26); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, dx + 64, y + 17); g_lx.cairo_show_text(cr, "A-");
        g_lx.cairo_move_to(cr, dx + 68 + bw, y + 17); g_lx.cairo_show_text(cr, "A+");
        y += 44;

        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, "Shortcuts");
        y += 20;
        const char* krows[12] = {
            "Tabs 1-9 (Hold Alt)  Alt+1..9",
            "Next / Prev Tab      Ctrl+Tab",
            "Split View      Ctrl+D/+Shift",
            "Focus Split Pane   Alt+Arrows",
            "Zoom Split Pane  Ctrl+Shf+Ent",
            "Copy / Paste      Alt+C/Alt+V",
            "Clip History      Alt+Shift+V",
            "Find / Fuzzy    Ctrl+F/+Shift",
            "Inline @ Auto          Type @",
            "Font Zoom        Ctrl++/-/0",
            "Clear Screen           Ctrl+L",
            "Light / Dark     Ctrl+Shift+L"
        };
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.0);
        for (int i = 0; i < 12; i++) {
            g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, krows[i]);
            y += 18;
        }

        /* Scrollable Theme Dropdown list overlay inside Settings Drawer */
        if (g_app.theme_dd_open && g_app.theme_count > 0) {
            int ddx = dx + 16, ddy = dy + 96, ddw = UP_LX_DRAWER_W - 32;
            int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
            int ddh = vis * 28 + 8;
            up_lx_set_rgb(cr, t->bg_subtle);
            g_lx.cairo_rectangle(cr, ddx, ddy, ddw, ddh); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, ddx + 0.5, ddy + 0.5, ddw - 1, ddh - 1); g_lx.cairo_stroke(cr);
            for (int i = 0; i < vis; i++) {
                int tidx = g_app.theme_dd_scroll + i;
                if (tidx >= g_app.theme_count) break;
                const UpTheme* ti = &g_app.themes[tidx];
                int iy = ddy + 4 + i * 28;
                int is_act = (tidx == g_app.active_theme);
                int is_hov = (tidx == g_app.theme_dd_hover);
                if (is_hov) { up_lx_set_rgb(cr, t->bg_active); g_lx.cairo_rectangle(cr, ddx + 4, iy, ddw - 8, 25); g_lx.cairo_fill(cr); }
                else if (is_act) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, ddx + 4, iy, ddw - 8, 25); g_lx.cairo_fill(cr); }
                up_lx_set_rgb(cr, ti->term_bg); g_lx.cairo_rectangle(cr, ddx + 10, iy + 7, 10, 10); g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, ti->term_fg); g_lx.cairo_rectangle(cr, ddx + 15, iy + 7, 5, 10); g_lx.cairo_fill(cr);
                g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
                g_lx.cairo_set_font_size(cr, 11.5);
                up_lx_set_rgb(cr, (is_act || is_hov) ? t->text_primary : t->text_secondary);
                g_lx.cairo_move_to(cr, ddx + 28, iy + 17); g_lx.cairo_show_text(cr, ti->name);
                if (is_act) {
                    int cx = ddx + ddw - 14, cy = iy + 12;
                    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                    g_lx.cairo_set_line_width(cr, 1.3);
                    g_lx.cairo_move_to(cr, cx - 3, cy); g_lx.cairo_line_to(cr, cx - 1, cy + 3); g_lx.cairo_line_to(cr, cx + 4, cy - 3);
                    g_lx.cairo_stroke(cr);
                }
            }
        }
    }

    /* Custom Styled Shell Context Menu popover */
    if (g_app.shell_menu_open && g_app.shell_count > 0) {
        int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
        int mx0 = g_app.shell_menu_x > 8 ? g_app.shell_menu_x : g_app.shell_btn_x;
        int my0 = UP_LX_TITLEBAR_H + 3;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);

        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.5);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + 12, my0 + 17);
        g_lx.cairo_show_text(cr, "DEFAULT SHELL");
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, mx0 + 6, my0 + hdr_h, mw - 12, 1); g_lx.cairo_fill(cr);

        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 12.0);
        for (int i = 0; i < g_app.shell_count; i++) {
            int iy = my0 + hdr_h + 4 + i * 32;
            int is_def = (i == g_app.default_shell);
            if (is_def) {
                up_lx_set_rgb(cr, t->bg_elevated);
                g_lx.cairo_rectangle(cr, mx0 + 6, iy, mw - 12, 28); g_lx.cairo_fill(cr);
            }
            up_lx_draw_icon(cr, g_app.shells[i].icon_kind, mx0 + 22, iy + 14, is_def ? t->text_primary : t->text_secondary);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, is_def ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 38, iy + 18);
            g_lx.cairo_show_text(cr, g_app.shells[i].name);
            if (is_def) {
                int cx = mx0 + mw - 18, cy = iy + 14;
                if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                g_lx.cairo_set_line_width(cr, 1.4);
                g_lx.cairo_move_to(cr, cx - 4, cy); g_lx.cairo_line_to(cr, cx - 1, cy + 3); g_lx.cairo_line_to(cr, cx + 4, cy - 3);
                g_lx.cairo_stroke(cr);
            }
        }
    }

    /* Terminal Search Bar (Ctrl+F) */
    if (g_app.search_open) {
        int bw = 310, bh = 34;
        int bx = w - bw - (g_app.settings_open ? UP_LX_DRAWER_W + 14 : 16);
        int by = UP_LX_TITLEBAR_H + 10;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, bx, by, bw, bh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, bx + 0.5, by + 0.5, bw - 1, bh - 1); g_lx.cairo_stroke(cr);
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 12.0);
        up_lx_set_rgb(cr, g_app.search_len > 0 ? t->text_primary : t->text_secondary);
        g_lx.cairo_move_to(cr, bx + 10, by + 21);
        g_lx.cairo_show_text(cr, g_app.search_len > 0 ? g_app.search_query : "Find...");
        char cnt[32];
        snprintf(cnt, sizeof(cnt), "%d/%d", g_app.search_hit_count > 0 ? g_app.search_active_idx + 1 : 0, g_app.search_hit_count);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, bx + bw - 48, by + 21);
        g_lx.cairo_show_text(cr, cnt);
    }

    /* Clipboard History Picker (Alt+Shift+V, newest on top) */
    if (g_app.clip_open) {
        int mw = 460;
        int show_n = g_app.clip_count > 8 ? 8 : g_app.clip_count;
        int mh = 34 + (show_n > 0 ? show_n : 1) * 36 + 10;
        int mx0 = (w - mw) / 2, my0 = UP_LX_TITLEBAR_H + 18;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.5);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + 14, my0 + 20);
        g_lx.cairo_show_text(cr, "CLIPBOARD HISTORY  (Alt+Shift+V   Newest first)");
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, mx0 + 8, my0 + 30, mw - 16, 1); g_lx.cairo_fill(cr);
        for (int i = 0; i < show_n; i++) {
            UpClipEntry* e = &g_app.clip_history[i];
            int iy = my0 + 36 + i * 36;
            if (i == g_app.clip_sel) {
                up_lx_set_rgb(cr, t->bg_elevated);
                g_lx.cairo_rectangle(cr, mx0 + 6, iy, mw - 12, 32); g_lx.cairo_fill(cr);
            }
            char row[200];
            const char* tag = e->img_count > 1 ? "[MULTI-IMG]" : (e->img_count == 1 ? "[IMG]" : "[TXT]");
            if (e->text[0]) snprintf(row, sizeof(row), "%s  %.42s", tag, e->text);
            else snprintf(row, sizeof(row), "%s  %d image(s): %.30s", tag, e->img_count, e->imgs[0].caption);
            for (size_t k = 0; row[k]; k++) if (row[k] == '\n' || row[k] == '\r') row[k] = ' ';
            g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
            g_lx.cairo_set_font_size(cr, 11.5);
            up_lx_set_rgb(cr, i == g_app.clip_sel ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 14, iy + 20); g_lx.cairo_show_text(cr, row);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + mw - 68, iy + 20); g_lx.cairo_show_text(cr, e->time_label);
        }
    }

    /* fzf-style Fuzzy Command History Search (Ctrl+Shift+F) */
    if (g_app.fzf_open) {
        int mw = 520;
        int show_n = g_app.fzf_match_count > 8 ? 8 : g_app.fzf_match_count;
        int mh = 42 + (show_n > 0 ? show_n : 1) * 30 + 10;
        int mx0 = (w - mw) / 2, my0 = UP_LX_TITLEBAR_H + 18;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);
        char hdr[192], cnt[32];
        snprintf(hdr, sizeof(hdr), "> %s", g_app.fzf_query);
        snprintf(cnt, sizeof(cnt), "%d/%d", g_app.fzf_match_count, g_app.cmd_hist_count);
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 12.5);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, mx0 + 14, my0 + 25); g_lx.cairo_show_text(cr, hdr);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + mw - 56, my0 + 25); g_lx.cairo_show_text(cr, cnt);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, mx0 + 8, my0 + 38, mw - 16, 1); g_lx.cairo_fill(cr);
        for (int i = 0; i < show_n; i++) {
            int iy = my0 + 44 + i * 30;
            if (i == g_app.fzf_sel) {
                up_lx_set_rgb(cr, t->bg_elevated);
                g_lx.cairo_rectangle(cr, mx0 + 6, iy, mw - 12, 26); g_lx.cairo_fill(cr);
            }
            up_lx_set_rgb(cr, i == g_app.fzf_sel ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 16, iy + 18);
            g_lx.cairo_show_text(cr, g_app.cmd_history[g_app.fzf_indices[i]]);
        }
    }

    /* Cursor-Anchored Inline @ IntelliSense Completion Popup (no modal panel!) */
    UpPane* atp = up_active_pane();
    if (atp && atp->inline_at_active) {
        UpAtCompletion items[8];
        int n = up_at_build_completions(atp->inline_at_buf, items, 8);
        if (n > 0) {
            int mw = 430; if (mw > w - 24) mw = w - 24;
            int mh = n * 28 + 8;
            int bx = atp->rect_x + 10 + atp->vt.cur_col * cell_w;
            int by = atp->rect_y + 8 + (atp->vt.cur_row + 1) * cell_h + 4;
            if (bx + mw > w - 12) bx = w - mw - 12;
            if (bx < 10) bx = 10;
            if (by + mh > h - 10) by = atp->rect_y + 8 + atp->vt.cur_row * cell_h - mh - 4;
            up_lx_set_rgb(cr, t->bg_subtle);
            g_lx.cairo_rectangle(cr, bx, by, mw, mh); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, border);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, bx + 0.5, by + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);
            int sel = (atp->inline_at_sel >= 0 && atp->inline_at_sel < n) ? atp->inline_at_sel : 0;
            for (int i = 0; i < n; i++) {
                int iy = by + 4 + i * 28;
                if (i == sel) {
                    up_lx_set_rgb(cr, t->bg_elevated);
                    g_lx.cairo_rectangle(cr, bx + 4, iy, mw - 8, 25); g_lx.cairo_fill(cr);
                }
                g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
                g_lx.cairo_set_font_size(cr, 11.5);
                up_lx_set_rgb(cr, i == sel ? 0x60A5FAu : t->text_primary);
                g_lx.cairo_move_to(cr, bx + 12, iy + 17);
                g_lx.cairo_show_text(cr, items[i].cmd);
                g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
                g_lx.cairo_set_font_size(cr, 10.5);
                up_lx_set_rgb(cr, t->text_secondary);
                g_lx.cairo_move_to(cr, bx + 190, iy + 17);
                g_lx.cairo_show_text(cr, items[i].desc);
            }
        }
    }

    /* Native Zoomable Media Lightbox */
    if (g_app.lightbox_open) {
        UpPane* p = up_active_pane();
        int idx = (p && p->lightbox_img_idx >= 0 && p->lightbox_img_idx < p->img_count) ? p->lightbox_img_idx : 0;
        if (p && p->img_count > 0 && p->imgs[idx].active && p->imgs[idx].bgra) {
            UpInlineImage* im = &p->imgs[idx];
            up_lx_set_rgb(cr, t->bg_canvas);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, h - UP_LX_TITLEBAR_H); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->bg_subtle);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, 34); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, border);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H + 34, w, 1); g_lx.cairo_fill(cr);
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "%s   (%d%%)   [Click or Esc to close]", im->caption, g_app.lightbox_zoom);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, 16, UP_LX_TITLEBAR_H + 21);
            g_lx.cairo_show_text(cr, lbl);

            void* surf = g_lx.cairo_image_surface_create_for_data((unsigned char*)im->bgra, 0, im->width, im->height, im->width * 4);
            if (surf) {
                double sc = g_app.lightbox_zoom / 100.0;
                double zw = im->width * sc, zh = im->height * sc;
                double ix = (w - zw) / 2.0, iy = UP_LX_TITLEBAR_H + 34 + (h - UP_LX_TITLEBAR_H - 34 - zh) / 2.0;
                g_lx.cairo_save(cr);
                g_lx.cairo_translate(cr, ix, iy);
                g_lx.cairo_scale(cr, sc, sc);
                g_lx.cairo_set_source_surface(cr, surf, 0, 0);
                g_lx.cairo_paint(cr);
                g_lx.cairo_restore(cr);
                g_lx.cairo_surface_destroy(surf);
            }
        }
    }

    /* Translucent blue pulsing gradient border while local LLM agent operates */
    if (g_app.agent_operating) {
        double pulse = 0.40 + 0.50 * (0.5 + 0.5 * sin((double)g_app.agent_pulse_phase * 0.22));
        for (int i = 0; i < 22; i++) {
            double a = (1.0 - i / 22.0) * 0.48 * pulse;
            g_lx.cairo_set_source_rgba(cr, 59 / 255.0, 130 / 255.0, 246 / 255.0, a);
            g_lx.cairo_rectangle(cr, i, i, w - 2 * i, 1); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, i, h - 1 - i, w - 2 * i, 1); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, i, i, 1, h - 2 * i); g_lx.cairo_fill(cr);
            g_lx.cairo_rectangle(cr, w - 1 - i, i, 1, h - 2 * i); g_lx.cairo_fill(cr);
        }
    }
}

static int up_lx_on_draw(void* widget, void* cr, void* data) {
    (void)data;
    int w = g_lx.gtk_widget_get_allocated_width(widget);
    int h = g_lx.gtk_widget_get_allocated_height(widget);
    up_lx_render_cairo(cr, w > 0 ? w : 1120, h > 0 ? h : 720);
    return 0;
}

static int up_lx_capture_png(const char* path, int w, int h) {
    void* surf = g_lx.cairo_image_surface_create(0 /* CAIRO_FORMAT_ARGB32 */, w, h);
    if (!surf) return -1;
    void* cr = g_lx.cairo_create(surf);
    up_lx_render_cairo(cr, w, h);
    int st = g_lx.cairo_surface_write_to_png(surf, path);
    g_lx.cairo_destroy(cr);
    g_lx.cairo_surface_destroy(surf);
    return st == 0 ? 0 : -2;
}

static int up_lx_on_button(void* widget, UpGdkEventButton* ev, void* data) {
    (void)widget; (void)data;
    int x = (int)ev->x, y = (int)ev->y;
    if (g_app.shell_menu_open) {
        int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
        int mx0 = g_app.shell_menu_x > 8 ? g_app.shell_menu_x : g_app.shell_btn_x;
        int my0 = UP_LX_TITLEBAR_H + 3;
        if (x >= mx0 && x < mx0 + mw && y >= my0 + hdr_h + 4 && y < my0 + mh) {
            int idx = (y - (my0 + hdr_h + 4)) / 32;
            if (idx >= 0 && idx < g_app.shell_count) g_app.default_shell = idx;
        }
        g_app.shell_menu_open = 0;
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (g_app.settings_open && x >= g_lx_w - UP_LX_DRAWER_W && y >= UP_LX_TITLEBAR_H) {
        int dx = g_lx_w - UP_LX_DRAWER_W;
        int dy = UP_LX_TITLEBAR_H;
        int bw = (UP_LX_DRAWER_W - 38) / 2;
        if (g_app.theme_dd_open && g_app.theme_count > 0) {
            int ddx = dx + 16, ddy = dy + 96, ddw = UP_LX_DRAWER_W - 32;
            int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
            int ddh = vis * 28 + 8;
            if (x >= ddx && x < ddx + ddw && y >= ddy + 4 && y < ddy + ddh) {
                int tidx = g_app.theme_dd_scroll + (y - (ddy + 4)) / 28;
                if (tidx >= 0 && tidx < g_app.theme_count) up_apply_theme_idx(tidx);
            }
            g_app.theme_dd_open = 0;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        int ty = dy + 66;
        if (y >= ty && y < ty + 28 && x >= dx + 16 && x < dx + UP_LX_DRAWER_W - 16) {
            g_app.theme_dd_open = !g_app.theme_dd_open;
            if (g_app.theme_dd_open) {
                int sc = g_app.active_theme - 3;
                if (sc < 0) sc = 0;
                if (sc > g_app.theme_count - 9) sc = g_app.theme_count - 9;
                if (sc < 0) sc = 0;
                g_app.theme_dd_scroll = sc;
            }
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        int my = ty + 36;
        if (y >= my && y < my + 28 && x >= dx + 16 && x < dx + 16 + bw) {
            up_toggle_theme_mode();
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        int iy = my + 58;
        int iw = (UP_LX_DRAWER_W - 32 - 18) / 4;
        if (y >= iy && y < iy + 28) {
            for (int i = 0; i < 4; i++) {
                int ix = dx + 16 + i * (iw + 6);
                if (x >= ix && x < ix + iw) { g_app.app_icon_preset = i; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
            }
        }
        int fy = iy + 58;
        if (y >= fy && y < fy + 26) {
            if (x >= dx + 16 && x < dx + 16 + bw && g_app.font_size > 10) { g_app.font_size--; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
            if (x >= dx + 22 + bw && x < dx + 22 + bw * 2 && g_app.font_size < 28) { g_app.font_size++; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
        }
        return 1;
    }
    if (g_app.lightbox_open) {
        g_app.lightbox_open = 0;
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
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
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (x >= g_app.shell_btn_x && x < g_app.shell_btn_x + g_app.shell_btn_w) {
            g_app.shell_menu_open = 1;
            g_app.shell_menu_x = g_app.shell_btn_x;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (x >= g_app.plus_x && x < g_app.plus_x + g_app.plus_w) {
            if (ev->button == 3) { g_app.shell_menu_open = 1; g_app.shell_menu_x = g_app.shell_btn_x; }
            else { up_create_tab(g_app.default_shell, 110, 32); }
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        for (int i = 0; i < g_app.tab_count; i++) {
            if (x >= g_app.tabs[i].tab_x && x < g_app.tabs[i].tab_x + g_app.tabs[i].tab_w) {
                if (x >= g_app.tabs[i].tab_x + g_app.tabs[i].tab_w - 24) {
                    up_close_tab_idx(i);
                    if (g_app.tab_count == 0) g_lx.gtk_window_close(g_lx_win);
                } else {
                    g_app.active_tab = i;
                }
                if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
                return 1;
            }
        }
        if (ev->button == 1 && g_lx.gtk_window_begin_move_drag) {
            g_lx.gtk_window_begin_move_drag(g_lx_win, 1, (int)ev->x_root, (int)ev->y_root, ev->time);
        }
        return 1;
    }
    UpPane* p = up_active_pane();
    if (p) {
        int fs = g_app.font_size > 8 ? g_app.font_size : 13;
        int cw = (int)(fs * 0.62 + 0.5); if (cw < 7) cw = 7;
        int ch = fs + 5;
        int pad_x = p->rect_x + 10, pad_y = p->rect_y + 8;
        int cc = (x - pad_x) / cw, crw = (y - pad_y) / ch;
        if (ev->button == 3) {
            char tmp[2048];
            pthread_mutex_lock(&p->lock);
            if (p->sel_active) up_sel_copy(p, tmp, sizeof(tmp));
            else if (g_app.clip_count > 0) up_clip_paste_entry(p, 0);
            pthread_mutex_unlock(&p->lock);
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if ((ev->state & 4) != 0 && ev->button == 1) {
            char url[512] = {0};
            pthread_mutex_lock(&p->lock);
            int ok = up_detect_link_at_cell(&p->vt, crw, cc, NULL, NULL, url, sizeof(url));
            pthread_mutex_unlock(&p->lock);
            if (ok) { up_open_link_or_path(url, 0); return 1; }
        }
        for (int mi = p->img_count - 1; mi >= 0; mi--) {
            UpInlineImage* im = &p->imgs[mi];
            int ix = pad_x + im->anchor_col * cw, iy = pad_y + im->anchor_row * ch - 4;
            if (im->active && x >= ix && x < ix + UP_INLINE_THUMB_W && y >= iy && y < iy + UP_INLINE_THUMB_H) {
                p->lightbox_img_idx = mi;
                g_app.lightbox_open = 1;
                g_app.lightbox_zoom = 100;
                if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
                return 1;
            }
        }
    }
    return 1;
}

static int up_lx_on_scroll(void* widget, UpGdkEventScroll* ev, void* data) {
    (void)widget; (void)data;
    if (g_app.settings_open && g_app.theme_dd_open && g_app.theme_count > 9) {
        g_app.theme_dd_scroll += (ev->direction == 0 ? -2 : 2);
        if (g_app.theme_dd_scroll < 0) g_app.theme_dd_scroll = 0;
        if (g_app.theme_dd_scroll > g_app.theme_count - 9) g_app.theme_dd_scroll = g_app.theme_count - 9;
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    return 0;
}

static int up_lx_on_key_release(void* widget, UpGdkEventKey* ev, void* data) {
    (void)widget; (void)data;
    if (ev->keyval == 0xFFE9 || ev->keyval == 0xFFEA) {
        if (g_app.alt_hints_visible) {
            g_app.alt_hints_visible = 0;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
    }
    return 0;
}

static int up_lx_on_key(void* widget, UpGdkEventKey* ev, void* data) {
    (void)widget; (void)data;
    int ctrl = (ev->state & 4) != 0;
    int shift = (ev->state & 1) != 0;
    int alt = (ev->state & 8) != 0;
    unsigned int kv = ev->keyval;
    UpPane* curp = up_active_pane();

    if (kv == 0xFFE9 || kv == 0xFFEA) {
        if (!g_app.alt_hints_visible) {
            g_app.alt_hints_visible = 1;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
        return 0;
    }
    if (kv == 0xFF1B) {
        if (curp && curp->inline_at_active) { curp->inline_at_active = 0; curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; }
        g_app.theme_dd_open = 0; g_app.clip_open = 0; g_app.fzf_open = 0; g_app.search_open = 0;
        g_app.shell_menu_open = 0; g_app.lightbox_open = 0; g_app.settings_open = 0;
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (alt && !shift && kv >= '1' && kv <= '9') {
        int idx = (int)(kv - '1');
        if (idx >= 0 && idx < g_app.tab_count) { g_app.active_tab = idx; g_app.zoomed_pane_active = 0; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); }
        return 1;
    }
    if (alt && !shift && (kv == 0xFF51 || kv == 0xFF52 || kv == 0xFF53 || kv == 0xFF54)) {
        UpTab* tab = up_active_tab();
        if (tab && tab->pane_count > 1) {
            int step = (kv == 0xFF51 || kv == 0xFF52) ? -1 : 1;
            tab->active_pane_idx = (tab->active_pane_idx + step + tab->pane_count) % tab->pane_count;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
        return 1;
    }
    if (ctrl && (kv == 0xFF09 || kv == 0xFE20)) {
        if (g_app.tab_count > 1) {
            g_app.active_tab = (g_app.active_tab + (shift ? -1 : 1) + g_app.tab_count) % g_app.tab_count;
            g_app.zoomed_pane_active = 0;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
        return 1;
    }
    if (ctrl && shift && kv == 0xFF0D) {
        UpTab* tab = up_active_tab();
        if (tab && tab->pane_count > 1) {
            g_app.zoomed_pane_active = !g_app.zoomed_pane_active;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
        return 1;
    }
    if (ctrl && (kv == '+' || kv == '=')) { if (g_app.font_size < 28) { g_app.font_size++; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); } return 1; }
    if (ctrl && kv == '-') { if (g_app.font_size > 10) { g_app.font_size--; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); } return 1; }
    if (ctrl && !shift && kv == '0') { g_app.font_size = 13; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'l' || kv == 'L')) { if (curp && curp->sid > 0) upkit_pty_write(curp->sid, "\x0c"); return 1; }
    if ((alt && !shift && (kv == 'c' || kv == 'C')) || (ctrl && kv == 0xFF63)) {
        UpPane* p = up_active_pane();
        if (p) { char tmp[2048]; pthread_mutex_lock(&p->lock); up_sel_copy(p, tmp, sizeof(tmp)); pthread_mutex_unlock(&p->lock); }
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if ((alt && !shift && (kv == 'v' || kv == 'V')) || (shift && kv == 0xFF63)) {
        UpPane* p = up_active_pane();
        if (p && g_app.clip_count > 0) { pthread_mutex_lock(&p->lock); up_clip_paste_entry(p, 0); pthread_mutex_unlock(&p->lock); }
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (alt && shift && (kv == 'v' || kv == 'V')) {
        g_app.clip_open = !g_app.clip_open; g_app.clip_sel = 0;
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (ctrl && !shift && (kv == 'f' || kv == 'F')) {
        g_app.search_open = !g_app.search_open; g_app.fzf_open = 0;
        if (g_app.search_open) up_search_recompute(up_active_pane());
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (ctrl && shift && (kv == 'f' || kv == 'F')) {
        g_app.fzf_open = !g_app.fzf_open; g_app.search_open = 0; g_app.fzf_len = 0; g_app.fzf_query[0] = '\0'; g_app.fzf_sel = 0;
        if (g_app.fzf_open) up_fzf_recompute();
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (ctrl && !shift && (kv == 't' || kv == 'T')) { up_create_tab(g_app.default_shell, 110, 32); if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'w' || kv == 'W')) { g_app.zoomed_pane_active = 0; if (up_close_active_pane() == 0) g_lx.gtk_window_close(g_lx_win); if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'd' || kv == 'D')) { g_app.zoomed_pane_active = 0; up_split_active_tab(0, 60, 30); if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && shift && (kv == 'd' || kv == 'D')) { g_app.zoomed_pane_active = 0; up_split_active_tab(1, 110, 15); if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && kv == ',') { g_app.settings_open = !g_app.settings_open; g_app.theme_dd_open = 0; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && shift && (kv == 'l' || kv == 'L')) { up_toggle_theme_mode(); if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    if (ctrl && !shift && (kv == 'k' || kv == 'K')) {
        if (curp) {
            curp->inline_at_active = !curp->inline_at_active;
            if (curp->inline_at_active) { snprintf(curp->inline_at_buf, sizeof(curp->inline_at_buf), "@"); curp->inline_at_len = 1; curp->inline_at_sel = 0; }
            else { curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; }
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        }
        return 1;
    }

    UpPane* p = curp;
    if (!p || p->sid <= 0) return 0;

    /* Inline @ cursor IntelliSense directly on the command line */
    if (p->inline_at_active) {
        UpAtCompletion items[8];
        int n = up_at_build_completions(p->inline_at_buf, items, 8);
        if (kv == 0xFF52) { if (n > 0) p->inline_at_sel = (p->inline_at_sel - 1 + n) % n; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
        if (kv == 0xFF54) { if (n > 0) p->inline_at_sel = (p->inline_at_sel + 1) % n; if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
        if (kv == 0xFF09 || kv == 0xFF53) {
            if (n > 0) {
                int sel = (p->inline_at_sel >= 0 && p->inline_at_sel < n) ? p->inline_at_sel : 0;
                snprintf(p->inline_at_buf, sizeof(p->inline_at_buf), "%s", items[sel].cmd);
                p->inline_at_len = (int)strlen(p->inline_at_buf);
                p->inline_at_sel = 0;
            }
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (kv == 0xFF08) {
            if (p->inline_at_len > 0) p->inline_at_buf[--p->inline_at_len] = '\0';
            if (p->inline_at_len <= 0) p->inline_at_active = 0;
            p->inline_at_sel = 0;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (kv == 0xFF0D) {
            char cmd[256];
            snprintf(cmd, sizeof(cmd), "%s", p->inline_at_buf);
            p->inline_at_active = 0; p->inline_at_len = 0; p->inline_at_buf[0] = '\0';
            up_handle_at_command(cmd, p->vt.cols, p->vt.rows);
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        if (ev->string && ev->length > 0 && (unsigned char)ev->string[0] >= 32) {
            if (p->inline_at_len + ev->length < (int)sizeof(p->inline_at_buf) - 2) {
                memcpy(p->inline_at_buf + p->inline_at_len, ev->string, (size_t)ev->length);
                p->inline_at_len += ev->length;
                p->inline_at_buf[p->inline_at_len] = '\0';
                p->inline_at_sel = 0;
                if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            }
        }
        return 1;
    }

    if (shift && !ctrl && (kv == 0xFF51 || kv == 0xFF52 || kv == 0xFF53 || kv == 0xFF54)) {
        int dr = (kv == 0xFF52) ? -1 : ((kv == 0xFF54) ? 1 : 0);
        int dc = (kv == 0xFF51) ? -1 : ((kv == 0xFF53) ? 1 : 0);
        up_sel_extend_shift_arrow(p, dr, dc);
        if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
        return 1;
    }
    if (kv == 0xFF08) {
        pthread_mutex_lock(&p->lock);
        int rem = up_pane_remove_image_at_cursor(p, 0);
        pthread_mutex_unlock(&p->lock);
        if (rem) { if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
        up_pane_track_char_input(p, "\x7f");
        upkit_pty_write(p->sid, "\x7f");
        return 1;
    }
    if (kv == 0xFFFF) {
        pthread_mutex_lock(&p->lock);
        int rem = up_pane_remove_image_at_cursor(p, 1);
        pthread_mutex_unlock(&p->lock);
        if (rem) { if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da); return 1; }
    }
    if ((kv == 0xFF53 || kv == 0xFF57) && !shift && !ctrl) {
        const char* ghost = up_pane_autosuggest(p);
        if (ghost && ghost[0]) {
            upkit_pty_write(p->sid, ghost);
            size_t gl = strlen(ghost);
            if (p->cur_input_len + (int)gl < (int)sizeof(p->cur_input) - 1) {
                memcpy(p->cur_input + p->cur_input_len, ghost, gl);
                p->cur_input_len += (int)gl; p->cur_input[p->cur_input_len] = '\0';
            }
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
    }
    if (kv == 0xFF0D) { up_pane_track_char_input(p, "\r"); upkit_pty_write(p->sid, "\r"); return 1; }
    if (kv == 0xFF09) { upkit_pty_write(p->sid, "\t"); return 1; }
    if (kv == 0xFF52) { upkit_pty_write(p->sid, "\x1b[A"); return 1; }
    if (kv == 0xFF54) { upkit_pty_write(p->sid, "\x1b[B"); return 1; }
    if (kv == 0xFF53) { upkit_pty_write(p->sid, "\x1b[C"); return 1; }
    if (kv == 0xFF51) { upkit_pty_write(p->sid, "\x1b[D"); return 1; }
    if (ev->string && ev->length > 0) {
        if (ev->string[0] == '@' && up_is_whitespace_only(p->cur_input, p->cur_input_len)) {
            p->inline_at_active = 1;
            snprintf(p->inline_at_buf, sizeof(p->inline_at_buf), "@");
            p->inline_at_len = 1;
            p->inline_at_sel = 0;
            if (g_lx_da) g_lx.gtk_widget_queue_draw(g_lx_da);
            return 1;
        }
        up_pane_track_char_input(p, ev->string);
        upkit_pty_write(p->sid, ev->string);
        return 1;
    }
    return 0;
}

static int64_t upkit_linux_run(const char* title, int64_t width, int64_t height) {
    if (!up_lx_load_api()) return -1;
    int argc = 0; char** argv = NULL;
    if (!g_lx.gtk_init_check(&argc, &argv)) return -2;

    g_lx_win = g_lx.gtk_window_new(0);
    g_lx.gtk_window_set_title(g_lx_win, title ? title : "upterm");
    g_lx.gtk_window_set_default_size(g_lx_win, (int)(width > 400 ? width : 1120), (int)(height > 300 ? height : 720));
    g_lx.gtk_window_set_decorated(g_lx_win, 0);

    g_lx_da = g_lx.gtk_drawing_area_new();
    g_lx.gtk_widget_set_can_focus(g_lx_da, 1);
    g_lx.gtk_widget_add_events(g_lx_da, 0x3FFFF);
    g_lx.gtk_container_add(g_lx_win, g_lx_da);

    g_lx.g_signal_connect_data(g_lx_win, "destroy", (void*)g_lx.gtk_main_quit, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "draw", (void*)up_lx_on_draw, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "button-press-event", (void*)up_lx_on_button, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "scroll-event", (void*)up_lx_on_scroll, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "key-press-event", (void*)up_lx_on_key, NULL, NULL, 0);
    g_lx.g_signal_connect_data(g_lx_da, "key-release-event", (void*)up_lx_on_key_release, NULL, NULL, 0);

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

static void up_lx_pump_ms(int has_gtk, int ms) {
    int64_t end = up_now_ms() + ms;
    while (up_now_ms() < end) {
        if (has_gtk && g_lx.gtk_events_pending && g_lx.gtk_main_iteration_do) {
            while (g_lx.gtk_events_pending()) g_lx.gtk_main_iteration_do(0);
        }
        usleep(15000);
    }
}

/* Drive EVERY live Linux GTK3+Cairo+forkpty UI/UX interaction and save pixel-exact PNG captures */
static int64_t upkit_linux_capture_e2e(const char* out_dir) {
    if (!out_dir || !out_dir[0] || !up_lx_load_api()) return -1;
    int argc = 0; char** argv = NULL;
    int has_gtk = g_lx.gtk_init_check(&argc, &argv);
    if (has_gtk) {
        g_lx_win = g_lx.gtk_window_new(0);
        g_lx.gtk_window_set_title(g_lx_win, "upterm");
        g_lx.gtk_window_set_default_size(g_lx_win, 1120, 720);
        g_lx.gtk_window_set_decorated(g_lx_win, 0);
        g_lx_da = g_lx.gtk_drawing_area_new();
        g_lx.gtk_container_add(g_lx_win, g_lx_da);
        g_lx.g_signal_connect_data(g_lx_da, "draw", (void*)up_lx_on_draw, NULL, NULL, 0);
        g_lx.gtk_widget_show_all(g_lx_win);
        g_app.on_notify = up_lx_notify;
    } else {
        g_app.on_notify = NULL;
    }

    char pbuf[640];
    int fails = 0;

    /* 1. Single unified CSD top bar + live Linux zsh/bash forkpty ANSI output in HOME directory */
    up_create_tab(g_app.default_shell, 118, 32);
    up_lx_pump_ms(has_gtk, 700);
    UpPane* p0 = up_active_pane();
    if (p0 && p0->sid > 0) {
        upkit_pty_write(p0->sid, "pwd && printf '\\033[32mUPTERM_LINUX_NATIVE_OK\\033[0m\\n\\033[36mPure GTK3 + Cairo + forkpty (Zero HTTP)\\033[0m\\n'\r");
        char snap[8192];
        for (int i = 0; i < 80; i++) {
            up_lx_pump_ms(has_gtk, 40);
            pthread_mutex_lock(&p0->lock);
            up_vt_extract_text(&p0->vt, snap, sizeof(snap));
            pthread_mutex_unlock(&p0->lock);
            if (strstr(snap, "\nUPTERM_LINUX_NATIVE_OK")) break;
        }
    }
    up_lx_pump_ms(has_gtk, 100);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_01_main.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 2. Open Tab 2 + Alt-held tab number hint badges (1, 2) + custom styled Shell Context Menu */
    up_create_tab(g_app.default_shell, 118, 32);
    up_lx_pump_ms(has_gtk, 400);
    g_app.alt_hints_visible = 1;
    g_app.shell_menu_open = 1;
    g_app.shell_menu_x = g_app.shell_btn_x;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_02_tabs_shellmenu.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;
    g_app.alt_hints_visible = 0;

    /* Pick native Bash shell as new default on Linux so split pane spawns native Linux shell cleanly */
    g_app.shell_menu_open = 0;
    for (int i = 0; i < g_app.shell_count; i++) {
        if (strcmp(g_app.shells[i].id, "bash") == 0) { g_app.default_shell = i; break; }
    }

    /* 3. Horizontal Split View (Ctrl+D) with 2 live forkpty panes side-by-side */
    g_app.active_tab = 0;
    up_split_active_tab(0, 58, 32);
    up_lx_pump_ms(has_gtk, 700);
    UpPane* p1 = up_active_pane();
    if (p1 && p1->sid > 0) {
        upkit_pty_write(p1->sid, "echo SPLIT_PANE_RIGHT_OK && uname -sr && pwd\r");
        char snap[8192];
        for (int i = 0; i < 80; i++) {
            up_lx_pump_ms(has_gtk, 40);
            pthread_mutex_lock(&p1->lock);
            up_vt_extract_text(&p1->vt, snap, sizeof(snap));
            pthread_mutex_unlock(&p1->lock);
            if (strstr(snap, "\nSPLIT_PANE_RIGHT_OK")) break;
        }
    }
    snprintf(pbuf, sizeof(pbuf), "%s/linux_03_split_view.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 4. Open Settings Drawer via [...] + Brogrammer + OPEN scrollable Theme Dropdown with color swatches */
    g_app.settings_open = 1;
    up_select_theme_by_id("brogrammer");
    g_app.app_icon_preset = 3;
    g_app.theme_dd_open = 1;
    g_app.theme_dd_scroll = g_app.active_theme > 2 ? g_app.active_theme - 2 : 0;
    g_app.theme_dd_hover = g_app.active_theme + 1 < g_app.theme_count ? g_app.active_theme + 1 : g_app.active_theme;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_04_settings_brogrammer.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 5. Close dropdown & Light Theme (Sungmin Light #FFFFFF) with full 12-shortcut Settings Drawer */
    g_app.theme_dd_open = 0;
    up_toggle_theme_mode();
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_05_light_theme.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 6. Inline @ directly at cursor + Ghost Auto-Suggestion + Cursor-Anchored IntelliSense + Guardrail + Blue Aura */
    g_app.settings_open = 0;
    up_select_theme_by_id("sungmin-dark");
    up_close_active_pane();
    up_handle_at_command("@agent approve", 118, 32);
    up_handle_at_command("@ run rm -rf /tmp/danger", 118, 32);
    UpPane* pat = up_active_pane();
    if (pat) {
        pat->inline_at_active = 1;
        snprintf(pat->inline_at_buf, sizeof(pat->inline_at_buf), "@th");
        pat->inline_at_len = 3;
        pat->inline_at_sel = 0;
    }
    g_app.agent_operating = 1;
    g_app.agent_pulse_phase = 7;
    g_app.agent_aura_ticks = 90;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_06_agent_aura_guardrail.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 7. Cursor-anchored rounded-box cropped multi-images + WYSIWYG Backspace/Delete + Auto-Suggestion */
    if (pat) { pat->inline_at_active = 0; pat->inline_at_len = 0; pat->inline_at_buf[0] = '\0'; }
    g_app.agent_operating = 0;
    UpPane* pm = up_active_pane();
    if (pm) {
        UpInlineImage im1, im2;
        memset(&im1, 0, sizeof(im1)); memset(&im2, 0, sizeof(im2));
        up_make_sample_image_variant(&im1, "architecture-chart.png", 0);
        up_make_sample_image_variant(&im2, "system-topology.png", 1);
        pthread_mutex_lock(&pm->lock);
        const char* demo_line = "\r\nhttps://github.com/microsoft/terminal   /home/user/README.md\r\n> ";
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
        pthread_mutex_unlock(&pm->lock);
        up_img_free(&im1); up_img_free(&im2);
    }
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_07_wysiwyg_images_autosuggest.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 8. Shift+Arrow / Drag Selection + Ctrl+Hover URL underline + Ctrl+F Terminal Search highlights */
    if (pm) {
        pthread_mutex_lock(&pm->lock);
        pm->sel_active = 1;
        pm->sel_r0 = pm->vt.cur_row; pm->sel_c0 = 2;
        pm->sel_r1 = pm->vt.cur_row; pm->sel_c1 = 22;
        int link_row = pm->vt.cur_row > 0 ? pm->vt.cur_row - 1 : 0;
        up_detect_link_at_cell(&pm->vt, link_row, 5, &pm->hover_link_c0, &pm->hover_link_c1, pm->hover_link_url, sizeof(pm->hover_link_url));
        pm->hover_link_row = link_row;
        g_app.search_open = 1;
        snprintf(g_app.search_query, sizeof(g_app.search_query), "LINUX");
        g_app.search_len = 5;
        up_search_recompute(pm);
        pthread_mutex_unlock(&pm->lock);
    }
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_08_selection_links_search.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 9. Alt+Shift+V Clipboard History (newest on top) */
    g_app.search_open = 0;
    if (pm) { pm->sel_active = 0; pm->hover_link_row = -1; }
    g_app.clip_open = 1;
    g_app.clip_sel = 0;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_09_clipboard_history.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 10. Ctrl+Shift+F fzf-style Fuzzy Command History Search */
    g_app.clip_open = 0;
    g_app.fzf_open = 1;
    snprintf(g_app.fzf_query, sizeof(g_app.fzf_query), "git");
    g_app.fzf_len = 3;
    g_app.fzf_sel = 0;
    up_fzf_recompute();
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_10_fzf_cmd_search.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    /* 11. Click inline rounded image -> native zoomable Lightbox (125%) */
    g_app.fzf_open = 0;
    if (pm) pm->lightbox_img_idx = 0;
    g_app.lightbox_open = 1;
    g_app.lightbox_zoom = 125;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_11_inline_media_lightbox.png", out_dir);
    if (up_lx_capture_png(pbuf, 1120, 720) != 0) fails++;

    g_app.on_notify = NULL;
    void* win_to_destroy = g_lx_win;
    g_lx_da = NULL;
    g_lx_win = NULL;
    up_app_shutdown_all();
    if (has_gtk && win_to_destroy && g_lx.gtk_widget_destroy) {
        g_lx.gtk_widget_destroy(win_to_destroy);
        up_lx_pump_ms(has_gtk, 30);
    }
    return fails == 0 ? 0 : -fails;
}

#endif /* UPKIT_LINUX */
#endif /* UPKIT_LINUX_GUI_H */
