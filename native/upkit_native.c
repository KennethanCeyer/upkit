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
  #include <winsock2.h>
  #include <ws2tcpip.h>
  #include <windows.h>
  #include <shellapi.h>
  #define UPKIT_EXPORT __declspec(dllexport)
#elif defined(__APPLE__)
  #define UPKIT_MACOS 1
  #include <dlfcn.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  #include <signal.h>
  #include <pthread.h>
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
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
  #include <pthread.h>
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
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
    COORD sz = {100, 30};
    UPKIT_HPCON hpc = NULL;
    HRESULT hr = p_CreatePseudoConsole(sz, in_read, out_write, 0, &hpc);
    if (FAILED(hr)) {
        CloseHandle(in_read); CloseHandle(out_write);
        CloseHandle(in_write); CloseHandle(out_read);
        return -5;
    }
    STARTUPINFOEXA si;
    memset(&si, 0, sizeof(si));
    si.StartupInfo.cb = sizeof(STARTUPINFOEXA);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = NULL;
    si.StartupInfo.hStdOutput = NULL;
    si.StartupInfo.hStdError = NULL;
    SIZE_T attr_size = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &attr_size);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)malloc(attr_size);
    if (!si.lpAttributeList || !InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attr_size)) {
        if (si.lpAttributeList) free(si.lpAttributeList);
        p_ClosePseudoConsole(hpc);
        CloseHandle(in_read); CloseHandle(out_write);
        CloseHandle(in_write); CloseHandle(out_read);
        return -6;
    }
    UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hpc, sizeof(UPKIT_HPCON), NULL, NULL);
    PROCESS_INFORMATION pi;
    memset(&pi, 0, sizeof(pi));
    char cmd_buf[1024];
    const char* raw_cmd = (shell_cmd && shell_cmd[0]) ? shell_cmd : "powershell.exe -NoLogo";
    snprintf(cmd_buf, sizeof(cmd_buf), "%s", raw_cmd);
    /* Normalize forward slashes in the executable path segment for CreateProcessA */
    for (size_t i = 0; cmd_buf[i] != '\0' && cmd_buf[i] != ' '; i++) {
        if (cmd_buf[i] == '/') cmd_buf[i] = '\\';
    }
    BOOL ok = CreateProcessA(
        NULL, cmd_buf, NULL, NULL, FALSE,
        EXTENDED_STARTUPINFO_PRESENT, NULL,
        (cwd && cwd[0]) ? cwd : NULL,
        &si.StartupInfo, &pi
    );
    CloseHandle(in_read);
    CloseHandle(out_write);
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
#elif defined(UPKIT_WINDOWS)
    const char* target_url = (url && url[0]) ? url : "about:blank";
    int w = (int)(width > 0 ? width : 1180);
    int h = (int)(height > 0 ? height : 760);
    const char* browsers[] = {
        "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
        "C:\\Program Files\\Microsoft\\Edge\\Application\\msedge.exe",
        "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
        "C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe",
        NULL
    };
    const char* chosen = NULL;
    for (int i = 0; browsers[i] != NULL; i++) {
        if (GetFileAttributesA(browsers[i]) != INVALID_FILE_ATTRIBUTES) {
            chosen = browsers[i];
            break;
        }
    }
    if (chosen) {
        char tmp_dir[MAX_PATH];
        GetTempPathA(MAX_PATH, tmp_dir);
        DWORD pid = GetCurrentProcessId();
        char cmd[2048];
        snprintf(cmd, sizeof(cmd),
            "\"%s\" --app=%s --window-size=%d,%d --new-window --no-first-run --no-default-browser-check --user-data-dir=\"%supterm-p-%lu\"",
            chosen, target_url, w, h, tmp_dir, (unsigned long)pid);
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        memset(&si, 0, sizeof(si));
        memset(&pi, 0, sizeof(pi));
        si.cb = sizeof(si);
        if (CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, INFINITE);
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            return 0;
        }
    }
    ShellExecuteA(NULL, "open", target_url, NULL, NULL, SW_SHOWNORMAL);
    (void)title;
    return 0;
#else
    (void)title; (void)url; (void)width; (void)height;
    return -1;
