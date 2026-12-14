/*
 * upkit_desktop_host.h - Native desktop window, window icon, and system tray host for upkit
 *
 * Uses dynamic library loading (dlopen on Linux, Win32 Shell/User32 on Windows)
 * with zero compile-time GUI headers required.
 */
#ifndef UPKIT_DESKTOP_HOST_H
#define UPKIT_DESKTOP_HOST_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define UPKIT_MAX_TRAYS 16
#define UPKIT_MAX_DESK_ITEMS 32

typedef struct {
    char title[128];
    char meta[64];
    char body[4096];
} UpDeskItem;

static char g_win_icon_file[512] = {0};
static UpDeskItem g_desk_items[UPKIT_MAX_DESK_ITEMS];
static int g_desk_item_count = 0;

/* =========================================================================
 * System Tray Slots (Linux AppIndicator3 / GtkStatusIcon, Windows Shell_NotifyIcon)
 * ========================================================================= */
typedef struct {
    int in_use;
    char id[64];
    char icon_path[512];
    char tooltip[256];
#if defined(UPKIT_LINUX)
    void* indicator;
    void* status_icon;
    int is_indicator;
#elif defined(UPKIT_WINDOWS)
    NOTIFYICONDATAW nid;
    int added;
#endif
} UpTraySlot;

static UpTraySlot g_trays[UPKIT_MAX_TRAYS];

#if defined(UPKIT_LINUX)
typedef struct {
    int loaded;
    void* gtk;
    void* gdk;
    void* pb;
    void* cairo;
    void* gobj;
    void* appind;

    int (*gtk_init_check)(int*, char***);
    int (*gtk_events_pending)(void);
    int (*gtk_main_iteration_do)(int);
    void (*gtk_main)(void);
    void (*gtk_main_quit)(void);
    void* (*gtk_settings_get_default)(void);

    void* (*gtk_window_new)(int);
    void (*gtk_window_set_title)(void*, const char*);
    void (*gtk_window_set_default_size)(void*, int, int);
    void (*gtk_window_set_titlebar)(void*, void*);
    int (*gtk_window_set_icon_from_file)(void*, const char*, void**);

    void* (*gtk_header_bar_new)(void);
    void (*gtk_header_bar_set_title)(void*, const char*);
    void (*gtk_header_bar_set_subtitle)(void*, const char*);
    void (*gtk_header_bar_set_show_close_button)(void*, int);
    void (*gtk_header_bar_set_decoration_layout)(void*, const char*);
    void (*gtk_header_bar_pack_start)(void*, void*);
    void (*gtk_header_bar_pack_end)(void*, void*);

    void* (*gtk_box_new)(int, int);
    void (*gtk_box_pack_start)(void*, void*, int, int, unsigned int);
    void (*gtk_box_pack_end)(void*, void*, int, int, unsigned int);
    void* (*gtk_paned_new)(int);
    void (*gtk_paned_pack1)(void*, void*, int, int);
    void (*gtk_paned_pack2)(void*, void*, int, int);
    void (*gtk_paned_set_position)(void*, int);
    void (*gtk_container_add)(void*, void*);
    void (*gtk_container_set_border_width)(void*, unsigned int);

    void* (*gtk_scrolled_window_new)(void*, void*);
    void (*gtk_scrolled_window_set_policy)(void*, int, int);
    void* (*gtk_list_box_new)(void);
    void (*gtk_list_box_insert)(void*, void*, int);
    void* (*gtk_list_box_get_row_at_index)(void*, int);
    void (*gtk_list_box_select_row)(void*, void*);
    int (*gtk_list_box_row_get_index)(void*);

    void* (*gtk_text_view_new)(void);
    void* (*gtk_text_view_get_buffer)(void*);
    void (*gtk_text_view_set_wrap_mode)(void*, int);
    void (*gtk_text_view_set_left_margin)(void*, int);
    void (*gtk_text_view_set_right_margin)(void*, int);
    void (*gtk_text_view_set_top_margin)(void*, int);
    void (*gtk_text_view_set_bottom_margin)(void*, int);
    void (*gtk_text_buffer_set_text)(void*, const char*, int);

    void* (*gtk_entry_new)(void);
    void (*gtk_entry_set_placeholder_text)(void*, const char*);
    void* (*gtk_button_new_with_label)(const char*);
    void* (*gtk_label_new)(const char*);
    void (*gtk_label_set_text)(void*, const char*);
    void (*gtk_label_set_xalign)(void*, float);
    void* (*gtk_separator_new)(int);
    void* (*gtk_image_new_from_pixbuf)(void*);
    void* (*gdk_pixbuf_new_from_file_at_scale)(const char*, int, int, int, void**);

    void* (*gtk_widget_get_style_context)(void*);
    void (*gtk_style_context_add_class)(void*, const char*);
    void* (*gtk_css_provider_new)(void);
    int (*gtk_css_provider_load_from_data)(void*, const char*, ssize_t, void**);
    void* (*gdk_screen_get_default)(void);
    void (*gtk_style_context_add_provider_for_screen)(void*, void*, unsigned int);
    void (*gtk_widget_set_size_request)(void*, int, int);
    void (*gtk_widget_set_margin_start)(void*, int);
    void (*gtk_widget_set_margin_end)(void*, int);
    void (*gtk_widget_set_margin_top)(void*, int);
    void (*gtk_widget_set_margin_bottom)(void*, int);
    void (*gtk_widget_show_all)(void*);
    void (*gtk_widget_grab_focus)(void*);
    void (*gtk_widget_destroy)(void*);
    void (*gtk_widget_draw)(void*, void*);
    int (*gtk_widget_get_allocated_width)(void*);
    int (*gtk_widget_get_allocated_height)(void*);

    /* Tray: StatusIcon + AppIndicator3 */
    void* (*gtk_status_icon_new_from_file)(const char*);
    void* (*gtk_status_icon_new_from_icon_name)(const char*);
    void (*gtk_status_icon_set_tooltip_text)(void*, const char*);
    void (*gtk_status_icon_set_visible)(void*, int);
    void* (*app_indicator_new)(const char*, const char*, int);
    void (*app_indicator_set_status)(void*, int);
    void (*app_indicator_set_title)(void*, const char*);
    void (*app_indicator_set_icon_full)(void*, const char*, const char*);

    unsigned long (*g_signal_connect_data)(void*, const char*, void*, void*, void*, int);
    void (*g_object_set)(void*, const char*, ...);
    void (*g_object_unref)(void*);

    void* (*cairo_image_surface_create)(int, int, int);
    void* (*cairo_create)(void*);
    void (*cairo_destroy)(void*);
    void (*cairo_surface_destroy)(void*);
    int (*cairo_surface_write_to_png)(void*, const char*);
} UpDeskGtk;

