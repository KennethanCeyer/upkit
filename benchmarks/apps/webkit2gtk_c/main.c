/* benchmarks/apps/webkit2gtk_c/main.c - Tauri/Wails-class native system WebView (GTK3 + WebKit2GTK) benchmark */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static volatile int g_loaded = 0;
static void on_load_changed(void* wv, int load_event, void* user_data) {
    (void)wv; (void)user_data;
    if (load_event == 3 /* WEBKIT_LOAD_FINISHED */) g_loaded = 1;
}

int main(int argc, char** argv) {
    int frames = (argc >= 2 && atoi(argv[1]) > 0) ? atoi(argv[1]) : 1;
    setenv("GDK_BACKEND", "x11", 0);
    setenv("WEBKIT_DISABLE_COMPOSITING_MODE", "1", 0);

    void* gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    void* wk  = dlopen("libwebkit2gtk-4.1.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!wk) wk = dlopen("libwebkit2gtk-4.0.so.37", RTLD_LAZY | RTLD_GLOBAL);
    void* crl = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_GLOBAL);
    void* gobj = dlopen("libgobject-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!gtk || !wk || !crl || !gobj) { fprintf(stderr, "missing webkit2gtk\n"); return 1; }

    int (*gtk_init_check)(int*, char***) = dlsym(gtk, "gtk_init_check");
    void* (*gtk_window_new)(int) = dlsym(gtk, "gtk_window_new");
    void (*gtk_window_set_default_size)(void*, int, int) = dlsym(gtk, "gtk_window_set_default_size");
    void* (*gtk_header_bar_new)(void) = dlsym(gtk, "gtk_header_bar_new");
    void (*gtk_header_bar_set_title)(void*, const char*) = dlsym(gtk, "gtk_header_bar_set_title");
    void (*gtk_header_bar_set_show_close_button)(void*, int) = dlsym(gtk, "gtk_header_bar_set_show_close_button");
    void (*gtk_window_set_titlebar)(void*, void*) = dlsym(gtk, "gtk_window_set_titlebar");
    void (*gtk_container_add)(void*, void*) = dlsym(gtk, "gtk_container_add");
    void (*gtk_widget_show_all)(void*) = dlsym(gtk, "gtk_widget_show_all");
    void (*gtk_widget_draw)(void*, void*) = dlsym(gtk, "gtk_widget_draw");
    void (*gtk_widget_destroy)(void*) = dlsym(gtk, "gtk_widget_destroy");
    int (*gtk_events_pending)(void) = dlsym(gtk, "gtk_events_pending");
    int (*gtk_main_iteration_do)(int) = dlsym(gtk, "gtk_main_iteration_do");
    void* (*webkit_web_view_new)(void) = dlsym(wk, "webkit_web_view_new");
    void (*webkit_web_view_load_html)(void*, const char*, const char*) = dlsym(wk, "webkit_web_view_load_html");
    unsigned long (*g_signal_connect_data)(void*, const char*, void*, void*, void*, int) = dlsym(gobj, "g_signal_connect_data");
    void* (*cairo_image_surface_create)(int, int, int) = dlsym(crl, "cairo_image_surface_create");
    void* (*cairo_create)(void*) = dlsym(crl, "cairo_create");
    void (*cairo_destroy)(void*) = dlsym(crl, "cairo_destroy");
    void (*cairo_surface_destroy)(void*) = dlsym(crl, "cairo_surface_destroy");

    int ac = 0; char** av = NULL;
    if (!gtk_init_check(&ac, &av)) return 2;

    void* win = gtk_window_new(0);
    gtk_window_set_default_size(win, 800, 520);
    void* hb = gtk_header_bar_new();
    gtk_header_bar_set_title(hb, "WebKit2GTK benchmark");
    gtk_header_bar_set_show_close_button(hb, 1);
    gtk_window_set_titlebar(win, hb);

    void* wv = webkit_web_view_new();
    g_signal_connect_data(wv, "load-changed", (void*)on_load_changed, NULL, NULL, 0);
    gtk_container_add(win, wv);
    const char* html =
        "<!doctype html><html><body style='margin:0;display:flex;height:100vh;background:#111;color:#eee;font-family:sans-serif'>"
        "<div style='width:220px;border-right:1px solid #333;padding:8px'>"
        "<div>Document 01.md</div><div>Document 02.md</div><div>Document 03.md</div><div>Document 04.md</div>"
        "<div>Document 05.md</div><div>Document 06.md</div><div>Document 07.md</div><div>Document 08.md</div>"
        "<div>Document 09.md</div><div>Document 10.md</div><div>Document 11.md</div><div>Document 12.md</div>"
        "</div><pre style='flex:1;padding:16px;margin:0'>WebKit2GTK GUI benchmark payload</pre></body></html>";
    webkit_web_view_load_html(wv, html, "file:///");
    gtk_widget_show_all(win);

    for (int i = 0; i < 400 && !g_loaded; i++) {
        while (gtk_events_pending()) gtk_main_iteration_do(0);
        usleep(5000);
    }

    void* surf = cairo_image_surface_create(0, 800, 520);
    void* cr = cairo_create(surf);
    for (int f = 0; f < frames; f++) {
        gtk_widget_draw(win, cr);
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    gtk_widget_destroy(win);
    while (gtk_events_pending()) gtk_main_iteration_do(0);
    printf("WEBKIT2GTK_BENCH_OK %d\n", frames);
    return 0;
}
