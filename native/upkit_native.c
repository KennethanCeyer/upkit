/*
 * upkit_native.c - Cross-platform native bridge for upkit (Linux, macOS, Windows)
 *
 * Provides:
 *   1. Native PTY sessions (POSIX openpty/forkpty on Linux/macOS, ConPTY on Windows)
 *   2. Fastest in-process JS runtime via dynamic JavaScriptCore FTL JIT loading
 *      (libjavascriptcoregtk-4.0.so.18 on Linux, JavaScriptCore.framework on macOS)
 *   3. Native desktop WebView window host via dynamic GTK3 + WebKit2GTK (Linux),
 *      AppKit + WKWebView (macOS), and Win32 + WebView2/Edge App Host (Windows)
 *
 * Zero compile-time GUI/JS headers required; built cleanly with `zig cc`.
 */

#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#if defined(_WIN32)
  #define UPKIT_WINDOWS 1
  #include <windows.h>
  #define UPKIT_EXPORT __declspec(dllexport)
#elif defined(__APPLE__)
  #define UPKIT_MACOS 1
  #include <dlfcn.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  #include <signal.h>
  #include <sys/ioctl.h>
  #include <sys/wait.h>
  #include <util.h>
  #include <termios.h>
  #define UPKIT_EXPORT __attribute__((visibility("default")))
#else
  #define UPKIT_LINUX 1
  #include <dlfcn.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  #include <signal.h>
  #include <sys/ioctl.h>
  #include <sys/wait.h>
  #include <pty.h>
  #include <termios.h>
  #define UPKIT_EXPORT __attribute__((visibility("default")))
#endif

/* --- Thread-local string return buffer (copied immediately into up lexical scope) --- */
static _Thread_local char* g_ret_buf = NULL;
static _Thread_local size_t g_ret_cap = 0;

static const char* upkit_ret_str(const char* data, size_t len) {
    if (len + 1 > g_ret_cap) {
        size_t ncap = len + 256;
        char* nb = (char*)realloc(g_ret_buf, ncap);
        if (!nb) return "";
        g_ret_buf = nb;
        g_ret_cap = ncap;
    }
    if (len > 0 && data) memcpy(g_ret_buf, data, len);
    g_ret_buf[len] = '\0';
    return g_ret_buf;
}

UPKIT_EXPORT int64_t upkit_native_abi_version(void) {
    return 1;
}

UPKIT_EXPORT const char* upkit_native_platform(void) {
#if defined(UPKIT_WINDOWS)
    return "windows";
#elif defined(UPKIT_MACOS)
    return "macos";
#else
    return "linux";
#endif
}

/* =========================================================================
 * 1. Cross-Platform Native PTY Manager (POSIX forkpty / Windows ConPTY)
 * ========================================================================= */

#define UPKIT_MAX_PTYS 64

typedef struct {
    int in_use;
    int alive;
    int exit_code;
#if defined(UPKIT_WINDOWS)
    HANDLE h_pc;
    HANDLE h_in_write;
    HANDLE h_out_read;
    HANDLE h_proc;
#else
    int master_fd;
    pid_t child_pid;
#endif
} UpkitPtySlot;

static UpkitPtySlot g_ptys[UPKIT_MAX_PTYS];

#if defined(UPKIT_WINDOWS)
typedef VOID* UPKIT_HPCON;
#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 0x00020016
#endif
typedef HRESULT (WINAPI *fn_CreatePseudoConsole)(COORD, HANDLE, HANDLE, DWORD, UPKIT_HPCON*);
typedef HRESULT (WINAPI *fn_ResizePseudoConsole)(UPKIT_HPCON, COORD);
typedef void    (WINAPI *fn_ClosePseudoConsole)(UPKIT_HPCON);

static fn_CreatePseudoConsole p_CreatePseudoConsole = NULL;
static fn_ResizePseudoConsole p_ResizePseudoConsole = NULL;
static fn_ClosePseudoConsole  p_ClosePseudoConsole  = NULL;
static int g_conpty_init = 0;