static UpDeskGtk g_dgtk = {0};

static int up_desk_load_gtk(void) {
    if (g_dgtk.loaded) return 1;
    setenv("GDK_BACKEND", "x11", 0);
    g_dgtk.gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_dgtk.gdk = dlopen("libgdk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_dgtk.pb = dlopen("libgdk_pixbuf-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_dgtk.cairo = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_GLOBAL);
    g_dgtk.gobj = dlopen("libgobject-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    g_dgtk.appind = dlopen("libappindicator3.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (!g_dgtk.gtk || !g_dgtk.gdk || !g_dgtk.cairo || !g_dgtk.gobj) return 0;

    #define LOAD_SYM(lib, name) g_dgtk.name = dlsym(lib, #name)
    LOAD_SYM(g_dgtk.gtk, gtk_init_check);
    LOAD_SYM(g_dgtk.gtk, gtk_events_pending);
    LOAD_SYM(g_dgtk.gtk, gtk_main_iteration_do);
    LOAD_SYM(g_dgtk.gtk, gtk_main);
    LOAD_SYM(g_dgtk.gtk, gtk_main_quit);
    LOAD_SYM(g_dgtk.gtk, gtk_settings_get_default);
    LOAD_SYM(g_dgtk.gtk, gtk_window_new);
    LOAD_SYM(g_dgtk.gtk, gtk_window_set_title);
    LOAD_SYM(g_dgtk.gtk, gtk_window_set_default_size);
    LOAD_SYM(g_dgtk.gtk, gtk_window_set_titlebar);
    LOAD_SYM(g_dgtk.gtk, gtk_window_set_icon_from_file);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_new);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_set_title);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_set_subtitle);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_set_show_close_button);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_set_decoration_layout);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_pack_start);
    LOAD_SYM(g_dgtk.gtk, gtk_header_bar_pack_end);
    LOAD_SYM(g_dgtk.gtk, gtk_box_new);
    LOAD_SYM(g_dgtk.gtk, gtk_box_pack_start);
    LOAD_SYM(g_dgtk.gtk, gtk_box_pack_end);
    LOAD_SYM(g_dgtk.gtk, gtk_paned_new);
    LOAD_SYM(g_dgtk.gtk, gtk_paned_pack1);
    LOAD_SYM(g_dgtk.gtk, gtk_paned_pack2);
    LOAD_SYM(g_dgtk.gtk, gtk_paned_set_position);
    LOAD_SYM(g_dgtk.gtk, gtk_container_add);
    LOAD_SYM(g_dgtk.gtk, gtk_container_set_border_width);
    LOAD_SYM(g_dgtk.gtk, gtk_scrolled_window_new);
    LOAD_SYM(g_dgtk.gtk, gtk_scrolled_window_set_policy);
    LOAD_SYM(g_dgtk.gtk, gtk_list_box_new);
    LOAD_SYM(g_dgtk.gtk, gtk_list_box_insert);
    LOAD_SYM(g_dgtk.gtk, gtk_list_box_get_row_at_index);
    LOAD_SYM(g_dgtk.gtk, gtk_list_box_select_row);
    LOAD_SYM(g_dgtk.gtk, gtk_list_box_row_get_index);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_new);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_get_buffer);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_set_wrap_mode);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_set_left_margin);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_set_right_margin);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_set_top_margin);
    LOAD_SYM(g_dgtk.gtk, gtk_text_view_set_bottom_margin);
    LOAD_SYM(g_dgtk.gtk, gtk_text_buffer_set_text);
    LOAD_SYM(g_dgtk.gtk, gtk_entry_new);
    LOAD_SYM(g_dgtk.gtk, gtk_entry_set_placeholder_text);
    LOAD_SYM(g_dgtk.gtk, gtk_button_new_with_label);
    LOAD_SYM(g_dgtk.gtk, gtk_label_new);
    LOAD_SYM(g_dgtk.gtk, gtk_label_set_text);
    LOAD_SYM(g_dgtk.gtk, gtk_label_set_xalign);
    LOAD_SYM(g_dgtk.gtk, gtk_separator_new);
    LOAD_SYM(g_dgtk.gtk, gtk_image_new_from_pixbuf);
    if (g_dgtk.pb) LOAD_SYM(g_dgtk.pb, gdk_pixbuf_new_from_file_at_scale);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_get_style_context);
    LOAD_SYM(g_dgtk.gtk, gtk_style_context_add_class);
    LOAD_SYM(g_dgtk.gtk, gtk_css_provider_new);
    LOAD_SYM(g_dgtk.gtk, gtk_css_provider_load_from_data);
    LOAD_SYM(g_dgtk.gdk, gdk_screen_get_default);
    LOAD_SYM(g_dgtk.gtk, gtk_style_context_add_provider_for_screen);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_set_size_request);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_set_margin_start);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_set_margin_end);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_set_margin_top);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_set_margin_bottom);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_show_all);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_grab_focus);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_destroy);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_draw);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_get_allocated_width);
    LOAD_SYM(g_dgtk.gtk, gtk_widget_get_allocated_height);
    LOAD_SYM(g_dgtk.gtk, gtk_status_icon_new_from_file);
    LOAD_SYM(g_dgtk.gtk, gtk_status_icon_new_from_icon_name);
    LOAD_SYM(g_dgtk.gtk, gtk_status_icon_set_tooltip_text);
    LOAD_SYM(g_dgtk.gtk, gtk_status_icon_set_visible);
    if (g_dgtk.appind) {
        LOAD_SYM(g_dgtk.appind, app_indicator_new);
        LOAD_SYM(g_dgtk.appind, app_indicator_set_status);
        LOAD_SYM(g_dgtk.appind, app_indicator_set_title);
        LOAD_SYM(g_dgtk.appind, app_indicator_set_icon_full);
    }
    LOAD_SYM(g_dgtk.gobj, g_signal_connect_data);
    LOAD_SYM(g_dgtk.gobj, g_object_set);
    LOAD_SYM(g_dgtk.gobj, g_object_unref);
    LOAD_SYM(g_dgtk.cairo, cairo_image_surface_create);
    LOAD_SYM(g_dgtk.cairo, cairo_create);
    LOAD_SYM(g_dgtk.cairo, cairo_destroy);
    LOAD_SYM(g_dgtk.cairo, cairo_surface_destroy);
    LOAD_SYM(g_dgtk.cairo, cairo_surface_write_to_png);
    #undef LOAD_SYM

    g_dgtk.loaded = (g_dgtk.gtk_init_check != NULL && g_dgtk.gtk_window_new != NULL);
    return g_dgtk.loaded;
}

