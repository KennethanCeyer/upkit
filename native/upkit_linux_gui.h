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
    double x_bearing, y_bearing, width, height, x_advance, y_advance;
} UpCairoTextExtents;

typedef struct {
    int x, y, width, height;
} UpGdkRect;

typedef struct {
    void* gtk;
    void* cairo;
    void* pango;
    void* pangocairo;
    void* pixbuf;
    void* (*gdk_pixbuf_new_from_file)(const char*, void**);
    int (*gdk_pixbuf_get_width)(void*);
    int (*gdk_pixbuf_get_height)(void*);
    int (*gdk_pixbuf_get_rowstride)(void*);
    int (*gdk_pixbuf_get_n_channels)(void*);
    int (*gdk_pixbuf_get_has_alpha)(void*);
    const unsigned char* (*gdk_pixbuf_get_pixels)(void*);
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
    void (*gtk_window_move)(void*, int, int);
    void (*gtk_window_get_position)(void*, int*, int*);
    void (*gtk_window_close)(void*);
    int (*gtk_window_set_icon_from_file)(void*, const char*, void**);
    void* (*gtk_drawing_area_new)(void);
    void (*gtk_container_add)(void*, void*);
    void (*gtk_widget_set_can_focus)(void*, int);
    void (*gtk_widget_grab_focus)(void*);
    void (*gtk_widget_add_events)(void*, int);
    void (*gtk_widget_queue_draw)(void*);
    void (*gtk_widget_destroy)(void*);
    void* (*gtk_widget_get_window)(void*);
    int (*gtk_widget_get_allocated_width)(void*);
    int (*gtk_widget_get_allocated_height)(void*);
    void (*gtk_widget_show_all)(void*);
    void (*gtk_main)(void);
    void (*gtk_main_quit)(void);
    /* GtkIMMulticontext for native IBus / Fcitx5 / Kime / XIM / Wayland IME */
    void* (*gtk_im_multicontext_new)(void);
    void (*gtk_im_context_set_client_window)(void*, void*);
    int (*gtk_im_context_filter_keypress)(void*, void*);
    void (*gtk_im_context_focus_in)(void*);
    void (*gtk_im_context_focus_out)(void*);
    void (*gtk_im_context_reset)(void*);
    void (*gtk_im_context_set_cursor_location)(void*, const UpGdkRect*);
    void (*gtk_im_context_get_preedit_string)(void*, char**, void**, int*);
    void (*gtk_im_context_set_use_preedit)(void*, int);
    void (*g_object_unref)(void*);
    void (*g_free)(void*);
    void* (*gdk_atom_intern)(const char*, int);
    void* (*gtk_clipboard_get)(void*);
    void (*gtk_clipboard_set_text)(void*, const char*, int);
    char* (*gtk_clipboard_wait_for_text)(void*);
    unsigned long (*g_signal_connect_data)(void*, const char*, void*, void*, void*, int);
    unsigned int (*g_idle_add)(int (*)(void*), void*);
    unsigned int (*g_timeout_add)(unsigned int, int (*)(void*), void*);
    /* Cairo */
    void* (*cairo_image_surface_create)(int, int, int);
    void* (*cairo_image_surface_create_for_data)(unsigned char*, int, int, int, int);
    void* (*cairo_create)(void*);
    void (*cairo_destroy)(void*);
    void (*cairo_surface_destroy)(void*);
    int (*cairo_surface_write_to_png)(void*, const char*);
    void (*cairo_set_source_surface)(void*, void*, double, double);
    void (*cairo_save)(void*);
    void (*cairo_restore)(void*);
    void (*cairo_clip)(void*);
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
    void (*cairo_text_extents)(void*, const char*, UpCairoTextExtents*);
    /* Pango + PangoCairo for automatic Unicode / Hangul / CJK fontconfig fallback & shaping */
    void* (*pango_cairo_create_layout)(void*);
    void (*pango_cairo_show_layout)(void*, void*);
    void (*pango_layout_set_text)(void*, const char*, int);
    void (*pango_layout_set_font_description)(void*, void*);
    void* (*pango_font_description_from_string)(const char*);
    void (*pango_font_description_free)(void*);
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

typedef struct {
    int type;
    void* window;
    int8_t send_event;
    uint32_t time;
    double x;
    double y;
    double* axes;
    unsigned int state;
    int16_t is_hint;
    void* device;
    double x_root;
    double y_root;
} UpGdkEventMotion;

static UpLxApi g_lx = {0};
static int g_lx_capture_mode = 0;
static double g_lx_cw_cache[32] = {0};

static double up_lx_cell_w_for_fs(void* cr, int fs) {
    if (fs < 10) fs = 10;
    if (fs > 28) fs = 28;
    if (g_lx_cw_cache[fs] > 1.0) return g_lx_cw_cache[fs];
    double cw = fs * 0.60;
    if (cr && g_lx.cairo_text_extents) {
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, (double)fs);
        UpCairoTextExtents ext;
        memset(&ext, 0, sizeof(ext));
        g_lx.cairo_text_extents(cr, "MMMMMMMMMM", &ext);
        if (ext.x_advance > 30.0) cw = ext.x_advance / 10.0;
    }
    if (cr) g_lx_cw_cache[fs] = cw;
    return cw;
}

static int up_lx_decode_image_file(const char* path, UpInlineImage* out_img) {
    if (!path || !path[0] || !out_img) return 0;
    if (!g_lx.pixbuf) {
        g_lx.pixbuf = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_LAZY | RTLD_LOCAL);
        if (g_lx.pixbuf) {
            g_lx.gdk_pixbuf_new_from_file = dlsym(g_lx.pixbuf, "gdk_pixbuf_new_from_file");
            g_lx.gdk_pixbuf_get_width = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_width");
            g_lx.gdk_pixbuf_get_height = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_height");
            g_lx.gdk_pixbuf_get_rowstride = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_rowstride");
            g_lx.gdk_pixbuf_get_n_channels = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_n_channels");
            g_lx.gdk_pixbuf_get_has_alpha = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_has_alpha");
            g_lx.gdk_pixbuf_get_pixels = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_pixels");
        }
    }
    if (!g_lx.gdk_pixbuf_new_from_file || !g_lx.gdk_pixbuf_get_pixels || !g_lx.gdk_pixbuf_get_width) return 0;
    void* pb = g_lx.gdk_pixbuf_new_from_file(path, NULL);
    if (!pb) return 0;
    int sw = g_lx.gdk_pixbuf_get_width(pb);
    int sh = g_lx.gdk_pixbuf_get_height(pb);
    int stride = g_lx.gdk_pixbuf_get_rowstride(pb);
    int ch = g_lx.gdk_pixbuf_get_n_channels(pb);
    int has_a = g_lx.gdk_pixbuf_get_has_alpha ? g_lx.gdk_pixbuf_get_has_alpha(pb) : (ch >= 4);
    const unsigned char* px = g_lx.gdk_pixbuf_get_pixels(pb);
    if (!px || sw <= 0 || sh <= 0 || sw > 16384 || sh > 16384 || ch < 3) {
        if (g_lx.g_object_unref) g_lx.g_object_unref(pb);
        return 0;
    }
    int dw = sw, dh = sh;
    if (dw > 1024 || dh > 1024) {
        if (dw >= dh) { dh = (dh * 1024) / dw; dw = 1024; }
        else { dw = (dw * 1024) / dh; dh = 1024; }
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
    }
    uint32_t* bgra = (uint32_t*)malloc((size_t)dw * (size_t)dh * 4);
    if (!bgra) {
        if (g_lx.g_object_unref) g_lx.g_object_unref(pb);
        return 0;
    }
    for (int y = 0; y < dh; y++) {
        int sy = (int)(((int64_t)y * (int64_t)sh) / dh);
        const unsigned char* row = px + sy * stride;
        for (int x = 0; x < dw; x++) {
            int sx = (int)(((int64_t)x * (int64_t)sw) / dw);
            const unsigned char* sp = row + sx * ch;
            uint32_t a = has_a ? sp[3] : 255u;
            uint32_t r = (sp[0] * a + 127u) / 255u;
            uint32_t g = (sp[1] * a + 127u) / 255u;
            uint32_t b = (sp[2] * a + 127u) / 255u;
            bgra[y * dw + x] = (a << 24) | (r << 16) | (g << 8) | b;
        }
    }
    if (g_lx.g_object_unref) g_lx.g_object_unref(pb);
    out_img->width = dw;
    out_img->height = dh;
    out_img->bgra = bgra;
    out_img->active = 1;
    return 1;
}

static void up_lx_redraw_all(void) {
    if (!g_lx.gtk_widget_queue_draw) return;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) {
        if (g_app.windows[i].in_use && g_app.windows[i].os_view) {
            g_lx.gtk_widget_queue_draw(g_app.windows[i].os_view);
        }
    }
}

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
    g_lx.gtk_window_move = dlsym(g_lx.gtk, "gtk_window_move");
    g_lx.gtk_window_get_position = dlsym(g_lx.gtk, "gtk_window_get_position");
    g_lx.gtk_window_close = dlsym(g_lx.gtk, "gtk_window_close");
    g_lx.gtk_window_set_icon_from_file = dlsym(g_lx.gtk, "gtk_window_set_icon_from_file");
    g_lx.gtk_drawing_area_new = dlsym(g_lx.gtk, "gtk_drawing_area_new");
    g_lx.gtk_container_add = dlsym(g_lx.gtk, "gtk_container_add");
    g_lx.gtk_widget_set_can_focus = dlsym(g_lx.gtk, "gtk_widget_set_can_focus");
    g_lx.gtk_widget_grab_focus = dlsym(g_lx.gtk, "gtk_widget_grab_focus");
    g_lx.gtk_widget_add_events = dlsym(g_lx.gtk, "gtk_widget_add_events");
    g_lx.gtk_widget_queue_draw = dlsym(g_lx.gtk, "gtk_widget_queue_draw");
    g_lx.gtk_widget_destroy = dlsym(g_lx.gtk, "gtk_widget_destroy");
    g_lx.gtk_widget_get_window = dlsym(g_lx.gtk, "gtk_widget_get_window");
    g_lx.gtk_widget_get_allocated_width = dlsym(g_lx.gtk, "gtk_widget_get_allocated_width");
    g_lx.gtk_widget_get_allocated_height = dlsym(g_lx.gtk, "gtk_widget_get_allocated_height");
    g_lx.gtk_widget_show_all = dlsym(g_lx.gtk, "gtk_widget_show_all");
    g_lx.gtk_main = dlsym(g_lx.gtk, "gtk_main");
    g_lx.gtk_main_quit = dlsym(g_lx.gtk, "gtk_main_quit");
    g_lx.gtk_im_multicontext_new = dlsym(g_lx.gtk, "gtk_im_multicontext_new");
    g_lx.gtk_im_context_set_client_window = dlsym(g_lx.gtk, "gtk_im_context_set_client_window");
    g_lx.gtk_im_context_filter_keypress = dlsym(g_lx.gtk, "gtk_im_context_filter_keypress");
    g_lx.gtk_im_context_focus_in = dlsym(g_lx.gtk, "gtk_im_context_focus_in");
    g_lx.gtk_im_context_focus_out = dlsym(g_lx.gtk, "gtk_im_context_focus_out");
    g_lx.gtk_im_context_reset = dlsym(g_lx.gtk, "gtk_im_context_reset");
    g_lx.gtk_im_context_set_cursor_location = dlsym(g_lx.gtk, "gtk_im_context_set_cursor_location");
    g_lx.gtk_im_context_get_preedit_string = dlsym(g_lx.gtk, "gtk_im_context_get_preedit_string");
    g_lx.gtk_im_context_set_use_preedit = dlsym(g_lx.gtk, "gtk_im_context_set_use_preedit");
    g_lx.g_object_unref = dlsym(g_lx.gtk, "g_object_unref");
    g_lx.g_free = dlsym(g_lx.gtk, "g_free");
    g_lx.gdk_atom_intern = dlsym(g_lx.gtk, "gdk_atom_intern");
    g_lx.gtk_clipboard_get = dlsym(g_lx.gtk, "gtk_clipboard_get");
    g_lx.gtk_clipboard_set_text = dlsym(g_lx.gtk, "gtk_clipboard_set_text");
    g_lx.gtk_clipboard_wait_for_text = dlsym(g_lx.gtk, "gtk_clipboard_wait_for_text");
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
    g_lx.cairo_clip = dlsym(g_lx.cairo, "cairo_clip");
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
    g_lx.cairo_text_extents = dlsym(g_lx.cairo, "cairo_text_extents");
    g_lx.pango = dlopen("libpango-1.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_lx.pixbuf = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (g_lx.pixbuf) {
        g_lx.gdk_pixbuf_new_from_file = dlsym(g_lx.pixbuf, "gdk_pixbuf_new_from_file");
        g_lx.gdk_pixbuf_get_width = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_width");
        g_lx.gdk_pixbuf_get_height = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_height");
        g_lx.gdk_pixbuf_get_rowstride = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_rowstride");
        g_lx.gdk_pixbuf_get_n_channels = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_n_channels");
        g_lx.gdk_pixbuf_get_has_alpha = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_has_alpha");
        g_lx.gdk_pixbuf_get_pixels = dlsym(g_lx.pixbuf, "gdk_pixbuf_get_pixels");
    }
    g_lx.pangocairo = dlopen("libpangocairo-1.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (g_lx.pango && g_lx.pangocairo) {
        g_lx.pango_cairo_create_layout = dlsym(g_lx.pangocairo, "pango_cairo_create_layout");
        g_lx.pango_cairo_show_layout = dlsym(g_lx.pangocairo, "pango_cairo_show_layout");
        g_lx.pango_layout_set_text = dlsym(g_lx.pango, "pango_layout_set_text");
        g_lx.pango_layout_set_font_description = dlsym(g_lx.pango, "pango_layout_set_font_description");
        g_lx.pango_font_description_from_string = dlsym(g_lx.pango, "pango_font_description_from_string");
        g_lx.pango_font_description_free = dlsym(g_lx.pango, "pango_font_description_free");
    }
    /* On WSL or minimal Linux installs lacking CJK packages, register host CJK fallback fonts via FontConfig */
    {
        void* fc = dlopen("libfontconfig.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (fc) {
            typedef int (*fn_FcAddFile)(void*, const unsigned char*);
            fn_FcAddFile pAdd = (fn_FcAddFile)dlsym(fc, "FcConfigAppFontAddFile");
            if (pAdd) {
                static const char* cjk_paths[] = {
                    "/mnt/c/Windows/Fonts/malgun.ttf",
                    "/mnt/c/Windows/Fonts/malgunbd.ttf",
                    "/mnt/c/Windows/Fonts/YuGothR.ttc",
                    "/mnt/c/Windows/Fonts/msgothic.ttc",
                    NULL
                };
                for (int i = 0; cjk_paths[i]; i++) {
                    if (access(cjk_paths[i], R_OK) == 0) pAdd(NULL, (const unsigned char*)cjk_paths[i]);
                }
            }
        }
    }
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
    up_lx_redraw_all();
    return 0;
}

static void up_lx_notify(void* userdata) {
    (void)userdata;
    if (g_lx.g_idle_add) g_lx.g_idle_add(up_lx_idle_redraw, NULL);
}

static int up_lx_timer_tick(void* data) {
    (void)data;
    int need_redraw = 0;
    if (g_app.agent_operating) {
        g_app.agent_pulse_phase++;
        if (g_app.agent_aura_ticks > 0) {
            g_app.agent_aura_ticks--;
            if (g_app.agent_aura_ticks == 0) g_app.agent_operating = 0;
        }
        need_redraw = 1;
    }
    int blink = up_cursor_is_visible();
    if (blink != g_app.cursor_blink_on) {
        g_app.cursor_blink_on = blink;
        need_redraw = 1;
    }
    int64_t now = up_now_ms();
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        if (g_app.windows[wi].in_use && g_app.windows[wi].toast_msg[0] && now >= g_app.windows[wi].toast_until_ms) {
            g_app.windows[wi].toast_msg[0] = '\0';
            need_redraw = 1;
        }
    }
    if (need_redraw) up_lx_redraw_all();
    return 1;
}

static void up_lx_draw_pango_cluster(void* cr, double x, double y, int fs, int bold, uint32_t rgb, const char* utf8, int blen) {
    if (!utf8 || blen <= 0) return;
    up_lx_set_rgb(cr, rgb);
    if (g_lx.pango_cairo_create_layout && g_lx.pango_layout_set_text &&
        g_lx.pango_font_description_from_string && g_lx.pango_layout_set_font_description &&
        g_lx.pango_cairo_show_layout && g_lx.g_object_unref) {
        void* layout = g_lx.pango_cairo_create_layout(cr);
        if (layout) {
            char fstr[220];
            snprintf(fstr, sizeof(fstr), "DejaVu Sans Mono, D2Coding, NanumGothicCoding, Noto Sans Mono CJK KR, Noto Sans CJK KR, Malgun Gothic, Yu Gothic, Unifont, monospace %s%dpx",
                     bold ? "Bold " : "", fs > 8 ? fs : 13);
            void* desc = g_lx.pango_font_description_from_string(fstr);
            if (desc) {
                g_lx.pango_layout_set_font_description(layout, desc);
                g_lx.pango_font_description_free(desc);
            }
            g_lx.pango_layout_set_text(layout, utf8, blen);
            g_lx.cairo_move_to(cr, x, y + 1.0);
            g_lx.pango_cairo_show_layout(cr, layout);
            g_lx.g_object_unref(layout);
            return;
        }
    }
    char tmp[32];
    int n = blen < 31 ? blen : 31;
    memcpy(tmp, utf8, (size_t)n);
    tmp[n] = '\0';
    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, bold ? 1 : 0);
    g_lx.cairo_set_font_size(cr, (double)fs);
    g_lx.cairo_move_to(cr, x, y + fs);
    g_lx.cairo_show_text(cr, tmp);
}

static int up_lx_draw_text_clusters(void* cr, double x, double y, double cell_w_f, int fs, int bold, uint32_t rgb, const char* utf8, int blen) {
    if (!utf8 || blen <= 0) return 0;
    int pos = 0, cols = 0;
    while (pos < blen) {
        int start = pos;
        uint32_t cp = up_utf8_decode_next(utf8, blen, &pos);
        if (cp < 0x20) continue;
        int w = up_wcwidth(cp);
        if (w <= 0) continue;
        while (pos < blen) {
            int save = pos;
            uint32_t ncp = up_utf8_decode_next(utf8, blen, &pos);
            if (!(up_wcwidth(ncp) == 0 && ncp >= 0x20)) { pos = save; break; }
        }
        int clen = pos - start;
        double px = x + cols * cell_w_f;
        if (cp < 128 && clen == 1) {
            char ch2[2] = { (char)cp, '\0' };
            g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, bold ? 1 : 0);
            g_lx.cairo_set_font_size(cr, (double)fs);
            up_lx_set_rgb(cr, rgb);
            g_lx.cairo_move_to(cr, px, y + fs);
            g_lx.cairo_show_text(cr, ch2);
        } else {
            up_lx_draw_pango_cluster(cr, px, y, fs, bold, rgb, utf8 + start, clen);
        }
        cols += w;
    }
    return cols;
}

static void up_lx_draw_x_sym(void* cr, double cx, double cy, double r, uint32_t rgb) {
    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
    g_lx.cairo_set_line_width(cr, 1.25);
    up_lx_set_rgb(cr, rgb);
    g_lx.cairo_move_to(cr, cx - r, cy - r); g_lx.cairo_line_to(cr, cx + r, cy + r); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, cx + r, cy - r); g_lx.cairo_line_to(cr, cx - r, cy + r); g_lx.cairo_stroke(cr);
}

static void up_lx_search_bar_rect(UpWindow* win, int w, int* bx, int* by, int* bw, int* bh, int* ix, int* iy, int* iw, int* ih) {
    int obw = 380;
    if (obw > w - 32) obw = w - 32;
    int obh = 38;
    int obx = w - obw - (win && win->settings_open ? UP_LX_DRAWER_W + 14 : 16);
    if (obx < 12) obx = 12;
    int oby = UP_LX_TITLEBAR_H + 10;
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
static void up_lx_paint_text_input(void* cr, int ix, int iy, int iw, int ih, double cell_w_f, int fs, const UpTextInput* ti, const char* placeholder, int show_ime) {
    const UpTheme* t = up_cur_theme();
    int cell_h = fs + 5;

    g_lx.cairo_save(cr);
    if (g_lx.cairo_clip) {
        g_lx.cairo_rectangle(cr, ix + 4, iy + 2, iw - 8, ih - 4);
        g_lx.cairo_clip(cr);
    }
    double tx = ix + 8.0;
    double ty = iy + (ih - cell_h) * 0.5;
    if (ty < iy + 2.0) ty = iy + 2.0;

    int ime_on = (show_ime && g_app.ime_active && g_app.ime_preedit_len > 0);
    int ime_cols = ime_on ? up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len) : 0;
    if (ime_on && ime_cols < 1) ime_cols = 1;
    int cur_cols = up_utf8_display_width(ti->buf, ti->cursor);
    double scroll_px = 0.0;
    double max_vis = iw - 20.0;
    double caret_rel = (cur_cols + ime_cols) * cell_w_f;
    if (caret_rel > max_vis && max_vis > 20.0) scroll_px = caret_rel - max_vis;

    if (ti->len == 0 && !ime_on) {
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, (double)fs);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, tx, ty + fs);
        g_lx.cairo_show_text(cr, placeholder ? placeholder : "Find...");
        if (up_cursor_is_visible()) {
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_rectangle(cr, tx, ty + 1, 1.5, cell_h - 2); g_lx.cairo_fill(cr);
        }
    } else {
        double bx0 = tx - scroll_px;
        if (up_ti_has_sel(ti)) {
            int s0, s1;
            up_ti_sel_range(ti, &s0, &s1);
            int c0 = up_utf8_display_width(ti->buf, s0);
            int c1 = up_utf8_display_width(ti->buf, s1);
            up_lx_set_rgb(cr, t->is_dark ? 0x343A46u : 0xD4DAE4u);
            g_lx.cairo_rectangle(cr, bx0 + c0 * cell_w_f, ty, (c1 - c0) * cell_w_f, cell_h); g_lx.cairo_fill(cr);
        }
        up_lx_draw_text_clusters(cr, bx0, ty, cell_w_f, fs, 0, t->text_primary, ti->buf, ti->cursor);
        double cx = bx0 + cur_cols * cell_w_f;
        if (ime_on) {
            up_lx_set_rgb(cr, t->is_dark ? 0x2563EBu : 0xBFDBFEu);
            g_lx.cairo_rectangle(cr, cx, ty, ime_cols * cell_w_f, cell_h); g_lx.cairo_fill(cr);
            up_lx_draw_text_clusters(cr, cx, ty, cell_w_f, fs, 0, t->is_dark ? 0xFFFFFFu : 0x111113u, g_app.ime_preedit, g_app.ime_preedit_len);
            up_lx_set_rgb(cr, t->is_dark ? 0x93C5FDu : 0x2563EBu);
            g_lx.cairo_rectangle(cr, cx, ty + cell_h - 2, ime_cols * cell_w_f, 2); g_lx.cairo_fill(cr);
            cx += ime_cols * cell_w_f;
        } else if (up_cursor_is_visible()) {
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_rectangle(cr, cx, ty + 1, 1.5, cell_h - 2); g_lx.cairo_fill(cr);
        }
        if (ti->cursor < ti->len) {
            up_lx_draw_text_clusters(cr, cx, ty, cell_w_f, fs, 0, t->text_primary, ti->buf + ti->cursor, ti->len - ti->cursor);
        }
    }
    g_lx.cairo_restore(cr);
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