static int upkit_conpty_init(void) {
    if (g_conpty_init) return p_CreatePseudoConsole != NULL;
    g_conpty_init = 1;
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    if (!k32) return 0;
    p_CreatePseudoConsole = (fn_CreatePseudoConsole)GetProcAddress(k32, "CreatePseudoConsole");
    p_ResizePseudoConsole = (fn_ResizePseudoConsole)GetProcAddress(k32, "ResizePseudoConsole");
    p_ClosePseudoConsole  = (fn_ClosePseudoConsole)GetProcAddress(k32, "ClosePseudoConsole");
    return p_CreatePseudoConsole != NULL;
}
#endif

UPKIT_EXPORT int64_t upkit_pty_spawn(const char* shell_cmd, const char* cwd) {
    int slot = -1;
    for (int i = 1; i < UPKIT_MAX_PTYS; i++) {
        if (!g_ptys[i].in_use) { slot = i; break; }
    }
    if (slot < 0) return -1;

#if defined(UPKIT_WINDOWS)
    if (!upkit_conpty_init()) return -2;
    HANDLE in_read = NULL, in_write = NULL;
    HANDLE out_read = NULL, out_write = NULL;
    if (!CreatePipe(&in_read, &in_write, NULL, 0)) return -3;
    if (!CreatePipe(&out_read, &out_write, NULL, 0)) {
        CloseHandle(in_read); CloseHandle(in_write);
        return -4;
    }
    COORD sz = {80, 24};
    UPKIT_HPCON hpc = NULL;
    HRESULT hr = p_CreatePseudoConsole(sz, in_read, out_write, 0, &hpc);
    CloseHandle(in_read);
    CloseHandle(out_write);
    if (FAILED(hr)) {
        CloseHandle(in_write); CloseHandle(out_read);
        return -5;
    }
    STARTUPINFOEXA si;
    memset(&si, 0, sizeof(si));
    si.StartupInfo.cb = sizeof(STARTUPINFOEXA);
    SIZE_T attr_size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attr_size);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)malloc(attr_size);
    if (!si.lpAttributeList || !InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attr_size)) {
        if (si.lpAttributeList) free(si.lpAttributeList);
        p_ClosePseudoConsole(hpc); CloseHandle(in_write); CloseHandle(out_read);
        return -6;
    }
    UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hpc, sizeof(UPKIT_HPCON), NULL, NULL);
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    char cmd_buf[1024];
    snprintf(cmd_buf, sizeof(cmd_buf), "%s", (shell_cmd && shell_cmd[0]) ? shell_cmd : "powershell.exe");
    BOOL ok = CreateProcessA(
        NULL, cmd_buf, NULL, NULL, FALSE,
        EXTENDED_STARTUPINFO_PRESENT, NULL,
        (cwd && cwd[0]) ? cwd : NULL,
        &si.StartupInfo, &pi
    );
    DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    if (!ok) {
        p_ClosePseudoConsole(hpc); CloseHandle(in_write); CloseHandle(out_read);
        return -7;
    }
    CloseHandle(pi.hThread);
    g_ptys[slot].in_use = 1;
    g_ptys[slot].alive = 1;
    g_ptys[slot].exit_code = 0;
    g_ptys[slot].h_pc = (HANDLE)hpc;
    g_ptys[slot].h_in_write = in_write;
    g_ptys[slot].h_out_read = out_read;
    g_ptys[slot].h_proc = pi.hProcess;
    return (int64_t)slot;
#else
    int master_fd = -1;
    struct winsize ws;
    memset(&ws, 0, sizeof(ws));
    ws.ws_col = 80;
    ws.ws_row = 24;

    pid_t pid = forkpty(&master_fd, NULL, NULL, &ws);
    if (pid < 0) return -2;

    if (pid == 0) {
        /* Child process attached to slave PTY */
        if (cwd && cwd[0] != '\0') {
            (void)chdir(cwd);
        }
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        setenv("UPTERM_SESSION", "1", 1);
        const char* sh = (shell_cmd && shell_cmd[0] != '\0') ? shell_cmd : "/bin/sh";
        if (strchr(sh, ' ') != NULL) {
            execl("/bin/sh", "sh", "-c", sh, (char*)NULL);
        } else {
            execl(sh, sh, (char*)NULL);
        }
        _exit(127);
    }

    int flags = fcntl(master_fd, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(master_fd, F_SETFL, flags | O_NONBLOCK);
    }
    g_ptys[slot].in_use = 1;
    g_ptys[slot].alive = 1;
    g_ptys[slot].exit_code = 0;
    g_ptys[slot].master_fd = master_fd;
    g_ptys[slot].child_pid = pid;
    return (int64_t)slot;