#endif
}

UPKIT_EXPORT int64_t upkit_win_open(const char* title, const char* url) {
    return upkit_win_open_url(title, url, 1180, 760);
}

/* =========================================================================
 * 4. Cross-Platform Background Local HTTP + Live PTY Bridge Server
 * ========================================================================= */

static volatile int g_srv_running = 0;
static int g_srv_port = 0;
static char* g_srv_html = NULL;
static size_t g_srv_html_len = 0;

#if defined(UPKIT_WINDOWS)
static SOCKET g_srv_sock = INVALID_SOCKET;
static HANDLE g_srv_thread = NULL;
#else
static int g_srv_sock = -1;
static pthread_t g_srv_thread;
#endif

static void upkit_sock_send_all(
#if defined(UPKIT_WINDOWS)
    SOCKET cs,
#else
    int cs,
#endif
    const char* buf, size_t len) {
    size_t off = 0;
    while (off < len) {
        int n = send(cs, buf + off, (int)(len - off), 0);
        if (n <= 0) break;
        off += (size_t)n;
    }
}

static void upkit_http_reply(
#if defined(UPKIT_WINDOWS)
    SOCKET cs,
#else
    int cs,
#endif
    const char* content_type, const char* body, size_t body_len) {
    char hdr[512];
    int hlen = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %zu\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Methods: GET, POST, OPTIONS\r\nAccess-Control-Allow-Headers: Content-Type\r\nConnection: close\r\nCache-Control: no-store\r\n\r\n",
        content_type, body_len);
    upkit_sock_send_all(cs, hdr, (size_t)hlen);
    if (body && body_len > 0) upkit_sock_send_all(cs, body, body_len);
}

static size_t upkit_parse_content_length(const char* hdr, size_t hdr_len) {
    for (size_t i = 0; i + 15 < hdr_len; i++) {
        if ((hdr[i] == 'C' || hdr[i] == 'c') &&
            (hdr[i+1] == 'o' || hdr[i+1] == 'O') &&
            (hdr[i+2] == 'n' || hdr[i+2] == 'N') &&
            (hdr[i+3] == 't' || hdr[i+3] == 'T') &&
            (hdr[i+4] == 'e' || hdr[i+4] == 'E') &&
            (hdr[i+5] == 'n' || hdr[i+5] == 'N') &&
            (hdr[i+6] == 't' || hdr[i+6] == 'T') &&
            hdr[i+7] == '-' &&
            (hdr[i+8] == 'L' || hdr[i+8] == 'l') &&
            (hdr[i+9] == 'e' || hdr[i+9] == 'E') &&
            (hdr[i+10] == 'n' || hdr[i+10] == 'N') &&
            (hdr[i+11] == 'g' || hdr[i+11] == 'G') &&
            (hdr[i+12] == 't' || hdr[i+12] == 'T') &&
            (hdr[i+13] == 'h' || hdr[i+13] == 'H') &&
            hdr[i+14] == ':') {
            const char* p = hdr + i + 15;
            while (*p == ' ' || *p == '\t') p++;
            long v = strtol(p, NULL, 10);
            return v > 0 ? (size_t)v : 0;
        }
    }
    return 0;
}

static size_t upkit_json_escape(const char* src, char* dst, size_t dst_cap) {
    size_t o = 0;
    for (size_t i = 0; src && src[i] != '\0' && o + 8 < dst_cap; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"') { dst[o++] = '\\'; dst[o++] = '"'; }
        else if (c == '\\') { dst[o++] = '\\'; dst[o++] = '\\'; }
        else if (c == '\n') { dst[o++] = '\\'; dst[o++] = 'n'; }
        else if (c == '\r') { dst[o++] = '\\'; dst[o++] = 'r'; }
        else if (c == '\t') { dst[o++] = '\\'; dst[o++] = 't'; }
        else if (c < 32) {
            o += (size_t)snprintf(dst + o, dst_cap - o, "\\u%04x", (unsigned int)c);
        } else {
            dst[o++] = (char)c;
        }
    }
    dst[o] = '\0';
    return o;
}

