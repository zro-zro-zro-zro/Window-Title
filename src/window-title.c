/*
 * window-title.asi: a VISE plugin that keeps the game's window titled "Grand Theft Auto VI", with the game's logo.
 *
 * The game names its window after its codename, "Americas", and larp writes that title again every second with its
 * frame rate after it. A launcher renaming the window from outside always loses that race for a moment, so the
 * title flips back and forth. This plugin runs inside the game: it catches every new title before Windows shows it
 * (WM_SETTEXT, by subclassing the window) and puts "Grand Theft Auto VI" in place of "Americas".
 *
 * The same goes for the window's icon: the plugin puts the logo in its own file (logo.ico, resource 1) on the window,
 * and every icon the game or another program sets later (WM_SETICON) becomes the logo too.
 *
 * The frame rate larp adds (" | larp 60 fps 16.7 ms/frame ...") stays, unless Ignition's launcher.ini (two folders up,
 * beside bin\ or darner\) says title_stats=0 or doesn't say it: Ignition's Settings > "Show the frame rate in the game
 * window's title". Without Ignition (no launcher.ini) it stays.
 *
 * The taskbar names a window after its program, larp.exe, with the icon it once read for that file, in its right-click
 * menu too. With Ignition (which starts the game with its own path in IGNITION_EXE), the plugin gives the window the
 * name Grand Theft Auto VI, Ignition's app ID and the command that starts the game again (Ignition --play), as the
 * window is made: the taskbar reads them as the window first shows, so it doesn't have to be hidden and shown again.
 *
 * Only the few pieces of VISE's C ABI (sdk/include/vise.h, ABI 1.x, MIT) this needs are declared here.
 * Build: build.cmd (MSVC, x64). MIT licence.
 */
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <shellapi.h>
#include <propsys.h>
#include <stdint.h>
#include <stddef.h>

typedef enum { VISE_OK = 0, VISE_ERR_INVALID_ARG = 1, VISE_ERR_ABI_MISMATCH = 2 } vise_status_t;
typedef struct { const char *data; size_t len; } vise_str_view_t;
typedef enum { VISE_LOG_INFO = 2, VISE_LOG_WARN = 3, VISE_LOG_ERROR = 4 } vise_log_level_t;

typedef struct vise_host_api_v1 {
    uint32_t size;
    uint16_t abi_major;
    uint16_t abi_minor;
    void *ctx;
    void (__cdecl *log)(void *ctx, vise_log_level_t level, vise_str_view_t message);
    /* the rest of the table isn't used */
} vise_host_api_v1;

typedef struct vise_plugin_info_v1 {
    uint32_t size;
    uint16_t abi_major;
    uint16_t abi_minor;
    vise_str_view_t name, version, author;
} vise_plugin_info_v1;

#define VERSION "1.2.0"
static const WCHAR CODENAME[] = L"Americas";
static const WCHAR NAME[] = L"Grand Theft Auto VI";
static const WCHAR PROP[] = L"window-title.orig"; /* the window's own procedure, kept on the window */
static const WCHAR NAMED[] = L"window-title.taskbar"; /* the taskbar identity is on the window */
static const WCHAR APP_ID[] = L"CNF.Ignition.Launcher"; /* Ignition's (Native.AppId), as Ignition gives Darner's window */

static WCHAR g_relaunch[MAX_PATH + 16]; /* "Ignition.exe" --play, or empty without Ignition */
static WCHAR g_ini[MAX_PATH];
static HINSTANCE g_self;
static HICON g_big, g_small; /* the logo, loaded once and kept */
static volatile LONG g_keep_stats = 1;

static vise_str_view_t view(const char *s) { vise_str_view_t v = { s, (size_t)lstrlenA(s) }; return v; }

static BOOL starts(const WCHAR *s, const WCHAR *prefix)
{
    int n = lstrlenW(prefix);
    return s && CompareStringOrdinal(s, min(lstrlenW(s), n), prefix, n, FALSE) == CSTR_EQUAL;
}