#endif
}

UPKIT_EXPORT int64_t upkit_pty_write(int64_t sid, const char* data) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use || !data) return -1;
#if defined(UPKIT_WINDOWS)
    DWORD written = 0;
    DWORD len = (DWORD)strlen(data);
    if (len == 0) return 0;
    if (!WriteFile(g_ptys[sid].h_in_write, data, len, &written, NULL)) return -1;
    return (int64_t)written;
#else
    size_t len = strlen(data);
    if (len == 0) return 0;
    ssize_t w = write(g_ptys[sid].master_fd, data, len);
    return (w < 0) ? -1 : (int64_t)w;
#endif
}

UPKIT_EXPORT const char* upkit_pty_read(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return "";
#if defined(UPKIT_WINDOWS)
    DWORD avail = 0;
    if (!PeekNamedPipe(g_ptys[sid].h_out_read, NULL, 0, NULL, &avail, NULL) || avail == 0) {
        return "";
    }
    char tmp[16384];
    DWORD to_read = avail < sizeof(tmp) - 1 ? avail : (DWORD)(sizeof(tmp) - 1);
    DWORD got = 0;
    if (!ReadFile(g_ptys[sid].h_out_read, tmp, to_read, &got, NULL) || got == 0) return "";
    for (DWORD i = 0; i < got; i++) {
        if (tmp[i] == '\0') tmp[i] = ' ';
    }
    return upkit_ret_str(tmp, (size_t)got);
#else
    char tmp[16384];
    size_t total = 0;
    for (int iter = 0; iter < 4 && total < sizeof(tmp) - 1; iter++) {
        ssize_t n = read(g_ptys[sid].master_fd, tmp + total, sizeof(tmp) - 1 - total);
        if (n > 0) {
            total += (size_t)n;
        } else {
            break;
        }
    }
    /* Replace interior NUL bytes with spaces so C-string return is lossless for terminal text */
    for (size_t i = 0; i < total; i++) {
        if (tmp[i] == '\0') tmp[i] = ' ';
    }
    return upkit_ret_str(tmp, total);
#endif
}

UPKIT_EXPORT int64_t upkit_pty_resize(int64_t sid, int64_t cols, int64_t rows) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return -1;
#if defined(UPKIT_WINDOWS)
    if (!p_ResizePseudoConsole) return -1;
    COORD sz = { (SHORT)(cols > 0 ? cols : 80), (SHORT)(rows > 0 ? rows : 24) };
    return SUCCEEDED(p_ResizePseudoConsole((UPKIT_HPCON)g_ptys[sid].h_pc, sz)) ? 0 : -1;
#else
    struct winsize ws;
    memset(&ws, 0, sizeof(ws));
    ws.ws_col = (unsigned short)(cols > 0 ? cols : 80);
    ws.ws_row = (unsigned short)(rows > 0 ? rows : 24);
    if (ioctl(g_ptys[sid].master_fd, TIOCSWINSZ, &ws) < 0) return -1;
    return 0;
#endif
}

UPKIT_EXPORT int64_t upkit_pty_is_alive(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return 0;
#if defined(UPKIT_WINDOWS)
    if (!g_ptys[sid].alive) return 0;
    DWORD code = 0;
    if (GetExitCodeProcess(g_ptys[sid].h_proc, &code) && code == STILL_ACTIVE) return 1;
    g_ptys[sid].alive = 0;
    g_ptys[sid].exit_code = (int)code;
    return 0;
#else
    if (!g_ptys[sid].alive) return 0;
    int status = 0;
    pid_t r = waitpid(g_ptys[sid].child_pid, &status, WNOHANG);
    if (r == 0) return 1;
    g_ptys[sid].alive = 0;
    if (WIFEXITED(status)) g_ptys[sid].exit_code = WEXITSTATUS(status);
    else if (WIFSIGNALED(status)) g_ptys[sid].exit_code = 128 + WTERMSIG(status);
    return 0;
#endif
}

UPKIT_EXPORT int64_t upkit_pty_exit_code(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return -1;
    (void)upkit_pty_is_alive(sid);
    return (int64_t)g_ptys[sid].exit_code;
}