typedef struct {
    void* editor_buf;
    void* doc_title_lbl;
    void* status_left_lbl;
} UpDeskCallbackCtx;

static void up_desk_on_row_selected(void* box, void* row, void* user_data) {
    (void)box;
    UpDeskCallbackCtx* ctx = (UpDeskCallbackCtx*)user_data;
    if (!ctx || !row || !g_dgtk.gtk_list_box_row_get_index) return;
    int idx = g_dgtk.gtk_list_box_row_get_index(row);
    if (idx >= 0 && idx < g_desk_item_count) {
        if (ctx->editor_buf) {
            g_dgtk.gtk_text_buffer_set_text(ctx->editor_buf, g_desk_items[idx].body, -1);
        }
        if (ctx->doc_title_lbl) {
            g_dgtk.gtk_label_set_text(ctx->doc_title_lbl, g_desk_items[idx].title);
        }
        if (ctx->status_left_lbl) {
            char sb[256];
            snprintf(sb, sizeof(sb), "%s   UTF-8   LF", g_desk_items[idx].title);
            g_dgtk.gtk_label_set_text(ctx->status_left_lbl, sb);
        }
    }
}

static void up_desk_on_destroy(void* widget, void* user_data) {
    (void)widget; (void)user_data;
    if (g_dgtk.gtk_main_quit) g_dgtk.gtk_main_quit();
}

