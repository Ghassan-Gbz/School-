/*
 * School Management System — Windows launcher (Win32 + Winsock)
 * --------------------------------------------------------------
 * Double-clicking School.exe:
 *   1. Serves the complete app (app\index.html, installed next to this exe)
 *      on http://127.0.0.1:23197/ (first free port from 23197 upwards).
 *   2. Opens it in a dedicated Chrome/Edge "--app" window using its own
 *      browser profile folder:
 *          %LOCALAPPDATA%\SchoolManagementSystem\BrowserProfile
 *      All school data (students, fees, photos, backups handled inside the
 *      app, ...) is stored by the browser in that profile — exactly like a
 *      native app's data folder. It survives updates and even uninstall/reinstall.
 *   3. Exits by itself when the app window is closed (page heartbeat/beacon).
 *
 * If neither Chrome nor Edge is found, the default browser is used instead.
 * Opening School.exe again while the app is running focuses/opens a new
 * app window connected to the already-running window (same profile/server).
 *
 * Build (cross-compile on Linux with Zig):
 *   zig cc -target x86_64-windows-gnu -O2 -s -o School.exe school-launcher.c app.res -lws2_32
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "ws2_32.lib")

#define APP_TITLE_W      L"School Management System"
#define BASE_PORT        23197
#define PORT_SCAN        20
#define SERVER_MARKER    "School Management System"   /* <title> of the app */

static wchar_t g_exeDir[MAX_PATH * 2];
static char    *g_page = NULL;        /* served HTML (with heartbeat script) */
static long     g_pageLen = 0;
static unsigned char *g_icon = NULL;  /* optional favicon bytes */
static long     g_iconLen = 0;
static volatile long long g_lastPingMs = 0;
static volatile long long g_startMs = 0;
static volatile int g_pingSeen = 0;
static volatile int g_bye = 0;
static volatile int g_rootServed = 0;

static long long now_ms(void) {
    return (long long)GetTickCount64();
}

/* ---------- small helpers ---------- */

static int file_exists_w(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY));
}

static void make_dirs_w(wchar_t *path) {
    /* create every level of a/b/c/... (in place, path is mutable) */
    for (wchar_t *p = path + 1; *p; p++) {
        if (*p == L'\\' || *p == L'/') {
            *p = 0;
            CreateDirectoryW(path, NULL);
            *p = L'\\';
        }
    }
    CreateDirectoryW(path, NULL);
}

static unsigned char *read_file_w(const wchar_t *path, long *outLen) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n <= 0) { fclose(f); return NULL; }
    unsigned char *buf = (unsigned char *)malloc((size_t)n + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t rd = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if ((long)rd != n) { free(buf); return NULL; }
    buf[n] = 0;
    *outLen = n;
    return buf;
}

static int send_all(SOCKET s, const char *data, long len) {
    long sent = 0;
    while (sent < len) {
        int n = send(s, data + sent, (int)(len - sent), 0);
        if (n <= 0) return 0;
        sent += n;
    }
    return 1;
}

static void http_response(SOCKET s, int code, const char *ctype, const unsigned char *body, long bodyLen) {
    char head[1024];
    const char *status = (code == 200) ? "200 OK" : (code == 204) ? "204 No Content" : "404 Not Found";
    int hl = _snprintf(head, sizeof(head),
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %ld\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",
        status, ctype ? ctype : "text/plain; charset=utf-8", bodyLen);
    if (hl > 0) send_all(s, head, hl);
    if (body && bodyLen > 0) send_all(s, (const char *)body, bodyLen);
}

/* ---------- browser launching ---------- */

/* Build the dedicated profile dir and return its path (static buffer). */
static const wchar_t *profile_dir(void) {
    static wchar_t buf[MAX_PATH * 2];
    const wchar_t *la = _wgetenv(L"LOCALAPPDATA");
    if (!la || !*la) {
        wsprintfW(buf, L"%s\\SchoolManagementSystem\\BrowserProfile", g_exeDir);
    } else {
        wsprintfW(buf, L"%s\\SchoolManagementSystem\\BrowserProfile", la);
    }
    wchar_t tmp[MAX_PATH * 2];
    lstrcpynW(tmp, buf, MAX_PATH * 2);
    make_dirs_w(tmp);
    return buf;
}