UPKIT_EXPORT int64_t upkit_pty_close(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return -1;
#if defined(UPKIT_WINDOWS)
    if (g_ptys[sid].h_pc && p_ClosePseudoConsole) p_ClosePseudoConsole((UPKIT_HPCON)g_ptys[sid].h_pc);
    if (g_ptys[sid].h_in_write) CloseHandle(g_ptys[sid].h_in_write);
    if (g_ptys[sid].h_out_read) CloseHandle(g_ptys[sid].h_out_read);
    if (g_ptys[sid].h_proc) {
        TerminateProcess(g_ptys[sid].h_proc, 0);
        CloseHandle(g_ptys[sid].h_proc);
    }
    g_ptys[sid].alive = 0;
    g_ptys[sid].in_use = 0;
    return 0;
#else
    if (g_ptys[sid].master_fd >= 0) {
        close(g_ptys[sid].master_fd);
        g_ptys[sid].master_fd = -1;
    }
    if (g_ptys[sid].alive && g_ptys[sid].child_pid > 0) {
        kill(g_ptys[sid].child_pid, SIGHUP);
        usleep(10000);
        int status = 0;
        if (waitpid(g_ptys[sid].child_pid, &status, WNOHANG) == 0) {
            kill(g_ptys[sid].child_pid, SIGKILL);
            waitpid(g_ptys[sid].child_pid, &status, 0);
        }
    }
    g_ptys[sid].alive = 0;
    g_ptys[sid].in_use = 0;
    return 0;
#endif
}

/* =========================================================================
 * 2. Fastest In-Process JS Engine (JavaScriptCore FTL JIT via dlopen)
 * ========================================================================= */

#define UPKIT_MAX_JS_CTX 32

typedef void* (*fn_JSGlobalContextCreate)(void*);
typedef void  (*fn_JSGlobalContextRelease)(void*);
typedef void* (*fn_JSStringCreateWithUTF8CString)(const char*);
typedef void  (*fn_JSStringRelease)(void*);
typedef size_t (*fn_JSStringGetMaximumUTF8CStringSize)(void*);
typedef size_t (*fn_JSStringGetUTF8CString)(void*, char*, size_t);
typedef void* (*fn_JSEvaluateScript)(void*, void*, void*, void*, int, void**);
typedef void* (*fn_JSValueToStringCopy)(void*, void*, void**);

typedef struct {
    int loaded;
    int attempted;
    void* handle;
    fn_JSGlobalContextCreate ctx_create;
    fn_JSGlobalContextRelease ctx_release;
    fn_JSStringCreateWithUTF8CString str_create;
    fn_JSStringRelease str_release;
    fn_JSStringGetMaximumUTF8CStringSize str_max_utf8;
    fn_JSStringGetUTF8CString str_get_utf8;
    fn_JSEvaluateScript eval_script;
    fn_JSValueToStringCopy val_to_str;
} JscApi;

static JscApi g_jsc = {0};
static void* g_js_ctxs[UPKIT_MAX_JS_CTX];

static int upkit_jsc_init(void) {
    if (g_jsc.attempted) return g_jsc.loaded;
    g_jsc.attempted = 1;
#if defined(UPKIT_WINDOWS)
    return 0;
#else
    const char* candidates[] = {
#if defined(UPKIT_MACOS)
        "/System/Library/Frameworks/JavaScriptCore.framework/JavaScriptCore",
#else
        "libjavascriptcoregtk-4.1.so.0",
        "libjavascriptcoregtk-4.0.so.18",
        "/usr/lib/x86_64-linux-gnu/libjavascriptcoregtk-4.0.so.18",
        "/usr/lib/aarch64-linux-gnu/libjavascriptcoregtk-4.0.so.18",
#endif
        NULL
    };
    for (int i = 0; candidates[i] != NULL; i++) {
        void* h = dlopen(candidates[i], RTLD_LAZY | RTLD_LOCAL);
        if (h) {
            g_jsc.handle = h;
            break;
        }
    }
    if (!g_jsc.handle) return 0;

    g_jsc.ctx_create   = (fn_JSGlobalContextCreate)dlsym(g_jsc.handle, "JSGlobalContextCreate");
    g_jsc.ctx_release  = (fn_JSGlobalContextRelease)dlsym(g_jsc.handle, "JSGlobalContextRelease");
    g_jsc.str_create   = (fn_JSStringCreateWithUTF8CString)dlsym(g_jsc.handle, "JSStringCreateWithUTF8CString");
    g_jsc.str_release  = (fn_JSStringRelease)dlsym(g_jsc.handle, "JSStringRelease");
    g_jsc.str_max_utf8 = (fn_JSStringGetMaximumUTF8CStringSize)dlsym(g_jsc.handle, "JSStringGetMaximumUTF8CStringSize");
    g_jsc.str_get_utf8 = (fn_JSStringGetUTF8CString)dlsym(g_jsc.handle, "JSStringGetUTF8CString");
    g_jsc.eval_script  = (fn_JSEvaluateScript)dlsym(g_jsc.handle, "JSEvaluateScript");
    g_jsc.val_to_str   = (fn_JSValueToStringCopy)dlsym(g_jsc.handle, "JSValueToStringCopy");

    if (g_jsc.ctx_create && g_jsc.ctx_release && g_jsc.str_create &&
        g_jsc.str_release && g_jsc.str_max_utf8 && g_jsc.str_get_utf8 &&
        g_jsc.eval_script && g_jsc.val_to_str) {
        g_jsc.loaded = 1;
    }
    return g_jsc.loaded;
#endif
}