static const char* UP_DESK_CSS_DARK =
    "window, .background { background-color: #111113; color: #f4f4f5; font-family: 'Plus Jakarta Sans', 'Inter', 'Noto Sans', sans-serif; font-size: 13px; }\n"
    "headerbar { background-color: #18181b; background-image: none; border-bottom: 1px solid #27272a; box-shadow: none; min-height: 42px; padding: 0 10px; }\n"
    "headerbar .title { color: #f4f4f5; font-weight: 600; font-size: 13px; }\n"
    "headerbar .subtitle { color: #a1a1aa; font-size: 11px; }\n"
    "headerbar button { background-image: none; background-color: transparent; border: 1px solid transparent; box-shadow: none; color: #d4d4d8; padding: 4px 8px; border-radius: 6px; }\n"
    "headerbar button:hover { background-color: #27272a; color: #ffffff; }\n"
    ".up-sidebar { background-color: #161619; border-right: 1px solid #27272a; }\n"
    ".up-sidebar-title { color: #a1a1aa; font-size: 11px; font-weight: 600; letter-spacing: 0.4px; }\n"
    ".up-search { background-color: #1f1f23; color: #f4f4f5; border: 1px solid #2e2e34; border-radius: 6px; padding: 6px 9px; box-shadow: none; background-image: none; min-height: 28px; }\n"
    "list { background-color: #161619; color: #e4e4e7; }\n"
    "list row { padding: 8px 12px; border-radius: 6px; margin: 2px 8px; background-color: transparent; }\n"
    "list row:selected { background-color: #27272b; color: #ffffff; }\n"
    ".up-row-title { font-weight: 500; font-size: 13px; color: #f4f4f5; }\n"
    ".up-row-meta { font-size: 11px; color: #8e8e96; }\n"
    ".up-editor-bar { background-color: #141417; border-bottom: 1px solid #27272a; padding: 8px 16px; }\n"
    ".up-doc-title { font-weight: 600; font-size: 13px; color: #f4f4f5; }\n"
    ".up-btn { background-image: none; background-color: #232327; color: #f4f4f5; border: 1px solid #323238; border-radius: 6px; padding: 4px 11px; box-shadow: none; font-size: 12px; }\n"
    ".up-btn-primary { background-image: none; background-color: #f4f4f5; color: #09090b; border: 1px solid #f4f4f5; border-radius: 6px; padding: 4px 12px; box-shadow: none; font-weight: 600; font-size: 12px; }\n"
    "textview, textview text { background-color: #111113; color: #e4e4e7; font-family: 'Roboto Mono', 'DejaVu Sans Mono', monospace; font-size: 12.5px; }\n"
    ".up-statusbar { background-color: #18181b; border-top: 1px solid #27272a; padding: 5px 14px; font-family: 'Roboto Mono', monospace; font-size: 11px; color: #a1a1aa; }\n"
    "paned > separator { background-color: #27272a; min-width: 1px; min-height: 1px; }\n";

static const char* UP_DESK_CSS_LIGHT =
    "window, .background { background-color: #ffffff; color: #111113; font-family: 'Plus Jakarta Sans', 'Inter', 'Noto Sans', sans-serif; font-size: 13px; }\n"
    "headerbar { background-color: #f4f4f5; background-image: none; border-bottom: 1px solid #e4e4e7; box-shadow: none; min-height: 42px; padding: 0 10px; }\n"
    "headerbar .title { color: #111113; font-weight: 600; font-size: 13px; }\n"
    "headerbar .subtitle { color: #52525b; font-size: 11px; }\n"
    "headerbar button { background-image: none; background-color: transparent; border: 1px solid transparent; box-shadow: none; color: #3f3f46; padding: 4px 8px; border-radius: 6px; }\n"
    "headerbar button:hover { background-color: #e4e4e7; color: #09090b; }\n"
    ".up-sidebar { background-color: #fafafa; border-right: 1px solid #e4e4e7; }\n"
    ".up-sidebar-title { color: #71717a; font-size: 11px; font-weight: 600; letter-spacing: 0.4px; }\n"
    ".up-search { background-color: #ffffff; color: #111113; border: 1px solid #d4d4d8; border-radius: 6px; padding: 6px 9px; box-shadow: none; background-image: none; min-height: 28px; }\n"
    "list { background-color: #fafafa; color: #18181b; }\n"
    "list row { padding: 8px 12px; border-radius: 6px; margin: 2px 8px; background-color: transparent; }\n"
    "list row:selected { background-color: #e4e4e7; color: #09090b; }\n"
    ".up-row-title { font-weight: 500; font-size: 13px; color: #111113; }\n"
    ".up-row-meta { font-size: 11px; color: #71717a; }\n"
    ".up-editor-bar { background-color: #fafafa; border-bottom: 1px solid #e4e4e7; padding: 8px 16px; }\n"
    ".up-doc-title { font-weight: 600; font-size: 13px; color: #111113; }\n"
    ".up-btn { background-image: none; background-color: #ffffff; color: #18181b; border: 1px solid #d4d4d8; border-radius: 6px; padding: 4px 11px; box-shadow: none; font-size: 12px; }\n"
    ".up-btn-primary { background-image: none; background-color: #111113; color: #ffffff; border: 1px solid #111113; border-radius: 6px; padding: 4px 12px; box-shadow: none; font-weight: 600; font-size: 12px; }\n"
    "textview, textview text { background-color: #ffffff; color: #18181b; font-family: 'Roboto Mono', 'DejaVu Sans Mono', monospace; font-size: 12.5px; }\n"
    ".up-statusbar { background-color: #f4f4f5; border-top: 1px solid #e4e4e7; padding: 5px 14px; font-family: 'Roboto Mono', monospace; font-size: 11px; color: #52525b; }\n"
    "paned > separator { background-color: #e4e4e7; min-width: 1px; min-height: 1px; }\n";
#endif

UPKIT_EXPORT int64_t upkit_win_set_icon_file(const char* icon_path) {
    if (icon_path && icon_path[0]) {
        snprintf(g_win_icon_file, sizeof(g_win_icon_file), "%s", icon_path);
    } else {
        g_win_icon_file[0] = '\0';
    }
    return 0;
}