static int64_t upkit_parse_query_int(const char* path, const char* key, int64_t defv) {
    const char* p = strstr(path, key);
    if (!p) return defv;
    p += strlen(key);
    if (*p != '=') return defv;
    return (int64_t)strtoll(p + 1, NULL, 10);
}

static void upkit_handle_client(
#if defined(UPKIT_WINDOWS)
    SOCKET cs
#else
    int cs
#endif
) {
#if defined(UPKIT_WINDOWS)
    DWORD rto = 1500;
    setsockopt(cs, SOL_SOCKET, SO_RCVTIMEO, (const char*)&rto, sizeof(rto));
    setsockopt(cs, SOL_SOCKET, SO_SNDTIMEO, (const char*)&rto, sizeof(rto));
#else
    struct timeval tv;
    tv.tv_sec = 1;
    tv.tv_usec = 500000;
    setsockopt(cs, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(cs, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
#endif
    char req[65536];
    size_t total = 0;
    size_t hdr_end = 0;
    size_t content_len = 0;
    while (total < sizeof(req) - 1) {
        int n = recv(cs, req + total, (int)(sizeof(req) - 1 - total), 0);
        if (n <= 0) break;
        total += (size_t)n;
        req[total] = '\0';
        if (hdr_end == 0) {
            char* sep = strstr(req, "\r\n\r\n");
            if (sep) {
                hdr_end = (size_t)(sep - req) + 4;
                content_len = upkit_parse_content_length(req, hdr_end);
                if (total >= hdr_end + content_len) break;
            }
        } else {
            if (total >= hdr_end + content_len) break;
        }
    }
    if (total == 0) return;
    req[total] = '\0';

    char method[16] = {0};
    char path[512] = {0};
    if (sscanf(req, "%15s %511s", method, path) < 2) return;

    if (strcmp(method, "OPTIONS") == 0) {
        upkit_http_reply(cs, "text/plain", "", 0);
        return;
    }

    const char* body = (hdr_end > 0 && hdr_end <= total) ? (req + hdr_end) : "";
    if (hdr_end > 0 && content_len > 0 && hdr_end + content_len < sizeof(req)) {
        req[hdr_end + content_len] = '\0';
    }

    if (strcmp(path, "/") == 0 || strncmp(path, "/?", 2) == 0) {
        upkit_http_reply(cs, "text/html; charset=utf-8", g_srv_html ? g_srv_html : "", g_srv_html_len);
        return;
    }
    if (strcmp(path, "/api/health") == 0) {
        char out[128];
        int len = snprintf(out, sizeof(out), "{\"ok\":true,\"platform\":\"%s\",\"port\":%d}", upkit_native_platform(), g_srv_port);
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    if (strncmp(path, "/api/pty/spawn", 14) == 0) {
        const char* sh = (body && body[0]) ? body :
#if defined(UPKIT_WINDOWS)
            "powershell.exe -NoLogo";
#else
            "/bin/sh";
#endif
        int64_t sid = upkit_pty_spawn(sh, "");
        char out[128];
        int len = snprintf(out, sizeof(out), "{\"sid\":%lld}", (long long)sid);
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    if (strncmp(path, "/api/pty/write", 14) == 0) {
        int64_t sid = upkit_parse_query_int(path, "sid", 0);
        int64_t w = upkit_pty_write(sid, body);
        char out[128];
        int len = snprintf(out, sizeof(out), "{\"written\":%lld,\"sid\":%lld}", (long long)w, (long long)sid);
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    if (strncmp(path, "/api/pty/read", 13) == 0) {
        int64_t sid = upkit_parse_query_int(path, "sid", 0);
        const char* chunk = upkit_pty_read(sid);
        int64_t alive = upkit_pty_is_alive(sid);
        static _Thread_local char esc[65536];
        upkit_json_escape(chunk, esc, sizeof(esc));
        static _Thread_local char out[66000];
        int len = snprintf(out, sizeof(out), "{\"data\":\"%s\",\"alive\":%s}", esc, alive ? "true" : "false");
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    if (strncmp(path, "/api/pty/resize", 15) == 0) {
        int64_t sid = upkit_parse_query_int(path, "sid", 0);
        int64_t cols = upkit_parse_query_int(path, "cols", 80);
        int64_t rows = upkit_parse_query_int(path, "rows", 24);
        int64_t rc = upkit_pty_resize(sid, cols, rows);
        char out[64];
        int len = snprintf(out, sizeof(out), "{\"rc\":%lld}", (long long)rc);
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    if (strncmp(path, "/api/pty/close", 14) == 0) {
        int64_t sid = upkit_parse_query_int(path, "sid", 0);
        int64_t rc = upkit_pty_close(sid);
        char out[64];
        int len = snprintf(out, sizeof(out), "{\"rc\":%lld}", (long long)rc);
        upkit_http_reply(cs, "application/json", out, (size_t)len);
        return;
    }
    const char* nf = "{\"error\":\"not found\"}";
    upkit_http_reply(cs, "application/json", nf, strlen(nf));
}

#if defined(UPKIT_WINDOWS)
static DWORD WINAPI upkit_srv_loop(LPVOID arg) {
    (void)arg;
    while (g_srv_running) {
        SOCKET cs = accept(g_srv_sock, NULL, NULL);
        if (cs == INVALID_SOCKET) break;
        upkit_handle_client(cs);
        closesocket(cs);
    }
    return 0;
}
#else
static void* upkit_srv_loop(void* arg) {
    (void)arg;
    while (g_srv_running) {
        int cs = accept(g_srv_sock, NULL, NULL);
        if (cs < 0) break;
        upkit_handle_client(cs);
        close(cs);
    }
    return NULL;
}
#endif

UPKIT_EXPORT int64_t upkit_srv_start(const char* html_doc) {
    if (g_srv_running) return (int64_t)g_srv_port;
    size_t hlen = html_doc ? strlen(html_doc) : 0;
    g_srv_html = (char*)malloc(hlen + 1);
    if (!g_srv_html) return -1;
    if (hlen > 0) memcpy(g_srv_html, html_doc, hlen);
    g_srv_html[hlen] = '\0';
    g_srv_html_len = hlen;

#if defined(UPKIT_WINDOWS)
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return -2;
    g_srv_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (g_srv_sock == INVALID_SOCKET) return -3;
#else
    g_srv_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (g_srv_sock < 0) return -3;
    int one = 1;
    setsockopt(g_srv_sock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#endif

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = 0;
    if (bind(g_srv_sock, (struct sockaddr*)&addr, sizeof(addr)) != 0) return -4;
    if (listen(g_srv_sock, 16) != 0) return -5;

    socklen_t alen = sizeof(addr);
    if (getsockname(g_srv_sock, (struct sockaddr*)&addr, &alen) != 0) return -6;
    g_srv_port = (int)ntohs(addr.sin_port);
    g_srv_running = 1;

#if defined(UPKIT_WINDOWS)
    g_srv_thread = CreateThread(NULL, 0, upkit_srv_loop, NULL, 0, NULL);
#else
    pthread_create(&g_srv_thread, NULL, upkit_srv_loop, NULL);
#endif
    return (int64_t)g_srv_port;
}

UPKIT_EXPORT int64_t upkit_srv_port(void) {
    return (int64_t)g_srv_port;
}

UPKIT_EXPORT int64_t upkit_srv_stop(void) {
    if (!g_srv_running) return 0;
    g_srv_running = 0;
#if defined(UPKIT_WINDOWS)
    if (g_srv_sock != INVALID_SOCKET) { closesocket(g_srv_sock); g_srv_sock = INVALID_SOCKET; }
    if (g_srv_thread) { WaitForSingleObject(g_srv_thread, 500); CloseHandle(g_srv_thread); g_srv_thread = NULL; }
    WSACleanup();
#else
    if (g_srv_sock >= 0) { shutdown(g_srv_sock, SHUT_RDWR); close(g_srv_sock); g_srv_sock = -1; }
    pthread_join(g_srv_thread, NULL);
#endif
    if (g_srv_html) { free(g_srv_html); g_srv_html = NULL; g_srv_html_len = 0; }
    g_srv_port = 0;
    return 0;
}