/* where larp's frame rate starts in the rest of a title (" | ... fps"), or NULL */
static const WCHAR *stats(const WCHAR *rest)
{
    for (const WCHAR *p = rest; *p; p++)
    {
        if (p[0] != L' ' || p[1] != L'|' || p[2] != L' ') continue;
        for (const WCHAR *q = p; *q; q++)
            if (starts(q, L"fps") || starts(q, L"ms/frame")) return p;
    }
    return NULL;
}

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM w, LPARAM l)
{
    WNDPROC orig = (WNDPROC)GetPropW(hwnd, PROP);
    if (!orig) return DefWindowProcW(hwnd, msg, w, l);
    if (msg == WM_SETTEXT && l)
    {
        const WCHAR *text = (const WCHAR *)l, *rest = NULL;
        if (starts(text, CODENAME)) rest = text + lstrlenW(CODENAME);
        else if (starts(text, NAME)) rest = text + lstrlenW(NAME);
        if (rest)
        {
            WCHAR buf[512];
            int keep = lstrlenW(rest);
            const WCHAR *cut = g_keep_stats ? NULL : stats(rest);
            if (cut) keep = (int)(cut - rest);
            if (keep > (int)(sizeof buf / sizeof buf[0]) - lstrlenW(NAME) - 1) keep = (int)(sizeof buf / sizeof buf[0]) - lstrlenW(NAME) - 1;
            lstrcpyW(buf, NAME);
            lstrcpynW(buf + lstrlenW(NAME), rest, keep + 1);
            return CallWindowProcW(orig, hwnd, msg, w, (LPARAM)buf);
        }
    }
    /* ICON_BIG is 1, ICON_SMALL 0 and ICON_SMALL2 2: the logo of that size goes on instead */
    if (msg == WM_SETICON && g_big && g_small)
        return CallWindowProcW(orig, hwnd, msg, w, (LPARAM)(w == ICON_BIG ? g_big : g_small));
    if (msg == WM_NCDESTROY)
    {
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)orig);
        RemovePropW(hwnd, PROP);
    }
    return CallWindowProcW(orig, hwnd, msg, w, l);
}

static BOOL game_title(HWND hwnd)
{
    WCHAR title[256];
    if (InternalGetWindowText(hwnd, title, 256) <= 0) return FALSE;
    return starts(title, CODENAME) || starts(title, NAME);
}

static void put(IPropertyStore *store, DWORD pid, const WCHAR *value)
{
    /* PKEY_AppUserModel_*: 5 the ID, 2 RelaunchCommand, 4 RelaunchDisplayNameResource */
    PROPERTYKEY key = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, pid };
    PROPVARIANT v;
    ZeroMemory(&v, sizeof v);
    v.vt = VT_LPWSTR;
    v.pwszVal = (LPWSTR)value; /* SetValue copies it */
    IPropertyStore_SetValue(store, &key, &v);
}

/* The taskbar's name, app ID and relaunch command on the window, once (only with Ignition). */
static void identity(HWND hwnd)
{
    IPropertyStore *store = NULL;
    if (!g_relaunch[0] || GetPropW(hwnd, NAMED)) return;
    HRESULT co = CoInitializeEx(NULL, COINIT_MULTITHREADED); /* the thread's own apartment stays as it is */
    if (SUCCEEDED(SHGetPropertyStoreForWindow(hwnd, &IID_IPropertyStore, (void **)&store)) && store)
    {
        put(store, 5, APP_ID);
        put(store, 2, g_relaunch);
        put(store, 4, NAME);
        IPropertyStore_Commit(store);
        IPropertyStore_Release(store);
        SetPropW(hwnd, NAMED, (HANDLE)1);
    }
    if (SUCCEEDED(co)) CoUninitialize();
}

/* A window of this process made or renamed: on the game's own thread (WINEVENT_INCONTEXT), before it shows. */
static void CALLBACK made(HWINEVENTHOOK hook, DWORD ev, HWND hwnd, LONG obj, LONG child, DWORD thread, DWORD time)
{
    (void)hook; (void)ev; (void)thread; (void)time;
    if (!hwnd || obj != OBJID_WINDOW || child != CHILDID_SELF || GetAncestor(hwnd, GA_ROOT) != hwnd) return;
    if (!IsWindowVisible(hwnd) && game_title(hwnd)) identity(hwnd);
}

/* the game's window: one of this process's, titled with the codename or the name */
static BOOL CALLBACK each(HWND hwnd, LPARAM unused)
{
    DWORD pid = 0;
    WCHAR title[256];
    (void)unused;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return TRUE;
    /* a game window the hook missed: named for the taskbar while it's still hidden; one shown already would have
       to be hidden and shown again for it, which can take the game's focus, so it is only counted */
    if (g_relaunch[0] && !GetPropW(hwnd, NAMED) && game_title(hwnd))
    {
        if (!IsWindowVisible(hwnd)) identity(hwnd);
        else SetPropW(hwnd, NAMED, (HANDLE)2);
    }
    if ((WNDPROC)GetWindowLongPtrW(hwnd, GWLP_WNDPROC) == proc) return TRUE;
    if (InternalGetWindowText(hwnd, title, 256) <= 0) return TRUE;
    if (!starts(title, CODENAME) && !starts(title, NAME)) return TRUE;
    LONG_PTR orig = GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
    if (!orig || !SetPropW(hwnd, PROP, (HANDLE)orig)) return TRUE;
    SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)proc);
    SetWindowTextW(hwnd, title); /* the title it has now, through the plugin once */
    if (g_big && g_small) /* the logo, through the plugin (the icons sent here are swapped for it anyway) */
    {
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_BIG, (LPARAM)g_big, SMTO_ABORTIFHUNG, 1000, NULL);
        SendMessageTimeoutW(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)g_small, SMTO_ABORTIFHUNG, 1000, NULL);
    }
    return TRUE;
}