/* spec: "iconPath|tooltip" */
UPKIT_EXPORT int64_t upkit_tray_create(const char* id, const char* spec) {
    int slot = -1;
    for (int i = 1; i < UPKIT_MAX_TRAYS; i++) {
        if (!g_trays[i].in_use) { slot = i; break; }
    }
    if (slot < 0) return -1;

    UpTraySlot* tr = &g_trays[slot];
    memset(tr, 0, sizeof(*tr));
    tr->in_use = 1;
    snprintf(tr->id, sizeof(tr->id), "%s", (id && id[0]) ? id : "upkit-tray");

    if (spec && spec[0]) {
        const char* sep = strchr(spec, '|');
        if (sep) {
            size_t ilen = (size_t)(sep - spec);
            if (ilen >= sizeof(tr->icon_path)) ilen = sizeof(tr->icon_path) - 1;
            memcpy(tr->icon_path, spec, ilen);
            tr->icon_path[ilen] = '\0';
            snprintf(tr->tooltip, sizeof(tr->tooltip), "%s", sep + 1);
        } else {
            snprintf(tr->icon_path, sizeof(tr->icon_path), "%s", spec);
        }
    }

#if defined(UPKIT_LINUX)
    if (up_desk_load_gtk()) {
        int argc = 0; char** argv = NULL;
        if (g_dgtk.gtk_init_check(&argc, &argv)) {
            if (g_dgtk.app_indicator_new && g_dgtk.app_indicator_set_status) {
                const char* icon_arg = tr->icon_path[0] ? tr->icon_path : "applications-system";
                tr->indicator = g_dgtk.app_indicator_new(tr->id, icon_arg, 0);
                if (tr->indicator) {
                    tr->is_indicator = 1;
                    g_dgtk.app_indicator_set_status(tr->indicator, 1); /* ACTIVE */
                    if (g_dgtk.app_indicator_set_title && tr->tooltip[0]) {
                        g_dgtk.app_indicator_set_title(tr->indicator, tr->tooltip);
                    }
                }
            } else if (g_dgtk.gtk_status_icon_new_from_file && tr->icon_path[0]) {
                tr->status_icon = g_dgtk.gtk_status_icon_new_from_file(tr->icon_path);
                if (tr->status_icon && g_dgtk.gtk_status_icon_set_tooltip_text && tr->tooltip[0]) {
                    g_dgtk.gtk_status_icon_set_tooltip_text(tr->status_icon, tr->tooltip);
                }
            }
        }
    }
#elif defined(UPKIT_WINDOWS)
    memset(&tr->nid, 0, sizeof(tr->nid));
    tr->nid.cbSize = sizeof(NOTIFYICONDATAW);
    tr->nid.uID = (UINT)slot;
    tr->nid.uFlags = NIF_TIP;
    MultiByteToWideChar(CP_UTF8, 0, tr->tooltip, -1, tr->nid.szTip, 128);
    tr->added = 0;
#endif
    return (int64_t)slot;
}

UPKIT_EXPORT int64_t upkit_tray_set_tooltip(int64_t handle, const char* tooltip) {
    if (handle <= 0 || handle >= UPKIT_MAX_TRAYS || !g_trays[handle].in_use) return -1;
    UpTraySlot* tr = &g_trays[handle];
    snprintf(tr->tooltip, sizeof(tr->tooltip), "%s", tooltip ? tooltip : "");
#if defined(UPKIT_LINUX)
    if (tr->is_indicator && tr->indicator && g_dgtk.app_indicator_set_title) {
        g_dgtk.app_indicator_set_title(tr->indicator, tr->tooltip);
    } else if (tr->status_icon && g_dgtk.gtk_status_icon_set_tooltip_text) {
        g_dgtk.gtk_status_icon_set_tooltip_text(tr->status_icon, tr->tooltip);
    }
#elif defined(UPKIT_WINDOWS)
    MultiByteToWideChar(CP_UTF8, 0, tr->tooltip, -1, tr->nid.szTip, 128);
    if (tr->added) Shell_NotifyIconW(NIM_MODIFY, &tr->nid);
#endif
    return 0;
}

UPKIT_EXPORT int64_t upkit_tray_destroy(int64_t handle) {
    if (handle <= 0 || handle >= UPKIT_MAX_TRAYS || !g_trays[handle].in_use) return -1;
    UpTraySlot* tr = &g_trays[handle];
#if defined(UPKIT_LINUX)
    if (tr->is_indicator && tr->indicator) {
        if (g_dgtk.app_indicator_set_status) g_dgtk.app_indicator_set_status(tr->indicator, 0); /* PASSIVE */
        if (g_dgtk.g_object_unref) g_dgtk.g_object_unref(tr->indicator);
        tr->indicator = NULL;
    }
    if (tr->status_icon) {
        if (g_dgtk.gtk_status_icon_set_visible) g_dgtk.gtk_status_icon_set_visible(tr->status_icon, 0);
        if (g_dgtk.g_object_unref) g_dgtk.g_object_unref(tr->status_icon);
        tr->status_icon = NULL;
    }
#elif defined(UPKIT_WINDOWS)
    if (tr->added) Shell_NotifyIconW(NIM_DELETE, &tr->nid);
#endif
    tr->in_use = 0;
    return 0;
}

UPKIT_EXPORT int64_t upkit_desktop_reset(void) {
    g_desk_item_count = 0;
    memset(g_desk_items, 0, sizeof(g_desk_items));
    return 0;
}

/* titleSpec: "title|meta" */
UPKIT_EXPORT int64_t upkit_desktop_add_item(const char* title_spec, const char* body) {
    if (g_desk_item_count >= UPKIT_MAX_DESK_ITEMS) return -1;
    UpDeskItem* it = &g_desk_items[g_desk_item_count++];
    memset(it, 0, sizeof(*it));
    if (title_spec && title_spec[0]) {
        const char* sep = strchr(title_spec, '|');
        if (sep) {
            size_t n = (size_t)(sep - title_spec);
            if (n >= sizeof(it->title)) n = sizeof(it->title) - 1;
            memcpy(it->title, title_spec, n);
            it->title[n] = '\0';
            snprintf(it->meta, sizeof(it->meta), "%s", sep + 1);
        } else {
            snprintf(it->title, sizeof(it->title), "%s", title_spec);
        }
    }
    if (body) snprintf(it->body, sizeof(it->body), "%s", body);
    return (int64_t)g_desk_item_count;
}

