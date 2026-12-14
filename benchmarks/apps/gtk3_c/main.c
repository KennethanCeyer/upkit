/* benchmarks/apps/gtk3_c/main.c - Reference C + GTK3 + Cairo split-pane desktop window benchmark */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

int main(int argc, char** argv) {
    int frames = (argc >= 2 && atoi(argv[1]) > 0) ? atoi(argv[1]) : 1;
    setenv("GDK_BACKEND", "x11", 0);

    void* gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    void* crl = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_GLOBAL);
    if (!gtk || !crl) { fprintf(stderr, "missing gtk3/cairo\n"); return 1; }

    int (*gtk_init_check)(int*, char***) = dlsym(gtk, "gtk_init_check");
    void* (*gtk_window_new)(int) = dlsym(gtk, "gtk_window_new");
    void (*gtk_window_set_title)(void*, const char*) = dlsym(gtk, "gtk_window_set_title");
    void (*gtk_window_set_default_size)(void*, int, int) = dlsym(gtk, "gtk_window_set_default_size");
    void* (*gtk_header_bar_new)(void) = dlsym(gtk, "gtk_header_bar_new");
    void (*gtk_header_bar_set_title)(void*, const char*) = dlsym(gtk, "gtk_header_bar_set_title");
    void (*gtk_header_bar_set_show_close_button)(void*, int) = dlsym(gtk, "gtk_header_bar_set_show_close_button");
    void (*gtk_window_set_titlebar)(void*, void*) = dlsym(gtk, "gtk_window_set_titlebar");
    void* (*gtk_paned_new)(int) = dlsym(gtk, "gtk_paned_new");
    void (*gtk_paned_set_position)(void*, int) = dlsym(gtk, "gtk_paned_set_position");
    void (*gtk_paned_pack1)(void*, void*, int, int) = dlsym(gtk, "gtk_paned_pack1");
    void (*gtk_paned_pack2)(void*, void*, int, int) = dlsym(gtk, "gtk_paned_pack2");
    void* (*gtk_list_box_new)(void) = dlsym(gtk, "gtk_list_box_new");
    void (*gtk_list_box_insert)(void*, void*, int) = dlsym(gtk, "gtk_list_box_insert");
    void* (*gtk_label_new)(const char*) = dlsym(gtk, "gtk_label_new");
    void* (*gtk_text_view_new)(void) = dlsym(gtk, "gtk_text_view_new");
    void* (*gtk_text_view_get_buffer)(void*) = dlsym(gtk, "gtk_text_view_get_buffer");
    void (*gtk_text_buffer_set_text)(void*, const char*, int) = dlsym(gtk, "gtk_text_buffer_set_text");
    void (*gtk_container_add)(void*, void*) = dlsym(gtk, "gtk_container_add");
    void (*gtk_widget_show_all)(void*) = dlsym(gtk, "gtk_widget_show_all");
    void (*gtk_widget_draw)(void*, void*) = dlsym(gtk, "gtk_widget_draw");
    void (*gtk_widget_destroy)(void*) = dlsym(gtk, "gtk_widget_destroy");
    int (*gtk_widget_get_allocated_width)(void*) = dlsym(gtk, "gtk_widget_get_allocated_width");
    int (*gtk_widget_get_allocated_height)(void*) = dlsym(gtk, "gtk_widget_get_allocated_height");
    int (*gtk_events_pending)(void) = dlsym(gtk, "gtk_events_pending");
    int (*gtk_main_iteration_do)(int) = dlsym(gtk, "gtk_main_iteration_do");

    void* (*cairo_image_surface_create)(int, int, int) = dlsym(crl, "cairo_image_surface_create");
    void* (*cairo_create)(void*) = dlsym(crl, "cairo_create");
    void (*cairo_destroy)(void*) = dlsym(crl, "cairo_destroy");
    void (*cairo_surface_destroy)(void*) = dlsym(crl, "cairo_surface_destroy");

    int ac = 0; char** av = NULL;
    if (!gtk_init_check(&ac, &av)) return 2;

    void* win = gtk_window_new(0);
    gtk_window_set_title(win, "gtk3-bench");
    gtk_window_set_default_size(win, 800, 520);
    void* hb = gtk_header_bar_new();
    gtk_header_bar_set_title(hb, "GTK3 C benchmark");
    gtk_header_bar_set_show_close_button(hb, 1);
    gtk_window_set_titlebar(win, hb);

    void* paned = gtk_paned_new(0);
    gtk_paned_set_position(paned, 220);
    void* lb = gtk_list_box_new();
    for (int i = 0; i < 12; i++) {
        char buf[32];
        snprintf(buf, sizeof(buf), "Document %02d.md", i + 1);
        gtk_list_box_insert(lb, gtk_label_new(buf), -1);
    }
    void* tv = gtk_text_view_new();
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(tv), "GTK3 C native GUI benchmark payload\n", -1);
    gtk_paned_pack1(paned, lb, 0, 0);
    gtk_paned_pack2(paned, tv, 1, 0);
    gtk_container_add(win, paned);
    gtk_widget_show_all(win);

    while (gtk_events_pending()) gtk_main_iteration_do(0);

    int aw = gtk_widget_get_allocated_width(win);
    int ah = gtk_widget_get_allocated_height(win);
    if (aw < 100) aw = 800;
    if (ah < 100) ah = 520;
    void* surf = cairo_image_surface_create(0, aw, ah);
    void* cr = cairo_create(surf);
    for (int f = 0; f < frames; f++) {
        gtk_widget_draw(win, cr);
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    gtk_widget_destroy(win);
    while (gtk_events_pending()) gtk_main_iteration_do(0);
    printf("GTK3_C_BENCH_OK %d\n", frames);
    return 0;
}