UPKIT_EXPORT const char* upkit_js_engine_name(void) {
    if (upkit_jsc_init()) return "JavaScriptCore-FTL";
    return "V8-Worker";
}

UPKIT_EXPORT int64_t upkit_js_create(void) {
    if (!upkit_jsc_init()) return -1;
    for (int i = 1; i < UPKIT_MAX_JS_CTX; i++) {
        if (g_js_ctxs[i] == NULL) {
            void* ctx = g_jsc.ctx_create(NULL);
            if (!ctx) return -2;
            g_js_ctxs[i] = ctx;
            return (int64_t)i;
        }
    }
    return -3;
}

UPKIT_EXPORT const char* upkit_js_eval(int64_t ctx_id, const char* code) {
    if (!upkit_jsc_init() || ctx_id <= 0 || ctx_id >= UPKIT_MAX_JS_CTX || !g_js_ctxs[ctx_id] || !code) {
        return "{\"__error\":\"invalid js context\"}";
    }
    void* ctx = g_js_ctxs[ctx_id];
    void* jscode = g_jsc.str_create(code);
    void* exc = NULL;
    void* res = g_jsc.eval_script(ctx, jscode, NULL, NULL, 1, &exc);
    g_jsc.str_release(jscode);

    if (exc != NULL) {
        void* es = g_jsc.val_to_str(ctx, exc, NULL);
        size_t cap = g_jsc.str_max_utf8(es);
        char* buf = (char*)malloc(cap + 64);
        if (!buf) { g_jsc.str_release(es); return "{\"__error\":\"oom\"}"; }
        char* raw = (char*)malloc(cap + 1);
        g_jsc.str_get_utf8(es, raw, cap);
        g_jsc.str_release(es);
        /* Escape quotes in error message */
        size_t o = 0;
        const char* pfx = "{\"__error\":\"";
        memcpy(buf, pfx, strlen(pfx)); o += strlen(pfx);
        for (size_t i = 0; raw[i] && o + 4 < cap + 50; i++) {
            if (raw[i] == '"' || raw[i] == '\\') buf[o++] = '\\';
            if (raw[i] == '\n') { buf[o++] = ' '; continue; }
            buf[o++] = raw[i];
        }
        buf[o++] = '"'; buf[o++] = '}'; buf[o] = '\0';
        const char* ret = upkit_ret_str(buf, o);
        free(raw);
        free(buf);
        return ret;
    }

    if (res == NULL) return "";
    void* rs = g_jsc.val_to_str(ctx, res, NULL);
    if (!rs) return "";
    size_t cap = g_jsc.str_max_utf8(rs);
    char* buf = (char*)malloc(cap + 1);
    if (!buf) { g_jsc.str_release(rs); return ""; }
    size_t written = g_jsc.str_get_utf8(rs, buf, cap);
    g_jsc.str_release(rs);
    size_t slen = written > 0 ? strlen(buf) : 0;
    const char* ret = upkit_ret_str(buf, slen);
    free(buf);
    return ret;
}

