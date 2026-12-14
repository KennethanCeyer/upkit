/* benchmarks/apps/sdl2_c/main.c - Native C + SDL2 split-pane window benchmark */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>

typedef struct { int x, y, w, h; } SdlRect;

int main(int argc, char** argv) {
    int frames = (argc >= 2 && atoi(argv[1]) > 0) ? atoi(argv[1]) : 1;
    void* sdl = dlopen("libSDL2-2.0.so.0", RTLD_LAZY | RTLD_GLOBAL);
    if (!sdl) { fprintf(stderr, "missing libSDL2\n"); return 1; }

    int (*SDL_Init)(uint32_t) = dlsym(sdl, "SDL_Init");
    void (*SDL_Quit)(void) = dlsym(sdl, "SDL_Quit");
    void* (*SDL_CreateWindow)(const char*, int, int, int, int, uint32_t) = dlsym(sdl, "SDL_CreateWindow");
    void (*SDL_DestroyWindow)(void*) = dlsym(sdl, "SDL_DestroyWindow");
    void* (*SDL_CreateRenderer)(void*, int, uint32_t) = dlsym(sdl, "SDL_CreateRenderer");
    void (*SDL_DestroyRenderer)(void*) = dlsym(sdl, "SDL_DestroyRenderer");
    int (*SDL_SetRenderDrawColor)(void*, uint8_t, uint8_t, uint8_t, uint8_t) = dlsym(sdl, "SDL_SetRenderDrawColor");
    int (*SDL_RenderClear)(void*) = dlsym(sdl, "SDL_RenderClear");
    int (*SDL_RenderFillRect)(void*, const SdlRect*) = dlsym(sdl, "SDL_RenderFillRect");
    void (*SDL_RenderPresent)(void*) = dlsym(sdl, "SDL_RenderPresent");

    if (SDL_Init(0x00000020u /* VIDEO */) != 0) return 2;
    void* win = SDL_CreateWindow("SDL2 C benchmark", 0x1FFF0000, 0x1FFF0000, 800, 520, 0);
    if (!win) { SDL_Quit(); return 3; }
    void* ren = SDL_CreateRenderer(win, -1, 1 /* SOFTWARE */);
    if (!ren) { SDL_DestroyWindow(win); SDL_Quit(); return 4; }

    for (int f = 0; f < frames; f++) {
        SDL_SetRenderDrawColor(ren, 17, 17, 19, 255);
        SDL_RenderClear(ren);
        SdlRect sidebar = { 0, 0, 220, 520 };
        SDL_SetRenderDrawColor(ren, 24, 24, 27, 255);
        SDL_RenderFillRect(ren, &sidebar);
        for (int i = 0; i < 12; i++) {
            SdlRect row = { 12, 16 + i * 36, 196, 28 };
            SDL_SetRenderDrawColor(ren, i == 0 ? 45 : 30, i == 0 ? 45 : 30, i == 0 ? 50 : 34, 255);
            SDL_RenderFillRect(ren, &row);
        }
        SdlRect editor = { 236, 16, 548, 488 };
        SDL_SetRenderDrawColor(ren, 20, 20, 23, 255);
        SDL_RenderFillRect(ren, &editor);
        SDL_RenderPresent(ren);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("SDL2_C_BENCH_OK %d\n", frames);
    return 0;
}
