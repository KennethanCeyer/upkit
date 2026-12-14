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
  #include <shellapi.h>
  #include <tlhelp32.h>
  #define UPKIT_EXPORT __declspec(dllexport)
#elif defined(__APPLE__)
  #define UPKIT_MACOS 1
  #include <dlfcn.h>
  #include <unistd.h>
  #include <fcntl.h>
  #include <errno.h>
  #include <signal.h>
  #include <pthread.h>
  #include <sys/ioctl.h>
  #include <sys/stat.h>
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
  #include <sys/ioctl.h>
  #include <sys/stat.h>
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

#define UPKIT_MAX_PTYS 512

typedef struct {
    int in_use;
    int alive;
    int exit_code;
#if defined(UPKIT_WINDOWS)
    HANDLE h_pc;
    HANDLE h_in_write;
    HANDLE h_out_read;
    HANDLE h_proc;
    HANDLE h_job;
    DWORD child_pid;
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

/* Recursively terminate all descendant processes of root_pid (fallback if nested Job Object fails) */
static void upkit_win_kill_tree(DWORD root_pid) {
    if (root_pid == 0) return;
    DWORD pids[64];
    int count = 0;
    pids[count++] = root_pid;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    for (int pass = 0; pass < 4; pass++) {
        int added = 0;
        PROCESSENTRY32 pe;
        memset(&pe, 0, sizeof(pe));
        pe.dwSize = sizeof(pe);
        if (Process32First(snap, &pe)) {
            do {
                if (pe.th32ProcessID == 0 || pe.th32ProcessID == root_pid) continue;
                int parent_match = 0, already = 0;
                for (int i = 0; i < count; i++) {
                    if (pids[i] == pe.th32ParentProcessID) parent_match = 1;
                    if (pids[i] == pe.th32ProcessID) already = 1;
                }
                if (parent_match && !already && count < 64) {
                    pids[count++] = pe.th32ProcessID;
                    added = 1;
                }
            } while (Process32Next(snap, &pe));
        }
        if (!added) break;
    }
    CloseHandle(snap);
    /* Terminate children first (reverse order), excluding root_pid which caller handles via h_proc */
    for (int i = count - 1; i >= 1; i--) {
        HANDLE hp = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, pids[i]);
        if (hp) {
            TerminateProcess(hp, 0);
            WaitForSingleObject(hp, 200);
            CloseHandle(hp);
        }
    }
}

static int upkit_win_count_procs_by_name(const char* exe_name) {
    if (!exe_name || !exe_name[0]) return 0;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    int total = 0;
    PROCESSENTRY32 pe;
    memset(&pe, 0, sizeof(pe));
    pe.dwSize = sizeof(pe);
    if (Process32First(snap, &pe)) {
        do {
            if (_stricmp(pe.szExeFile, exe_name) == 0) total++;
        } while (Process32Next(snap, &pe));
    }
    CloseHandle(snap);
    return total;
}

static BOOL CALLBACK upkit_win_err_child_cb(HWND ch, LPARAM lp) {
    int* found = (int*)lp;
    if (*found) return FALSE;
    wchar_t txt[256];
    txt[0] = 0;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(ch, WM_GETTEXT, 255, (LPARAM)txt, SMTO_ABORTIFHUNG | SMTO_BLOCK, 40, &res) && res > 0) {
        txt[res < 255 ? res : 255] = 0;
        if (wcsstr(txt, L"0xc0000142") || wcsstr(txt, L"0xC0000142")) {
            *found = 1;
            return FALSE;
        }
    }
    return TRUE;
}

static BOOL CALLBACK upkit_win_err_dlg_cb(HWND hwnd, LPARAM lp) {
    int* count = (int*)lp;
    if (!IsWindowVisible(hwnd)) return TRUE;
    wchar_t cls[64];
    if (GetClassNameW(hwnd, cls, 63) <= 0 || wcscmp(cls, L"#32770") != 0) return TRUE;
    int hit = 0;
    wchar_t title[256];
    title[0] = 0;
    DWORD_PTR res = 0;
    if (SendMessageTimeoutW(hwnd, WM_GETTEXT, 255, (LPARAM)title, SMTO_ABORTIFHUNG | SMTO_BLOCK, 40, &res) && res > 0) {
        title[res < 255 ? res : 255] = 0;
        if (wcsstr(title, L"wsl.exe") || wcsstr(title, L"0xc0000142") || wcsstr(title, L"0xC0000142")) {
            hit = 1;
        }
    }
    if (!hit) {
        EnumChildWindows(hwnd, upkit_win_err_child_cb, (LPARAM)&hit);
    }
    if (hit) (*count)++;
    return TRUE;
}