static void up_lx_draw_btn_box(void* cr, int x, int y, int w, int h, const UpTheme* t, int is_base_elev, int is_selected, int is_hover, int is_pressed) {
    uint32_t bg = is_base_elev ? t->bg_elevated : t->bg_subtle;
    if (is_selected) bg = t->bg_active;
    if (is_hover) bg = is_base_elev ? t->bg_active : t->bg_elevated;
    if (is_pressed) bg = up_ui_press_bg(t);
    if (is_base_elev || is_selected || is_hover || is_pressed) {
        up_lx_set_rgb(cr, bg);
        g_lx.cairo_rectangle(cr, x, y, w, h); g_lx.cairo_fill(cr);
    }
    if (is_hover || is_pressed) {
        up_lx_set_rgb(cr, is_pressed ? up_ui_press_border(t) : up_ui_hover_border(t));
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, x + 0.5, y + 0.5, w - 1, h - 1); g_lx.cairo_stroke(cr);
    }
}

static int up_lx_hit_titlebar_zone(UpWindow* win, int x, int y) {
    if (!win || y < 0 || y >= UP_LX_TITLEBAR_H) return 0;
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

static int up_lx_hit_drawer_btn(UpWindow* win, int x, int y) {
    if (!win || !win->settings_open || win->theme_dd_open) return 0;
    int dx = win->win_w - UP_LX_DRAWER_W;
    if (x < dx || y < UP_LX_TITLEBAR_H) return 0;
    int dy = UP_LX_TITLEBAR_H;
    int bw = (UP_LX_DRAWER_W - 38) / 2;
    int ty = dy + 66;
    if (y >= ty && y < ty + 28 && x >= dx + 16 && x < dx + UP_LX_DRAWER_W - 16) return 1;
    int my = ty + 36;
    if (y >= my && y < my + 28) {
        if (x >= dx + 16 && x < dx + 16 + bw) return 2;
        if (x >= dx + 22 + bw && x < dx + 22 + bw * 2) return 3;
    }
    int iy = my + 58;
    int iw = (UP_LX_DRAWER_W - 32 - 18) / 4;
    if (y >= iy && y < iy + 28) {
        for (int i = 0; i < 4; i++) {
            int ix = dx + 16 + i * (iw + 6);
            if (x >= ix && x < ix + iw) return 4 + i;
        }
    }
    int fy = iy + 58;
    if (y >= fy && y < fy + 26) {
        if (x >= dx + 16 && x < dx + 16 + bw) return 9;
        if (x >= dx + 22 + bw && x < dx + 22 + bw * 2) return 10;
    }
    return 0;
}

static void up_lx_render_cairo(void* cr, UpWindow* win, int w, int h) {
    if (!win) return;
    win->win_w = w;
    win->win_h = h;
    int widx = -1;
    for (int i = 0; i < UP_MAX_WINDOWS; i++) if (&g_app.windows[i] == win) { widx = i; break; }
    const UpTheme* t = up_cur_theme();
    uint32_t border = t->is_dark ? 0x26262Bu : 0xE0E0E4u;

    int fs = g_app.font_size > 8 ? g_app.font_size : 13;
    double cell_w_f = up_lx_cell_w_for_fs(cr, fs);
    int cell_w = (int)(cell_w_f + 0.5);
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
    up_win_layout_tabbar(win, w, cw);

    g_lx.cairo_save(cr);
    if (g_lx.cairo_clip) {
        g_lx.cairo_rectangle(cr, win->tab_area_x, 0, win->tab_area_w, UP_LX_TITLEBAR_H);
        g_lx.cairo_clip(cr);
    }
    g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
    g_lx.cairo_set_font_size(cr, 12.0);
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
            up_lx_set_rgb(cr, is_prs ? up_ui_press_bg(t) : t->term_bg);
            g_lx.cairo_rectangle(cr, x, 6, tab_w, UP_LX_TITLEBAR_H - 5);
            g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, is_ren ? up_ui_press_border(t) : (is_prs ? up_ui_press_border(t) : (is_hov ? up_ui_hover_border(t) : border)));
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_move_to(cr, x + 0.5, UP_LX_TITLEBAR_H);
            g_lx.cairo_line_to(cr, x + 0.5, 6.5);
            g_lx.cairo_line_to(cr, x + tab_w - 0.5, 6.5);
            g_lx.cairo_line_to(cr, x + tab_w - 0.5, UP_LX_TITLEBAR_H);
            g_lx.cairo_stroke(cr);
        } else if (is_prs) {
            up_lx_set_rgb(cr, up_ui_press_bg(t));
            g_lx.cairo_rectangle(cr, x, 6, tab_w, UP_LX_TITLEBAR_H - 7); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, up_ui_press_border(t));
            g_lx.cairo_rectangle(cr, x, 6, tab_w, 1); g_lx.cairo_fill(cr);
        } else if (is_hov) {
            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, x, 6, tab_w, UP_LX_TITLEBAR_H - 7); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, up_ui_hover_border(t));
            g_lx.cairo_rectangle(cr, x, 6, tab_w, 1); g_lx.cairo_fill(cr);
        }
        if (g_app.alt_hints_visible && i < 9 && !is_ren) {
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
            up_lx_draw_icon(cr, tab->icon_kind, x + 16, 22, (is_act || is_hov || is_prs || is_ren) ? t->text_primary : t->text_secondary);
        }
        if (is_ren) {
            up_lx_paint_text_input(cr, x + 24, 9, tab_w - 28, UP_LX_TITLEBAR_H - 12, up_lx_cell_w_for_fs(cr, 11), 11, &win->rename_input, "Tab name...", 1);
        } else {
            g_lx.cairo_save(cr);
            if (g_lx.cairo_clip) {
                g_lx.cairo_rectangle(cr, x + 26, 6, tab_w - 50, UP_LX_TITLEBAR_H - 8);
                g_lx.cairo_clip(cr);
            }
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, (is_act || is_hov || is_prs) ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, x + 28, 25);
            g_lx.cairo_show_text(cr, tab->title);
            g_lx.cairo_restore(cr);
            if (is_act || is_hov) {
                int cx = x + tab_w - 14, cy = 22;
                int x_hov = (win->hover_zone == 2000 + i);
                int x_prs = (win->pressed_zone == 2000 + i);
                uint32_t xfg = t->text_secondary;
                if (x_prs) {
                    up_lx_set_rgb(cr, 0xB91C1Cu);
                    g_lx.cairo_rectangle(cr, cx - 8, cy - 8, 16, 16); g_lx.cairo_fill(cr);
                    xfg = 0xFFFFFFu;
                } else if (x_hov) {
                    up_lx_set_rgb(cr, t->bg_active);
                    g_lx.cairo_rectangle(cr, cx - 8, cy - 8, 16, 16); g_lx.cairo_fill(cr);
                    xfg = t->text_primary;
                }
                if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                g_lx.cairo_set_line_width(cr, 1.1);
                up_lx_set_rgb(cr, xfg);
                g_lx.cairo_move_to(cr, cx - 3, cy - 3); g_lx.cairo_line_to(cr, cx + 3, cy + 3); g_lx.cairo_stroke(cr);
                g_lx.cairo_move_to(cr, cx + 3, cy - 3); g_lx.cairo_line_to(cr, cx - 3, cy + 3); g_lx.cairo_stroke(cr);
            }
        }
    }
    g_lx.cairo_restore(cr);

    /* Overflow tab navigation controls (<, >, v N) when many tabs are open */
    if (win->tab_overflow) {
        up_lx_draw_btn_box(cr, win->tab_left_x, 8, win->tab_left_w, 24, t, 0, 0, win->hover_zone == 7, win->pressed_zone == 7);
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        g_lx.cairo_set_line_width(cr, 1.25);
        up_lx_set_rgb(cr, t->text_primary);
        double lcx = win->tab_left_x + win->tab_left_w * 0.5;
        g_lx.cairo_move_to(cr, lcx + 2, 16); g_lx.cairo_line_to(cr, lcx - 2, 20); g_lx.cairo_line_to(cr, lcx + 2, 24); g_lx.cairo_stroke(cr);

        up_lx_draw_btn_box(cr, win->tab_right_x, 8, win->tab_right_w, 24, t, 0, 0, win->hover_zone == 8, win->pressed_zone == 8);
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        double rcx = win->tab_right_x + win->tab_right_w * 0.5;
        g_lx.cairo_move_to(cr, rcx - 2, 16); g_lx.cairo_line_to(cr, rcx + 2, 20); g_lx.cairo_line_to(cr, rcx - 2, 24); g_lx.cairo_stroke(cr);

        up_lx_draw_btn_box(cr, win->tab_list_x, 8, win->tab_list_w, 24, t, 0, win->tab_list_open, win->hover_zone == 9, win->pressed_zone == 9);
        char cntb[16];
        snprintf(cntb, sizeof(cntb), "%d", win->tab_count);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.5);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, win->tab_list_x + 6, 23.5);
        g_lx.cairo_show_text(cr, cntb);
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        up_lx_set_rgb(cr, t->text_secondary);
        double vcx = win->tab_list_x + win->tab_list_w - 9;
        g_lx.cairo_move_to(cr, vcx - 3, 19); g_lx.cairo_line_to(cr, vcx, 22); g_lx.cairo_line_to(cr, vcx + 3, 19); g_lx.cairo_stroke(cr);
    }

    /* [+] and default shell OS icon right beside it with hover & pressed feedback */
    up_lx_draw_btn_box(cr, win->plus_x, 8, win->plus_w, 24, t, 0, 0, win->hover_zone == 1, win->pressed_zone == 1);
    up_lx_set_rgb(cr, t->text_primary);
    g_lx.cairo_set_line_width(cr, 1.3);
    g_lx.cairo_move_to(cr, win->plus_x + 10, 20); g_lx.cairo_line_to(cr, win->plus_x + 18, 20); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, win->plus_x + 14, 16); g_lx.cairo_line_to(cr, win->plus_x + 14, 24); g_lx.cairo_stroke(cr);

    up_lx_draw_btn_box(cr, win->shell_btn_x, 8, win->shell_btn_w, 24, t, 0, win->shell_menu_open, win->hover_zone == 2, win->pressed_zone == 2);
    int def_ic = (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count) ? g_app.shells[g_app.default_shell].icon_kind : 0;
    up_lx_draw_icon(cr, def_ic, win->shell_btn_x + 14, 20, t->text_primary);

    /* Single [...] button at far right before window caption controls */
    up_lx_draw_btn_box(cr, win->more_x, 6, win->more_w, 26, t, 0, win->settings_open, win->hover_zone == 3, win->pressed_zone == 3);
    up_lx_set_rgb(cr, t->text_primary);
    double mx = win->more_x + win->more_w / 2.0;
    g_lx.cairo_rectangle(cr, mx - 6, 18.5, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx - 1, 18.5, 2, 2); g_lx.cairo_fill(cr);
    g_lx.cairo_rectangle(cr, mx + 4, 18.5, 2, 2); g_lx.cairo_fill(cr);

    /* Window caption buttons (_, [], x) with hover & pressed feedback */
    if (win->pressed_zone == 4) { up_lx_set_rgb(cr, up_ui_press_bg(t)); g_lx.cairo_rectangle(cr, win->min_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); }
    else if (win->hover_zone == 4) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, win->min_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); }
    if (win->pressed_zone == 5) { up_lx_set_rgb(cr, up_ui_press_bg(t)); g_lx.cairo_rectangle(cr, win->max_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); }
    else if (win->hover_zone == 5) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, win->max_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); }
    uint32_t cl_fg = t->text_primary;
    if (win->pressed_zone == 6) { up_lx_set_rgb(cr, 0xB91C1Cu); g_lx.cairo_rectangle(cr, win->close_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); cl_fg = 0xFFFFFFu; }
    else if (win->hover_zone == 6) { up_lx_set_rgb(cr, 0xE81123u); g_lx.cairo_rectangle(cr, win->close_x, 0, cw, UP_LX_TITLEBAR_H - 1); g_lx.cairo_fill(cr); cl_fg = 0xFFFFFFu; }

    g_lx.cairo_set_line_width(cr, 1.1);
    up_lx_set_rgb(cr, t->text_primary);
    g_lx.cairo_move_to(cr, win->min_x + 17, 19.5); g_lx.cairo_line_to(cr, win->min_x + 27, 19.5); g_lx.cairo_stroke(cr);
    g_lx.cairo_rectangle(cr, win->max_x + 17.5, 14.5, 9, 9); g_lx.cairo_stroke(cr);
    up_lx_set_rgb(cr, cl_fg);
    g_lx.cairo_move_to(cr, win->close_x + 18, 15); g_lx.cairo_line_to(cr, win->close_x + 26, 23); g_lx.cairo_stroke(cr);
    g_lx.cairo_move_to(cr, win->close_x + 26, 15); g_lx.cairo_line_to(cr, win->close_x + 18, 23); g_lx.cairo_stroke(cr);

    /* Active tab split panes (recursive binary split tree + per-pane font zoom + inactive dimming) */
    UpTab* tab = up_win_active_tab(win);
    int is_multi = (tab && tab->pane_count > 1 && !win->zoomed_pane_active);
    int hdr_h = is_multi ? UP_PANE_HDR_H : 0;
    int win_focused = win->is_focused;
    uint32_t active_pborder = t->is_dark ? 0x5C5C68u : 0x8C8C98u;
    uint32_t inactive_pborder = t->is_dark ? 0x222228u : 0xDCDCE2u;
    if (tab && tab->pane_count > 0) {
        int uw = w - (win->settings_open ? UP_LX_DRAWER_W : 0);
        int uh = h - UP_LX_TITLEBAR_H;
        up_tab_layout_panes(tab, win->zoomed_pane_active, 0, UP_LX_TITLEBAR_H, uw, uh);
        for (int pi = 0; pi < tab->pane_count; pi++) {
            UpPane* p = tab->panes[pi];
            if (!p || p->rect_w <= 0 || p->rect_h <= 0) continue;

            int is_act_p = (pi == tab->active_pane_idx);
            int pane_dimmed = (!win_focused || (is_multi && !is_act_p));
            int fg_pct = (!win_focused) ? 62 : ((is_multi && !is_act_p) ? 52 : 100);
            int pfs = p->font_size >= 10 ? p->font_size : fs;
            double pcw_f = up_lx_cell_w_for_fs(cr, pfs);
            int pcw = (int)(pcw_f + 0.5);
            if (pcw < 6) pcw = 6;
            int pch = pfs + 5;
            p->cell_w = pcw;
            p->cell_h = pch;
            p->cell_w_f = pcw_f;

            up_lx_set_rgb(cr, t->term_bg);
            g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y, p->rect_w, p->rect_h);
            g_lx.cairo_fill(cr);

            /* Minimal 20px split-pane drag grip bar when multiple panes are visible */
            if (is_multi) {
                up_lx_set_rgb(cr, (is_act_p && win_focused) ? t->bg_elevated : t->bg_subtle);
                g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y, p->rect_w, hdr_h);
                g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, border);
                g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y + hdr_h - 1, p->rect_w, 1);
                g_lx.cairo_fill(cr);
                uint32_t hfg = (is_act_p && win_focused) ? t->text_primary : up_blend_rgb(t->text_secondary, t->bg_subtle, 65);
                up_lx_set_rgb(cr, hfg);
                for (int rr = 0; rr < 3; rr++) {
                    g_lx.cairo_rectangle(cr, p->rect_x + 8, p->rect_y + 5 + rr * 3, 2, 2); g_lx.cairo_fill(cr);
                    g_lx.cairo_rectangle(cr, p->rect_x + 12, p->rect_y + 5 + rr * 3, 2, 2); g_lx.cairo_fill(cr);
                }
                up_lx_draw_icon(cr, p->icon_kind, p->rect_x + 24, p->rect_y + 10, hfg);
                g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
                g_lx.cairo_set_font_size(cr, 11.0);
                up_lx_set_rgb(cr, hfg);
                g_lx.cairo_move_to(cr, p->rect_x + 36, p->rect_y + 14);
                g_lx.cairo_show_text(cr, p->title);
                int cx = p->rect_x + p->rect_w - 13, cy = p->rect_y + 10;
                if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                g_lx.cairo_set_line_width(cr, 1.1);
                g_lx.cairo_move_to(cr, cx - 3, cy - 3); g_lx.cairo_line_to(cr, cx + 3, cy + 3); g_lx.cairo_stroke(cr);
                g_lx.cairo_move_to(cr, cx + 3, cy - 3); g_lx.cairo_line_to(cr, cx - 3, cy + 3); g_lx.cairo_stroke(cr);
            }

            pthread_mutex_lock(&p->lock);
            up_scan_pane_inline_images(p);
            int cols = (p->rect_w - 20) / pcw;
            int rows = (p->rect_h - hdr_h - 14) / pch;
            if (cols >= 20 && rows >= 4 && (cols != p->vt.cols || rows != p->vt.rows)) {
                up_vt_resize(&p->vt, cols, rows);
                if (p->sid > 0) upkit_pty_resize(p->sid, cols, rows);
            }

            int pad_x = p->rect_x + 10;
            int pad_y = p->rect_y + hdr_h + 8;
            for (int r = 0; r < p->vt.rows; r++) {
                int y = pad_y + r * pch;
                if (y + pch > p->rect_y + p->rect_h) break;
                UpCell* row_cells = NULL;
                int row_cols = p->vt.cols;
                int eff = r - p->vt.scroll_offset;
                if (eff < 0) {
                    int sb_idx = p->vt.sb_count + eff;
                    int sc = 0;
                    row_cells = up_vt_sb_row(&p->vt, sb_idx, &sc);
                    if (sc < row_cols) row_cols = sc;
                } else if (eff < p->vt.rows) {
                    row_cells = up_vt_row(&p->vt, eff);
                }
                if (!row_cells) continue;
                int c = 0;
                while (c < row_cols) {
                    if (row_cells[c].width == 0) { c++; continue; }
                    uint32_t fg = row_cells[c].fg;
                    uint32_t bg = row_cells[c].bg;
                    uint8_t bold = row_cells[c].bold;
                    uint32_t draw_fg = (fg_pct < 100) ? up_blend_rgb(fg, t->term_bg, fg_pct) : fg;
                    uint32_t draw_bg = (bg != t->term_bg && fg_pct < 100) ? up_blend_rgb(bg, t->term_bg, fg_pct) : bg;

                    /* Non-ASCII, wide 2-column CJK/Hangul, or combining glyph -> render via PangoCairo fallback */
                    if (row_cells[c].width > 1 || row_cells[c].ch >= 128 || row_cells[c].comb_len > 0) {
                        int cw = row_cells[c].width > 0 ? row_cells[c].width : 1;
                        double rx = pad_x + c * pcw_f;
                        if (bg != t->term_bg) {
                            up_lx_set_rgb(cr, draw_bg);
                            g_lx.cairo_rectangle(cr, rx, y, cw * pcw_f + 0.5, pch);
                            g_lx.cairo_fill(cr);
                        }
                        for (int k = 0; k < cw && (c + k) < p->vt.cols; k++) {
                            int cc = c + k;
                            int sm = up_cell_search_match(win->search_open, r, cc);
                            int sel = up_cell_in_selection(p, r, cc);
                            double cx_c = pad_x + cc * pcw_f;
                            if (sm == 2) { up_lx_set_rgb(cr, 0xEAB308u); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                            else if (sm == 1) { up_lx_set_rgb(cr, t->is_dark ? 0x5C4A18u : 0xFEF08Au); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                            else if (sel) { up_lx_set_rgb(cr, t->is_dark ? 0x264F78u : 0xBFDBFEu); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                        }
                        /* Pixel-exact procedural renderer for Block Elements, Box Drawing, Braille, & Geometric blocks */
                        UpCellRect grects[16];
                        int gn = (row_cells[c].comb_len == 0) ? up_decode_cell_glyph(row_cells[c].ch, grects, 16) : 0;
                        if (gn != 0) {
                            uint32_t cell_bg_rgb = (bg != t->term_bg) ? draw_bg : t->term_bg;
                            int bx0 = (int)(rx + 0.5);
                            int bx1 = (int)(rx + cw * pcw_f + 0.5);
                            int bw_i = bx1 - bx0;
                            if (bw_i < 1) bw_i = 1;
                            for (int gi = 0; gi < gn; gi++) {
                                int gx0 = bx0 + (grects[gi].x0 * bw_i) / 1000;
                                int gy0 = y + (grects[gi].y0 * pch) / 1000;
                                int gx1 = bx0 + (grects[gi].x1 * bw_i) / 1000;
                                int gy1 = y + (grects[gi].y1 * pch) / 1000;
                                if (gx1 <= gx0) gx1 = gx0 + 1;
                                if (gy1 <= gy0) gy1 = gy0 + 1;
                                uint32_t col_rgb = (grects[gi].shade_pct < 100)
                                    ? up_blend_rgb(draw_fg, cell_bg_rgb, grects[gi].shade_pct) : draw_fg;
                                up_lx_set_rgb(cr, col_rgb);
                                g_lx.cairo_rectangle(cr, gx0, gy0, gx1 - gx0, gy1 - gy0);
                                g_lx.cairo_fill(cr);
                            }
                            c += cw;
                            continue;
                        }
                        char u8[24];
                        int n = up_cell_to_utf8(&row_cells[c], u8, sizeof(u8));
                        if (n > 0) up_lx_draw_pango_cluster(cr, rx, y, pfs, bold, draw_fg, u8, n);
                        c += cw;
                        continue;
                    }

                    char run[UP_VT_MAX_COLS + 1];
                    int rlen = 0, start_c = c;
                    while (c < row_cols && row_cells[c].width == 1 && row_cells[c].ch < 128 && row_cells[c].comb_len == 0 &&
                           row_cells[c].fg == fg && row_cells[c].bg == bg && row_cells[c].bold == bold) {
                        uint32_t cp = row_cells[c].ch;
                        run[rlen++] = (cp >= 32 && cp < 127) ? (char)cp : ' ';
                        c++;
                    }
                    run[rlen] = '\0';
                    int rx = pad_x + (int)(start_c * pcw_f + 0.5);
                    if (bg != t->term_bg) {
                        up_lx_set_rgb(cr, draw_bg);
                        g_lx.cairo_rectangle(cr, rx, y, (int)(rlen * pcw_f + 0.5), pch);
                        g_lx.cairo_fill(cr);
                    }
                    /* Selection & Search highlights per cell */
                    for (int k = 0; k < rlen; k++) {
                        int cc = start_c + k;
                        int sm = up_cell_search_match(win->search_open, r, cc);
                        int sel = up_cell_in_selection(p, r, cc);
                        int cx_c = pad_x + (int)(cc * pcw_f + 0.5);
                        if (sm == 2) { up_lx_set_rgb(cr, 0xEAB308u); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                        else if (sm == 1) { up_lx_set_rgb(cr, t->is_dark ? 0x5C4A18u : 0xFEF08Au); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                        else if (sel) { up_lx_set_rgb(cr, t->is_dark ? 0x264F78u : 0xBFDBFEu); g_lx.cairo_rectangle(cr, cx_c, y, pcw_f + 0.5, pch); g_lx.cairo_fill(cr); }
                    }
                    int has_ink = 0;
                    for (int k = 0; k < rlen; k++) if (run[k] != ' ') { has_ink = 1; break; }
                    if (has_ink) {
                        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, bold ? 1 : 0);
                        g_lx.cairo_set_font_size(cr, (double)pfs);
                        up_lx_set_rgb(cr, draw_fg);
                        g_lx.cairo_move_to(cr, rx, y + pfs);
                        g_lx.cairo_show_text(cr, run);
                    }
                }
                /* Ctrl+hover URL / path underline */
                if (r == p->hover_link_row && p->hover_link_c1 >= p->hover_link_c0) {
                    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                    up_lx_set_rgb(cr, 0x60A5FAu);
                    g_lx.cairo_set_line_width(cr, 1.0);
                    g_lx.cairo_move_to(cr, pad_x + p->hover_link_c0 * pcw_f, y + pch - 2);
                    g_lx.cairo_line_to(cr, pad_x + (p->hover_link_c1 + 1) * pcw_f, y + pch - 2);
                    g_lx.cairo_stroke(cr);
                }
            }
            /* Inline @ command text + ghost Auto-Suggestion directly at cursor (no modal panel!) */
            int ime_in_pane = (win_focused && is_act_p && !win->search_open && !win->fzf_open &&
                               !win->clip_open && !g_app.agent_consent_open && !g_app.agent_config_open &&
                               g_app.ime_active && g_app.ime_preedit_len > 0);
            if (win_focused && is_act_p && p->inline_at_active) {
                double gx = pad_x + p->vt.cur_col * pcw_f;
                int gy = pad_y + p->vt.cur_row * pch;
                if (p->inline_at_len > 0) {
                    int drawn = up_lx_draw_text_clusters(cr, gx, gy, pcw_f, pfs, 1, t->is_dark ? 0x60A5FAu : 0x2563EBu, p->inline_at_buf, p->inline_at_len);
                    gx += drawn * pcw_f;
                }
                if (ime_in_pane) {
                    int pw = up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len);
                    if (pw < 1) pw = 1;
                    up_lx_set_rgb(cr, t->is_dark ? 0x2563EBu : 0xBFDBFEu);
                    g_lx.cairo_rectangle(cr, gx, gy, pw * pcw_f, pch); g_lx.cairo_fill(cr);
                    up_lx_draw_text_clusters(cr, gx, gy, pcw_f, pfs, 0, t->is_dark ? 0xFFFFFFu : 0x111113u, g_app.ime_preedit, g_app.ime_preedit_len);
                    up_lx_set_rgb(cr, t->is_dark ? 0x93C5FDu : 0x2563EBu);
                    g_lx.cairo_rectangle(cr, gx, gy + pch - 2, pw * pcw_f, 2); g_lx.cairo_fill(cr);
                    gx += pw * pcw_f;
                }
                if (up_cursor_is_visible()) {
                    up_lx_set_rgb(cr, 0x60A5FAu);
                    g_lx.cairo_rectangle(cr, gx, gy + 1, 2, pch - 2);
                    g_lx.cairo_fill(cr);
                }
                char gbuf[128] = {0};
                const char* ghost = up_at_inline_ghost(p, gbuf, sizeof(gbuf));
                if (ghost && ghost[0]) {
                    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
                    g_lx.cairo_set_font_size(cr, (double)pfs);
                    up_lx_set_rgb(cr, t->is_dark ? 0x6A6A74u : 0xA1A1AAu);
                    g_lx.cairo_move_to(cr, gx + 2, gy + pfs);
                    g_lx.cairo_show_text(cr, ghost);
                }
            } else if (win_focused && is_act_p && !win->search_open && !win->fzf_open && !win->clip_open) {
                const char* ghost = up_pane_autosuggest(p);
                if (ghost && ghost[0]) {
                    g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
                    g_lx.cairo_set_font_size(cr, (double)pfs);
                    up_lx_set_rgb(cr, t->is_dark ? 0x6A6A74u : 0xA1A1AAu);
                    g_lx.cairo_move_to(cr, pad_x + (int)(p->vt.cur_col * pcw_f + 0.5), pad_y + p->vt.cur_row * pch + pfs);
                    g_lx.cairo_show_text(cr, ghost);
                }
            }
            /* Native inline IME preedit right inside the shell (selected-style highlight + bottom underline) */
            if (ime_in_pane && !p->inline_at_active) {
                double ix = pad_x + p->vt.cur_col * pcw_f;
                int iy = pad_y + p->vt.cur_row * pch;
                int pw = up_utf8_display_width(g_app.ime_preedit, g_app.ime_preedit_len);
                if (pw < 1) pw = 1;
                up_lx_set_rgb(cr, t->is_dark ? 0x2563EBu : 0xBFDBFEu);
                g_lx.cairo_rectangle(cr, ix, iy, pw * pcw_f, pch); g_lx.cairo_fill(cr);
                up_lx_draw_text_clusters(cr, ix, iy, pcw_f, pfs, 0, t->is_dark ? 0xFFFFFFu : 0x111113u, g_app.ime_preedit, g_app.ime_preedit_len);
                up_lx_set_rgb(cr, t->is_dark ? 0x93C5FDu : 0x2563EBu);
                g_lx.cairo_rectangle(cr, ix, iy + pch - 2, pw * pcw_f, 2); g_lx.cairo_fill(cr);
            } else if (win_focused && is_act_p && p->vt.show_cursor && !p->inline_at_active &&
                       !win->search_open && !win->fzf_open && up_cursor_is_visible()) {
                /* Crisp blinking vertical bar cursor */
                up_lx_set_rgb(cr, t->term_fg);
                g_lx.cairo_rectangle(cr, pad_x + (int)(p->vt.cur_col * pcw_f + 0.5), pad_y + p->vt.cur_row * pch + 1, 2, pch - 2);
                g_lx.cairo_fill(cr);
            }
            /* Cursor-anchored WYSIWYG rounded-box cropped inline multi-images */
            for (int mi = 0; mi < p->img_count; mi++) {
                UpInlineImage* im = &p->imgs[mi];
                if (!im->active || !im->bgra || !g_lx.cairo_image_surface_create_for_data) continue;
                int ix = pad_x + im->anchor_col * pcw;
                int iy = pad_y + im->anchor_row * pch - 4;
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

            /* Subtle dimming veil over inactive split panes and unfocused windows */
            if (pane_dimmed) {
                double va = (!win_focused) ? 0.16 : 0.25;
                if (t->is_dark) g_lx.cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, va);
                else g_lx.cairo_set_source_rgba(cr, 0.96, 0.96, 0.97, va);
                g_lx.cairo_rectangle(cr, p->rect_x, p->rect_y + hdr_h, p->rect_w, p->rect_h - hdr_h);
                g_lx.cairo_fill(cr);
            }

            if (is_multi) {
                up_lx_set_rgb(cr, (is_act_p && win_focused) ? active_pborder : inactive_pborder);
                g_lx.cairo_set_line_width(cr, 1.0);
                g_lx.cairo_rectangle(cr, p->rect_x + 0.5, p->rect_y + 0.5, p->rect_w - 1, p->rect_h - 1);
                g_lx.cairo_stroke(cr);
            }
        }
    }

    /* Flat Settings Drawer */
    if (win->settings_open) {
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
        char tlbl[48];
        snprintf(tlbl, sizeof(tlbl), "Color Theme (%d)", g_app.theme_count);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, tlbl);
        y += 10;

        /* Theme Dropdown trigger button with live color swatch + chevron + hover/pressed feedback */
        up_lx_draw_btn_box(cr, dx + 16, y, UP_LX_DRAWER_W - 32, 28, t, 1, win->theme_dd_open, win->hover_drawer_btn == 1, win->pressed_drawer_btn == 1);
        if (!win->theme_dd_open && win->hover_drawer_btn != 1 && win->pressed_drawer_btn != 1) {
            up_lx_set_rgb(cr, border);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, dx + 16.5, y + 0.5, UP_LX_DRAWER_W - 33, 27);
            g_lx.cairo_stroke(cr);
        }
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
        up_lx_draw_btn_box(cr, dx + 16, y, bw, 28, t, 1, 0, win->hover_drawer_btn == 2, win->pressed_drawer_btn == 2);
        up_lx_draw_btn_box(cr, dx + 22 + bw, y, bw, 28, t, 1, 0, win->hover_drawer_btn == 3, win->pressed_drawer_btn == 3);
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
            int sel = (i == g_app.app_icon_preset);
            int hov = (win->hover_drawer_btn == 4 + i);
            int prs = (win->pressed_drawer_btn == 4 + i);
            up_lx_draw_btn_box(cr, ix, y, iw, 28, t, 1, sel, hov, prs);
            up_lx_set_rgb(cr, (sel || hov || prs) ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, ix + 16, y + 18); g_lx.cairo_show_text(cr, ilbls[i]);
        }
        y += 48;

        UpPane* fsp = up_win_active_pane(win);
        int cur_fs = (fsp && fsp->font_size >= 10) ? fsp->font_size : fs;
        char flbl[64];
        snprintf(flbl, sizeof(flbl), "Font Size: %d px", cur_fs);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, dx + 16, y); g_lx.cairo_show_text(cr, flbl);
        y += 10;
        up_lx_draw_btn_box(cr, dx + 16, y, bw, 26, t, 1, 0, win->hover_drawer_btn == 9, win->pressed_drawer_btn == 9);
        up_lx_draw_btn_box(cr, dx + 22 + bw, y, bw, 26, t, 1, 0, win->hover_drawer_btn == 10, win->pressed_drawer_btn == 10);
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
            "Find / History  Ctrl+F/+Shift",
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
        if (win->theme_dd_open && g_app.theme_count > 0) {
            int ddx = dx + 16, ddy = dy + 96, ddw = UP_LX_DRAWER_W - 32;
            int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
            int ddh = vis * 28 + 8;
            up_lx_set_rgb(cr, t->bg_subtle);
            g_lx.cairo_rectangle(cr, ddx, ddy, ddw, ddh); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, ddx + 0.5, ddy + 0.5, ddw - 1, ddh - 1); g_lx.cairo_stroke(cr);
            for (int i = 0; i < vis; i++) {
                int tidx = win->theme_dd_scroll + i;
                if (tidx >= g_app.theme_count) break;
                const UpTheme* ti = &g_app.themes[tidx];
                int iy = ddy + 4 + i * 28;
                int is_act = (tidx == g_app.active_theme);
                int is_hov = (tidx == win->theme_dd_hover);
                if (is_hov) { up_lx_set_rgb(cr, t->bg_active); g_lx.cairo_rectangle(cr, ddx + 4, iy, ddw - 14, 25); g_lx.cairo_fill(cr); }
                else if (is_act) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, ddx + 4, iy, ddw - 14, 25); g_lx.cairo_fill(cr); }
                up_lx_set_rgb(cr, ti->term_bg); g_lx.cairo_rectangle(cr, ddx + 10, iy + 7, 10, 10); g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, ti->term_fg); g_lx.cairo_rectangle(cr, ddx + 15, iy + 7, 5, 10); g_lx.cairo_fill(cr);
                g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
                g_lx.cairo_set_font_size(cr, 11.5);
                up_lx_set_rgb(cr, (is_act || is_hov) ? t->text_primary : t->text_secondary);
                g_lx.cairo_move_to(cr, ddx + 28, iy + 17); g_lx.cairo_show_text(cr, ti->name);
                if (is_act) {
                    int cx = ddx + ddw - 20, cy = iy + 12;
                    if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
                    g_lx.cairo_set_line_width(cr, 1.3);
                    g_lx.cairo_move_to(cr, cx - 3, cy); g_lx.cairo_line_to(cr, cx - 1, cy + 3); g_lx.cairo_line_to(cr, cx + 4, cy - 3);
                    g_lx.cairo_stroke(cr);
                }
            }
            if (g_app.theme_count > vis) {
                int track_h = ddh - 8;
                int thumb_h = (track_h * vis) / g_app.theme_count;
                if (thumb_h < 18) thumb_h = 18;
                int max_sc = g_app.theme_count - vis;
                int thumb_y = ddy + 4 + (max_sc > 0 ? ((track_h - thumb_h) * win->theme_dd_scroll) / max_sc : 0);
                up_lx_set_rgb(cr, t->bg_elevated);
                g_lx.cairo_rectangle(cr, ddx + ddw - 7, ddy + 4, 4, track_h); g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, t->text_secondary);
                g_lx.cairo_rectangle(cr, ddx + ddw - 7, thumb_y, 4, thumb_h); g_lx.cairo_fill(cr);
            }
        }
    }

    /* Custom Styled Shell Context Menu popover */
    if (win->shell_menu_open && g_app.shell_count > 0) {
        int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
        int mx0 = win->shell_menu_x > 8 ? win->shell_menu_x : win->shell_btn_x;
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

    /* Custom Tab Right-Click Context Menu */
    if (win->tab_menu_open && win->tab_menu_idx >= 0 && win->tab_menu_idx < win->tab_count) {
        int mw = 216, mh = 6 * 30 + 10;
        int mx0 = win->tab_menu_x;
        if (mx0 + mw > w - 8) mx0 = w - mw - 8;
        if (mx0 < 8) mx0 = 8;
        int my0 = UP_LX_TITLEBAR_H + 3;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);

        const char* labels[6] = {
            "Rename Tab",
            "Duplicate Tab",
            "Close Tab",
            "Close Other Tabs",
            "Close Tabs to the Right",
            "Close Tabs to the Left"
        };
        const char* hints[6] = { "F2", "", "Ctrl+W", "", "", "" };
        int en[6] = {
            1,
            win->tab_count < UP_MAX_TABS,
            1,
            win->tab_count > 1,
            win->tab_menu_idx < win->tab_count - 1,
            win->tab_menu_idx > 0
        };
        uint32_t mdis = up_blend_rgb(t->text_secondary, t->bg_subtle, 45);
        for (int i = 0; i < 6; i++) {
            int iy = my0 + 5 + i * 30;
            if (en[i] && win->tab_menu_hover == i) {
                up_lx_set_rgb(cr, t->bg_active);
                g_lx.cairo_rectangle(cr, mx0 + 5, iy, mw - 10, 26); g_lx.cairo_fill(cr);
            }
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, !en[i] ? mdis : (win->tab_menu_hover == i ? t->text_primary : t->text_secondary));
            g_lx.cairo_move_to(cr, mx0 + 14, iy + 17);
            g_lx.cairo_show_text(cr, labels[i]);
            if (hints[i][0]) {
                g_lx.cairo_set_font_size(cr, 10.5);
                up_lx_set_rgb(cr, t->text_secondary);
                g_lx.cairo_move_to(cr, mx0 + mw - 46, iy + 17);
                g_lx.cairo_show_text(cr, hints[i]);
            }
        }
    }

    /* Overflow Tab Switcher Popup (200+ tabs fast navigation) */
    if (win->tab_list_open && win->tab_count > 0) {
        int mw = 280, vis = 10, rh = 28;
        int mh = 38 + vis * rh + 8;
        int mx0 = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (w - mw - 16);
        if (mx0 < 8) mx0 = 8;
        if (mx0 + mw > w - 8) mx0 = w - mw - 8;
        int my0 = UP_LX_TITLEBAR_H + 3;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);

        up_lx_paint_text_input(cr, mx0 + 4, my0 + 2, mw - 8, 32, cell_w_f, fs > 12 ? 12 : fs, &win->tab_list_filter, "Filter tabs...", 1);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, mx0, my0 + 36, mw, 1); g_lx.cairo_fill(cr);

        int matches[UP_MAX_TABS], mc = 0;
        for (int i = 0; i < win->tab_count && mc < UP_MAX_TABS; i++) {
            if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) matches[mc++] = i;
        }
        int max_sc = mc > vis ? (mc - vis) : 0;
        if (win->tab_list_scroll > max_sc) win->tab_list_scroll = max_sc;
        if (win->tab_list_scroll < 0) win->tab_list_scroll = 0;

        for (int r = 0; r < vis && (win->tab_list_scroll + r) < mc; r++) {
            int ti = matches[win->tab_list_scroll + r];
            int iy = my0 + 40 + r * rh;
            int is_act = (ti == win->active_tab);
            int is_hov = (r == win->tab_list_hover);
            if (is_hov) { up_lx_set_rgb(cr, t->bg_active); g_lx.cairo_rectangle(cr, mx0 + 5, iy, mw - 16, rh - 2); g_lx.cairo_fill(cr); }
            else if (is_act) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, mx0 + 5, iy, mw - 16, rh - 2); g_lx.cairo_fill(cr); }
            up_lx_draw_icon(cr, win->tabs[ti].icon_kind, mx0 + 18, iy + 13, (is_act || is_hov) ? t->text_primary : t->text_secondary);
            char line[160];
            snprintf(line, sizeof(line), "%d. %s", ti + 1, win->tabs[ti].title);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 11.5);
            up_lx_set_rgb(cr, (is_act || is_hov) ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 32, iy + 17);
            g_lx.cairo_show_text(cr, line);
        }
        if (mc > vis) {
            int track_h = vis * rh;
            int thumb_h = (track_h * vis) / mc;
            if (thumb_h < 18) thumb_h = 18;
            int thumb_y = my0 + 40 + (max_sc > 0 ? ((track_h - thumb_h) * win->tab_list_scroll) / max_sc : 0);
            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, mx0 + mw - 7, my0 + 40, 4, track_h); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_rectangle(cr, mx0 + mw - 7, thumb_y, 4, thumb_h); g_lx.cairo_fill(cr);
        }
    }

    /* Terminal Search Bar (Ctrl+F) - single flat bar, borderless direct input, symmetric controls */
    if (win->search_open) {
        int bx, by, bw, bh, ix, iy, iw, ih;
        up_lx_search_bar_rect(win, w, &bx, &by, &bw, &bh, &ix, &iy, &iw, &ih);
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, bx, by, bw, bh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, bx + 0.5, by + 0.5, bw - 1, bh - 1); g_lx.cairo_stroke(cr);

        up_lx_paint_text_input(cr, ix, iy, iw, ih, cell_w_f, fs > 12 ? 12 : fs, &g_app.search_input, "Find...", 1);

        char cnt[32];
        snprintf(cnt, sizeof(cnt), "%d/%d", g_app.search_hit_count > 0 ? g_app.search_active_idx + 1 : 0, g_app.search_hit_count);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, bx + bw - 114, by + bh / 2.0 + 4.0);
        g_lx.cairo_show_text(cr, cnt);

        int btn_y = by + (bh - 24) / 2;
        int px = bx + bw - 80, nx = bx + bw - 54, xx = bx + bw - 28;
        up_lx_draw_btn_box(cr, px, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 1, win->pressed_search_btn == 1);
        up_lx_draw_btn_box(cr, nx, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 2, win->pressed_search_btn == 2);
        up_lx_draw_btn_box(cr, xx, btn_y, 24, 24, t, 0, 0, win->hover_search_btn == 3, win->pressed_search_btn == 3);
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        g_lx.cairo_set_line_width(cr, 1.25);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, px + 8.0, btn_y + 14.0); g_lx.cairo_line_to(cr, px + 12.0, btn_y + 10.0); g_lx.cairo_line_to(cr, px + 16.0, btn_y + 14.0); g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, nx + 8.0, btn_y + 10.0); g_lx.cairo_line_to(cr, nx + 12.0, btn_y + 14.0); g_lx.cairo_line_to(cr, nx + 16.0, btn_y + 10.0); g_lx.cairo_stroke(cr);
        up_lx_draw_x_sym(cr, xx + 12.0, btn_y + 12.0, 3.8, (win->hover_search_btn == 3 || win->pressed_search_btn == 3) ? t->text_primary : t->text_secondary);
    }

    /* Clipboard History Picker (Alt+Shift+V, newest on top) */
    if (win->clip_open) {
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
            if (i == win->clip_sel) {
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
            up_lx_set_rgb(cr, i == win->clip_sel ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 14, iy + 20); g_lx.cairo_show_text(cr, row);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + mw - 68, iy + 20); g_lx.cairo_show_text(cr, e->time_label);
        }
    }

    /* Full-width bottom-docked command history search (Ctrl+Shift+F) - minimal, borderless input bar, zero blue accent bars */
    if (win->fzf_open) {
        int px, py, pw, ph, ix, iy, iw, ih, list_y, row_h, max_rows;
        up_fzf_panel_rect(w, h, win->settings_open, UP_LX_DRAWER_W, UP_LX_TITLEBAR_H,
                          &px, &py, &pw, &ph, &ix, &iy, &iw, &ih, &list_y, &row_h, &max_rows);
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, px, py, pw, ph); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, px, py, pw, 1); g_lx.cairo_fill(cr);

        /* Top 44px strip IS the full-width input bar directly */
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 13.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, px + 14, py + 27);
        g_lx.cairo_show_text(cr, ">");

        up_lx_paint_text_input(cr, ix, iy, iw, ih, cell_w_f, fs > 13 ? 13 : fs, &g_app.fzf_input, "Search commands...", 1);

        char cnt[32];
        snprintf(cnt, sizeof(cnt), "%d/%d", g_app.fzf_match_count, g_app.cmd_hist_count);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, px + pw - 78, py + 26); g_lx.cairo_show_text(cr, cnt);

        int xx = px + pw - 36, xy = py + 10;
        up_lx_draw_btn_box(cr, xx, xy, 24, 24, t, 0, 0, win->hover_fzf_row == -2, win->pressed_fzf_row == -2);
        up_lx_draw_x_sym(cr, xx + 12.0, xy + 12.0, 3.8, (win->hover_fzf_row == -2 || win->pressed_fzf_row == -2) ? t->text_primary : t->text_secondary);

        up_lx_set_rgb(cr, border);
        g_lx.cairo_rectangle(cr, px, py + 44, pw, 1); g_lx.cairo_fill(cr);

        int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 12.0);
        for (int i = 0; i < show_n; i++) {
            int ry = list_y + i * row_h;
            int is_sel = (i == g_app.fzf_sel);
            int is_hov = (i == win->hover_fzf_row);
            int is_prs = (i == win->pressed_fzf_row);
            if (is_prs) { up_lx_set_rgb(cr, up_ui_press_bg(t)); g_lx.cairo_rectangle(cr, px + 12, ry, pw - 24, row_h - 2); g_lx.cairo_fill(cr); }
            else if (is_sel) { up_lx_set_rgb(cr, t->bg_active); g_lx.cairo_rectangle(cr, px + 12, ry, pw - 24, row_h - 2); g_lx.cairo_fill(cr); }
            else if (is_hov) { up_lx_set_rgb(cr, t->bg_elevated); g_lx.cairo_rectangle(cr, px + 12, ry, pw - 24, row_h - 2); g_lx.cairo_fill(cr); }
            up_lx_set_rgb(cr, (is_sel || is_hov || is_prs) ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, px + 24, ry + 19);
            g_lx.cairo_show_text(cr, g_app.cmd_history[g_app.fzf_indices[i]]);
        }
    }

    /* Cursor-Anchored Inline @ IntelliSense Completion Popup (no modal panel!) */
    UpPane* atp = up_win_active_pane(win);
    if (atp && atp->inline_at_active) {
        UpAtCompletion items[8];
        int n = up_at_build_completions(atp->inline_at_buf, items, 8);
        if (n > 0) {
            int mw = 430; if (mw > w - 24) mw = w - 24;
            int mh = n * 28 + 8;
            int pcw = (atp->cell_w > 0) ? atp->cell_w : cell_w;
            int pch = (atp->cell_h > 0) ? atp->cell_h : cell_h;
            int bx = atp->rect_x + 10 + atp->vt.cur_col * pcw;
            int by = atp->rect_y + hdr_h + 8 + (atp->vt.cur_row + 1) * pch + 4;
            if (bx + mw > w - 12) bx = w - mw - 12;
            if (bx < 10) bx = 10;
            if (by + mh > h - 10) by = atp->rect_y + hdr_h + 8 + atp->vt.cur_row * pch - mh - 4;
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

    /* Non-Destructive Floating Streaming Agent / @ Command HUD (NEVER mutates p->vt lines!) */
    if (g_app.agent_hud_open) {
        int hw = 540; if (hw > w - 28) hw = w - 28;
        int hh = 172;
        int hx = w - hw - (win->settings_open ? UP_LX_DRAWER_W + 14 : 16);
        int hy = h - hh - 16;
        if (hx < 12) hx = 12;
        if (hy < UP_LX_TITLEBAR_H + 12) hy = UP_LX_TITLEBAR_H + 12;
        uint32_t hb = g_app.agent_streaming ? 0x3B82F6u : border;
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, hx, hy, hw, hh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, hx, hy, hw, 28); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, hb);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, hx + 0.5, hy + 0.5, hw - 1, hh - 1); g_lx.cairo_stroke(cr);
        g_lx.cairo_rectangle(cr, hx, hy + 28, hw, 1); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, g_app.agent_streaming ? 0x60A5FAu : 0x22C55Eu);
        g_lx.cairo_rectangle(cr, hx + 10, hy + 10, 7, 7); g_lx.cairo_fill(cr);

        char tcopy[128], bcopy[4096];
        up_agent_lock_ensure();
        pthread_mutex_lock(&g_app.agent_lock);
        snprintf(tcopy, sizeof(tcopy), "%s", g_app.agent_hud_title);
        snprintf(bcopy, sizeof(bcopy), "%s%s", g_app.agent_hud_text, g_app.agent_streaming ? " |" : "");
        pthread_mutex_unlock(&g_app.agent_lock);

        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, hx + 24, hy + 18); g_lx.cairo_show_text(cr, tcopy);

        up_lx_draw_btn_box(cr, hx + hw - 82, hy + 4, 52, 20, t, 0, 0, win->hover_hud_btn == 1, win->pressed_hud_btn == 1);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.5);
        up_lx_set_rgb(cr, (win->hover_hud_btn == 1 || win->pressed_hud_btn == 1) ? t->text_primary : t->text_secondary);
        g_lx.cairo_move_to(cr, hx + hw - 72, hy + 17); g_lx.cairo_show_text(cr, "Config");
        up_lx_draw_btn_box(cr, hx + hw - 24, hy + 4, 20, 20, t, 0, 0, win->hover_hud_btn == 2, win->pressed_hud_btn == 2);
        int cx = hx + hw - 14, cy = hy + 14;
        if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
        g_lx.cairo_set_line_width(cr, 1.1);
        up_lx_set_rgb(cr, (win->hover_hud_btn == 2 || win->pressed_hud_btn == 2) ? t->text_primary : t->text_secondary);
        g_lx.cairo_move_to(cr, cx - 3, cy - 3); g_lx.cairo_line_to(cr, cx + 3, cy + 3); g_lx.cairo_stroke(cr);
        g_lx.cairo_move_to(cr, cx + 3, cy - 3); g_lx.cairo_line_to(cr, cx - 3, cy + 3); g_lx.cairo_stroke(cr);

        /* Clean multi-line wrapped monospace body */
        g_lx.cairo_select_font_face(cr, "DejaVu Sans Mono", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_primary);
        int max_chars = (hw - 24) / 7;
        if (max_chars < 20) max_chars = 20;
        const char* sp = bcopy;
        int ly = hy + 46;
        while (*sp && ly < hy + hh - 8) {
            char line[160];
            int k = 0;
            while (*sp && *sp != '\n' && k < max_chars && k < 150) {
                if (*sp != '\r') line[k++] = *sp;
                sp++;
            }
            if (*sp == '\n') sp++;
            line[k] = '\0';
            g_lx.cairo_move_to(cr, hx + 12, ly);
            g_lx.cairo_show_text(cr, line);
            ly += 16;
        }
    }

    /* Interactive Local LLM Agent Activation & Consent Screen (Model Picker + Terms + Guardrail Notice) */
    if (g_app.agent_consent_open) {
        int mw = 620, mh = 474;
        if (mw > w - 32) mw = w - 32;
        if (mh > h - UP_LX_TITLEBAR_H - 24) mh = h - UP_LX_TITLEBAR_H - 24;
        int mx0 = (w - mw) / 2, my0 = UP_LX_TITLEBAR_H + (h - UP_LX_TITLEBAR_H - mh) / 2;
        g_lx.cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
        g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, h - UP_LX_TITLEBAR_H); g_lx.cairo_fill(cr);

        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);

        int y = my0 + 28;
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
        g_lx.cairo_set_font_size(cr, 14.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, mx0 + 20, y); g_lx.cairo_show_text(cr, "Activate Local LLM Agent");
        y += 18;
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + 20, y); g_lx.cairo_show_text(cr, "Choose a lightweight open-weight local model and accept the terms before enabling.");
        y += 16;

        for (int i = 0; i < UP_AGENT_MODEL_COUNT; i++) {
            int is_sel = (i == g_app.agent_model_sel);
            up_lx_set_rgb(cr, is_sel ? t->bg_active : t->bg_elevated);
            g_lx.cairo_rectangle(cr, mx0 + 20, y, mw - 40, 32); g_lx.cairo_fill(cr);
            if (is_sel) {
                up_lx_set_rgb(cr, 0x3B82F6u);
                g_lx.cairo_set_line_width(cr, 1.0);
                g_lx.cairo_rectangle(cr, mx0 + 20.5, y + 0.5, mw - 41, 31); g_lx.cairo_stroke(cr);
            }
            up_lx_set_rgb(cr, is_sel ? 0x60A5FAu : border);
            g_lx.cairo_rectangle(cr, mx0 + 30, y + 12, 8, 8); g_lx.cairo_fill(cr);
            char mline[96];
            snprintf(mline, sizeof(mline), "%s  (%s)", g_agent_models[i].name, g_agent_models[i].size);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, is_sel ? 1 : 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, is_sel ? t->text_primary : t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 46, y + 20); g_lx.cairo_show_text(cr, mline);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 10.5);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_move_to(cr, mx0 + 242, y + 20); g_lx.cairo_show_text(cr, g_agent_models[i].note);
            y += 36;
        }
        y += 8;

        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, mx0 + 20, y, mw - 40, 134); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 20.5, y + 0.5, mw - 41, 133); g_lx.cairo_stroke(cr);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, mx0 + 30, y + 18); g_lx.cairo_show_text(cr, "Terms of Use & Guardrail Notice");
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 10.5);
        up_lx_set_rgb(cr, t->text_secondary);
        const char* tlines[6] = {
            "1. Model Accuracy & Liability: Local LLMs can make mistakes and propose unintended commands.",
            "   upterm and model authors are not liable for executed actions; you remain responsible.",
            "2. Local-Only Data: Terminal output and 5s in-memory session context are processed strictly",
            "   by the local model on this device and cleared when the terminal closes.",
            "3. Network & Guardrails: Commands (curl, wget, ssh, git) can access external networks.",
            "   Configure explicit allow/block rules in @agent config before automating tasks."
        };
        for (int i = 0; i < 6; i++) {
            g_lx.cairo_move_to(cr, mx0 + 30, y + 38 + i * 16);
            g_lx.cairo_show_text(cr, tlines[i]);
        }
        y += 146;

        int cbx = mx0 + 20, cby = y;
        up_lx_set_rgb(cr, g_app.agent_terms_accepted ? 0x3B82F6u : t->bg_elevated);
        g_lx.cairo_rectangle(cr, cbx, cby + 2, 16, 16); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, g_app.agent_terms_accepted ? 0x60A5FAu : t->text_secondary);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, cbx + 0.5, cby + 2.5, 15, 15); g_lx.cairo_stroke(cr);
        if (g_app.agent_terms_accepted) {
            if (g_lx.cairo_new_path) g_lx.cairo_new_path(cr);
            up_lx_set_rgb(cr, 0xFFFFFFu);
            g_lx.cairo_set_line_width(cr, 1.8);
            g_lx.cairo_move_to(cr, cbx + 3, cby + 10); g_lx.cairo_line_to(cr, cbx + 7, cby + 14); g_lx.cairo_line_to(cr, cbx + 13, cby + 6);
            g_lx.cairo_stroke(cr);
        }
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, cbx + 24, cby + 14);
        g_lx.cairo_show_text(cr, "[Space] I have read the terms and accept responsibility for local agent actions.");
        y += 30;

        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, mx0 + mw - 270, y, 100, 30); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + mw - 254, y + 19); g_lx.cairo_show_text(cr, "Cancel (Esc)");

        up_lx_set_rgb(cr, g_app.agent_terms_accepted ? 0x2563EBu : t->bg_elevated);
        g_lx.cairo_rectangle(cr, mx0 + mw - 160, y, 140, 30); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, g_app.agent_terms_accepted ? 0xFFFFFFu : t->text_secondary);
        g_lx.cairo_move_to(cr, mx0 + mw - 134, y + 19); g_lx.cairo_show_text(cr, "Activate (Enter)");
    }

    /* Agent Guardrail Config Modal (@agent config) */
    if (g_app.agent_config_open) {
        int mw = 540, mh = 276;
        if (mw > w - 32) mw = w - 32;
        int mx0 = (w - mw) / 2, my0 = UP_LX_TITLEBAR_H + (h - UP_LX_TITLEBAR_H - mh) / 2;
        g_lx.cairo_set_source_rgba(cr, 0, 0, 0, 0.48);
        g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, h - UP_LX_TITLEBAR_H); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->bg_subtle);
        g_lx.cairo_rectangle(cr, mx0, my0, mw, mh); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, mx0 + 0.5, my0 + 0.5, mw - 1, mh - 1); g_lx.cairo_stroke(cr);

        int y = my0 + 28;
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
        g_lx.cairo_set_font_size(cr, 13.0);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, mx0 + 20, y); g_lx.cairo_show_text(cr, "Agent Guardrail Config (@agent config)");
        y += 16;
        const char* labels[4] = {
            "Block destructive force / recursive commands (rm -rf, git push -f)",
            "Block destructive database drop / truncate statements",
            "Block external network access (curl, wget, ssh, scp, nc, iwr)",
            "Allow direct terminal execution & cd (uncheck for dry-run only)"
        };
        int vals[4] = { g_app.guard_block_force, g_app.guard_block_drop, g_app.guard_block_network, g_app.guard_allow_exec };
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.0);
        for (int i = 0; i < 4; i++) {
            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, mx0 + 20, y, mw - 40, 34); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, vals[i] ? 0x3B82F6u : t->bg_subtle);
            g_lx.cairo_rectangle(cr, mx0 + 30, y + 9, 16, 16); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, mx0 + 54, y + 21); g_lx.cairo_show_text(cr, labels[i]);
            y += 40;
        }
        y += 8;
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, mx0 + mw - 120, y, 100, 28); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, mx0 + mw - 98, y + 18); g_lx.cairo_show_text(cr, "Done (Esc)");
    }

    /* Hover Miniature Image Preview Floating Directly Above Cursor (Mixed Text + Image Link) */
    if (win->hover_img_active && !win->lightbox_open && win->hover_img_path[0]) {
        const UpInlineImage* im = up_load_local_image_cached(win->hover_img_path);
        if (im && im->active && im->bgra && im->width > 0 && im->height > 0) {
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
            if (py < UP_LX_TITLEBAR_H + 6) py = win->hover_img_y + 18;
            if (py + ch > h - 8) py = h - ch - 8;

            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, px, py, cw, ch); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->is_dark ? 0x404048u : 0xCCCCD4u);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, px + 0.5, py + 0.5, cw - 1, ch - 1); g_lx.cairo_stroke(cr);

            void* surf = g_lx.cairo_image_surface_create_for_data((unsigned char*)im->bgra, 0, im->width, im->height, im->width * 4);
            if (surf) {
                g_lx.cairo_save(cr);
                g_lx.cairo_translate(cr, px + pad, py + pad);
                g_lx.cairo_scale(cr, (double)tw / im->width, (double)th / im->height);
                g_lx.cairo_set_source_surface(cr, surf, 0, 0);
                g_lx.cairo_paint(cr);
                g_lx.cairo_restore(cr);
                g_lx.cairo_surface_destroy(surf);
            }
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 10.5);
            up_lx_set_rgb(cr, t->text_secondary);
            g_lx.cairo_move_to(cr, px + pad, py + pad + th + 14);
            g_lx.cairo_show_text(cr, im->caption);
        }
    }

    /* Native Zoomable Media Lightbox (inline image OR clicked mixed-line image link overlay) */
    if (win->lightbox_open) {
        UpInlineImage* im = NULL;
        if (win->lightbox_use_overlay && win->lightbox_overlay_img.active && win->lightbox_overlay_img.bgra) {
            im = &win->lightbox_overlay_img;
        } else {
            UpPane* p = up_win_active_pane(win);
            int idx = (p && p->lightbox_img_idx >= 0 && p->lightbox_img_idx < p->img_count) ? p->lightbox_img_idx : 0;
            if (p && p->img_count > 0 && p->imgs[idx].active && p->imgs[idx].bgra) im = &p->imgs[idx];
        }
        if (im) {
            up_lx_set_rgb(cr, t->bg_canvas);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, h - UP_LX_TITLEBAR_H); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, t->bg_subtle);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H, w, 34); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, border);
            g_lx.cairo_rectangle(cr, 0, UP_LX_TITLEBAR_H + 34, w, 1); g_lx.cairo_fill(cr);
            char lbl[192];
            snprintf(lbl, sizeof(lbl), "%s   (%d%%)   [Click or Esc to close]", im->caption, win->lightbox_zoom);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 12.0);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, 16, UP_LX_TITLEBAR_H + 21);
            g_lx.cairo_show_text(cr, lbl);

            void* surf = g_lx.cairo_image_surface_create_for_data((unsigned char*)im->bgra, 0, im->width, im->height, im->width * 4);
            if (surf) {
                double avail_w = (double)(w - 48 > 80 ? w - 48 : 80);
                double avail_h = (double)(h - UP_LX_TITLEBAR_H - 72 > 80 ? h - UP_LX_TITLEBAR_H - 72 : 80);
                double fit = 1.0;
                if (im->width > avail_w) fit = avail_w / im->width;
                if (im->height * fit > avail_h) fit = avail_h / im->height;
                double sc = fit * (win->lightbox_zoom / 100.0);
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

    /* Live Translucent Drop-Zone Preview & Floating Drag Pill */
    if (g_app.drag.active) {
        if (g_app.drag.dst_win_idx == widx) {
            int px = g_app.drag.preview_x, py = g_app.drag.preview_y;
            int pw = g_app.drag.preview_w, ph = g_app.drag.preview_h;
            if (g_app.drag.drop_zone == UP_DROP_TABBAR && pw > 0 && ph > 0) {
                up_lx_set_rgb(cr, 0x3B82F6u);
                g_lx.cairo_rectangle(cr, px, py, pw, ph); g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, 0x60A5FAu);
                g_lx.cairo_rectangle(cr, px - 3, py, 9, 3); g_lx.cairo_fill(cr);
            } else if (pw > 10 && ph > 10) {
                g_lx.cairo_set_source_rgba(cr, 59 / 255.0, 130 / 255.0, 246 / 255.0, 0.22);
                g_lx.cairo_rectangle(cr, px, py, pw, ph); g_lx.cairo_fill(cr);
                up_lx_set_rgb(cr, 0x3B82F6u);
                g_lx.cairo_set_line_width(cr, 2.0);
                g_lx.cairo_rectangle(cr, px + 1, py + 1, pw - 2, ph - 2); g_lx.cairo_stroke(cr);

                const char* zlbl = up_drop_zone_label(g_app.drag.drop_zone);
                if (zlbl[0]) {
                    int bw = 136, bh = 28;
                    int bx = px + (pw - bw) / 2, by = py + (ph - bh) / 2;
                    up_lx_set_rgb(cr, t->bg_subtle);
                    g_lx.cairo_rectangle(cr, bx, by, bw, bh); g_lx.cairo_fill(cr);
                    up_lx_set_rgb(cr, 0x3B82F6u);
                    g_lx.cairo_set_line_width(cr, 1.0);
                    g_lx.cairo_rectangle(cr, bx + 0.5, by + 0.5, bw - 1, bh - 1); g_lx.cairo_stroke(cr);
                    g_lx.cairo_select_font_face(cr, "sans-serif", 0, 1);
                    g_lx.cairo_set_font_size(cr, 12.0);
                    up_lx_set_rgb(cr, 0x60A5FAu);
                    g_lx.cairo_move_to(cr, bx + 28, by + 18);
                    g_lx.cairo_show_text(cr, zlbl);
                }
            }
            int gx = g_app.drag.cur_client_x + 14, gy = g_app.drag.cur_client_y + 14;
            int gw = 164, gh = 26;
            if (gx + gw > w - 8) gx = w - gw - 8;
            if (gy + gh > h - 8) gy = h - gh - 8;
            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, gx, gy, gw, gh); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, 0x3B82F6u);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, gx + 0.5, gy + 0.5, gw - 1, gh - 1); g_lx.cairo_stroke(cr);
            up_lx_draw_icon(cr, g_app.drag.icon_kind, gx + 14, gy + 13, t->text_primary);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 11.0);
            up_lx_set_rgb(cr, t->text_primary);
            g_lx.cairo_move_to(cr, gx + 28, gy + 17);
            g_lx.cairo_show_text(cr, g_app.drag.label);
        } else if (g_app.drag.drop_zone == UP_DROP_DETACH && g_app.drag.src_win_idx == widx) {
            int bw = 240, bh = 28, bx = (w - bw) / 2, by = UP_LX_TITLEBAR_H + 12;
            up_lx_set_rgb(cr, t->bg_elevated);
            g_lx.cairo_rectangle(cr, bx, by, bw, bh); g_lx.cairo_fill(cr);
            up_lx_set_rgb(cr, 0x3B82F6u);
            g_lx.cairo_set_line_width(cr, 1.0);
            g_lx.cairo_rectangle(cr, bx + 0.5, by + 0.5, bw - 1, bh - 1); g_lx.cairo_stroke(cr);
            g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
            g_lx.cairo_set_font_size(cr, 11.0);
            up_lx_set_rgb(cr, 0x60A5FAu);
            g_lx.cairo_move_to(cr, bx + 24, by + 18);
            g_lx.cairo_show_text(cr, "Release to detach into New Window");
        }
    }

    /* Subtle monochrome toast banner (split limit / tab limit feedback) */
    if (win->toast_msg[0] && up_now_ms() < win->toast_until_ms) {
        int tw = 340, th = 30;
        if (tw > w - 32) tw = w - 32;
        int tx = (w - tw) / 2, ty = h - th - 16;
        up_lx_set_rgb(cr, t->bg_elevated);
        g_lx.cairo_rectangle(cr, tx, ty, tw, th); g_lx.cairo_fill(cr);
        up_lx_set_rgb(cr, border);
        g_lx.cairo_set_line_width(cr, 1.0);
        g_lx.cairo_rectangle(cr, tx + 0.5, ty + 0.5, tw - 1, th - 1); g_lx.cairo_stroke(cr);
        g_lx.cairo_select_font_face(cr, "sans-serif", 0, 0);
        g_lx.cairo_set_font_size(cr, 11.5);
        up_lx_set_rgb(cr, t->text_primary);
        g_lx.cairo_move_to(cr, tx + 16, ty + 19);
        g_lx.cairo_show_text(cr, win->toast_msg);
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
    int widx = (int)(intptr_t)data;
    UpWindow* win = up_win_at(widx);
    if (!win) return 0;
    int w = g_lx.gtk_widget_get_allocated_width(widget);
    int h = g_lx.gtk_widget_get_allocated_height(widget);
    up_lx_render_cairo(cr, win, w > 0 ? w : 1120, h > 0 ? h : 720);
    return 0;
}