/* configSpec: "title|subtitle|mode|width|height|activeIdx|statusRight" */
UPKIT_EXPORT int64_t upkit_desktop_run(const char* config_spec, const char* capture_png_path) {
#if defined(UPKIT_LINUX)
    if (!up_desk_load_gtk()) return -1;
    int argc = 0; char** argv = NULL;
    if (!g_dgtk.gtk_init_check(&argc, &argv)) return -2;

    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", (config_spec && config_spec[0]) ? config_spec : "upkit|Workspace|dark|960|580|0|upkit native");
    char* parts[7] = {0};
    int np = 0;
    char* p = buf;
    parts[np++] = p;
    while (*p && np < 7) {
        if (*p == '|') { *p = '\0'; parts[np++] = p + 1; }
        p++;
    }

    const char* title = (np > 0 && parts[0][0]) ? parts[0] : "upkit";
    const char* subtitle = (np > 1) ? parts[1] : "";
    int is_dark = (np > 2 && strcmp(parts[2], "light") == 0) ? 0 : 1;
    int width = (np > 3 && atoi(parts[3]) > 200) ? atoi(parts[3]) : 960;
    int height = (np > 4 && atoi(parts[4]) > 200) ? atoi(parts[4]) : 580;
    int active_idx = (np > 5) ? atoi(parts[5]) : 0;
    const char* status_right = (np > 6 && parts[6][0]) ? parts[6] : "upkit GTK3  |  0 B leak";

    void* settings = g_dgtk.gtk_settings_get_default();
    if (settings && g_dgtk.g_object_set) {
        g_dgtk.g_object_set(settings, "gtk-application-prefer-dark-theme", is_dark ? 1 : 0, NULL);
    }

    void* css = g_dgtk.gtk_css_provider_new();
    const char* css_src = is_dark ? UP_DESK_CSS_DARK : UP_DESK_CSS_LIGHT;
    g_dgtk.gtk_css_provider_load_from_data(css, css_src, -1, NULL);
    void* screen = g_dgtk.gdk_screen_get_default();
    if (screen) {
        g_dgtk.gtk_style_context_add_provider_for_screen(screen, css, 800 /* APPLICATION */);
    }

    void* win = g_dgtk.gtk_window_new(0);
    g_dgtk.gtk_window_set_title(win, title);
    g_dgtk.gtk_window_set_default_size(win, width, height);
    if (g_win_icon_file[0] && g_dgtk.gtk_window_set_icon_from_file) {
        g_dgtk.gtk_window_set_icon_from_file(win, g_win_icon_file, NULL);
    }

    /* Native OS HeaderBar with app icon, title/subtitle, and window buttons */
    void* hb = g_dgtk.gtk_header_bar_new();
    g_dgtk.gtk_header_bar_set_title(hb, title);
    if (subtitle[0]) g_dgtk.gtk_header_bar_set_subtitle(hb, subtitle);
    g_dgtk.gtk_header_bar_set_show_close_button(hb, 1);
    g_dgtk.gtk_header_bar_set_decoration_layout(hb, ":minimize,maximize,close");

    if (g_win_icon_file[0] && g_dgtk.gdk_pixbuf_new_from_file_at_scale && g_dgtk.gtk_image_new_from_pixbuf) {
        void* ic_pb = g_dgtk.gdk_pixbuf_new_from_file_at_scale(g_win_icon_file, 18, 18, 1, NULL);
        if (ic_pb) {
            void* ic_img = g_dgtk.gtk_image_new_from_pixbuf(ic_pb);
            g_dgtk.gtk_widget_set_margin_start(ic_img, 4);
            g_dgtk.gtk_header_bar_pack_start(hb, ic_img);
            if (g_dgtk.g_object_unref) g_dgtk.g_object_unref(ic_pb);
        }
    }
    void* new_btn = g_dgtk.gtk_button_new_with_label("+ New");
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(new_btn), "up-btn");
    g_dgtk.gtk_header_bar_pack_start(hb, new_btn);
    g_dgtk.gtk_window_set_titlebar(win, hb);

    /* Root vertical layout: Paned workspace + Status bar */
    void* root_box = g_dgtk.gtk_box_new(1 /* VERTICAL */, 0);
    void* paned = g_dgtk.gtk_paned_new(0 /* HORIZONTAL */);
    g_dgtk.gtk_paned_set_position(paned, 250);

    /* Left sidebar: Search + File/Note List */
    void* side = g_dgtk.gtk_box_new(1 /* VERTICAL */, 8);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(side), "up-sidebar");
    g_dgtk.gtk_widget_set_size_request(side, 230, -1);

    void* side_hdr = g_dgtk.gtk_label_new("WORKSPACE FILES");
    g_dgtk.gtk_label_set_xalign(side_hdr, 0.0f);
    g_dgtk.gtk_widget_set_margin_start(side_hdr, 12);
    g_dgtk.gtk_widget_set_margin_top(side_hdr, 12);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(side_hdr), "up-sidebar-title");
    g_dgtk.gtk_box_pack_start(side, side_hdr, 0, 0, 0);

    void* search = g_dgtk.gtk_entry_new();
    g_dgtk.gtk_entry_set_placeholder_text(search, "Filter files (Ctrl+P)...");
    g_dgtk.gtk_widget_set_margin_start(search, 10);
    g_dgtk.gtk_widget_set_margin_end(search, 10);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(search), "up-search");
    g_dgtk.gtk_box_pack_start(side, search, 0, 0, 0);

    void* list_scroll = g_dgtk.gtk_scrolled_window_new(NULL, NULL);
    g_dgtk.gtk_scrolled_window_set_policy(list_scroll, 2 /* NEVER */, 1 /* AUTOMATIC */);
    void* listbox = g_dgtk.gtk_list_box_new();
    for (int i = 0; i < g_desk_item_count; i++) {
        void* rbox = g_dgtk.gtk_box_new(1, 2);
        void* tl = g_dgtk.gtk_label_new(g_desk_items[i].title);
        g_dgtk.gtk_label_set_xalign(tl, 0.0f);
        g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(tl), "up-row-title");
        g_dgtk.gtk_box_pack_start(rbox, tl, 0, 0, 0);
        if (g_desk_items[i].meta[0]) {
            void* ml = g_dgtk.gtk_label_new(g_desk_items[i].meta);
            g_dgtk.gtk_label_set_xalign(ml, 0.0f);
            g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(ml), "up-row-meta");
            g_dgtk.gtk_box_pack_start(rbox, ml, 0, 0, 0);
        }
        g_dgtk.gtk_list_box_insert(listbox, rbox, -1);
    }
    g_dgtk.gtk_container_add(list_scroll, listbox);
    g_dgtk.gtk_box_pack_start(side, list_scroll, 1, 1, 0);
    g_dgtk.gtk_paned_pack1(paned, side, 0, 0);

    /* Right editor pane: Document bar + Monospace TextView */
    void* right = g_dgtk.gtk_box_new(1, 0);
    void* ed_bar = g_dgtk.gtk_box_new(0, 8);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(ed_bar), "up-editor-bar");

    const char* init_doc = (active_idx >= 0 && active_idx < g_desk_item_count) ? g_desk_items[active_idx].title : "Untitled";
    void* doc_lbl = g_dgtk.gtk_label_new(init_doc);
    g_dgtk.gtk_label_set_xalign(doc_lbl, 0.0f);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(doc_lbl), "up-doc-title");
    g_dgtk.gtk_box_pack_start(ed_bar, doc_lbl, 1, 1, 0);

    void* fmt_btn = g_dgtk.gtk_button_new_with_label("Format");
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(fmt_btn), "up-btn");
    g_dgtk.gtk_box_pack_end(ed_bar, fmt_btn, 0, 0, 0);

    void* save_btn = g_dgtk.gtk_button_new_with_label("Save");
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(save_btn), "up-btn-primary");
    g_dgtk.gtk_box_pack_end(ed_bar, save_btn, 0, 0, 0);
    g_dgtk.gtk_box_pack_start(right, ed_bar, 0, 0, 0);

    void* ed_scroll = g_dgtk.gtk_scrolled_window_new(NULL, NULL);
    g_dgtk.gtk_scrolled_window_set_policy(ed_scroll, 1 /* AUTOMATIC */, 1 /* AUTOMATIC */);
    void* tv = g_dgtk.gtk_text_view_new();
    g_dgtk.gtk_text_view_set_wrap_mode(tv, 2 /* WORD */);
    g_dgtk.gtk_text_view_set_left_margin(tv, 18);
    g_dgtk.gtk_text_view_set_right_margin(tv, 18);
    g_dgtk.gtk_text_view_set_top_margin(tv, 14);
    g_dgtk.gtk_text_view_set_bottom_margin(tv, 14);
    void* tbuf = g_dgtk.gtk_text_view_get_buffer(tv);
    if (active_idx >= 0 && active_idx < g_desk_item_count) {
        g_dgtk.gtk_text_buffer_set_text(tbuf, g_desk_items[active_idx].body, -1);
    }
    g_dgtk.gtk_container_add(ed_scroll, tv);
    g_dgtk.gtk_box_pack_start(right, ed_scroll, 1, 1, 0);
    g_dgtk.gtk_paned_pack2(paned, right, 1, 0);

    g_dgtk.gtk_box_pack_start(root_box, paned, 1, 1, 0);

    /* Bottom native status bar */
    void* status = g_dgtk.gtk_box_new(0, 12);
    g_dgtk.gtk_style_context_add_class(g_dgtk.gtk_widget_get_style_context(status), "up-statusbar");
    char sleft[256];
    snprintf(sleft, sizeof(sleft), "%s   UTF-8   LF", init_doc);
    void* slbl = g_dgtk.gtk_label_new(sleft);
    g_dgtk.gtk_label_set_xalign(slbl, 0.0f);
    void* srbl = g_dgtk.gtk_label_new(status_right);
    g_dgtk.gtk_label_set_xalign(srbl, 1.0f);
    g_dgtk.gtk_box_pack_start(status, slbl, 1, 1, 0);
    g_dgtk.gtk_box_pack_end(status, srbl, 0, 0, 0);
    g_dgtk.gtk_box_pack_start(root_box, status, 0, 0, 0);

    g_dgtk.gtk_container_add(win, root_box);

    UpDeskCallbackCtx cb = { tbuf, doc_lbl, slbl };
    int is_capture = (capture_png_path && capture_png_path[0]);
    if (g_dgtk.g_signal_connect_data) {
        g_dgtk.g_signal_connect_data(listbox, "row-selected", (void*)up_desk_on_row_selected, &cb, NULL, 0);
        if (!is_capture) {
            g_dgtk.g_signal_connect_data(win, "destroy", (void*)up_desk_on_destroy, NULL, NULL, 0);
        }
    }

    if (active_idx >= 0 && active_idx < g_desk_item_count) {
        void* row = g_dgtk.gtk_list_box_get_row_at_index(listbox, active_idx);
        if (row) g_dgtk.gtk_list_box_select_row(listbox, row);
    }

    g_dgtk.gtk_widget_show_all(win);
    if (g_dgtk.gtk_widget_grab_focus) g_dgtk.gtk_widget_grab_focus(tv);

    if (is_capture) {
        for (int i = 0; i < 24; i++) {
            while (g_dgtk.gtk_events_pending()) g_dgtk.gtk_main_iteration_do(0);
            usleep(12000);
        }
        int aw = g_dgtk.gtk_widget_get_allocated_width(win);
        int ah = g_dgtk.gtk_widget_get_allocated_height(win);
        if (aw < 100) aw = width;
        if (ah < 100) ah = height;
        void* surf = g_dgtk.cairo_image_surface_create(0 /* ARGB32 */, aw, ah);
        void* cr = g_dgtk.cairo_create(surf);
        g_dgtk.gtk_widget_draw(win, cr);
        int st = g_dgtk.cairo_surface_write_to_png(surf, capture_png_path);
        g_dgtk.cairo_destroy(cr);
        g_dgtk.cairo_surface_destroy(surf);
        g_dgtk.gtk_widget_destroy(win);
        while (g_dgtk.gtk_events_pending()) g_dgtk.gtk_main_iteration_do(0);
        return (st == 0) ? 0 : -3;
    }

    g_dgtk.gtk_main();
    return 0;