static int upkit_win_count_error_dialogs(void) {
    int count = 0;
    EnumWindows(upkit_win_err_dlg_cb, (LPARAM)&count);
    return count;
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
    /* Suppress Windows CSRSS 0xc0000142 modal error popups on rapid ConPTY close/exit */
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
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
    /* Create a Job Object with KILL_ON_JOB_CLOSE so child trees (e.g. wsl.exe helpers) never leak or trigger 0xc0000142 */
    HANDLE hjob = CreateJobObjectA(NULL, NULL);
    if (hjob) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli;
        memset(&jeli, 0, sizeof(jeli));
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(hjob, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
    }
    BOOL ok = CreateProcessA(
        NULL, cmd_buf, NULL, NULL, FALSE,
        EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED, NULL,
        (cwd && cwd[0]) ? cwd : NULL,
        &si.StartupInfo, &pi
    );
    CloseHandle(in_read);
    CloseHandle(out_write);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    if (!ok) {
        if (hjob) CloseHandle(hjob);
        p_ClosePseudoConsole(hpc); CloseHandle(in_write); CloseHandle(out_read);
        return -7;
    }
    if (hjob) {
        if (!AssignProcessToJobObject(hjob, pi.hProcess)) {
            CloseHandle(hjob);
            hjob = NULL;
        }
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    g_ptys[slot].in_use = 1;
    g_ptys[slot].alive = 1;
    g_ptys[slot].exit_code = 0;
    g_ptys[slot].h_pc = (HANDLE)hpc;
    g_ptys[slot].h_in_write = in_write;
    g_ptys[slot].h_out_read = out_read;
    g_ptys[slot].h_proc = pi.hProcess;
    g_ptys[slot].h_job = hjob;
    g_ptys[slot].child_pid = pi.dwProcessId;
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
        {
            const char* cur_lang = getenv("LANG");
            if (!cur_lang || !cur_lang[0] || strcmp(cur_lang, "C") == 0 || strcmp(cur_lang, "POSIX") == 0) {
                setenv("LANG", "C.UTF-8", 1);
            }
        }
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
    size_t len = strlen(data);
    if (len == 0) return 0;
    size_t total = 0;
    while (total < len) {
        DWORD chunk = (len - total) > 4096 ? 4096 : (DWORD)(len - total);
        DWORD written = 0;
        if (!WriteFile(g_ptys[sid].h_in_write, data + total, chunk, &written, NULL)) {
            return total > 0 ? (int64_t)total : -1;
        }
        if (written == 0) break;
        total += (size_t)written;
    }
    return (int64_t)total;
#else
    size_t len = strlen(data);
    if (len == 0) return 0;
    size_t total = 0;
    int retries = 0;
    while (total < len) {
        ssize_t w = write(g_ptys[sid].master_fd, data + total, len - total);
        if (w > 0) {
            total += (size_t)w;
            retries = 0;
        } else if (w < 0 && (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK)) {
            if (++retries > 200) break;
            usleep(1000);
        } else {
            return total > 0 ? (int64_t)total : -1;
        }
    }
    return (int64_t)total;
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

UPKIT_EXPORT int64_t upkit_pty_child_pid(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return 0;
    return (int64_t)g_ptys[sid].child_pid;
}

UPKIT_EXPORT int64_t upkit_pty_close(int64_t sid) {
    if (sid <= 0 || sid >= UPKIT_MAX_PTYS || !g_ptys[sid].in_use) return -1;
#if defined(UPKIT_WINDOWS)
    /* Terminate entire child process tree and wait for kernel exit BEFORE closing ConPTY
     * so attached children (e.g. wsl.exe helpers) never hit STATUS_DLL_INIT_FAILED (0xc0000142). */
    if (g_ptys[sid].h_job) {
        TerminateJobObject(g_ptys[sid].h_job, 0);
    }
    if (g_ptys[sid].child_pid != 0) {
        upkit_win_kill_tree(g_ptys[sid].child_pid);
    }
    if (g_ptys[sid].h_proc) {
        TerminateProcess(g_ptys[sid].h_proc, 0);
        WaitForSingleObject(g_ptys[sid].h_proc, 500);
        CloseHandle(g_ptys[sid].h_proc);
        g_ptys[sid].h_proc = NULL;
    }
    if (g_ptys[sid].h_job) {
        for (int wait_i = 0; wait_i < 100; wait_i++) {
            JOBOBJECT_BASIC_ACCOUNTING_INFORMATION acct;
            memset(&acct, 0, sizeof(acct));
            if (!QueryInformationJobObject(g_ptys[sid].h_job, JobObjectBasicAccountingInformation, &acct, sizeof(acct), NULL)) {
                break;
            }
            if (acct.ActiveProcesses == 0) break;
            Sleep(5);
        }
        CloseHandle(g_ptys[sid].h_job);
        g_ptys[sid].h_job = NULL;
    }
    if (g_ptys[sid].h_in_write) { CloseHandle(g_ptys[sid].h_in_write); g_ptys[sid].h_in_write = NULL; }
    if (g_ptys[sid].h_out_read) { CloseHandle(g_ptys[sid].h_out_read); g_ptys[sid].h_out_read = NULL; }
    if (g_ptys[sid].h_pc && p_ClosePseudoConsole) {
        p_ClosePseudoConsole((UPKIT_HPCON)g_ptys[sid].h_pc);
        g_ptys[sid].h_pc = NULL;
    }
    g_ptys[sid].child_pid = 0;
    g_ptys[sid].alive = 0;
    g_ptys[sid].in_use = 0;
    return 0;
#else
    if (g_ptys[sid].master_fd >= 0) {
        close(g_ptys[sid].master_fd);
        g_ptys[sid].master_fd = -1;
    }
    pid_t pid = g_ptys[sid].child_pid;
    if (pid > 0) {
        /* Signal the entire PTY session process group (-pid) so grandchild processes never leak */
        (void)kill(-pid, SIGHUP);
        (void)kill(-pid, SIGTERM);
        int status = 0;
        int reaped = (g_ptys[sid].alive == 0);
        for (int i = 0; i < 6; i++) {
            if (!reaped && waitpid(pid, &status, WNOHANG) > 0) reaped = 1;
            if (reaped && kill(-pid, 0) != 0) break;
            usleep(5000);
        }
        if (!reaped || kill(-pid, 0) == 0) {
            (void)kill(-pid, SIGKILL);
            (void)kill(pid, SIGKILL);
            if (!reaped) {
                (void)waitpid(pid, &status, 0);
            }
            for (int i = 0; i < 40 && kill(-pid, 0) == 0; i++) {
                usleep(5000);
            }
        }
    }
    g_ptys[sid].child_pid = 0;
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
 * 3. True Native In-Process Desktop GUI Runtime (Zero HTTP, Zero Browser)
 *    - Windows: Win32 NonClientIslandWindow + DWM + GDI + direct ConPTY
 *    - Linux:   GTK3 CSD Frameless + Cairo + direct forkpty
 * ========================================================================= */

#include "upkit_term_core.h"
#if defined(UPKIT_WINDOWS)
#include "upkit_win32_gui.h"
#elif defined(UPKIT_LINUX)
#include "upkit_linux_gui.h"
#endif

UPKIT_EXPORT int64_t upkit_win_available(void) {
#if defined(UPKIT_WINDOWS)
    return 1;
#elif defined(UPKIT_MACOS)
    return 1;
#else
    void* gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_LOCAL);
    void* cr  = dlopen("libcairo.so.2", RTLD_LAZY | RTLD_LOCAL);
    int ok = (gtk != NULL && cr != NULL) ? 1 : 0;
    if (cr) dlclose(cr);
    if (gtk) dlclose(gtk);
    return ok;
#endif
}

UPKIT_EXPORT int64_t upkit_app_reset(void) {
    up_app_shutdown_all();
    memset(&g_app, 0, sizeof(g_app));
    g_app.font_size = 13;
    g_app.last_time_bucket = -1;
    g_app.session_start_ms = up_now_ms();
    g_app.last_activity_ms = g_app.session_start_ms;
    g_app.cursor_blink_on = 1;
    g_app.guard_block_force = 1;
    g_app.guard_block_drop = 1;
    g_app.guard_block_network = 0;
    g_app.guard_allow_exec = 1;
    snprintf(g_app.agent_model_id, sizeof(g_app.agent_model_id), "%s", g_agent_models[0].id);
    return 0;
}

UPKIT_EXPORT int64_t upkit_app_set_cwd(const char* cwd) {
    if (cwd && cwd[0]) snprintf(g_app.initial_cwd, sizeof(g_app.initial_cwd), "%s", cwd);
    else g_app.initial_cwd[0] = '\0';
    return 0;
}

/* spec: "id|name|mode|bgCanvas|bgSubtle|bgElevated|bgActive|textPrimary|textSecondary|termBg|termFg" */
UPKIT_EXPORT int64_t upkit_app_add_theme(const char* spec) {
    if (!spec || g_app.theme_count >= UP_MAX_THEMES) return -1;
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", spec);
    char* parts[11] = {0};
    int np = 0;
    char* p = buf;
    parts[np++] = p;
    while (*p && np < 11) {
        if (*p == '|') { *p = '\0'; parts[np++] = p + 1; }
        p++;
    }
    if (np < 11) return -2;
    UpTheme* t = &g_app.themes[g_app.theme_count++];
    memset(t, 0, sizeof(*t));
    snprintf(t->id, sizeof(t->id), "%s", parts[0]);
    snprintf(t->name, sizeof(t->name), "%s", parts[1]);
    t->is_dark = (strcmp(parts[2], "light") != 0);
    t->bg_canvas      = up_parse_hex(parts[3], 0x0B0B0C);
    t->bg_subtle      = up_parse_hex(parts[4], 0x141416);
    t->bg_elevated    = up_parse_hex(parts[5], 0x1D1D20);
    t->bg_active      = up_parse_hex(parts[6], 0x27272B);
    t->text_primary   = up_parse_hex(parts[7], 0xF4F4F5);
    t->text_secondary = up_parse_hex(parts[8], 0xA1A1AA);
    t->term_bg        = up_parse_hex(parts[9], 0x0B0B0C);
    t->term_fg        = up_parse_hex(parts[10], 0xF4F4F5);
    return (int64_t)g_app.theme_count;
}

/* spec: "id|name|command|iconKind|isDefault" (iconKind: 0=term, 1=windows, 2=ubuntu, 3=zsh) */
UPKIT_EXPORT int64_t upkit_app_add_shell(const char* spec) {
    if (!spec || g_app.shell_count >= UP_MAX_SHELLS) return -1;
    char buf[1024];
    snprintf(buf, sizeof(buf), "%s", spec);
    char* parts[5] = {0};
    int np = 0;
    char* p = buf;
    parts[np++] = p;
    while (*p && np < 5) {
        if (*p == '|') { *p = '\0'; parts[np++] = p + 1; }
        p++;
    }
    if (np < 5) return -2;
    int idx = g_app.shell_count++;
    UpShell* s = &g_app.shells[idx];
    memset(s, 0, sizeof(*s));
    snprintf(s->id, sizeof(s->id), "%s", parts[0]);
    snprintf(s->name, sizeof(s->name), "%s", parts[1]);
    snprintf(s->command, sizeof(s->command), "%s", parts[2]);
    s->icon_kind = atoi(parts[3]);
    s->is_default = atoi(parts[4]);
    if (s->is_default) g_app.default_shell = idx;
    return (int64_t)g_app.shell_count;
}

UPKIT_EXPORT int64_t upkit_app_set_theme(const char* theme_id) {
    return up_select_theme_by_id(theme_id) ? 0 : -1;
}

UPKIT_EXPORT int64_t upkit_app_set_app_icon(int64_t preset, const char* custom_path) {
    g_app.app_icon_preset = (int)(preset >= 0 && preset <= 3 ? preset : 0);
    if (custom_path && custom_path[0]) {
        snprintf(g_app.custom_icon_path, sizeof(g_app.custom_icon_path), "%s", custom_path);
    } else {
        g_app.custom_icon_path[0] = '\0';
    }
    return 0;
}

UPKIT_EXPORT int64_t upkit_app_set_config_path(const char* cfg_path) {
    if (cfg_path && cfg_path[0]) snprintf(g_app.config_path, sizeof(g_app.config_path), "%s", cfg_path);
    else g_app.config_path[0] = '\0';
    return 0;
}

UPKIT_EXPORT const char* upkit_app_get_default_shell(void) {
    if (g_app.default_shell >= 0 && g_app.default_shell < g_app.shell_count) {
        return g_app.shells[g_app.default_shell].id;
    }
    return "";
}

UPKIT_EXPORT const char* upkit_app_get_theme(void) {
    if (g_app.active_theme >= 0 && g_app.active_theme < g_app.theme_count) {
        return g_app.themes[g_app.active_theme].id;
    }
    return "mono-dark";
}

UPKIT_EXPORT int64_t upkit_app_get_app_icon(void) {
    return (int64_t)g_app.app_icon_preset;
}

UPKIT_EXPORT int64_t upkit_app_get_font_size(void) {
    return (int64_t)(g_app.font_size >= 9 ? g_app.font_size : 13);
}

UPKIT_EXPORT int64_t upkit_app_run(const char* title) {
#if defined(UPKIT_WINDOWS)
    return upkit_win32_run(title, 1120, 720);
#elif defined(UPKIT_LINUX)
    return upkit_linux_run(title, 1120, 720);
#else
    (void)title;
    return -1;
#endif
}

UPKIT_EXPORT int64_t upkit_app_smoke_test(void) {
#if defined(UPKIT_WINDOWS)
    return upkit_win32_smoke_test();
#elif defined(UPKIT_LINUX)
    return upkit_linux_smoke_test();
#else
    return -1;
#endif
}

UPKIT_EXPORT int64_t upkit_app_capture_e2e(const char* out_dir) {
#if defined(UPKIT_WINDOWS)
    return upkit_win32_capture_e2e(out_dir);
#elif defined(UPKIT_LINUX)
    return upkit_linux_capture_e2e(out_dir);
#else
    (void)out_dir;
    return -1;
#endif
}

/* =========================================================================
 * 4. Native Desktop App Window, Window Icon, and System Tray Host
 * ========================================================================= */
#include "upkit_desktop_host.h"