/* Try to launch Chrome/Edge in --app mode. Returns 1 on success. */
static int launch_app_window(int port) {
    wchar_t url[128];
    wsprintfW(url, L"http://127.0.0.1:%d/", port);

    wchar_t browser[MAX_PATH * 2] = {0};
    const wchar_t *pf    = _wgetenv(L"ProgramFiles");
    const wchar_t *pfx86 = _wgetenv(L"ProgramFiles(x86)");
    const wchar_t *la    = _wgetenv(L"LOCALAPPDATA");

    const wchar_t *cands[8];
    wchar_t storage[8][MAX_PATH * 2];
    int nc = 0;
    if (la)   { wsprintfW(storage[nc++], L"%s\\Google\\Chrome\\Application\\chrome.exe", la); }
    if (pf)   { wsprintfW(storage[nc++], L"%s\\Google\\Chrome\\Application\\chrome.exe", pf); }
    if (pfx86){ wsprintfW(storage[nc++], L"%s\\Google\\Chrome\\Application\\chrome.exe", pfx86); }
    if (pfx86){ wsprintfW(storage[nc++], L"%s\\Microsoft\\Edge\\Application\\msedge.exe", pfx86); }
    if (pf)   { wsprintfW(storage[nc++], L"%s\\Microsoft\\Edge\\Application\\msedge.exe", pf); }
    if (la)   { wsprintfW(storage[nc++], L"%s\\Microsoft\\Edge\\Application\\msedge.exe", la); }
    for (int i = 0; i < nc; i++) cands[i] = storage[i];

    int found = 0;
    for (int i = 0; i < nc; i++) {
        if (file_exists_w(cands[i])) { lstrcpynW(browser, cands[i], MAX_PATH * 2); found = 1; break; }
    }

    if (found) {
        wchar_t cmd[4096];
        wsprintfW(cmd, L"\"%s\" --app=%s --user-data-dir=\"%s\" --no-first-run --disable-features=Translate --window-size=1440,900",
                  browser, url, profile_dir());
        STARTUPINFOW si; PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
        ZeroMemory(&pi, sizeof(pi));
        if (CreateProcessW(NULL, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return 1;
        }
    }
    /* Fallback: default browser */
    HINSTANCE r = ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
    return (INT_PTR)r > 32;
}

/* If a School server is already running, open its window and return 1. */
static int open_existing_server(void) {
    struct sockaddr_in a;
    for (int port = BASE_PORT; port < BASE_PORT + PORT_SCAN; port++) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) return 0;
        DWORD timeoutMs = 250;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeoutMs, sizeof(timeoutMs));
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&timeoutMs, sizeof(timeoutMs));
        ZeroMemory(&a, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_port = htons((u_short)port);
        a.sin_addr.s_addr = htonl(0x7f000001UL);
        if (connect(s, (struct sockaddr *)&a, sizeof(a)) == 0) {
            const char *req = "GET / HTTP/1.0\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n";
            char buf[16384];
            send_all(s, req, (long)strlen(req));
            int n = recv(s, buf, sizeof(buf) - 1, 0);
            closesocket(s);
            if (n > 0) {
                buf[n] = 0;
                if (strstr(buf, SERVER_MARKER) != NULL) {
                    launch_app_window(port);
                    return 1;
                }
                continue; /* something else uses this port */
            }
        } else {
            closesocket(s);
        }
    }
    return 0;
}

/* ---------- HTTP server ---------- */

static void handle_client(SOCKET s) {
    static char req[65536];
    int got = 0;
    DWORD timeoutMs = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeoutMs, sizeof(timeoutMs));
    while (got < (int)sizeof(req) - 1) {
        int n = recv(s, req + got, (int)sizeof(req) - 1 - got, 0);
        if (n <= 0) break;
        got += n;
        req[got] = 0;
        if (strstr(req, "\r\n\r\n") != NULL) break;
    }
    if (got <= 0) return;

    char path[512] = "";
    /* request line: METHOD SP PATH SP VERSION */
    const char *sp1 = strchr(req, ' ');
    if (sp1) {
        const char *sp2 = strchr(sp1 + 1, ' ');
        int pl = sp2 ? (int)(sp2 - (sp1 + 1)) : (int)strlen(sp1 + 1);
        if (pl >= (int)sizeof(path)) pl = (int)sizeof(path) - 1;
        if (pl > 0) memcpy(path, sp1 + 1, (size_t)pl);
    }
    char *q = strchr(path, '?');
    if (q) *q = 0;

    if (strcmp(path, "/__ping") == 0) {
        g_lastPingMs = now_ms();
        g_pingSeen = 1;
        http_response(s, 204, NULL, NULL, 0);
    } else if (strcmp(path, "/__bye") == 0) {
        g_lastPingMs = now_ms();
        g_pingSeen = 1;
        g_bye = 1;
        http_response(s, 204, NULL, NULL, 0);
    } else if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
        g_rootServed = 1;
        http_response(s, 200, "text/html; charset=utf-8", (const unsigned char *)g_page, g_pageLen);
    } else if (strcmp(path, "/favicon.ico") == 0) {
        if (g_icon && g_iconLen > 0) http_response(s, 200, "image/x-icon", g_icon, g_iconLen);
        else http_response(s, 204, NULL, NULL, 0);
    } else {
        const char *nf = "Not found";
        http_response(s, 404, NULL, (const unsigned char *)nf, (long)strlen(nf));
    }
}

/* ---------- page preparation (heartbeat injection) ---------- */

static const char HEARTBEAT[] =
    "<script>(function(){function hb(){try{fetch('/__ping').catch(function(){})}catch(e){}}"
    "hb();setInterval(hb,3000);"
    "addEventListener('unload',function(){try{navigator.sendBeacon('/__bye')}catch(e){}});})();</script>";