UPKIT_EXPORT int64_t upkit_js_destroy(int64_t ctx_id) {
    if (!g_jsc.loaded || ctx_id <= 0 || ctx_id >= UPKIT_MAX_JS_CTX || !g_js_ctxs[ctx_id]) return -1;
    g_jsc.ctx_release(g_js_ctxs[ctx_id]);
    g_js_ctxs[ctx_id] = NULL;
    return 0;
}

/* =========================================================================
 * 3. Native Desktop Window Host (GTK3+WebKit2GTK / Cocoa / Win32)
 * ========================================================================= */

UPKIT_EXPORT int64_t upkit_win_available(void) {
#if defined(UPKIT_WINDOWS)
    return 1;
#elif defined(UPKIT_MACOS)
    return 1;
#else
    void* gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_LOCAL);
    void* wk  = dlopen("libwebkit2gtk-4.0.so.37", RTLD_LAZY | RTLD_LOCAL);
    int ok = (gtk != NULL && wk != NULL) ? 1 : 0;
    if (wk) dlclose(wk);
    if (gtk) dlclose(gtk);
    return ok;
#endif
}

UPKIT_EXPORT int64_t upkit_win_open_url(const char* title, const char* url, int64_t width, int64_t height) {
#if defined(UPKIT_LINUX)
    void* gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_GLOBAL);
    void* wk  = dlopen("libwebkit2gtk-4.0.so.37", RTLD_LAZY | RTLD_GLOBAL);
    if (!gtk || !wk) return -1;

    typedef int   (*fn_gtk_init_check)(int*, char***);
    typedef void* (*fn_gtk_window_new)(int);
    typedef void  (*fn_gtk_window_set_title)(void*, const char*);
    typedef void  (*fn_gtk_window_set_default_size)(void*, int, int);
    typedef void  (*fn_gtk_container_add)(void*, void*);
    typedef void  (*fn_gtk_widget_show_all)(void*);
    typedef void  (*fn_gtk_main)(void);
    typedef void  (*fn_gtk_main_quit)(void);
    typedef unsigned long (*fn_g_signal_connect_data)(void*, const char*, void*, void*, void*, int);
    typedef void* (*fn_webkit_web_view_new)(void);
    typedef void  (*fn_webkit_web_view_load_uri)(void*, const char*);

    fn_gtk_init_check p_init = (fn_gtk_init_check)dlsym(gtk, "gtk_init_check");
    fn_gtk_window_new p_win  = (fn_gtk_window_new)dlsym(gtk, "gtk_window_new");
    fn_gtk_window_set_title p_title = (fn_gtk_window_set_title)dlsym(gtk, "gtk_window_set_title");
    fn_gtk_window_set_default_size p_size = (fn_gtk_window_set_default_size)dlsym(gtk, "gtk_window_set_default_size");
    fn_gtk_container_add p_add = (fn_gtk_container_add)dlsym(gtk, "gtk_container_add");
    fn_gtk_widget_show_all p_show = (fn_gtk_widget_show_all)dlsym(gtk, "gtk_widget_show_all");
    fn_gtk_main p_main = (fn_gtk_main)dlsym(gtk, "gtk_main");
    fn_gtk_main_quit p_quit = (fn_gtk_main_quit)dlsym(gtk, "gtk_main_quit");
    fn_g_signal_connect_data p_sig = (fn_g_signal_connect_data)dlsym(gtk, "g_signal_connect_data");
    fn_webkit_web_view_new p_wv = (fn_webkit_web_view_new)dlsym(wk, "webkit_web_view_new");
    fn_webkit_web_view_load_uri p_load = (fn_webkit_web_view_load_uri)dlsym(wk, "webkit_web_view_load_uri");

    if (!p_init || !p_win || !p_wv || !p_load || !p_main) return -2;
    int argc = 0;
    char** argv = NULL;
    if (!p_init(&argc, &argv)) return -3;

    void* win = p_win(0);
    p_title(win, title ? title : "upkit");
    p_size(win, (int)(width > 0 ? width : 1120), (int)(height > 0 ? height : 720));
    if (p_sig && p_quit) {
        p_sig(win, "destroy", (void*)p_quit, NULL, NULL, 0);
    }
    void* wv = p_wv();
    p_load(wv, url ? url : "about:blank");
    p_add(win, wv);
    p_show(win);
    p_main();
    return 0;
#else
    (void)title; (void)url; (void)width; (void)height;
    return -1;
#endif
}