static int up_lx_capture_png(UpWindow* win, const char* path, int w, int h) {
    if (!win) return -1;
    void* surf = g_lx.cairo_image_surface_create(0 /* CAIRO_FORMAT_ARGB32 */, w, h);
    if (!surf) return -1;
    void* cr = g_lx.cairo_create(surf);
    up_lx_render_cairo(cr, win, w, h);
    int st = g_lx.cairo_surface_write_to_png(surf, path);
    g_lx.cairo_destroy(cr);
    g_lx.cairo_surface_destroy(surf);
    return st == 0 ? 0 : -2;
}

static double up_lx_approx_cell_w(void) {
    int fs = g_app.font_size > 8 ? g_app.font_size : 13;
    return fs * 0.60;
}

static void up_lx_update_ime_spot(UpWindow* win) {
    if (!win || !win->os_im || !g_lx.gtk_im_context_set_cursor_location) return;
    int fs = g_app.font_size > 8 ? g_app.font_size : 13;
    double cw = up_lx_approx_cell_w();
    int ch = fs + 5;
    UpGdkRect r = { 16, UP_LX_TITLEBAR_H + 16, 2, ch };
    if (win->rename_tab_idx >= 0 && win->rename_tab_idx < win->tab_count) {
        UpTab* rt = &win->tabs[win->rename_tab_idx];
        int cols = up_utf8_display_width(win->rename_input.buf, win->rename_input.cursor);
        r.x = rt->tab_x + 30 + (int)(cols * cw);
        if (r.x > rt->tab_x + rt->tab_w - 10) r.x = rt->tab_x + rt->tab_w - 10;
        r.y = UP_LX_TITLEBAR_H + 2;
        r.height = ch;
    } else if (win->tab_list_open) {
        int mw = 280;
        int mx = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (win->win_w - mw - 16);
        if (mx < 8) mx = 8;
        int cols = up_utf8_display_width(win->tab_list_filter.buf, win->tab_list_filter.cursor);
        r.x = mx + 12 + (int)(cols * cw);
        r.y = UP_LX_TITLEBAR_H + 38;
    } else if (win->search_open) {
        int ix, iy, iw, ih;
        up_lx_search_bar_rect(win, win->win_w, NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih);
        int cols = up_utf8_display_width(g_app.search_input.buf, g_app.search_input.cursor);
        r.x = ix + 8 + (int)(cols * cw);
        if (r.x > ix + iw - 10) r.x = ix + iw - 10;
        r.y = iy; r.height = ih;
    } else if (win->fzf_open) {
        int ix, iy, iw, ih;
        up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_LX_DRAWER_W, UP_LX_TITLEBAR_H,
                          NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih, NULL, NULL, NULL);
        int cols = up_utf8_display_width(g_app.fzf_input.buf, g_app.fzf_input.cursor);
        r.x = ix + 8 + (int)(cols * cw);
        if (r.x > ix + iw - 10) r.x = ix + iw - 10;
        r.y = iy; r.height = ih;
    } else {
        UpTab* tab = up_win_active_tab(win);
        UpPane* p = up_win_active_pane(win);
        if (p) {
            int hdr_h = (tab && tab->pane_count > 1 && !win->zoomed_pane_active) ? UP_PANE_HDR_H : 0;
            double pcw = (p->cell_w_f > 1.0) ? p->cell_w_f : cw;
            int pch = (p->cell_h > 0) ? p->cell_h : ch;
            r.x = p->rect_x + 10 + (int)(p->vt.cur_col * pcw);
            r.y = p->rect_y + hdr_h + 8 + p->vt.cur_row * pch;
            r.height = pch;
        }
    }
    g_lx.gtk_im_context_set_cursor_location(win->os_im, &r);
}