static int ci_starts_with(const char *p, const char *word, int n) {
    for (int i = 0; i < n; i++) {
        char a = p[i], b = word[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
    }
    return 1;
}

static void build_served_page(const unsigned char *html, long len) {
    long insertAt = len; /* default: append */
    for (long i = len - 7; i >= 0; i--) {
        if (ci_starts_with((const char *)html + i, "</body", 6)) { insertAt = i; break; }
    }
    long hl = (long)strlen(HEARTBEAT);
    g_page = (char *)malloc((size_t)(len + hl + 1));
    memcpy(g_page, html, (size_t)insertAt);
    memcpy(g_page + insertAt, HEARTBEAT, (size_t)hl);
    memcpy(g_page + insertAt + hl, html + insertAt, (size_t)(len - insertAt));
    g_pageLen = len + hl;
    g_page[g_pageLen] = 0;
}

/* ---------- main ---------- */

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmdLine, int showCmd) {
    (void)hInst; (void)hPrev; (void)cmdLine; (void)showCmd;
    g_startMs = now_ms();

    /* exe directory */
    GetModuleFileNameW(NULL, g_exeDir, MAX_PATH * 2);
    wchar_t *bs = wcsrchr(g_exeDir, L'\\');
    if (bs) *bs = 0;
    else if (wcsrchr(g_exeDir, L'/')) *wcsrchr(g_exeDir, L'/') = 0;

    /* single instance: if ours is already running, open a window & exit */
    HANDLE hMutex = CreateMutexW(NULL, FALSE, L"SchoolManagementSystem.SingleInstance");
    if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
        if (open_existing_server()) return 0;
        /* mutex held but server not found (stale?) -> fall through */
    }

    /* load app page */
    wchar_t htmlPath[MAX_PATH * 2];
    wsprintfW(htmlPath, L"%s\\app\\index.html", g_exeDir);
    long htmlLen = 0;
    unsigned char *html = read_file_w(htmlPath, &htmlLen);
    if (!html) {
        wsprintfW(htmlPath, L"%s\\index.html", g_exeDir);
        html = read_file_w(htmlPath, &htmlLen);
    }
    if (!html) {
        MessageBoxW(NULL,
            L"School Management System files are missing (app\\index.html not found).\n\n"
            L"Please install the app again using the Setup file, or run School.exe from its installed folder.",
            APP_TITLE_W, MB_OK | MB_ICONERROR);
        return 1;
    }
    build_served_page(html, htmlLen);
    free(html);

    /* optional favicon */
    wchar_t icoPath[MAX_PATH * 2];
    wsprintfW(icoPath, L"%s\\app.ico", g_exeDir);
    g_icon = read_file_w(icoPath, &g_iconLen);
    if (!g_icon) g_iconLen = 0;

    /* winsock + bind (scan ports) */
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        MessageBoxW(NULL, L"Network initialization failed.", APP_TITLE_W, MB_OK | MB_ICONERROR);
        return 1;
    }
    SOCKET listener = INVALID_SOCKET;
    int chosenPort = 0;
    for (int port = BASE_PORT; port < BASE_PORT + PORT_SCAN && listener == INVALID_SOCKET; port++) {
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) break;
        BOOL on = TRUE;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof(on));
        struct sockaddr_in a;
        ZeroMemory(&a, sizeof(a));
        a.sin_family = AF_INET;
        a.sin_port = htons((u_short)port);
        a.sin_addr.s_addr = htonl(0x7f000001UL);
        if (bind(s, (struct sockaddr *)&a, sizeof(a)) == 0 && listen(s, 16) == 0) {
            listener = s;
            chosenPort = port;
        } else {
            closesocket(s);
        }
    }
    if (listener == INVALID_SOCKET) {
        MessageBoxW(NULL, L"Could not start the local app server (ports busy).\nPlease close other programs and try again.",
                    APP_TITLE_W, MB_OK | MB_ICONERROR);
        WSACleanup();
        return 1;
    }

    /* open the app window, then serve until it is closed */
    if (!launch_app_window(chosenPort)) {
        MessageBoxW(NULL, L"Could not open the browser. Please install Google Chrome or Microsoft Edge and try again.",
                    APP_TITLE_W, MB_OK | MB_ICONERROR);
        closesocket(listener);
        WSACleanup();
        return 1;
    }

    for (;;) {
        fd_set rf;
        FD_ZERO(&rf);
        FD_SET(listener, &rf);
        struct timeval tv;
        tv.tv_sec = 0; tv.tv_usec = 500000; /* 0.5s */
        int r = select(0, &rf, NULL, NULL, &tv);
        if (r > 0 && FD_ISSET(listener, &rf)) {
            SOCKET c = accept(listener, NULL, NULL);
            if (c != INVALID_SOCKET) {
                handle_client(c);
                closesocket(c);
            }
        }
        long long now = now_ms();
        if (g_bye) break;
        if (g_pingSeen && now - g_lastPingMs > 30000) break;      /* app window closed */
        if (!g_rootServed && now - g_startMs > 120000) break;    /* browser never loaded it */
    }

    closesocket(listener);
    WSACleanup();
    if (hMutex) CloseHandle(hMutex);
    return 0;
}