#else
    (void)config_spec; (void)capture_png_path;
    return -1;
#endif
}

/* Native GUI redraw benchmark: renders `frames` full passes of a real GTK3 desktop window to Cairo */
UPKIT_EXPORT int64_t upkit_desktop_bench(int64_t frames) {
#if defined(UPKIT_LINUX)
    if (!up_desk_load_gtk()) return -1;
    int argc = 0; char** argv = NULL;
    if (!g_dgtk.gtk_init_check(&argc, &argv)) return -2;

    void* win = g_dgtk.gtk_window_new(0);
    g_dgtk.gtk_window_set_title(win, "upkit-bench");
    g_dgtk.gtk_window_set_default_size(win, 800, 520);
    void* hb = g_dgtk.gtk_header_bar_new();
    g_dgtk.gtk_header_bar_set_title(hb, "upkit benchmark");
    g_dgtk.gtk_header_bar_set_show_close_button(hb, 1);
    g_dgtk.gtk_window_set_titlebar(win, hb);

    void* paned = g_dgtk.gtk_paned_new(0);
    g_dgtk.gtk_paned_set_position(paned, 220);
    void* listbox = g_dgtk.gtk_list_box_new();
    for (int i = 0; i < 12; i++) {
        char lbl[32];
        snprintf(lbl, sizeof(lbl), "Document %02d.md", i + 1);
        g_dgtk.gtk_list_box_insert(listbox, g_dgtk.gtk_label_new(lbl), -1);
    }
    void* tv = g_dgtk.gtk_text_view_new();
    void* tbuf = g_dgtk.gtk_text_view_get_buffer(tv);
    g_dgtk.gtk_text_buffer_set_text(tbuf, "upkit native GUI benchmark payload\n", -1);
    g_dgtk.gtk_paned_pack1(paned, listbox, 0, 0);
    g_dgtk.gtk_paned_pack2(paned, tv, 1, 0);
    g_dgtk.gtk_container_add(win, paned);
    g_dgtk.gtk_widget_show_all(win);

    for (int i = 0; i < 6; i++) {
        while (g_dgtk.gtk_events_pending()) g_dgtk.gtk_main_iteration_do(0);
        if (g_dgtk.gtk_widget_get_allocated_width(win) >= 100) break;
        usleep(5000);
    }

    int aw = g_dgtk.gtk_widget_get_allocated_width(win);
    int ah = g_dgtk.gtk_widget_get_allocated_height(win);
    if (aw < 100) aw = 800;
    if (ah < 100) ah = 520;
    void* surf = g_dgtk.cairo_image_surface_create(0, aw, ah);
    void* cr = g_dgtk.cairo_create(surf);

    int64_t n = frames > 0 ? frames : 1;
    for (int64_t f = 0; f < n; f++) {
        g_dgtk.gtk_widget_draw(win, cr);
    }

    g_dgtk.cairo_destroy(cr);
    g_dgtk.cairo_surface_destroy(surf);
    g_dgtk.gtk_widget_destroy(win);
    while (g_dgtk.gtk_events_pending()) g_dgtk.gtk_main_iteration_do(0);
    return n;
#else
    (void)frames;
    return -1;
#endif
}

#endif /* UPKIT_DESKTOP_HOST_H */