static void up_lx_commit_utf8(UpWindow* win, const char* utf8) {
    if (!win || !utf8 || !utf8[0]) return;
    up_cursor_touch_activity();
    if (win->rename_tab_idx >= 0) {
        up_ti_insert_utf8(&win->rename_input, utf8);
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
        return;
    }
    if (win->tab_list_open) {
        up_ti_insert_utf8(&win->tab_list_filter, utf8);
        win->tab_list_scroll = 0;
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
        return;
    }
    UpPane* p = up_win_active_pane(win);
    if (win->fzf_open) {
        up_ti_insert_utf8(&g_app.fzf_input, utf8);
        up_fzf_recompute();
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
        return;
    }
    if (win->search_open) {
        up_ti_insert_utf8(&g_app.search_input, utf8);
        up_search_recompute(p);
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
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
            up_lx_redraw_all();
        }
        return;
    }
    if (utf8[0] == '@' && utf8[1] == '\0' && up_is_whitespace_only(p->cur_input, p->cur_input_len)) {
        p->inline_at_active = 1;
        snprintf(p->inline_at_buf, sizeof(p->inline_at_buf), "@");
        p->inline_at_len = 1;
        p->inline_at_sel = 0;
        up_lx_redraw_all();
        return;
    }
    p->sel_active = 0;
    p->vt.scroll_offset = 0;
    up_pane_track_char_input(p, utf8);
    upkit_pty_write(p->sid, utf8);
    up_lx_update_ime_spot(win);
    up_lx_redraw_all();
}