/* s without the spaces around it (cut in place) */
static char *trim(char *s)
{
    char *end;
    while (*s == ' ' || *s == '\t') s++;
    end = s + lstrlenA(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) *--end = 0;
    return s;
}

/* launcher.ini: title_stats=1 keeps larp's frame rate; without the file it's kept too */
static void read_ini(void)
{
    char data[8192];
    DWORD n = 0;
    LONG keep = 1;
    HANDLE f = CreateFileW(g_ini, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE)
    {
        keep = 0; /* Ignition's default: off */
        if (ReadFile(f, data, sizeof data - 1, &n, NULL))
        {
            data[n] = 0;
            for (char *line = data; *line;)
            {
                char *next = line, *eq = NULL;
                while (*next && *next != '\n') next++;
                if (*next) *next++ = 0;
                for (char *c = line; *c; c++) if (*c == ';' || *c == '#') { *c = 0; break; } /* comments */
                for (char *c = line; *c; c++) if (*c == '=') { eq = c; break; }
                if (eq)
                {
                    *eq = 0;
                    if (!lstrcmpiA(trim(line), "title_stats")) keep = !lstrcmpA(trim(eq + 1), "1");
                }
                line = next;
            }
        }
        CloseHandle(f);
    }
    InterlockedExchange(&g_keep_stats, keep);
}

static DWORD WINAPI watch(LPVOID unused)
{
    (void)unused;
    for (;;)
    {
        read_ini();
        EnumWindows(each, 0);
        Sleep(1000);
    }
}

/* <root>\bin\plugins\NNN-window-title.asi -> <root>\launcher.ini */
static BOOL find_ini(void)
{
    HMODULE self = NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCWSTR)(void *)&find_ini, &self)) return FALSE;
    DWORD n = GetModuleFileNameW(self, g_ini, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return FALSE;
    for (int up = 0; up < 3; up++) /* the file name, plugins, bin */
    {
        WCHAR *cut = NULL;
        for (WCHAR *c = g_ini; *c; c++) if (*c == L'\\' || *c == L'/') cut = c;
        if (!cut) return FALSE;
        *cut = 0;
    }
    if (lstrlenW(g_ini) + 14 >= MAX_PATH) return FALSE;
    lstrcatW(g_ini, L"\\launcher.ini");
    return TRUE;
}

__declspec(dllexport) vise_status_t __cdecl vise_plugin_init(const vise_host_api_v1 *host, vise_plugin_info_v1 *info)
{
    HMODULE pinned = NULL;
    if (!host || !info || host->size < sizeof(vise_host_api_v1)) return VISE_ERR_INVALID_ARG;
    if (host->abi_major != 1) return VISE_ERR_ABI_MISMATCH;
    /* VISE zeroes this and turns away (and unloads) a plugin whose size is too small: every field is filled */
    info->size = (uint32_t)sizeof(vise_plugin_info_v1);
    info->abi_major = 1;
    info->abi_minor = 1;
    info->name = view("window-title");
    info->version = view(VERSION);
    info->author = view("zro");

    /* the window's procedure is in this file: it must never be unloaded */
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)(void *)&proc, &pinned);
    if (!find_ini()) g_ini[0] = 0;
    g_big = (HICON)LoadImageW(g_self, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    g_small = (HICON)LoadImageW(g_self, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);

    /* the taskbar's name for the window, with Ignition: set by the window's own thread as it is made or named */
    WCHAR exe[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"IGNITION_EXE", exe, MAX_PATH);
    BOOL hooked = FALSE;
    if (n > 0 && n < MAX_PATH)
    {
        wsprintfW(g_relaunch, L"\"%s\" --play", exe);
        hooked = SetWinEventHook(EVENT_OBJECT_CREATE, EVENT_OBJECT_CREATE, g_self, made, GetCurrentProcessId(), 0, WINEVENT_INCONTEXT) != NULL;
        hooked = SetWinEventHook(EVENT_OBJECT_NAMECHANGE, EVENT_OBJECT_NAMECHANGE, g_self, made, GetCurrentProcessId(), 0, WINEVENT_INCONTEXT) != NULL && hooked;
    }

    HANDLE t = CreateThread(NULL, 0, watch, NULL, 0, NULL);
    if (t) CloseHandle(t);
    if (host->log)
    {
        host->log(host->ctx, t ? VISE_LOG_INFO : VISE_LOG_ERROR,
                  view(t ? "window-title " VERSION ": keeps the window titled Grand Theft Auto VI, with its logo" : "window-title: could not start"));
        host->log(host->ctx, hooked || !g_relaunch[0] ? VISE_LOG_INFO : VISE_LOG_WARN,
                  view(!g_relaunch[0] ? "window-title: no IGNITION_EXE, the taskbar keeps larp's name"
                       : hooked ? "window-title: names the window Grand Theft Auto VI in the taskbar"
                       : "window-title: can't watch for the window; the taskbar may keep larp's name"));
    }
    return VISE_OK;
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) { g_self = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}