static void up_lx_im_commit(void* im, const char* str, void* data) {
    (void)im;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    g_app.ime_preedit[0] = '\0';
    g_app.ime_preedit_len = 0;
    g_app.ime_active = 0;
    if (win && str && str[0]) up_lx_commit_utf8(win, str);
}

static void up_lx_im_preedit_changed(void* im, void* data) {
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (!g_lx.gtk_im_context_get_preedit_string) return;
    char* str = NULL;
    int cpos = 0;
    g_lx.gtk_im_context_get_preedit_string(im, &str, NULL, &cpos);
    if (str && str[0]) {
        snprintf(g_app.ime_preedit, sizeof(g_app.ime_preedit), "%s", str);
        g_app.ime_preedit_len = (int)strlen(g_app.ime_preedit);
        g_app.ime_preedit_cursor = cpos;
        g_app.ime_active = 1;
    } else {
        g_app.ime_preedit[0] = '\0';
        g_app.ime_preedit_len = 0;
        g_app.ime_active = 0;
    }
    if (str && g_lx.g_free) g_lx.g_free(str);
    up_cursor_touch_activity();
    if (win) up_lx_update_ime_spot(win);
    up_lx_redraw_all();
}

static void up_lx_im_preedit_end(void* im, void* data) {
    (void)im; (void)data;
    g_app.ime_preedit[0] = '\0';
    g_app.ime_preedit_len = 0;
    g_app.ime_active = 0;
    up_lx_redraw_all();
}

static void up_lx_on_realize(void* widget, void* data) {
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (win && win->os_im && g_lx.gtk_widget_get_window && g_lx.gtk_im_context_set_client_window) {
        void* gwin = g_lx.gtk_widget_get_window(widget);
        if (gwin) g_lx.gtk_im_context_set_client_window(win->os_im, gwin);
    }
}

static int up_lx_on_focus_in(void* widget, void* ev, void* data) {
    (void)widget; (void)ev;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (win) {
        win->is_focused = 1;
        if (win->os_im && g_lx.gtk_im_context_focus_in) {
            g_lx.gtk_im_context_focus_in(win->os_im);
            up_lx_update_ime_spot(win);
        }
        up_lx_redraw_all();
    }
    return 0;
}

static int up_lx_on_focus_out(void* widget, void* ev, void* data) {
    (void)widget; (void)ev;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (win) {
        win->is_focused = 0;
        if (win->os_im && g_lx.gtk_im_context_focus_out) {
            g_lx.gtk_im_context_focus_out(win->os_im);
        }
        up_lx_redraw_all();
    }
    return 0;
}

static int up_lx_on_leave(void* widget, void* ev, void* data) {
    (void)widget; (void)ev;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (win) {
        win->hover_zone = 0;
        win->hover_drawer_btn = 0;
        win->hover_search_btn = 0;
        win->hover_hud_btn = 0;
        win->hover_fzf_row = -1;
        win->hover_pane_close = -1;
        win->hover_img_active = 0;
        up_lx_redraw_all();
    }
    return 0;
}

static int up_lx_on_motion(void* widget, UpGdkEventMotion* ev, void* data) {
    (void)widget;
    int widx = (int)(intptr_t)data;
    UpWindow* curw = up_win_at(widx);
    if (curw && curw->search_open && g_app.search_input.dragging) {
        int ix, iy, iw, ih;
        up_lx_search_bar_rect(curw, curw->win_w, NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih);
        double cw = up_lx_approx_cell_w();
        int col = (int)(((ev->x - (ix + 8.0)) + cw * 0.5) / cw);
        if (col < 0) col = 0;
        g_app.search_input.cursor = up_utf8_col_to_byte(g_app.search_input.buf, g_app.search_input.len, col);
        up_cursor_touch_activity();
        up_lx_redraw_all();
        return 1;
    }
    if (curw && curw->fzf_open && g_app.fzf_input.dragging) {
        int ix, iy, iw, ih;
        up_fzf_panel_rect(curw->win_w, curw->win_h, curw->settings_open, UP_LX_DRAWER_W, UP_LX_TITLEBAR_H,
                          NULL, NULL, NULL, NULL, &ix, &iy, &iw, &ih, NULL, NULL, NULL);
        double cw = up_lx_approx_cell_w();
        int col = (int)(((ev->x - (ix + 8.0)) + cw * 0.5) / cw);
        if (col < 0) col = 0;
        g_app.fzf_input.cursor = up_utf8_col_to_byte(g_app.fzf_input.buf, g_app.fzf_input.len, col);
        up_cursor_touch_activity();
        up_lx_redraw_all();
        return 1;
    }
    if (!g_app.drag.pending) {
        if (!curw) return 0;
        int x = (int)ev->x, y = (int)ev->y;
        int chg = 0;
        int z = up_lx_hit_titlebar_zone(curw, x, y);
        if (z != curw->hover_zone) { curw->hover_zone = z; chg = 1; }
        int db = up_lx_hit_drawer_btn(curw, x, y);
        if (db != curw->hover_drawer_btn) { curw->hover_drawer_btn = db; chg = 1; }
        int sb = 0;
        if (curw->search_open) {
            int bx, by, bw, bh;
            up_lx_search_bar_rect(curw, curw->win_w, &bx, &by, &bw, &bh, NULL, NULL, NULL, NULL);
            int btn_y = by + (bh - 24) / 2;
            if (y >= btn_y && y < btn_y + 24) {
                if (x >= bx + bw - 80 && x < bx + bw - 56) sb = 1;
                else if (x >= bx + bw - 54 && x < bx + bw - 30) sb = 2;
                else if (x >= bx + bw - 28 && x < bx + bw - 4) sb = 3;
            }
        }
        if (sb != curw->hover_search_btn) { curw->hover_search_btn = sb; chg = 1; }
        int hb = 0;
        if (g_app.agent_hud_open) {
            int hw = 540; if (hw > curw->win_w - 28) hw = curw->win_w - 28;
            int hh = 172;
            int hx = curw->win_w - hw - (curw->settings_open ? UP_LX_DRAWER_W + 14 : 16);
            int hy = curw->win_h - hh - 16;
            if (hx < 12) hx = 12;
            if (y >= hy + 4 && y < hy + 24) {
                if (x >= hx + hw - 82 && x < hx + hw - 30) hb = 1;
                else if (x >= hx + hw - 24 && x < hx + hw - 4) hb = 2;
            }
        }
        if (hb != curw->hover_hud_btn) { curw->hover_hud_btn = hb; chg = 1; }
        int fr = -1;
        if (curw->fzf_open) {
            int px, py, pw, ph, list_y, row_h, max_rows;
            up_fzf_panel_rect(curw->win_w, curw->win_h, curw->settings_open, UP_LX_DRAWER_W, UP_LX_TITLEBAR_H,
                              &px, &py, &pw, &ph, NULL, NULL, NULL, NULL, &list_y, &row_h, &max_rows);
            int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
            if (x >= px + pw - 36 && x < px + pw - 12 && y >= py + 10 && y < py + 34) fr = -2;
            else if (x >= px + 12 && x < px + pw - 12 && y >= list_y && y < list_y + show_n * row_h) {
                fr = (y - list_y) / row_h;
            }
        }
        if (fr != curw->hover_fzf_row) { curw->hover_fzf_row = fr; chg = 1; }
        if (curw->tab_menu_open) {
            int mw = 216, mh = 6 * 30 + 10;
            int mx = curw->tab_menu_x;
            if (mx + mw > curw->win_w - 8) mx = curw->win_w - mw - 8;
            if (mx < 8) mx = 8;
            int my = UP_LX_TITLEBAR_H + 3;
            int nh = -1;
            if (x >= mx && x < mx + mw && y >= my + 5 && y < my + mh - 5) {
                int idx = (y - (my + 5)) / 30;
                if (idx >= 0 && idx < 6) nh = idx;
            }
            if (nh != curw->tab_menu_hover) { curw->tab_menu_hover = nh; chg = 1; }
        }
        if (curw->tab_list_open) {
            int mw = 280, vis = 10, rh = 28;
            int mx = curw->tab_list_x > 8 ? (curw->tab_list_x + curw->tab_list_w - mw) : (curw->win_w - mw - 16);
            if (mx < 8) mx = 8;
            if (mx + mw > curw->win_w - 8) mx = curw->win_w - mw - 8;
            int my = UP_LX_TITLEBAR_H + 3;
            int nh = -1;
            if (x >= mx && x < mx + mw && y >= my + 40 && y < my + 40 + vis * rh) {
                nh = (y - (my + 40)) / rh;
            }
            if (nh != curw->tab_list_hover) { curw->tab_list_hover = nh; chg = 1; }
        }
        if (curw->settings_open && curw->theme_dd_open && g_app.theme_count > 0) {
            int dx = curw->win_w - UP_LX_DRAWER_W;
            int ddx = dx + 16, ddy = UP_LX_TITLEBAR_H + 96, ddw = UP_LX_DRAWER_W - 32;
            int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
            int ddh = vis * 28 + 8;
            int nh = -1;
            if (x >= ddx && x < ddx + ddw && y >= ddy + 4 && y < ddy + ddh) {
                int tidx = curw->theme_dd_scroll + (y - (ddy + 4)) / 28;
                if (tidx >= 0 && tidx < g_app.theme_count) nh = tidx;
            }
            if (nh != curw->theme_dd_hover) { curw->theme_dd_hover = nh; chg = 1; }
        }
        /* Hover over local image path link on mixed text line -> underline + floating preview above cursor */
        UpTab* htab = up_win_active_tab(curw);
        UpPane* hap = up_win_active_pane(curw);
        int hhdr = (htab && htab->pane_count > 1 && !curw->zoomed_pane_active) ? 20 : 0;
        if (hap && y >= UP_LX_TITLEBAR_H && !curw->lightbox_open) {
            int pcw = hap->cell_w > 0 ? hap->cell_w : 8;
            int pch = hap->cell_h > 0 ? hap->cell_h : 18;
            int cc = (x - (hap->rect_x + 10)) / pcw;
            int crw = (y - (hap->rect_y + hhdr + 8)) / pch;
            int c0 = 0, c1 = -1;
            char ubuf[512] = {0}, resolved[512] = {0};
            int is_img_link = 0;
            pthread_mutex_lock(&hap->lock);
            int ok = up_detect_link_at_cell(&hap->vt, crw, cc, &c0, &c1, ubuf, sizeof(ubuf));
            if (ok && up_resolve_local_image_path(ubuf, resolved, sizeof(resolved))) {
                if (up_classify_row_image_paths(&hap->vt, crw, NULL, NULL, 0, NULL) == UP_IMG_LINE_LINK) is_img_link = 1;
            }
            pthread_mutex_unlock(&hap->lock);
            if (is_img_link) {
                if (hap->hover_link_row != crw || hap->hover_link_c0 != c0 || hap->hover_link_c1 != c1 ||
                    !curw->hover_img_active || strcmp(curw->hover_img_path, resolved) != 0 ||
                    curw->hover_img_x != x || curw->hover_img_y != y) {
                    hap->hover_link_row = crw; hap->hover_link_c0 = c0; hap->hover_link_c1 = c1;
                    hap->hover_link_is_img = 1;
                    snprintf(hap->hover_link_url, sizeof(hap->hover_link_url), "%s", resolved);
                    curw->hover_img_active = 1; curw->hover_img_x = x; curw->hover_img_y = y;
                    snprintf(curw->hover_img_path, sizeof(curw->hover_img_path), "%s", resolved);
                    chg = 1;
                }
            } else if ((ev->state & 4) != 0 && ok) {
                if (hap->hover_link_row != crw || hap->hover_link_c0 != c0 || hap->hover_link_c1 != c1 || curw->hover_img_active) {
                    hap->hover_link_row = crw; hap->hover_link_c0 = c0; hap->hover_link_c1 = c1;
                    hap->hover_link_is_img = 0;
                    snprintf(hap->hover_link_url, sizeof(hap->hover_link_url), "%s", ubuf);
                    curw->hover_img_active = 0;
                    chg = 1;
                }
            } else if (hap->hover_link_row >= 0 || curw->hover_img_active) {
                hap->hover_link_row = -1; hap->hover_link_is_img = 0;
                curw->hover_img_active = 0;
                chg = 1;
            }
        }
        if (chg) up_lx_redraw_all();
        return 0;
    }
    int sx = (int)ev->x_root, sy = (int)ev->y_root;
    int dst_widx = -1, dst_cx = (int)ev->x, dst_cy = (int)ev->y;
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* cand = up_win_at(wi);
        if (!cand || !cand->os_win) continue;
        int wx = 0, wy = 0;
        if (g_lx.gtk_window_get_position) g_lx.gtk_window_get_position(cand->os_win, &wx, &wy);
        int ww = cand->win_w > 0 ? cand->win_w : 1120;
        int wh = cand->win_h > 0 ? cand->win_h : 720;
        if (sx >= wx && sx < wx + ww && sy >= wy && sy < wy + wh) {
            dst_widx = wi;
            dst_cx = sx - wx;
            dst_cy = sy - wy;
            break;
        }
    }
    if (dst_widx < 0 && !g_lx.gtk_window_get_position && ev->x >= 0 && ev->y >= 0) {
        UpWindow* sw = up_win_at(widx);
        if (sw && ev->x < sw->win_w && ev->y < sw->win_h) { dst_widx = widx; dst_cx = (int)ev->x; dst_cy = (int)ev->y; }
    }
    up_drag_update(dst_widx, dst_cx, dst_cy, sx, sy, UP_LX_TITLEBAR_H);
    up_lx_redraw_all();
    return 1;
}

static int up_lx_on_button_release(void* widget, UpGdkEventButton* ev, void* data) {
    (void)widget;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    int x = ev ? (int)ev->x : -1, y = ev ? (int)ev->y : -1;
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
        if (pz > 0 && pz < 100 && up_lx_hit_titlebar_zone(win, x, y) == pz) {
            if (pz == 6) { g_lx.gtk_window_close(win->os_win); return 1; }
            if (pz == 5) {
                if (g_lx.gtk_window_is_maximized(win->os_win)) g_lx.gtk_window_unmaximize(win->os_win);
                else g_lx.gtk_window_maximize(win->os_win);
                up_lx_redraw_all();
                return 1;
            }
            if (pz == 4) { g_lx.gtk_window_iconify(win->os_win); up_lx_redraw_all(); return 1; }
            if (pz == 3) { win->settings_open = !win->settings_open; win->theme_dd_open = 0; up_lx_redraw_all(); return 1; }
            if (pz == 2) { win->shell_menu_open = 1; win->shell_menu_x = win->shell_btn_x; up_lx_redraw_all(); return 1; }
            if (pz == 1) { up_win_create_tab(win, g_app.default_shell, 110, 32); up_lx_redraw_all(); return 1; }
            if (pz == 7) { up_win_scroll_tabs(win, -160); up_lx_redraw_all(); return 1; }
            if (pz == 8) { up_win_scroll_tabs(win, 160); up_lx_redraw_all(); return 1; }
            if (pz == 9) {
                win->tab_list_open = !win->tab_list_open;
                win->tab_menu_open = 0;
                win->shell_menu_open = 0;
                if (win->tab_list_open) { up_ti_clear(&win->tab_list_filter); win->tab_list_scroll = 0; win->tab_list_hover = -1; }
                up_lx_redraw_all();
                return 1;
            }
        }
        if (pz >= 2000 && pz < 2000 + win->tab_count && up_lx_hit_titlebar_zone(win, x, y) == pz) {
            up_win_close_tab_idx(win, pz - 2000);
            if (win->tab_count == 0) g_lx.gtk_window_close(win->os_win);
            up_lx_redraw_all();
            return 1;
        }
        if (pdb > 0 && up_lx_hit_drawer_btn(win, x, y) == pdb) {
            if (pdb == 1) {
                win->theme_dd_open = !win->theme_dd_open;
                if (win->theme_dd_open) {
                    int sc = g_app.active_theme - 3;
                    if (sc < 0) sc = 0;
                    if (sc > g_app.theme_count - 9) sc = g_app.theme_count - 9;
                    if (sc < 0) sc = 0;
                    win->theme_dd_scroll = sc;
                }
            } else if (pdb == 2) { up_toggle_theme_mode(); }
            else if (pdb >= 4 && pdb <= 7) { g_app.app_icon_preset = pdb - 4; up_app_persist_prefs(); }
            else if (pdb == 9 || pdb == 10) {
                UpPane* fp = up_win_active_pane(win);
                if (fp) {
                    int cfs = fp->font_size >= 10 ? fp->font_size : g_app.font_size;
                    if (pdb == 9 && cfs > 10) fp->font_size = cfs - 1;
                    else if (pdb == 10 && cfs < 28) fp->font_size = cfs + 1;
                }
            }
            up_lx_redraw_all();
            return 1;
        }
        if (psb > 0 && win->search_open) {
            if (psb == 1 && g_app.search_hit_count > 0) g_app.search_active_idx = (g_app.search_active_idx - 1 + g_app.search_hit_count) % g_app.search_hit_count;
            else if (psb == 2 && g_app.search_hit_count > 0) g_app.search_active_idx = (g_app.search_active_idx + 1) % g_app.search_hit_count;
            else if (psb == 3) win->search_open = 0;
            up_lx_redraw_all();
            return 1;
        }
        if (phb > 0 && g_app.agent_hud_open) {
            if (phb == 2) { g_app.agent_hud_open = 0; g_app.agent_cancel_req = 1; }
            else if (phb == 1) { g_app.agent_config_open = 1; }
            up_lx_redraw_all();
            return 1;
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
            up_lx_redraw_all();
            return 1;
        }
        if (pz != 0 || pdb != 0 || psb != 0 || phb != 0 || pfr != -1) up_lx_redraw_all();
    }
    if (g_app.search_input.dragging) { g_app.search_input.dragging = 0; return 1; }
    if (g_app.fzf_input.dragging) { g_app.fzf_input.dragging = 0; return 1; }
    if (g_app.drag.pending) {
        up_drag_finish();
        up_lx_redraw_all();
        return 1;
    }
    return 0;
}

static int up_lx_on_button(void* widget, UpGdkEventButton* ev, void* data) {
    (void)widget;
    int widx = (int)(intptr_t)data;
    UpWindow* win = up_win_at(widx);
    if (!win) return 0;
    g_app.active_win_idx = widx;
    int x = (int)ev->x, y = (int)ev->y;
    if (g_app.agent_consent_open) {
        int mw = 620, mh = 474;
        if (mw > win->win_w - 32) mw = win->win_w - 32;
        if (mh > win->win_h - UP_LX_TITLEBAR_H - 24) mh = win->win_h - UP_LX_TITLEBAR_H - 24;
        int mx0 = (win->win_w - mw) / 2, my0 = UP_LX_TITLEBAR_H + (win->win_h - UP_LX_TITLEBAR_H - mh) / 2;
        int list_y = my0 + 62;
        for (int i = 0; i < UP_AGENT_MODEL_COUNT; i++) {
            int ry = list_y + i * 36;
            if (x >= mx0 + 20 && x < mx0 + mw - 20 && y >= ry && y < ry + 32) {
                g_app.agent_model_sel = i; up_lx_redraw_all(); return 1;
            }
        }
        int cb_y = list_y + UP_AGENT_MODEL_COUNT * 36 + 154;
        if (x >= mx0 + 20 && x < mx0 + mw - 20 && y >= cb_y - 4 && y < cb_y + 24) {
            g_app.agent_terms_accepted = !g_app.agent_terms_accepted; up_lx_redraw_all(); return 1;
        }
        int btn_y = cb_y + 30;
        if (y >= btn_y && y < btn_y + 30) {
            if (x >= mx0 + mw - 270 && x < mx0 + mw - 170) { g_app.agent_consent_open = 0; g_app.pending_question[0] = '\0'; up_lx_redraw_all(); return 1; }
            if (x >= mx0 + mw - 160 && x < mx0 + mw - 20 && g_app.agent_terms_accepted) { up_agent_activate_selected(1); up_lx_redraw_all(); return 1; }
        }
        return 1;
    }
    if (g_app.agent_config_open) {
        int mw = 540, mh = 276; if (mw > win->win_w - 32) mw = win->win_w - 32;
        int mx0 = (win->win_w - mw) / 2, my0 = UP_LX_TITLEBAR_H + (win->win_h - UP_LX_TITLEBAR_H - mh) / 2;
        int ry0 = my0 + 44;
        for (int i = 0; i < 4; i++) {
            int ry = ry0 + i * 40;
            if (x >= mx0 + 20 && x < mx0 + mw - 20 && y >= ry && y < ry + 34) {
                if (i == 0) g_app.guard_block_force = !g_app.guard_block_force;
                else if (i == 1) g_app.guard_block_drop = !g_app.guard_block_drop;
                else if (i == 2) g_app.guard_block_network = !g_app.guard_block_network;
                else if (i == 3) g_app.guard_allow_exec = !g_app.guard_allow_exec;
                up_lx_redraw_all(); return 1;
            }
        }
        if ((x >= mx0 + mw - 120 && x < mx0 + mw - 20 && y >= ry0 + 168 && y < ry0 + 196) ||
            x < mx0 || x >= mx0 + mw || y < my0 || y >= my0 + mh) {
            g_app.agent_config_open = 0; up_lx_redraw_all();
        }
        return 1;
    }
    if (g_app.agent_hud_open) {
        int hw = 540; if (hw > win->win_w - 28) hw = win->win_w - 28;
        int hh = 172;
        int hx = win->win_w - hw - (win->settings_open ? UP_LX_DRAWER_W + 14 : 16);
        int hy = win->win_h - hh - 16;
        if (hx < 12) hx = 12;
        if (x >= hx && x < hx + hw && y >= hy && y < hy + 28) {
            if (x >= hx + hw - 28) { win->pressed_hud_btn = 2; up_lx_redraw_all(); return 1; }
            if (x >= hx + hw - 84) { win->pressed_hud_btn = 1; up_lx_redraw_all(); return 1; }
        }
    }
    if (win->search_open) {
        int bx, by, bw, bh, ix, iy, iw, ih;
        up_lx_search_bar_rect(win, win->win_w, &bx, &by, &bw, &bh, &ix, &iy, &iw, &ih);
        if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
            if (x >= ix && x < ix + iw && y >= iy && y < iy + ih) {
                if (ev->type == 5 /* GDK_2BUTTON_PRESS */) {
                    up_ti_select_all(&g_app.search_input);
                } else {
                    double cw = up_lx_approx_cell_w();
                    int col = (int)(((ev->x - (ix + 8.0)) + cw * 0.5) / cw);
                    if (col < 0) col = 0;
                    int bpos = up_utf8_col_to_byte(g_app.search_input.buf, g_app.search_input.len, col);
                    g_app.search_input.cursor = bpos;
                    if ((ev->state & 1) == 0) g_app.search_input.sel_anchor = bpos;
                    g_app.search_input.dragging = 1;
                }
                up_cursor_touch_activity();
                up_lx_update_ime_spot(win);
                up_lx_redraw_all();
                return 1;
            }
            int btn_y = by + (bh - 24) / 2;
            int px = bx + bw - 80, nx = bx + bw - 54, xx = bx + bw - 28;
            if (y >= btn_y && y < btn_y + 24) {
                if (x >= px && x < px + 24) win->pressed_search_btn = 1;
                else if (x >= nx && x < nx + 24) win->pressed_search_btn = 2;
                else if (x >= xx && x < xx + 24) win->pressed_search_btn = 3;
                up_lx_redraw_all();
                return 1;
            }
            return 1;
        }
    }
    if (win->fzf_open) {
        int px, py, pw, ph, ix, iy, iw, ih, list_y, row_h, max_rows;
        up_fzf_panel_rect(win->win_w, win->win_h, win->settings_open, UP_LX_DRAWER_W, UP_LX_TITLEBAR_H,
                          &px, &py, &pw, &ph, &ix, &iy, &iw, &ih, &list_y, &row_h, &max_rows);
        if (x >= px && x < px + pw && y >= py && y < py + ph) {
            if (x >= px + pw - 36 && x < px + pw - 12 && y >= py + 10 && y < py + 34) {
                win->pressed_fzf_row = -2;
                up_lx_redraw_all();
                return 1;
            }
            if (x >= px && x < px + pw - 44 && y >= py && y < py + 44) {
                if (ev->type == 5) {
                    up_ti_select_all(&g_app.fzf_input);
                } else {
                    double cw = up_lx_approx_cell_w();
                    int col = (int)(((ev->x - (ix + 8.0)) + cw * 0.5) / cw);
                    if (col < 0) col = 0;
                    int bpos = up_utf8_col_to_byte(g_app.fzf_input.buf, g_app.fzf_input.len, col);
                    g_app.fzf_input.cursor = bpos;
                    if ((ev->state & 1) == 0) g_app.fzf_input.sel_anchor = bpos;
                    g_app.fzf_input.dragging = 1;
                }
                up_cursor_touch_activity();
                up_lx_update_ime_spot(win);
                up_lx_redraw_all();
                return 1;
            }
            int show_n = g_app.fzf_match_count < max_rows ? g_app.fzf_match_count : max_rows;
            if (x >= px + 12 && x < px + pw - 12 && y >= list_y && y < list_y + show_n * row_h) {
                int idx = (y - list_y) / row_h;
                g_app.fzf_sel = idx;
                win->pressed_fzf_row = idx;
                up_lx_redraw_all();
                return 1;
            }
            return 1;
        }
        win->fzf_open = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (win->tab_menu_open) {
        int mw = 216, mh = 6 * 30 + 10;
        int mx0 = win->tab_menu_x;
        if (mx0 + mw > win->win_w - 8) mx0 = win->win_w - mw - 8;
        if (mx0 < 8) mx0 = 8;
        int my0 = UP_LX_TITLEBAR_H + 3;
        int tidx = win->tab_menu_idx;
        win->tab_menu_open = 0;
        win->tab_menu_hover = -1;
        if (x >= mx0 && x < mx0 + mw && y >= my0 + 5 && y < my0 + mh - 5 && tidx >= 0 && tidx < win->tab_count) {
            int row = (y - (my0 + 5)) / 30;
            if (row == 0) { up_win_begin_rename_tab(win, tidx); up_lx_update_ime_spot(win); }
            else if (row == 1) { up_win_duplicate_tab(win, tidx, 110, 32); }
            else if (row == 2) { up_win_close_tab_idx(win, tidx); if (win->tab_count == 0) g_lx.gtk_window_close(win->os_win); }
            else if (row == 3 && win->tab_count > 1) { up_win_close_other_tabs(win, tidx); }
            else if (row == 4 && tidx < win->tab_count - 1) { up_win_close_tabs_right(win, tidx); }
            else if (row == 5 && tidx > 0) { up_win_close_tabs_left(win, tidx); }
        }
        up_lx_redraw_all();
        return 1;
    }
    if (win->tab_list_open) {
        int mw = 280, vis = 10, rh = 28;
        int mh = 38 + vis * rh + 8;
        int mx0 = win->tab_list_x > 8 ? (win->tab_list_x + win->tab_list_w - mw) : (win->win_w - mw - 16);
        if (mx0 < 8) mx0 = 8;
        if (mx0 + mw > win->win_w - 8) mx0 = win->win_w - mw - 8;
        int my0 = UP_LX_TITLEBAR_H + 3;
        if (x >= mx0 && x < mx0 + mw && y >= my0 && y < my0 + mh) {
            if (y >= my0 + 40 && y < my0 + 40 + vis * rh) {
                int matches[UP_MAX_TABS], mc = 0;
                for (int i = 0; i < win->tab_count && mc < UP_MAX_TABS; i++) {
                    if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) matches[mc++] = i;
                }
                int row = (y - (my0 + 40)) / rh;
                int mi = win->tab_list_scroll + row;
                if (mi >= 0 && mi < mc) up_win_activate_tab(win, matches[mi]);
                win->tab_list_open = 0;
            }
            up_lx_redraw_all();
            return 1;
        }
        win->tab_list_open = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (win->rename_tab_idx >= 0) {
        int rz = up_lx_hit_titlebar_zone(win, x, y);
        if (rz != 1000 + win->rename_tab_idx) {
            up_win_commit_rename_tab(win);
            up_lx_redraw_all();
        } else {
            return 1;
        }
    }
    if (win->shell_menu_open) {
        int mw = 236, hdr_h = 26, mh = hdr_h + g_app.shell_count * 32 + 8;
        int mx0 = win->shell_menu_x > 8 ? win->shell_menu_x : win->shell_btn_x;
        int my0 = UP_LX_TITLEBAR_H + 3;
        if (x >= mx0 && x < mx0 + mw && y >= my0 + hdr_h + 4 && y < my0 + mh) {
            int idx = (y - (my0 + hdr_h + 4)) / 32;
            if (idx >= 0 && idx < g_app.shell_count) {
                g_app.default_shell = idx;
                up_app_persist_prefs();
            }
        }
        win->shell_menu_open = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (win->settings_open && x >= win->win_w - UP_LX_DRAWER_W && y >= UP_LX_TITLEBAR_H) {
        int dx = win->win_w - UP_LX_DRAWER_W;
        int dy = UP_LX_TITLEBAR_H;
        if (win->theme_dd_open && g_app.theme_count > 0) {
            int ddx = dx + 16, ddy = dy + 96, ddw = UP_LX_DRAWER_W - 32;
            int vis = g_app.theme_count < 9 ? g_app.theme_count : 9;
            int ddh = vis * 28 + 8;
            if (x >= ddx && x < ddx + ddw && y >= ddy + 4 && y < ddy + ddh) {
                int tidx = win->theme_dd_scroll + (y - (ddy + 4)) / 28;
                if (tidx >= 0 && tidx < g_app.theme_count) up_apply_theme_idx(tidx);
            }
            win->theme_dd_open = 0;
            up_lx_redraw_all();
            return 1;
        }
        int db = up_lx_hit_drawer_btn(win, x, y);
        if (db > 0) {
            win->pressed_drawer_btn = db;
            up_lx_redraw_all();
        }
        return 1;
    }
    if (win->lightbox_open) {
        win->lightbox_open = 0;
        win->lightbox_use_overlay = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (y < UP_LX_TITLEBAR_H) {
        int z = up_lx_hit_titlebar_zone(win, x, y);
        if ((z == 1 || z == 2) && ev->button == 3) {
            win->tab_menu_open = 0; win->tab_list_open = 0;
            win->shell_menu_open = 1; win->shell_menu_x = win->shell_btn_x;
            up_lx_redraw_all();
            return 1;
        }
        if (((z >= 1000 && z < 1000 + win->tab_count) || (z >= 2000 && z < 2000 + win->tab_count)) && ev->button == 3) {
            int tidx = (z >= 2000) ? (z - 2000) : (z - 1000);
            win->shell_menu_open = 0;
            win->tab_list_open = 0;
            win->tab_menu_open = 1;
            win->tab_menu_idx = tidx;
            win->tab_menu_x = x;
            win->tab_menu_hover = -1;
            up_lx_redraw_all();
            return 1;
        }
        if ((z >= 1 && z <= 9) || (z >= 2000 && z < 2000 + win->tab_count)) {
            win->pressed_zone = z;
            up_lx_redraw_all();
            return 1;
        }
        if (z >= 1000 && z < 1000 + win->tab_count) {
            int tidx = z - 1000;
            if (ev->type == 5 /* GDK_2BUTTON_PRESS */) {
                up_win_begin_rename_tab(win, tidx);
                up_lx_update_ime_spot(win);
                up_lx_redraw_all();
                return 1;
            }
            win->pressed_zone = z;
            up_drag_begin_tab(widx, tidx, x, y);
            up_win_activate_tab(win, tidx);
            up_lx_redraw_all();
            return 1;
        }
        if (ev->button == 1 && g_lx.gtk_window_begin_move_drag) {
            g_lx.gtk_window_begin_move_drag(win->os_win, 1, (int)ev->x_root, (int)ev->y_root, ev->time);
        }
        return 1;
    }
    UpTab* tab = up_win_active_tab(win);
    if (tab) {
        int is_multi = (tab->pane_count > 1 && !win->zoomed_pane_active);
        int hdr_h = is_multi ? UP_PANE_HDR_H : 0;
        for (int pi = 0; pi < tab->pane_count; pi++) {
            UpPane* p = tab->panes[pi];
            if (!p || p->rect_w <= 0) continue;
            if (x >= p->rect_x && x < p->rect_x + p->rect_w && y >= p->rect_y && y < p->rect_y + p->rect_h) {
                tab->active_pane_idx = pi;
                if (is_multi && y < p->rect_y + hdr_h && ev->button == 1) {
                    if (x >= p->rect_x + p->rect_w - 24) {
                        if (up_win_close_pane_idx(win, win->active_tab, pi) == 0) g_lx.gtk_window_close(win->os_win);
                    } else {
                        up_drag_begin_pane(widx, win->active_tab, pi, x, y);
                    }
                    up_lx_redraw_all();
                    return 1;
                }
                int pfs = p->font_size >= 10 ? p->font_size : (g_app.font_size > 8 ? g_app.font_size : 13);
                int cw = (p->cell_w > 0) ? p->cell_w : (int)(pfs * 0.62 + 0.5);
                if (cw < 6) cw = 6;
                int ch = (p->cell_h > 0) ? p->cell_h : (pfs + 5);
                int pad_x = p->rect_x + 10, pad_y = p->rect_y + hdr_h + 8;
                int cc = (x - pad_x) / cw, crw = (y - pad_y) / ch;
                if (ev->button == 3) {
                    char tmp[2048];
                    pthread_mutex_lock(&p->lock);
                    if (p->sel_active) up_sel_copy(p, tmp, sizeof(tmp));
                    else if (g_app.clip_count > 0) up_clip_paste_entry(p, 0);
                    pthread_mutex_unlock(&p->lock);
                    up_lx_redraw_all();
                    return 1;
                }
                if (ev->button == 1) {
                    char url[512] = {0}, resolved[512] = {0};
                    int ok = 0, is_img_link = 0;
                    pthread_mutex_lock(&p->lock);
                    ok = up_detect_link_at_cell(&p->vt, crw, cc, NULL, NULL, url, sizeof(url));
                    if (ok && up_resolve_local_image_path(url, resolved, sizeof(resolved))) {
                        if (up_classify_row_image_paths(&p->vt, crw, NULL, NULL, 0, NULL) == UP_IMG_LINE_LINK) is_img_link = 1;
                    }
                    pthread_mutex_unlock(&p->lock);
                    if (is_img_link) {
                        up_win_open_overlay_image(win, resolved);
                        up_lx_redraw_all();
                        return 1;
                    }
                    if (ok && (ev->state & 4) != 0) { up_open_link_or_path(url, 0); return 1; }
                }
                for (int mi = p->img_count - 1; mi >= 0; mi--) {
                    UpInlineImage* im = &p->imgs[mi];
                    int ix = pad_x + im->anchor_col * cw, iy = pad_y + im->anchor_row * ch - 4;
                    if (im->active && x >= ix && x < ix + UP_INLINE_THUMB_W && y >= iy && y < iy + UP_INLINE_THUMB_H) {
                        p->lightbox_img_idx = mi;
                        win->lightbox_use_overlay = 0;
                        win->lightbox_open = 1;
                        win->lightbox_zoom = 100;
                        up_lx_redraw_all();
                        return 1;
                    }
                }
                break;
            }
        }
    }
    return 1;
}

static int up_lx_on_scroll(void* widget, UpGdkEventScroll* ev, void* data) {
    (void)widget;
    UpWindow* win = up_win_at((int)(intptr_t)data);
    if (!win) return 0;
    if (win->tab_list_open) {
        win->tab_list_scroll += (ev->direction == 0 ? -2 : 2);
        if (win->tab_list_scroll < 0) win->tab_list_scroll = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (ev->y >= 0 && ev->y < UP_LX_TITLEBAR_H && win->tab_overflow) {
        up_win_scroll_tabs(win, (ev->direction == 0 || ev->direction == 2) ? -130 : 130);
        up_lx_redraw_all();
        return 1;
    }
    if (win->settings_open && win->theme_dd_open && g_app.theme_count > 9) {
        win->theme_dd_scroll += (ev->direction == 0 ? -2 : 2);
        if (win->theme_dd_scroll < 0) win->theme_dd_scroll = 0;
        if (win->theme_dd_scroll > g_app.theme_count - 9) win->theme_dd_scroll = g_app.theme_count - 9;
        up_lx_redraw_all();
        return 1;
    }
    UpPane* p = up_win_active_pane(win);
    if (p) {
        pthread_mutex_lock(&p->lock);
        if (ev->direction == 0) {
            p->vt.scroll_offset += 3;
            if (p->vt.scroll_offset > p->vt.sb_count) p->vt.scroll_offset = p->vt.sb_count;
        } else if (ev->direction == 1) {
            p->vt.scroll_offset -= 3;
            if (p->vt.scroll_offset < 0) p->vt.scroll_offset = 0;
        }
        pthread_mutex_unlock(&p->lock);
        up_lx_redraw_all();
        return 1;
    }
    return 0;
}

static int up_lx_on_key_release(void* widget, UpGdkEventKey* ev, void* data) {
    (void)widget; (void)data;
    if (ev->keyval == 0xFFE9 || ev->keyval == 0xFFEA) {
        if (g_app.alt_hints_visible) {
            g_app.alt_hints_visible = 0;
            up_lx_redraw_all();
        }
    }
    return 0;
}

static int up_lx_on_key(void* widget, UpGdkEventKey* ev, void* data) {
    (void)widget;
    int widx = (int)(intptr_t)data;
    UpWindow* win = up_win_at(widx);
    if (!win) return 0;
    g_app.active_win_idx = widx;
    int ctrl = (ev->state & 4) != 0;
    int shift = (ev->state & 1) != 0;
    int alt = (ev->state & 8) != 0;
    unsigned int kv = ev->keyval;
    UpPane* curp = up_win_active_pane(win);

    if (kv == 0xFFE9 || kv == 0xFFEA) {
        if (!g_app.alt_hints_visible) {
            g_app.alt_hints_visible = 1;
            up_lx_redraw_all();
        }
        return 0;
    }
    if (kv == 0xFF1B) {
        if (g_app.drag.pending) { up_drag_cancel(); up_lx_redraw_all(); return 1; }
        if (g_app.agent_consent_open) { g_app.agent_consent_open = 0; g_app.pending_question[0] = '\0'; up_lx_redraw_all(); return 1; }
        if (g_app.agent_config_open) { g_app.agent_config_open = 0; up_lx_redraw_all(); return 1; }
        if (curp && curp->inline_at_active) { curp->inline_at_active = 0; curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; up_lx_redraw_all(); return 1; }
        if (g_app.agent_hud_open) { g_app.agent_hud_open = 0; g_app.agent_cancel_req = 1; up_lx_redraw_all(); return 1; }
        if (win->rename_tab_idx >= 0) { up_win_cancel_rename_tab(win); up_lx_redraw_all(); return 1; }
        win->tab_menu_open = 0; win->tab_list_open = 0;
        win->theme_dd_open = 0; win->clip_open = 0; win->fzf_open = 0; win->search_open = 0;
        win->shell_menu_open = 0; win->lightbox_open = 0; win->settings_open = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (g_app.agent_consent_open) {
        if (kv == 0xFF52) { g_app.agent_model_sel = (g_app.agent_model_sel - 1 + UP_AGENT_MODEL_COUNT) % UP_AGENT_MODEL_COUNT; up_lx_redraw_all(); return 1; }
        if (kv == 0xFF54) { g_app.agent_model_sel = (g_app.agent_model_sel + 1) % UP_AGENT_MODEL_COUNT; up_lx_redraw_all(); return 1; }
        if (kv == ' ') { g_app.agent_terms_accepted = !g_app.agent_terms_accepted; up_lx_redraw_all(); return 1; }
        if (kv == 0xFF0D && g_app.agent_terms_accepted) { up_agent_activate_selected(1); up_lx_redraw_all(); return 1; }
        return 1;
    }
    if (g_app.agent_config_open) {
        if (kv == 0xFF0D) { g_app.agent_config_open = 0; up_lx_redraw_all(); }
        return 1;
    }
    if (kv == 0xFFBF /* GDK_KEY_F2 */ && !ctrl && !alt && !shift && win->rename_tab_idx < 0) {
        up_win_begin_rename_tab(win, win->active_tab);
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
        return 1;
    }
    if (alt && !shift && kv >= '1' && kv <= '9') {
        int idx = (int)(kv - '1');
        if (idx >= 0 && idx < win->tab_count) { up_win_activate_tab(win, idx); up_lx_redraw_all(); }
        return 1;
    }
    if (alt && !ctrl && !shift && (kv == 0xFF51 || kv == 0xFF52 || kv == 0xFF53 || kv == 0xFF54)) {
        UpTab* tab = up_win_active_tab(win);
        if (tab && tab->pane_count > 1) {
            int dx = (kv == 0xFF51) ? -1 : ((kv == 0xFF53) ? 1 : 0);
            int dy = (kv == 0xFF52) ? -1 : ((kv == 0xFF54) ? 1 : 0);
            up_tab_focus_direction(tab, dx, dy);
            up_lx_redraw_all();
        } else if (curp && curp->sid > 0) {
            const char* seq = (kv == 0xFF52) ? "\x1b[1;3A"
                            : (kv == 0xFF54) ? "\x1b[1;3B"
                            : (kv == 0xFF53) ? "\x1b[1;3C" : "\x1b[1;3D";
            upkit_pty_write(curp->sid, seq);
        }
        return 1;
    }
    if (ctrl && (kv == 0xFF09 || kv == 0xFE20)) {
        if (win->tab_count > 1) {
            int nxt = (win->active_tab + (shift ? -1 : 1) + win->tab_count) % win->tab_count;
            up_win_activate_tab(win, nxt);
            up_lx_redraw_all();
        }
        return 1;
    }
    if (ctrl && shift && kv == 0xFF0D) {
        UpTab* tab = up_win_active_tab(win);
        if (tab && tab->pane_count > 1) {
            win->zoomed_pane_active = !win->zoomed_pane_active;
            up_lx_redraw_all();
        }
        return 1;
    }
    if (ctrl && (kv == '+' || kv == '=' || kv == 0xFFAB)) {
        if (curp) {
            int cfs = curp->font_size >= 10 ? curp->font_size : g_app.font_size;
            if (cfs < 28) { curp->font_size = cfs + 1; up_lx_redraw_all(); }
        }
        return 1;
    }
    if (ctrl && (kv == '-' || kv == 0xFFAD)) {
        if (curp) {
            int cfs = curp->font_size >= 10 ? curp->font_size : g_app.font_size;
            if (cfs > 10) { curp->font_size = cfs - 1; up_lx_redraw_all(); }
        }
        return 1;
    }
    if (ctrl && !shift && (kv == '0' || kv == 0xFFB0)) {
        if (curp) { curp->font_size = 13; up_lx_redraw_all(); }
        return 1;
    }
    if (ctrl && !shift && (kv == 'l' || kv == 'L')) { if (curp && curp->sid > 0) upkit_pty_write(curp->sid, "\x0c"); return 1; }
    if ((alt && !ctrl && !shift && (kv == 'c' || kv == 'C')) || (ctrl && shift && (kv == 'c' || kv == 'C')) || (ctrl && kv == 0xFF63)) {
        char copied_buf[2048] = {0};
        if (win->search_open) {
            if (up_ti_copy_sel(&g_app.search_input, copied_buf, sizeof(copied_buf)) > 0) up_clip_push(copied_buf, NULL, 0);
        } else if (win->fzf_open) {
            if (up_ti_copy_sel(&g_app.fzf_input, copied_buf, sizeof(copied_buf)) > 0) up_clip_push(copied_buf, NULL, 0);
        } else if (curp) {
            pthread_mutex_lock(&curp->lock); up_sel_copy(curp, copied_buf, sizeof(copied_buf)); pthread_mutex_unlock(&curp->lock);
        }
        if (copied_buf[0] && g_lx.gtk_clipboard_get && g_lx.gdk_atom_intern && g_lx.gtk_clipboard_set_text) {
            void* cb = g_lx.gtk_clipboard_get(g_lx.gdk_atom_intern("CLIPBOARD", 0));
            if (cb) g_lx.gtk_clipboard_set_text(cb, copied_buf, -1);
        }
        up_lx_redraw_all();
        return 1;
    }
    if ((alt && !ctrl && !shift && (kv == 'v' || kv == 'V')) || (ctrl && shift && (kv == 'v' || kv == 'V')) || (shift && kv == 0xFF63)) {
        char* os_txt = NULL;
        if (g_lx.gtk_clipboard_get && g_lx.gdk_atom_intern && g_lx.gtk_clipboard_wait_for_text) {
            void* cb = g_lx.gtk_clipboard_get(g_lx.gdk_atom_intern("CLIPBOARD", 0));
            if (cb) os_txt = g_lx.gtk_clipboard_wait_for_text(cb);
        }
        if (win->search_open) {
            const char* src = (os_txt && os_txt[0]) ? os_txt : ((g_app.clip_count > 0) ? g_app.clip_history[0].text : "");
            if (src[0]) { up_ti_insert_utf8(&g_app.search_input, src); up_search_recompute(curp); }
        } else if (win->fzf_open) {
            const char* src = (os_txt && os_txt[0]) ? os_txt : ((g_app.clip_count > 0) ? g_app.clip_history[0].text : "");
            if (src[0]) { up_ti_insert_utf8(&g_app.fzf_input, src); up_fzf_recompute(); }
        } else if (curp) {
            if (os_txt && os_txt[0]) {
                up_pane_paste_text(curp, os_txt);
                up_clip_push(os_txt, NULL, 0);
            } else if (g_app.clip_count > 0) {
                pthread_mutex_lock(&curp->lock); up_clip_paste_entry(curp, 0); pthread_mutex_unlock(&curp->lock);
            }
        }
        if (os_txt && g_lx.g_free) g_lx.g_free(os_txt);
        up_lx_redraw_all();
        return 1;
    }
    if (alt && shift && (kv == 'v' || kv == 'V')) {
        win->clip_open = !win->clip_open; win->clip_sel = 0;
        up_lx_redraw_all();
        return 1;
    }
    if (ctrl && !shift && (kv == 'f' || kv == 'F')) {
        win->search_open = !win->search_open; win->fzf_open = 0;
        if (win->search_open) {
            up_ti_select_all(&g_app.search_input);
            up_search_recompute(curp);
            up_lx_update_ime_spot(win);
        }
        up_lx_redraw_all();
        return 1;
    }
    if (ctrl && shift && (kv == 'f' || kv == 'F')) {
        win->fzf_open = !win->fzf_open; win->search_open = 0; up_ti_clear(&g_app.fzf_input); g_app.fzf_sel = 0;
        if (win->fzf_open) {
            up_fzf_recompute();
            up_lx_update_ime_spot(win);
        }
        up_lx_redraw_all();
        return 1;
    }
    if (ctrl && !shift && (kv == 't' || kv == 'T')) { up_win_create_tab(win, g_app.default_shell, 110, 32); up_lx_redraw_all(); return 1; }
    if (ctrl && !shift && (kv == 'w' || kv == 'W')) { win->zoomed_pane_active = 0; if (up_win_close_active_pane(win) == 0) g_lx.gtk_window_close(win->os_win); up_lx_redraw_all(); return 1; }
    if (ctrl && !shift && (kv == 'd' || kv == 'D')) { win->zoomed_pane_active = 0; up_win_split_active_tab(win, 0, 60, 30); up_lx_redraw_all(); return 1; }
    if (ctrl && shift && (kv == 'd' || kv == 'D')) { win->zoomed_pane_active = 0; up_win_split_active_tab(win, 1, 110, 15); up_lx_redraw_all(); return 1; }
    if (ctrl && kv == ',') { win->settings_open = !win->settings_open; win->theme_dd_open = 0; up_lx_redraw_all(); return 1; }
    if (ctrl && shift && (kv == 'l' || kv == 'L')) { up_toggle_theme_mode(); up_lx_redraw_all(); return 1; }
    if (ctrl && !shift && (kv == 'k' || kv == 'K')) {
        if (curp) {
            curp->inline_at_active = !curp->inline_at_active;
            if (curp->inline_at_active) { snprintf(curp->inline_at_buf, sizeof(curp->inline_at_buf), "@"); curp->inline_at_len = 1; curp->inline_at_sel = 0; }
            else { curp->inline_at_len = 0; curp->inline_at_buf[0] = '\0'; }
            up_lx_redraw_all();
        }
        return 1;
    }

    up_cursor_touch_activity();

    /* Let native GtkIMMulticontext (IBus / Fcitx5 / Kime / XIM / Wayland) process Hangul & CJK IME composition! */
    if (!ctrl && !alt && win->os_im && g_lx.gtk_im_context_filter_keypress) {
        if (g_lx.gtk_im_context_filter_keypress(win->os_im, ev)) {
            return 1;
        }
    }

    /* Interactive UTF-8 + IME text editing for Inline Tab Rename, Tab List Filter, Ctrl+F, and Ctrl+Shift+F */
    if (win->rename_tab_idx >= 0 || win->tab_list_open || win->search_open || win->fzf_open) {
        UpTextInput* ti = (win->rename_tab_idx >= 0) ? &win->rename_input
                        : (win->tab_list_open ? &win->tab_list_filter
                        : (win->search_open ? &g_app.search_input : &g_app.fzf_input));
        int chg = 0;
        if (ctrl && !shift && (kv == 'a' || kv == 'A')) { up_ti_select_all(ti); up_lx_redraw_all(); return 1; }
        if (ctrl && !shift && (kv == 'c' || kv == 'C')) {
            char sel[256];
            if (up_ti_copy_sel(ti, sel, sizeof(sel)) > 0) up_clip_push(sel, NULL, 0);
            return 1;
        }
        if (ctrl && !shift && (kv == 'x' || kv == 'X')) {
            char sel[256];
            if (up_ti_copy_sel(ti, sel, sizeof(sel)) > 0) { up_clip_push(sel, NULL, 0); up_ti_delete_sel(ti); chg = 1; }
        } else if (ctrl && !shift && (kv == 'v' || kv == 'V')) {
            if (g_app.clip_count > 0 && g_app.clip_history[0].text[0]) { up_ti_insert_utf8(ti, g_app.clip_history[0].text); chg = 1; }
        } else if (kv == 0xFF51) { up_ti_move_left(ti, shift); }
        else if (kv == 0xFF53) { up_ti_move_right(ti, shift); }
        else if (kv == 0xFF50) { up_ti_move_home(ti, shift); }
        else if (kv == 0xFF57) { up_ti_move_end(ti, shift); }
        else if (kv == 0xFF08) { chg = up_ti_backspace(ti); }
        else if (kv == 0xFFFF) { chg = up_ti_delete(ti); }
        else if (win->fzf_open && kv == 0xFF52 && g_app.fzf_sel > 0) { g_app.fzf_sel--; }
        else if (win->fzf_open && kv == 0xFF54 && g_app.fzf_sel + 1 < g_app.fzf_match_count) { g_app.fzf_sel++; }
        else if (kv == 0xFF0D) {
            if (win->rename_tab_idx >= 0) {
                up_win_commit_rename_tab(win);
            } else if (win->tab_list_open) {
                for (int i = 0; i < win->tab_count; i++) {
                    if (win->tab_list_filter.len == 0 || up_fuzzy_score(win->tab_list_filter.buf, win->tabs[i].title) >= 0) {
                        up_win_activate_tab(win, i);
                        break;
                    }
                }
                win->tab_list_open = 0;
            } else if (win->search_open && g_app.search_hit_count > 0) {
                g_app.search_active_idx = shift
                    ? (g_app.search_active_idx - 1 + g_app.search_hit_count) % g_app.search_hit_count
                    : (g_app.search_active_idx + 1) % g_app.search_hit_count;
            } else if (win->fzf_open) {
                if (curp && g_app.fzf_match_count > 0 && curp->sid > 0) {
                    const char* cmd = g_app.cmd_history[g_app.fzf_indices[g_app.fzf_sel]];
                    up_pane_insert_history_cmd(curp, cmd);
                }
                win->fzf_open = 0;
            }
        } else if (ev->string && ev->length > 0 && (unsigned char)ev->string[0] >= 32) {
            up_ti_insert_utf8(ti, ev->string);
            chg = 1;
        }
        if (chg) {
            if (win->tab_list_open) win->tab_list_scroll = 0;
            else if (win->search_open) up_search_recompute(curp);
            else if (win->fzf_open) up_fzf_recompute();
        }
        up_lx_update_ime_spot(win);
        up_lx_redraw_all();
        return 1;
    }

    UpPane* p = curp;
    if (!p || p->sid <= 0) return 0;

    /* Inline @ cursor IntelliSense directly on the command line */
    if (p->inline_at_active) {
        UpAtCompletion items[8];
        int n = up_at_build_completions(p->inline_at_buf, items, 8);
        if (kv == 0xFF52) { if (n > 0) p->inline_at_sel = (p->inline_at_sel - 1 + n) % n; up_lx_redraw_all(); return 1; }
        if (kv == 0xFF54) { if (n > 0) p->inline_at_sel = (p->inline_at_sel + 1) % n; up_lx_redraw_all(); return 1; }
        if (kv == 0xFF09 || kv == 0xFF53) {
            if (n > 0) {
                int sel = (p->inline_at_sel >= 0 && p->inline_at_sel < n) ? p->inline_at_sel : 0;
                snprintf(p->inline_at_buf, sizeof(p->inline_at_buf), "%s", items[sel].cmd);
                p->inline_at_len = (int)strlen(p->inline_at_buf);
                p->inline_at_sel = 0;
            }
            up_lx_redraw_all();
            return 1;
        }
        if (kv == 0xFF08) {
            if (p->inline_at_len > 0) p->inline_at_buf[--p->inline_at_len] = '\0';
            if (p->inline_at_len <= 0) p->inline_at_active = 0;
            p->inline_at_sel = 0;
            up_lx_redraw_all();
            return 1;
        }
        if (kv == 0xFF0D) {
            char cmd[256];
            snprintf(cmd, sizeof(cmd), "%s", p->inline_at_buf);
            p->inline_at_active = 0; p->inline_at_len = 0; p->inline_at_buf[0] = '\0';
            up_handle_at_command(cmd, p->vt.cols, p->vt.rows);
            up_lx_redraw_all();
            return 1;
        }
        if (ev->string && ev->length > 0 && (unsigned char)ev->string[0] >= 32) {
            if (p->inline_at_len + ev->length < (int)sizeof(p->inline_at_buf) - 2) {
                memcpy(p->inline_at_buf + p->inline_at_len, ev->string, (size_t)ev->length);
                p->inline_at_len += ev->length;
                p->inline_at_buf[p->inline_at_len] = '\0';
                p->inline_at_sel = 0;
                up_lx_redraw_all();
            }
        }
        return 1;
    }

    if (shift && !ctrl && (kv == 0xFF51 || kv == 0xFF52 || kv == 0xFF53 || kv == 0xFF54)) {
        int dr = (kv == 0xFF52) ? -1 : ((kv == 0xFF54) ? 1 : 0);
        int dc = (kv == 0xFF51) ? -1 : ((kv == 0xFF53) ? 1 : 0);
        up_sel_extend_shift_arrow(p, dr, dc);
        up_lx_redraw_all();
        return 1;
    }
    if (kv == 0xFF08) {
        pthread_mutex_lock(&p->lock);
        int rem = up_pane_remove_image_at_cursor(p, 0);
        pthread_mutex_unlock(&p->lock);
        if (rem) { up_lx_redraw_all(); return 1; }
        up_pane_track_char_input(p, "\x7f");
        upkit_pty_write(p->sid, "\x7f");
        return 1;
    }
    if (kv == 0xFFFF) {
        pthread_mutex_lock(&p->lock);
        int rem = up_pane_remove_image_at_cursor(p, 1);
        pthread_mutex_unlock(&p->lock);
        if (rem) { up_lx_redraw_all(); return 1; }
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
            up_lx_redraw_all();
            return 1;
        }
    }
    /* Forward Alt+<key> (e.g., Alt+m for agy, Alt+b/f/d, Alt+Enter, Alt+Backspace) as ESC + key to PTY */
    if (alt && !ctrl) {
        if (kv == 0xFF0D) { upkit_pty_write(p->sid, "\x1b\r"); return 1; }
        if (kv == 0xFF08) { upkit_pty_write(p->sid, "\x1b\x7f"); return 1; }
        if (kv == 0xFFFF) { upkit_pty_write(p->sid, "\x1b[3;3~"); return 1; }
        if (kv == 0xFF50) { upkit_pty_write(p->sid, "\x1b[1;3H"); return 1; }
        if (kv == 0xFF57) { upkit_pty_write(p->sid, "\x1b[1;3F"); return 1; }
        if (kv >= 0x20 && kv < 0x7F) {
            char seq[4] = { 0x1B, (char)kv, 0, 0 };
            upkit_pty_write(p->sid, seq);
            return 1;
        }
        if (ev->string && ev->length > 0 && (unsigned char)ev->string[0] >= 0x20) {
            char seq[16];
            seq[0] = 0x1B;
            int n = ev->length < 14 ? ev->length : 14;
            memcpy(seq + 1, ev->string, (size_t)n);
            seq[1 + n] = '\0';
            upkit_pty_write(p->sid, seq);
            return 1;
        }
        return 1;
    }
    if (kv == 0xFF0D) { up_pane_track_char_input(p, "\r"); upkit_pty_write(p->sid, "\r"); return 1; }
    if (kv == 0xFF09) { upkit_pty_write(p->sid, "\t"); return 1; }
    if (kv == 0xFF52) { upkit_pty_write(p->sid, "\x1b[A"); return 1; }
    if (kv == 0xFF54) { upkit_pty_write(p->sid, "\x1b[B"); return 1; }
    if (kv == 0xFF53) { upkit_pty_write(p->sid, "\x1b[C"); return 1; }
    if (kv == 0xFF51) { upkit_pty_write(p->sid, "\x1b[D"); return 1; }
    if (ev->string && ev->length > 0) {
        up_lx_commit_utf8(win, ev->string);
        return 1;
    }
    return 0;
}

static void up_lx_on_destroy(void* widget, void* data) {
    (void)widget;
    int widx = (int)(intptr_t)data;
    UpWindow* win = up_win_at(widx);
    if (win) up_win_destroy_tabs(win);
    if (!g_lx_capture_mode && up_open_window_count() == 0 && g_lx.gtk_main_quit) {
        g_lx.gtk_main_quit();
    }
}

static int up_lx_spawn_host_window(int widx, int sx, int sy, int w, int h) {
    UpWindow* nw = up_win_at(widx);
    if (!nw || !g_lx.gtk_window_new) return -1;
    void* gw = g_lx.gtk_window_new(0);
    g_lx.gtk_window_set_title(gw, "upterm");
    g_lx.gtk_window_set_default_size(gw, w > 400 ? w : 1040, h > 300 ? h : 680);
    g_lx.gtk_window_set_decorated(gw, 0);
    if (g_lx.gtk_window_set_icon_from_file) {
        const char* icon_cands[] = {
            g_app.custom_icon_path[0] ? g_app.custom_icon_path : NULL,
            "upterm.png",
            "docs/assets/upterm.png",
            NULL
        };
        for (int ii = 0; ii < 3; ii++) {
            if (icon_cands[ii] && access(icon_cands[ii], R_OK) == 0) {
                g_lx.gtk_window_set_icon_from_file(gw, icon_cands[ii], NULL);
                break;
            }
        }
    }
    if (g_lx.gtk_window_move && sx > 0 && sy > 0) g_lx.gtk_window_move(gw, sx, sy);
    void* da = g_lx.gtk_drawing_area_new();
    g_lx.gtk_widget_set_can_focus(da, 1);
    g_lx.gtk_widget_add_events(da, 0x3FFFF);
    g_lx.gtk_container_add(gw, da);
    nw->os_win = gw;
    nw->os_view = da;
    nw->os_im = NULL;
    nw->win_w = w > 400 ? w : 1040;
    nw->win_h = h > 300 ? h : 680;
    void* ud = (void*)(intptr_t)widx;
    if (g_lx.gtk_im_multicontext_new) {
        nw->os_im = g_lx.gtk_im_multicontext_new();
        if (nw->os_im) {
            if (g_lx.gtk_im_context_set_use_preedit) g_lx.gtk_im_context_set_use_preedit(nw->os_im, 1);
            g_lx.g_signal_connect_data(nw->os_im, "commit", (void*)up_lx_im_commit, ud, NULL, 0);
            g_lx.g_signal_connect_data(nw->os_im, "preedit-changed", (void*)up_lx_im_preedit_changed, ud, NULL, 0);
            g_lx.g_signal_connect_data(nw->os_im, "preedit-end", (void*)up_lx_im_preedit_end, ud, NULL, 0);
        }
    }
    g_lx.g_signal_connect_data(gw, "destroy", (void*)up_lx_on_destroy, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "draw", (void*)up_lx_on_draw, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "realize", (void*)up_lx_on_realize, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "focus-in-event", (void*)up_lx_on_focus_in, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "focus-out-event", (void*)up_lx_on_focus_out, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "button-press-event", (void*)up_lx_on_button, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "button-release-event", (void*)up_lx_on_button_release, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "motion-notify-event", (void*)up_lx_on_motion, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "leave-notify-event", (void*)up_lx_on_leave, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "scroll-event", (void*)up_lx_on_scroll, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "key-press-event", (void*)up_lx_on_key, ud, NULL, 0);
    g_lx.g_signal_connect_data(da, "key-release-event", (void*)up_lx_on_key_release, ud, NULL, 0);
    g_lx.gtk_widget_show_all(gw);
    if (!g_lx_capture_mode) g_lx.gtk_widget_grab_focus(da);
    return 0;
}

static void up_lx_close_host_window(int widx) {
    UpWindow* w = up_win_at(widx);
    if (!w) return;
    void* gw = w->os_win;
    if (w->os_im && g_lx.g_object_unref) { g_lx.g_object_unref(w->os_im); w->os_im = NULL; }
    w->os_win = NULL;
    w->os_view = NULL;
    w->in_use = 0;
    if (gw && g_lx.gtk_widget_destroy) g_lx.gtk_widget_destroy(gw);
}

static int64_t upkit_linux_run(const char* title, int64_t width, int64_t height) {
    if (!up_lx_load_api()) return -1;
    int argc = 0; char** argv = NULL;
    if (!g_lx.gtk_init_check(&argc, &argv)) return -2;
    g_lx_capture_mode = 0;

    int w = (int)(width > 400 ? width : 1120);
    int h = (int)(height > 300 ? height : 720);
    int widx = up_win_alloc(w, h);
    if (widx < 0) return -3;
    g_app.on_notify = up_lx_notify;
    g_app.notify_userdata = NULL;
    g_app.on_spawn_window = up_lx_spawn_host_window;
    g_app.on_close_window = up_lx_close_host_window;
    g_app.on_decode_image_file = up_lx_decode_image_file;

    up_win_create_tab(&g_app.windows[widx], g_app.default_shell, 110, 32);
    up_lx_spawn_host_window(widx, 0, 0, w, h);
    if (title && g_app.windows[widx].os_win) g_lx.gtk_window_set_title(g_app.windows[widx].os_win, title);
    if (g_lx.g_timeout_add) g_lx.g_timeout_add(33, up_lx_timer_tick, NULL);

    g_lx.gtk_main();
    up_app_shutdown_all();
    return 0;
}

static int64_t upkit_linux_smoke_test(void) {
    g_app.on_notify = NULL;
    g_app.on_decode_image_file = up_lx_decode_image_file;
    int widx = up_win_alloc(1000, 640);
    if (widx < 0) return -1;
    up_win_create_tab(&g_app.windows[widx], g_app.default_shell, 100, 30);
    UpPane* p = up_win_active_pane(&g_app.windows[widx]);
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
    /* Regression test: VT100 DEC ?2004h/l (Bracketed Paste), CSI b (REP), procedural block/box/braille glyphs,
     * live multiline Bracketed Paste + Alt+m (\x1bm) forwarding, and non-truncating 8KB PTY write. */
    if (echoed && p && p->sid > 0) {
        pthread_mutex_lock(&p->lock);
        up_vt_feed(&p->vt, "\x1b[?2004h", 8);
        int bp_on = p->vt.bracketed_paste;
        up_vt_feed(&p->vt, "\x1b[?2004l", 8);
        int bp_off = p->vt.bracketed_paste;
        up_vt_feed(&p->vt, "\r\n\xE2\x94\x80\x1b[9b", 9);
        UpCell* rrow = up_vt_row(&p->vt, p->vt.cur_row);
        int rep_ok = (rrow != NULL);
        for (int ci = 0; ci < 10 && rep_ok; ci++) {
            if (rrow[ci].ch != 0x2500u) rep_ok = 0;
        }
        pthread_mutex_unlock(&p->lock);

        UpCellRect gr[16];
        int g_ok = (up_decode_cell_glyph(0x2588u, gr, 16) == 1 && gr[0].x0 == 0 && gr[0].x1 == 1000 && gr[0].y1 == 1000 &&
                    up_decode_cell_glyph(0x2580u, gr, 16) == 1 && gr[0].y1 == 500 &&
                    up_decode_cell_glyph(0x2584u, gr, 16) == 1 && gr[0].y0 == 500 &&
                    up_decode_cell_glyph(0x259Bu, gr, 16) == 3 &&
                    up_decode_cell_glyph(0x259Fu, gr, 16) == 3 &&
                    up_decode_cell_glyph(0x256Du, gr, 16) == 2 &&
                    up_decode_cell_glyph(0x28FFu, gr, 16) == 8);
        if (!(bp_on == 1 && bp_off == 0 && rep_ok && g_ok)) {
            up_app_shutdown_all();
            return -5;
        }

        /* Verify scrollback viewport stays pinned during live spinner animations and scrolling output */
        pthread_mutex_lock(&p->lock);
        for (int li = 0; li < 40; li++) up_vt_feed(&p->vt, "scrollback_line\r\n", 17);
        p->vt.scroll_offset = 5;
        up_vt_feed(&p->vt, "\r\xE2\xA0\x8B Thinking...\x1b[K", 19);
        int pin_anim = (p->vt.scroll_offset == 5);
        up_vt_feed(&p->vt, "\r\nstream_a\r\nstream_b\r\n", 22);
        int pin_stream = (p->vt.scroll_offset >= 7);
        p->vt.scroll_offset = 0;
        pthread_mutex_unlock(&p->lock);
        if (!(pin_anim && pin_stream)) {
            up_app_shutdown_all();
            return -7;
        }

        /* Verify smart local image path classification (pure single/multi -> inline; mixed text -> link + overlay) */
        const char* img_a = "/tmp/upkit_lx_img_a.bmp";
        const char* img_b = "/tmp/upkit_lx_img_b.bmp";
        int img_ok = 0;
        if (up_write_test_bmp(img_a) && up_write_test_bmp(img_b)) {
            char line1[256], line2[512], line3[320];
            snprintf(line1, sizeof(line1), "\x1b[2J\x1b[H%s\r\n", img_a);
            snprintf(line2, sizeof(line2), "%s, %s\r\n", img_a, img_b);
            snprintf(line3, sizeof(line3), "Saved screenshot to %s successfully\r\n", img_a);
            pthread_mutex_lock(&p->lock);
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
            pthread_mutex_unlock(&p->lock);
            up_win_open_overlay_image(&g_app.windows[widx], img_a);
            int ov_ok = (g_app.windows[widx].lightbox_open && g_app.windows[widx].lightbox_use_overlay &&
                         g_app.windows[widx].lightbox_overlay_img.width == 4);
            g_app.windows[widx].lightbox_open = 0; g_app.windows[widx].lightbox_use_overlay = 0;
            img_ok = (k1 == UP_IMG_LINE_INLINE && c1 == 1 &&
                      k2 == UP_IMG_LINE_INLINE && c2 == 2 &&
                      k3 == UP_IMG_LINE_LINK && c3 == 1 &&
                      auto_cnt == 3 && ov_ok);
            unlink(img_a); unlink(img_b);
        }
        if (!img_ok) {
            up_app_shutdown_all();
            return -8;
        }

        /* Verify default shell & theme preference persistence across restarts */
        if (g_app.shell_count >= 2) {
            int saved_def = g_app.default_shell;
            int target_idx = g_app.shell_count - 1;
            const char* tmp_cfg = "/tmp/upkit_lx_prefs_test/config.json";
            snprintf(g_app.config_path, sizeof(g_app.config_path), "%s", tmp_cfg);
            g_app.default_shell = target_idx;
            up_app_persist_prefs();
            int pref_ok = 0;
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
            unlink(tmp_cfg);
            if (!pref_ok) {
                up_app_shutdown_all();
                return -9;
            }
        }

        /* Live PTY test on a clean /bin/sh tab (zero .zshrc/ZLE startup race):
         *  1) Ctrl+Shift+C does NOT leak 0x03 (SIGINT) to PTY
         *  2) up_pane_paste_text wraps multiline text in Bracketed Paste (\x1b[200~...\x1b[201~) with LF only
         *  3) Alt+m forwards \x1bm (1b 6d) to PTY */
        int sh_idx = g_app.default_shell;
        for (int si = 0; si < g_app.shell_count; si++) {
            if (strcmp(g_app.shells[si].id, "sh") == 0) { sh_idx = si; break; }
        }
        up_win_create_tab(&g_app.windows[widx], sh_idx, 100, 30);
        UpPane* rp = up_win_active_pane(&g_app.windows[widx]);
        if (!rp || rp->sid <= 0) { up_app_shutdown_all(); return -60; }
        usleep(40000);
        upkit_pty_write(rp->sid, "python3 -c 'import os,sys,termios,tty; old=termios.tcgetattr(0); tty.setraw(0); os.write(1,b\"\\r\\n\"+b\"PY_\"+b\"READY_RAW\\r\\n\"); d=sys.stdin.buffer.read(31); termios.tcsetattr(0,termios.TCSADRAIN,old); os.write(1,b\"\\r\\nHEX:\"+d.hex().encode()+b\"\\r\\n\")'\r");
        int py_ready = 0;
        char snap[8192];
        for (int i = 0; i < 120; i++) {
            usleep(25000);
            pthread_mutex_lock(&rp->lock);
            up_vt_extract_text(&rp->vt, snap, sizeof(snap));
            pthread_mutex_unlock(&rp->lock);
            if (strstr(snap, "PY_READY_RAW")) { py_ready = 1; break; }
        }
        if (!py_ready) {
            up_app_shutdown_all();
            return -61;
        }
        /* Ctrl+Shift+C MUST copy and NEVER emit 0x03 (SIGINT) into PTY */
        UpGdkEventKey cs_c;
        memset(&cs_c, 0, sizeof(cs_c));
        cs_c.state = 5; /* Ctrl (4) | Shift (1) */
        cs_c.keyval = 'C';
        cs_c.string = "\x03";
        cs_c.length = 1;
        up_lx_on_key(NULL, &cs_c, (void*)(intptr_t)widx);

        pthread_mutex_lock(&rp->lock);
        rp->vt.bracketed_paste = 1;
        pthread_mutex_unlock(&rp->lock);
        /* 29 bytes: \x1b[200~ (6) + "lineA\nlineB\nlineC" (17) + \x1b[201~ (6) */
        up_pane_paste_text(rp, "lineA\r\nlineB\nlineC");
        /* + 2 bytes: Alt+m -> \x1bm */
        UpGdkEventKey alt_m;
        memset(&alt_m, 0, sizeof(alt_m));
        alt_m.state = 8; /* GDK_MOD1_MASK (Alt) */
        alt_m.keyval = 'm';
        alt_m.string = "m";
        alt_m.length = 1;
        up_lx_on_key(NULL, &alt_m, (void*)(intptr_t)widx);

        int raw_ok = 0;
        for (int i = 0; i < 120; i++) {
            usleep(25000);
            pthread_mutex_lock(&rp->lock);
            up_vt_extract_text(&rp->vt, snap, sizeof(snap));
            pthread_mutex_unlock(&rp->lock);
            /* Exact expected hex: 1b5b3230307e + lineA\nlineB\nlineC + 1b5b3230317e + 1b6d */
            if (strstr(snap, "HEX:1b5b3230307e6c696e65410a6c696e65420a6c696e65431b5b3230317e1b6d")) {
                raw_ok = 1;
                break;
            }
        }
        if (!raw_ok) {
            up_app_shutdown_all();
            return -62;
        }
    }

    up_app_shutdown_all();
    if (!echoed) return -1;

    /* Regression test: rapid forkpty spawn + immediate close with live grandchild (`sleep 30 & wait`)
     * must terminate the entire session process group (-pgid) leaving zero orphan processes. */
    const int race_delays_ms[3] = { 0, 20, 60 };
    for (int i = 0; i < 3; i++) {
        int64_t sid = upkit_pty_spawn("sleep 30 & echo UPKIT_PGID_TEST; wait", "/tmp");
        if (sid <= 0) return -2;
        pid_t pgid = (pid_t)upkit_pty_child_pid(sid);
        if (pgid <= 0) { upkit_pty_close(sid); return -2; }
        if (race_delays_ms[i] > 0) usleep((useconds_t)(race_delays_ms[i] * 1000));
        if (upkit_pty_close(sid) != 0) return -3;
        if (upkit_pty_is_alive(sid) != 0) return -3;
        if (kill(-pgid, 0) == 0 || errno != ESRCH) return -4;
    }
    return 0;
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
    g_lx_capture_mode = 1;

    int widx = up_win_alloc(1120, 720);
    if (widx < 0) return -2;
    UpWindow* win = &g_app.windows[widx];
    if (has_gtk) {
        up_lx_spawn_host_window(widx, 80, 60, 1120, 720);
        g_app.on_notify = up_lx_notify;
        g_app.on_spawn_window = up_lx_spawn_host_window;
        g_app.on_close_window = up_lx_close_host_window;
    } else {
        g_app.on_notify = NULL;
        g_app.on_spawn_window = NULL;
        g_app.on_close_window = NULL;
    }

    char pbuf[640];
    int fails = 0;

    /* 1. Single unified CSD top bar + live Linux zsh/bash forkpty ANSI output in HOME directory */
    up_win_create_tab(win, g_app.default_shell, 118, 32);
    up_lx_pump_ms(has_gtk, 700);
    UpPane* p0 = up_win_active_pane(win);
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
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 2. Open Tab 2 + Alt-held tab number hint badges (1, 2) + custom styled Shell Context Menu */
    up_win_create_tab(win, g_app.default_shell, 118, 32);
    up_lx_pump_ms(has_gtk, 400);
    g_app.alt_hints_visible = 1;
    win->hover_zone = 1000;
    win->pressed_zone = 2;
    win->shell_menu_open = 1;
    win->shell_menu_x = win->shell_btn_x;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_02_tabs_shellmenu.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
    g_app.alt_hints_visible = 0;
    win->hover_zone = 0;
    win->pressed_zone = 0;

    /* Pick native Bash shell as new default on Linux so split pane spawns native Linux shell cleanly */
    win->shell_menu_open = 0;
    for (int i = 0; i < g_app.shell_count; i++) {
        if (strcmp(g_app.shells[i].id, "bash") == 0) { g_app.default_shell = i; break; }
    }

    /* 3. Horizontal Split View (Ctrl+D) with 2 live forkpty panes side-by-side + split pane drag headers */
    win->active_tab = 0;
    up_win_split_active_tab(win, 0, 58, 32);
    up_lx_pump_ms(has_gtk, 700);
    UpPane* p1 = up_win_active_pane(win);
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
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 4. Open Settings Drawer via [...] + Brogrammer + OPEN scrollable Theme Dropdown with color swatches */
    win->settings_open = 1;
    up_select_theme_by_id("brogrammer");
    g_app.app_icon_preset = 3;
    win->theme_dd_open = 1;
    win->theme_dd_scroll = g_app.active_theme > 2 ? g_app.active_theme - 2 : 0;
    win->theme_dd_hover = g_app.active_theme + 1 < g_app.theme_count ? g_app.active_theme + 1 : g_app.active_theme;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_04_settings_brogrammer.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 5. Close dropdown & Light Theme (Mono Light #FFFFFF) with full 12-shortcut Settings Drawer */
    win->theme_dd_open = 0;
    up_toggle_theme_mode();
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_05_light_theme.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 6. Interactive Consent Modal -> Live Streaming Guardrail HUD + Inline @th IntelliSense + Blue Aura */
    win->settings_open = 0;
    up_select_theme_by_id("mono-dark");
    up_win_close_active_pane(win);
    g_app.agent_ready = 0;
    up_handle_at_command("@agent", 118, 32);
    g_app.agent_terms_accepted = 1;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_16_agent_consent_modal.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    up_agent_activate_selected(0);
    up_handle_at_command("@ run rm -rf /tmp/danger", 118, 32);
    up_lx_pump_ms(has_gtk, 350);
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
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_06_agent_aura_guardrail.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 17. Real-Time Streaming Agent HUD operating on live terminal without advancing @ line */
    if (pat) { pat->inline_at_active = 0; pat->inline_at_len = 0; pat->inline_at_buf[0] = '\0'; }
    up_handle_at_command("@ pwd", 118, 32);
    up_lx_pump_ms(has_gtk, 500);
    g_app.agent_operating = 1;
    g_app.agent_pulse_phase = 7;
    snprintf(pbuf, sizeof(pbuf), "%s/linux_17_agent_streaming_hud.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 7. Cursor-anchored rounded-box cropped multi-images + WYSIWYG Backspace/Delete + Auto-Suggestion */
    g_app.agent_hud_open = 0;
    g_app.agent_operating = 0;
    UpPane* pm = up_win_active_pane(win);
    if (pm) {
        UpInlineImage im1, im2;
        memset(&im1, 0, sizeof(im1)); memset(&im2, 0, sizeof(im2));
        up_make_sample_image_variant(&im1, "architecture-chart.png", 0);
        up_make_sample_image_variant(&im2, "system-topology.png", 1);
        pthread_mutex_lock(&pm->lock);
        const char* demo_line = "\r\nhttps://github.com/microsoft/terminal   /tmp/demo/README.md\r\n> ";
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
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 8. Shift+Arrow / Drag Selection + Ctrl+Hover URL underline + Ctrl+F Terminal Search highlights */
    if (pm) {
        pthread_mutex_lock(&pm->lock);
        pm->sel_active = 1;
        pm->sel_r0 = pm->vt.cur_row; pm->sel_c0 = 2;
        pm->sel_r1 = pm->vt.cur_row; pm->sel_c1 = 22;
        int link_row = pm->vt.cur_row > 0 ? pm->vt.cur_row - 1 : 0;
        up_detect_link_at_cell(&pm->vt, link_row, 5, &pm->hover_link_c0, &pm->hover_link_c1, pm->hover_link_url, sizeof(pm->hover_link_url));
        pm->hover_link_row = link_row;
        win->search_open = 1;
        up_ti_set(&g_app.search_input, "LINUX");
        g_app.search_input.sel_anchor = 0;
        g_app.search_input.cursor = 5;
        up_search_recompute(pm);
        pthread_mutex_unlock(&pm->lock);
    }
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_08_selection_links_search.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 18. Korean/Unicode wide chars + NFD Jamo composition + Real Ctrl+F Korean TextBox with selection & caret */
    if (pm) {
        pthread_mutex_lock(&pm->lock);
        pm->sel_active = 0;
        pm->hover_link_row = -1;
        const char* ko_demo = "\r\n\r\n\r\nUnicode/IME: \xED\x95\x9C\xEA\xB8\x80 \xED\x85\x8C\xEC\x8A\xA4\xED\x8A\xB8 (NFD: \xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB\xE1\x84\x80\xE1\x85\xB3\xE1\x86\xAF) / \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E OK\r\n> \xEC\x95\x88\xEB\x85\x95 ";
        up_vt_feed(&pm->vt, ko_demo, strlen(ko_demo));
        win->search_open = 1;
        up_ti_set(&g_app.search_input, "\xED\x95\x9C\xEA\xB8\x80");
        g_app.search_input.sel_anchor = 0;
        g_app.search_input.cursor = 3;
        up_search_recompute(pm);
        pthread_mutex_unlock(&pm->lock);
        g_app.ime_active = 0;
        g_app.ime_preedit_len = 0;
        up_cursor_touch_activity();
    }
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_18_unicode_ime_find.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 19. In-Shell IME Composition (composing Hangul syllable highlighted like selection + bottom underline right at cursor!) */
    win->search_open = 0;
    snprintf(g_app.ime_preedit, sizeof(g_app.ime_preedit), "\xEC\xA1\xB0");
    g_app.ime_preedit_len = (int)strlen(g_app.ime_preedit);
    g_app.ime_active = 1;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_19_shell_ime_preedit.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
    g_app.ime_active = 0;
    g_app.ime_preedit_len = 0;

    /* 9. Alt+Shift+V Clipboard History (newest on top) */
    win->search_open = 0;
    if (pm) { pm->sel_active = 0; pm->hover_link_row = -1; }
    win->clip_open = 1;
    win->clip_sel = 0;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_09_clipboard_history.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 10. Ctrl+Shift+F Full-Width Bottom-Docked Fuzzy Command History Search */
    win->clip_open = 0;
    win->fzf_open = 1;
    up_ti_set(&g_app.fzf_input, "git");
    g_app.fzf_sel = 0;
    win->hover_fzf_row = 1;
    win->hover_zone = 1;
    up_fzf_recompute();
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_10_fzf_cmd_search.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
    win->hover_fzf_row = -1;
    win->hover_zone = 0;

    /* 11. Click inline rounded image -> native zoomable Lightbox (125%) */
    win->fzf_open = 0;
    if (pm) pm->lightbox_img_idx = 0;
    win->lightbox_open = 1;
    win->lightbox_zoom = 125;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_11_inline_media_lightbox.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 12. Drag Tab 2 into Bottom Drop Zone of Tab 1 -> Live Vertical Split Drop-Zone Preview */
    win->lightbox_open = 0;
    if (win->tab_count >= 2) {
        win->active_tab = 0;
        up_drag_begin_tab(widx, 1, win->tabs[1].tab_x + 40, 20);
        up_drag_update(widx, win->win_w / 2, win->win_h - 80, 500, 620, UP_LX_TITLEBAR_H);
        up_lx_pump_ms(has_gtk, 80);
        snprintf(pbuf, sizeof(pbuf), "%s/linux_12_drag_tab_to_split_preview.png", out_dir);
        if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

        /* 13. Drop Tab 2 -> Live Vertical Split View (Top/Bottom with pane drag handles) */
        up_drag_finish();
        up_lx_pump_ms(has_gtk, 100);
        snprintf(pbuf, sizeof(pbuf), "%s/linux_13_tab_dropped_vertical_split.png", out_dir);
        if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

        /* 14. Tear off bottom Split Pane outside Window 1 -> Brand-new native Window 2 with live PTY intact! */
        UpTab* vt = up_win_active_tab(win);
        if (vt && vt->pane_count >= 2) {
            up_drag_begin_pane(widx, win->active_tab, 1, 80, vt->panes[1]->rect_y + 10);
            up_drag_update(-1, -120, -40, 220, 140, UP_LX_TITLEBAR_H);
            up_drag_finish();
            up_lx_pump_ms(has_gtk, 150);
            int w2_idx = -1;
            for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
                if (wi != widx && g_app.windows[wi].in_use) { w2_idx = wi; break; }
            }
            if (w2_idx >= 0) {
                UpWindow* win2 = &g_app.windows[w2_idx];
                snprintf(pbuf, sizeof(pbuf), "%s/linux_14_tearoff_window2.png", out_dir);
                if (up_lx_capture_png(win2, pbuf, 1120, 720) != 0) fails++;

                /* 15. Drag Window 2's tab onto Window 1's titlebar -> Merge back into Window 1 (Window 2 closes cleanly!) */
                up_drag_begin_tab(w2_idx, 0, 50, 20);
                up_drag_update(widx, win->tabs[0].tab_x + win->tabs[0].tab_w + 10, 20, 320, 80, UP_LX_TITLEBAR_H);
                up_drag_finish();
                up_lx_pump_ms(has_gtk, 120);
                snprintf(pbuf, sizeof(pbuf), "%s/linux_15_cross_window_merged.png", out_dir);
                if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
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
        up_tab_layout_panes(ntab, 0, 0, UP_LX_TITLEBAR_H, 1120, 720 - UP_LX_TITLEBAR_H);
        if (ntab->pane_count == 5) {
            UpPane* r1 = ntab->panes[0];
            UpPane* r2 = ntab->panes[1];
            UpPane* r3a = ntab->panes[2];
            UpPane* r4 = ntab->panes[3];
            UpPane* r3b = ntab->panes[4];
            int geom_ok = (r1->rect_w == 1120 && r2->rect_w == 1120 && r4->rect_w == 1120 &&
                           r3a->rect_y == r3b->rect_y && r3a->rect_h == r3b->rect_h &&
                           r3a->rect_x < r3b->rect_x && r3a->rect_w < 1120 && r3b->rect_w < 1120);
            if (!geom_ok) fails++;

            r3b->font_size = 18;
            up_lx_pump_ms(has_gtk, 100);
            const char* labels[5] = {
                "\r\n[Row 1] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 2] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 3 - Left] Nested column 1 (dimmed inactive, 13px)",
                "\r\n[Row 4] Full-width stacked pane (dimmed inactive, 13px)",
                "\r\n[Row 3 - Right] ACTIVE PANE (Zoomed 18px, Bright)"
            };
            for (int pi = 0; pi < 5; pi++) {
                UpPane* pp = ntab->panes[pi];
                pthread_mutex_lock(&pp->lock);
                up_vt_feed(&pp->vt, labels[pi], strlen(labels[pi]));
                pthread_mutex_unlock(&pp->lock);
            }
            /* Verify Ctrl+Shift+F history insert puts command on current line without executing \r */
            up_pane_insert_history_cmd(r3b, "git log --oneline -n 5");
            if (strcmp(r3b->cur_input, "git log --oneline -n 5") != 0) fails++;
        } else {
            fails++;
        }
    } else {
        fails++;
    }
    win->is_focused = 1;
    up_lx_pump_ms(has_gtk, 80);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_20_nested_split_zoom_dim.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;

    /* 21. Tab Right-Click Context Menu + Inline Rename + Background LLM Auto-Naming */
    while (win->tab_count > 1) up_win_close_tab_idx(win, win->tab_count - 1);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    up_win_create_tab_ex(win, g_app.default_shell, 110, 30, 1, 0);
    up_win_begin_rename_tab(win, 0);
    up_ti_set(&win->rename_input, "API Server");
    up_win_commit_rename_tab(win);
    g_app.agent_ready = 1;
    up_pane_record_recent_cmd(win->tabs[0].panes[0], "cargo test --workspace");
    up_pane_record_recent_cmd(win->tabs[1].panes[0], "git rebase -i main");
    up_pane_record_recent_cmd(win->tabs[2].panes[0], "docker compose up -d");
    up_tab_namer_run_once();
    if (strcmp(win->tabs[0].title, "API Server") != 0) fails++;
    if (strcmp(win->tabs[1].title, "git rebase") != 0) fails++;
    if (strcmp(win->tabs[2].title, "docker compose") != 0) fails++;
    up_win_layout_tabbar(win, 1120, 44);
    win->tab_menu_open = 1;
    win->tab_menu_idx = 1;
    win->tab_menu_x = win->tabs[1].tab_x + 24;
    win->tab_menu_hover = 4;
    up_lx_pump_ms(has_gtk, 60);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_21_tab_context_rename_llm.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
    win->tab_menu_open = 0;
    up_win_close_tabs_right(win, 1);
    if (win->tab_count != 2) fails++;
    up_win_close_other_tabs(win, 0);
    if (win->tab_count != 1 || strcmp(win->tabs[0].title, "API Server") != 0) fails++;

    /* 22. Extreme 200-Tab Stress Test (Memory Stability + Scrollable Tab Strip + Overflow Picker + Split Limit Guard) */
    for (int k = 1; k < 200; k++) {
        int ti = up_win_create_tab_ex(win, g_app.default_shell, 100, 28, 1, 0);
        if (ti < 0) { fails++; break; }
        snprintf(win->tabs[ti].title, sizeof(win->tabs[ti].title), "Worker #%03d", k + 1);
    }
    if (win->tab_count != 200) fails++;
    size_t mem_200 = up_app_estimate_vt_bytes();
    if (mem_200 > 64u * 1024u * 1024u) fails++;
    up_win_activate_tab(win, 149);
    int split_blocked = 0;
    for (int s = 0; s < 14; s++) {
        UpTab* ct = up_win_active_tab(win);
        if (ct) up_tab_layout_panes(ct, 0, 0, UP_LX_TITLEBAR_H, 1120, 720 - UP_LX_TITLEBAR_H);
        if (up_win_split_active_tab(win, 0, 40, 28) < 0) { split_blocked = 1; break; }
    }
    if (!split_blocked || !win->toast_msg[0]) fails++;
    win->tab_list_open = 1;
    up_ti_set(&win->tab_list_filter, "15");
    win->tab_list_scroll = 0;
    win->tab_list_hover = 0;
    up_lx_pump_ms(has_gtk, 60);
    snprintf(pbuf, sizeof(pbuf), "%s/linux_22_200_tabs_and_split_limit.png", out_dir);
    if (up_lx_capture_png(win, pbuf, 1120, 720) != 0) fails++;
    win->tab_list_open = 0;
    up_win_close_other_tabs(win, 0);
    if (win->tab_count != 1) fails++;

    g_app.on_notify = NULL;
    void* to_destroy[UP_MAX_WINDOWS];
    int dc = 0;
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        if (g_app.windows[wi].in_use && g_app.windows[wi].os_win) {
            to_destroy[dc++] = g_app.windows[wi].os_win;
            g_app.windows[wi].os_win = NULL;
            g_app.windows[wi].os_view = NULL;
        }
    }
    up_app_shutdown_all();
    for (int i = 0; i < dc; i++) {
        if (has_gtk && g_lx.gtk_widget_destroy) g_lx.gtk_widget_destroy(to_destroy[i]);
    }
    if (has_gtk) up_lx_pump_ms(has_gtk, 30);
    g_lx_capture_mode = 0;
    return fails == 0 ? 0 : -fails;
}

#endif /* UPKIT_LINUX */
#endif /* UPKIT_LINUX_GUI_H */
