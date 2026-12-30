/* Pet AI and updates on Windows: web requests through WinINet, what is on the screen through UI Automation (in a thread, a slow program
 * must not hold up the pets), clicks and keys through SendInput, and the boxes that ask. Included by main.c. */
#pragma once
#define COBJMACROS
#include <objbase.h>
#include <uiautomation.h>
#define WM_AIDONE (WM_APP + 3)          /* a thread has finished: wp = what, lp = its answer (AiMsg) */
enum { AW_HTTP, AW_LOOK, AW_UPDATE };
typedef struct { int kind, tag, status; char *text; } AiMsg;
static void ai_post(int kind, int tag, int status, char *text)
{
    AiMsg *m = (AiMsg *)calloc(1, sizeof *m); m->kind = kind; m->tag = tag; m->status = status; m->text = text;
    if (!PostMessageW(g_ctl, WM_AIDONE, 0, (LPARAM)m)) { free(text); free(m); }
}
static void aw_thread(LPTHREAD_START_ROUTINE f, void *a) { HANDLE t = CreateThread(NULL, 0, f, a, 0, NULL); if (t) CloseHandle(t); }
static wchar_t *aw_wide(const char *s) { int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0); wchar_t *w = (wchar_t *)malloc((size_t)(n + 1) * 2); MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n); return w; }

/* ------------------------------------------------------------------ the web */
typedef struct { int tag; char *url, *key, *body; } HttpReq;
/* Windows 7 and 8 leave TLS 1.2 switched off, and nobody answers anything older any more */
static int win7_tls(HINTERNET s) { DWORD p = 0x80 | 0x200 | 0x800; if (s && !win10()) InternetSetOptionW(s, 31 /* INTERNET_OPTION_SECURE_PROTOCOLS */, &p, sizeof p); return s != NULL; }
static DWORD WINAPI http_thread(LPVOID a)
{
    HttpReq *r = (HttpReq *)a; int status = 0; UiStr out = { NULL, 0, 0 }; ui_raw(&out, "", 0);
    wchar_t *url = aw_wide(r->url), host[256] = L"", path[1024] = L"";
    URL_COMPONENTSW u; memset(&u, 0, sizeof u); u.dwStructSize = sizeof u; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = path; u.dwUrlPathLength = 1024;
    HINTERNET s = InternetOpenW(L"Clockwise", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0), c = NULL, q = NULL;
    DWORD ms = 12000, long_ = 75000;
    win7_tls(s);
    if (s) { InternetSetOptionW(s, INTERNET_OPTION_CONNECT_TIMEOUT, &ms, sizeof ms); InternetSetOptionW(s, INTERNET_OPTION_RECEIVE_TIMEOUT, &long_, sizeof long_); InternetSetOptionW(s, INTERNET_OPTION_SEND_TIMEOUT, &long_, sizeof long_); }
    if (s && InternetCrackUrlW(url, 0, 0, &u)) c = InternetConnectW(s, host, u.nPort, NULL, NULL, INTERNET_SERVICE_HTTP, 0, 0);
    if (c) q = HttpOpenRequestW(c, r->body ? L"POST" : L"GET", path, NULL, NULL, NULL, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI | (r->body ? INTERNET_FLAG_NO_AUTO_REDIRECT : 0) | (u.nScheme == INTERNET_SCHEME_HTTPS ? INTERNET_FLAG_SECURE : 0), 0);
    if (q) {
        char h[460] = ""; if (r->body) strcpy(h, "Content-Type: application/json\r\n");
        if ((r->tag & 15) == HT_WEB) strcat(h, "Accept: " WEB_ACCEPT "\r\n");
        if (r->key[0]) snprintf(h + strlen(h), sizeof h - strlen(h), "Authorization: Bearer %s\r\n", r->key);
        if (HttpSendRequestA(q, h[0] ? h : NULL, (DWORD)strlen(h), r->body, r->body ? (DWORD)strlen(r->body) : 0)) {
            DWORD st = 0, n = sizeof st; if (HttpQueryInfoW(q, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &st, &n, NULL)) status = (int)st;
            char b[8192]; while (out.n < 4000000 && InternetReadFile(q, b, sizeof b, &n) && n) ui_raw(&out, b, n);
        }
    }
    if (q) InternetCloseHandle(q);
    if (c) InternetCloseHandle(c);
    if (s) InternetCloseHandle(s);
    SecureZeroMemory(r->key, strlen(r->key)); free(url); free(r->url); free(r->key); free(r->body);
    ai_post(AW_HTTP, r->tag, status, out.s); free(r);
    return 0;
}
static void plat_http(int tag, const char *url, const char *key, const char *body)
{
    HttpReq *r = (HttpReq *)calloc(1, sizeof *r); r->tag = tag; r->url = _strdup(url); r->key = _strdup(key ? key : ""); r->body = body ? _strdup(body) : NULL;
    aw_thread(http_thread, r);
}
static void plat_open_url(const char *url) { wchar_t *w = aw_wide(url); ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL); free(w); }
static void plat_notify(const char *title, const char *text)
{
    NOTIFYICONDATAW n = g_nid; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_INFO;
    MultiByteToWideChar(CP_UTF8, 0, title, -1, n.szInfoTitle, 64); MultiByteToWideChar(CP_UTF8, 0, text, -1, n.szInfo, 256);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

#ifdef CW_MODS
/* a balloon has no buttons, so this one is a small window of our own above the tray. It takes nobody's keyboard and goes away by itself */
static HWND g_mn; static char g_mn_id[64];
static void mn_done(int see) { HWND h = g_mn; char id[64]; if (!h) return; g_mn = NULL; strcpy(id, g_mn_id); DestroyWindow(h); if (see) mods_see(id); }
static LRESULT CALLBACK mn_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_COMMAND && HIWORD(wp) == BN_CLICKED && (LOWORD(wp) == 1 || LOWORD(wp) == 2)) { if (h == g_mn) mn_done(LOWORD(wp) == 1); return 0; }
    if (m == WM_TIMER || m == WM_CLOSE) { if (h == g_mn) mn_done(0); return 0; }
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); }
    return DefWindowProcW(h, m, wp, lp);
}
static void plat_mod_notice(const char *title, const char *text, const char *id)
{
    static ATOM cls; static HFONT font, bold;
    if (!cls) { WNDCLASSW c; memset(&c, 0, sizeof c); c.lpfnWndProc = mn_proc; c.hInstance = g_inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = GetSysColorBrush(COLOR_WINDOW); c.lpszClassName = L"ClockwiseNote"; cls = RegisterClassW(&c); }
    if (g_mn) mn_done(0);                                           /* the newest one counts; the log has them all */
    HDC dc = GetDC(NULL); int dpi = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc);
#define DX(v) MulDiv(v, dpi, 96)
    if (!font) { font = CreateFontW(-DX(14), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); bold = CreateFontW(-DX(15), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); }
    RECT a; SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0); int W = DX(370), H = DX(150); wchar_t w[340];
    HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"ClockwiseNote", L"Clockwise", WS_POPUP | WS_BORDER, a.right - W - DX(12), a.bottom - H - DX(12), W, H, NULL, NULL, g_inst, NULL); if (!h) return;
    HWND k[4]; MultiByteToWideChar(CP_UTF8, 0, title, -1, w, 340); w[339] = 0;
    k[0] = CreateWindowExW(0, L"STATIC", w, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_ENDELLIPSIS, DX(14), DX(10), W - DX(28), DX(22), h, NULL, g_inst, NULL);
    MultiByteToWideChar(CP_UTF8, 0, text, -1, w, 340); w[339] = 0;
    k[1] = CreateWindowExW(0, L"STATIC", w, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_EDITCONTROL, DX(14), DX(34), W - DX(28), DX(66), h, NULL, g_inst, NULL);
    k[2] = CreateWindowExW(0, L"BUTTON", L"Close", WS_CHILD | WS_VISIBLE, W - DX(206), H - DX(40), DX(90), DX(28), h, (HMENU)2, g_inst, NULL);
    k[3] = CreateWindowExW(0, L"BUTTON", L"See more", WS_CHILD | WS_VISIBLE, W - DX(108), H - DX(40), DX(94), DX(28), h, (HMENU)1, g_inst, NULL);
#undef DX
    for (int i = 0; i < 4; i++) SendMessageW(k[i], WM_SETFONT, (WPARAM)(i ? font : bold), TRUE);
    snprintf(g_mn_id, sizeof g_mn_id, "%s", id); g_mn = h; SetTimer(h, 1, 15000, NULL); ShowWindow(h, SW_SHOWNOACTIVATE);
}
static void plat_mod_page(void) { g_ui_front++; open_studio(); }
#endif

/* ------------------------------------------------------------------ updates: the zip replaces this program where it stands; if it was installed, the new installer runs */
static int aw_installed(void)
{
    wchar_t me[MAX_PATH], pf[MAX_PATH]; GetModuleFileNameW(NULL, me, MAX_PATH);
    DWORD n = GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH);
    if (n && n < MAX_PATH && !_wcsnicmp(me, pf, n)) return 1;
    wchar_t *sl = wcsrchr(me, L'\\'); if (!sl) return 0;
    wcscpy(sl + 1, L"update.tmp"); HANDLE f = CreateFileW(me, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);      /* cannot write next to us: same thing */
    if (f == INVALID_HANDLE_VALUE) return 1;
    CloseHandle(f); return 0;
}
static const char *cw_asset(void)
{
#ifdef __aarch64__
    return aw_installed() ? "Clockwise-windows-installer-arm64.zip" : "Clockwise-windows-arm64.zip";
#else
    return aw_installed() ? "Clockwise-windows-installer-x64.zip" : "Clockwise-windows-x64.zip";
#endif
}
static wchar_t g_new_run[MAX_PATH];
static int aw_swap(const wchar_t *from, const wchar_t *dir, const wchar_t *name)       /* a running program can be renamed, not overwritten */
{
    wchar_t a[MAX_PATH * 2], b[MAX_PATH * 2], old[MAX_PATH * 2];
    swprintf(a, MAX_PATH * 2, L"%ls\\%ls", from, name); swprintf(b, MAX_PATH * 2, L"%ls\\%ls", dir, name); swprintf(old, MAX_PATH * 2, L"%ls\\%ls.old", dir, name);
    if (GetFileAttributesW(a) == INVALID_FILE_ATTRIBUTES) return 0;
    DeleteFileW(old);
    int had = MoveFileExW(b, old, MOVEFILE_REPLACE_EXISTING);
    if (MoveFileExW(a, b, MOVEFILE_COPY_ALLOWED)) return 1;
    if (had) MoveFileExW(old, b, 0);
    return 0;
}
static DWORD WINAPI update_thread(LPVOID a)
{
    char *url = (char *)a; int ok = 0; wchar_t t[MAX_PATH], zip[MAX_PATH + 32], tar[MAX_PATH + 64], cmd[MAX_PATH * 4];
    GetTempPathW(MAX_PATH - 40, t); swprintf(t + wcslen(t), 40, L"clockwise-%lu-%lu", GetCurrentProcessId(), GetTickCount());
    CreateDirectoryW(t, NULL); swprintf(zip, MAX_PATH + 32, L"%ls\\u.zip", t);
    HINTERNET s = InternetOpenW(L"Clockwise", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0), q = win7_tls(s) ? InternetOpenUrlA(s, url, NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE | INTERNET_FLAG_NO_CACHE_WRITE, 0) : NULL;
    DWORD st = 0, n = sizeof st, total = 0, w; HANDLE f = INVALID_HANDLE_VALUE;
    if (q && HttpQueryInfoW(q, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &st, &n, NULL) && st == 200 && (f = CreateFileW(zip, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)) != INVALID_HANDLE_VALUE) {
        static char b[65536]; ok = 1;
        for (;;) { if (!InternetReadFile(q, b, sizeof b, &n)) { ok = 0; break; } if (!n) break; if (!WriteFile(f, b, n, &w, NULL) || w != n) { ok = 0; break; } total += n; g_up.got = total; }
        CloseHandle(f);
    }
    if (q) InternetCloseHandle(q);
    if (s) InternetCloseHandle(s);
    ok = ok && total > 1000000;
    if (ok) {                                            /* tar.exe has come with Windows since 2018 and opens zips */
        GetSystemDirectoryW(tar, MAX_PATH); wcscat(tar, L"\\tar.exe"); swprintf(cmd, MAX_PATH * 4, L"\"%ls\" -xf \"%ls\" -C \"%ls\"", tar, zip, t);
        STARTUPINFOW si; PROCESS_INFORMATION pi; memset(&si, 0, sizeof si); si.cb = sizeof si;
        ok = CreateProcessW(tar, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, t, &si, &pi);
        if (ok) { DWORD code = 1; WaitForSingleObject(pi.hProcess, 60000); GetExitCodeProcess(pi.hProcess, &code); ok = code == 0; CloseHandle(pi.hProcess); CloseHandle(pi.hThread); }
        DeleteFileW(zip);
    }
    if (ok) {
        wchar_t me[MAX_PATH], msi[MAX_PATH + 32]; GetModuleFileNameW(NULL, me, MAX_PATH);
        swprintf(msi, MAX_PATH + 32, L"%ls\\Clockwise.msi", t);
        if (GetFileAttributesW(msi) != INVALID_FILE_ATTRIBUTES) wcsncpy(g_new_run, msi, MAX_PATH - 1);
        else {
            wchar_t dir[MAX_PATH]; wcscpy(dir, me); wchar_t *sl = wcsrchr(dir, L'\\'); ok = sl && !_wcsicmp(sl, L"\\Clockwise.exe");       /* (renamed by the user: leave it alone) */
            if (ok) { *sl = 0; aw_swap(t, dir, L"ClockwiseStudio.exe"); ok = aw_swap(t, dir, L"Clockwise.exe"); }
            if (ok) wcscpy(g_new_run, me);
        }
    }
    ai_post(AW_UPDATE, 0, ok, url);
    return 0;
}
static int plat_update(const char *url)
{
    if (url) { aw_thread(update_thread, _strdup(url)); return 1; }
    if (g_new_run[0]) {
        if ((INT_PTR)ShellExecuteW(NULL, L"open", g_new_run, NULL, NULL, SW_SHOWNORMAL) > 32) plat_quit(); else g_up.st = UP_FAILED;
    }
    return 1;
}
static void update_tidy(void)                            /* what the last update left behind */
{
    wchar_t p[MAX_PATH + 32]; GetModuleFileNameW(NULL, p, MAX_PATH); wchar_t *sl = wcsrchr(p, L'\\'); if (!sl) return;
    wcscpy(sl + 1, L"Clockwise.exe.old"); DeleteFileW(p); wcscpy(sl + 1, L"ClockwiseStudio.exe.old"); DeleteFileW(p);
}

/* ------------------------------------------------------------------ seeing */
static HWND g_wins[AI_WINS], g_mins[AI_WINS]; static int g_nwins, g_nmins; static UiStr g_look_m;      /* the W and M lines */
static HWND g_target; static DWORD g_target_pid; static char *g_look_w; static unsigned g_look_n;
static int plat_ai_caps(void) { return AIC_NAMES | AIC_CONTENT | AIC_ACT | AIC_SEE | AIC_HOLD; }
static BOOL aw_ours(HWND h)
{
    DWORD pid; GetWindowThreadProcessId(h, &pid); if (pid == GetCurrentProcessId()) return TRUE;
    wchar_t t[64] = L""; GetWindowTextW(h, t, 64);
    return !_wcsnicmp(t, L"Clockwise settings", 18) || !wcscmp(t, L"Clockwise");           /* the settings window is another program */
}
static BOOL CALLBACK look_enum(HWND h, LPARAM lp)
{
    UiStr *u = (UiStr *)lp; LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); BOOL cloaked = FALSE; wchar_t t[200];
    if (!IsWindowVisible(h) || (ex & WS_EX_TOOLWINDOW) || aw_ours(h) || GetWindowTextW(h, t, 200) <= 0) return TRUE;
    DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof cloaked); if (cloaked) return TRUE;
    wchar_t cls[64] = L""; GetClassNameW(h, cls, 64); if (!wcscmp(cls, L"Progman") || !wcscmp(cls, L"WorkerW")) return TRUE;
    for (wchar_t *c = t; *c; c++) if (*c < 32) *c = ' ';
    if (IsIconic(h)) { if (g_nmins < AI_WINS) { g_mins[g_nmins++] = h; ui_raw(&g_look_m, "M\t", 2); ai_w8(&g_look_m, t); ui_raw(&g_look_m, "\n", 1); } return TRUE; }
    if (g_nwins >= AI_WINS) return TRUE;
    g_wins[g_nwins++] = h;
    if (!g_target) { g_target = h; GetWindowThreadProcessId(h, &g_target_pid); }
    ui_raw(u, "W\t", 2); ai_w8(u, t); ui_raw(u, "\n", 1);
    return TRUE;
}
static void aw_front(HWND h)
{
    if (!h || GetForegroundWindow() == h) return;
    DWORD me = GetCurrentThreadId(), fg = GetWindowThreadProcessId(GetForegroundWindow(), NULL);
    if (fg && fg != me) AttachThreadInput(me, fg, TRUE);
    SetForegroundWindow(h);
    if (fg && fg != me) AttachThreadInput(me, fg, FALSE);
}
static const char *aw_role(CONTROLTYPEID t)
{
    switch (t) {
    case UIA_ButtonControlTypeId: case UIA_SplitButtonControlTypeId: return "button";
    case UIA_CheckBoxControlTypeId: return "check box";  case UIA_RadioButtonControlTypeId: return "radio button";
    case UIA_EditControlTypeId: return "text box";       case UIA_ComboBoxControlTypeId: return "combo box";
    case UIA_HyperlinkControlTypeId: return "link";      case UIA_MenuItemControlTypeId: return "menu item";
    case UIA_ListItemControlTypeId: return "list item";  case UIA_TabItemControlTypeId: return "tab";
    case UIA_TreeItemControlTypeId: return "tree item";  case UIA_TextControlTypeId: return "text";
    case UIA_DataItemControlTypeId: return "item";       case UIA_SliderControlTypeId: return "slider";
    case UIA_DocumentControlTypeId: return "text box";
    }
    return NULL;
}
typedef struct { HWND h; unsigned n; } LookReq;
static DWORD WINAPI look_thread(LPVOID a)
{
    LookReq rq = *(LookReq *)a; free(a);
    static const GUID CL = { 0xff48dba4, 0x60ef, 0x4201, { 0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e } }, II = { 0x30cbe57d, 0xd9d0, 0x452a, { 0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee } };
    HMODULE ole = LoadLibraryW(L"ole32.dll"), aut = LoadLibraryW(L"oleaut32.dll");
    HRESULT (WINAPI *init)(LPVOID, DWORD) = (HRESULT (WINAPI *)(LPVOID, DWORD))(void *)GetProcAddress(ole, "CoInitializeEx");
    HRESULT (WINAPI *make)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *) = (HRESULT (WINAPI *)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID *))(void *)GetProcAddress(ole, "CoCreateInstance");
    void (WINAPI *done)(void) = (void (WINAPI *)(void))(void *)GetProcAddress(ole, "CoUninitialize");
    void (WINAPI *sfree)(BSTR) = (void (WINAPI *)(BSTR))(void *)GetProcAddress(aut, "SysFreeString");
    UiStr u = { NULL, 0, 0 }; ui_raw(&u, "", 0); IUIAutomation *ui = NULL; IUIAutomationElement *root = NULL; IUIAutomationElementArray *all = NULL; IUIAutomationCacheRequest *cr = NULL; IUIAutomationCondition *cv = NULL;
    init(NULL, COINIT_MULTITHREADED);
    RECT wr = { 0, 0, 0, 0 }; GetWindowRect(rq.h, &wr);
    if (SUCCEEDED(make(&CL, NULL, CLSCTX_INPROC_SERVER, &II, (void **)&ui)) && ui && SUCCEEDED(IUIAutomation_CreateCacheRequest(ui, &cr)) && SUCCEEDED(IUIAutomation_get_ControlViewCondition(ui, &cv)) &&
        SUCCEEDED(IUIAutomation_ElementFromHandle(ui, rq.h, &root)) && root) {
        static const PROPERTYID P[] = { UIA_NamePropertyId, UIA_ControlTypePropertyId, UIA_BoundingRectanglePropertyId, UIA_IsPasswordPropertyId, UIA_IsOffscreenPropertyId, UIA_IsEnabledPropertyId, UIA_ValueValuePropertyId, UIA_AutomationIdPropertyId, UIA_ClassNamePropertyId, UIA_FrameworkIdPropertyId, UIA_ToggleToggleStatePropertyId, UIA_SelectionItemIsSelectedPropertyId };
        for (size_t i = 0; i < sizeof P / sizeof *P; i++) IUIAutomationCacheRequest_AddProperty(cr, P[i]);
        IUIAutomationCacheRequest_put_AutomationElementMode(cr, AutomationElementMode_None);
        int n = 0, out = 0, typed = 0, bare = 0, paged = 0;
        if (SUCCEEDED(IUIAutomationElement_FindAllBuildCache(root, TreeScope_Descendants, cv, cr, &all)) && all) IUIAutomationElementArray_get_Length(all, &n);
        wchar_t last[160] = L"";
        for (int i = 0; i < n && out < AI_ELS; i++) {
            IUIAutomationElement *e = NULL; if (FAILED(IUIAutomationElementArray_GetElement(all, i, &e)) || !e) continue;
            CONTROLTYPEID ct = 0; BOOL pass = FALSE, off = FALSE, en = TRUE; RECT r = { 0, 0, 0, 0 }; BSTR nm = NULL; const char *role;
            IUIAutomationElement_get_CachedControlType(e, &ct); IUIAutomationElement_get_CachedIsPassword(e, &pass); IUIAutomationElement_get_CachedIsOffscreen(e, &off); IUIAutomationElement_get_CachedIsEnabled(e, &en); IUIAutomationElement_get_CachedBoundingRectangle(e, &r);
            role = aw_role(ct); char more[130] = "", fw[24] = ""; int web = 0;
            {   BSTR q = NULL; IUIAutomationElement_get_CachedFrameworkId(e, &q); if (q) { WideCharToMultiByte(CP_UTF8, 0, q, -1, fw, sizeof fw - 1, NULL, NULL); sfree(q); } web = !strcmp(fw, "Chrome") || !strcmp(fw, "Gecko"); }
            if (web && ct == UIA_DocumentControlTypeId) {       /* the page itself: its value is the address */
                VARIANT v; memset(&v, 0, sizeof v); IUIAutomationElement_GetCachedPropertyValue(e, UIA_ValueValuePropertyId, &v); int is = v.vt == VT_BSTR && v.bstrVal && wcsstr(v.bstrVal, L"://");
                if (is && !paged) { char a8[900], t8[200]; if (WideCharToMultiByte(CP_UTF8, 0, v.bstrVal, -1, a8, sizeof a8, NULL, NULL)) { ai_url(t8, sizeof t8, a8); if (t8[0]) { ui_add(&u, "U\t%s\n", t8); paged = 1; } } }
                if (v.vt == VT_BSTR) sfree(v.bstrVal);
                if (is) role = NULL;
            }
            if (web && !pass && ct != UIA_TextControlTypeId && (role || ct == UIA_ImageControlTypeId || ct == UIA_GroupControlTypeId || ct == UIA_CustomControlTypeId)) {       /* what the HTML says about it */
                char id[80] = "", cls[300] = "", to[400] = ""; BSTR q = NULL; const char *st = en ? "" : "disabled"; VARIANT v;
                IUIAutomationElement_get_CachedAutomationId(e, &q); if (q) { WideCharToMultiByte(CP_UTF8, 0, q, -1, id, sizeof id - 1, NULL, NULL); sfree(q); } q = NULL;
                IUIAutomationElement_get_CachedClassName(e, &q); if (q) { WideCharToMultiByte(CP_UTF8, 0, q, -1, cls, sizeof cls - 1, NULL, NULL); sfree(q); }
                if (ct == UIA_HyperlinkControlTypeId) { memset(&v, 0, sizeof v); IUIAutomationElement_GetCachedPropertyValue(e, UIA_ValueValuePropertyId, &v); if (v.vt == VT_BSTR) { if (v.bstrVal) WideCharToMultiByte(CP_UTF8, 0, v.bstrVal, -1, to, sizeof to - 1, NULL, NULL); sfree(v.bstrVal); } }
                if (ct == UIA_CheckBoxControlTypeId || ct == UIA_ButtonControlTypeId) { memset(&v, 0, sizeof v); IUIAutomationElement_GetCachedPropertyValueEx(e, UIA_ToggleToggleStatePropertyId, TRUE, &v); if (v.vt == VT_I4 && en) st = v.lVal == 1 ? "on" : v.lVal ? "" : "off"; }
                if (ct == UIA_RadioButtonControlTypeId || ct == UIA_TabItemControlTypeId || ct == UIA_ListItemControlTypeId) { memset(&v, 0, sizeof v); IUIAutomationElement_GetCachedPropertyValueEx(e, UIA_SelectionItemIsSelectedPropertyId, TRUE, &v); if (v.vt == VT_BOOL && v.boolVal && en) st = "selected"; }
                ai_more(more, sizeof more, id, cls, to, st);
                if (!role && more[0] && r.right - r.left < 200 && r.bottom - r.top < 200 && bare < 60) role = "icon";
            }
            if (r.left < wr.left) r.left = wr.left;
            if (r.top < wr.top) r.top = wr.top;
            if (r.right > wr.right) r.right = wr.right;
            if (r.bottom > wr.bottom) r.bottom = wr.bottom;
            if (role && !pass && !off && (en || more[0] || ct == UIA_TextControlTypeId) && r.right - r.left > 3 && r.bottom - r.top > 3) {
                IUIAutomationElement_get_CachedName(e, &nm); wchar_t t[160] = L""; if (nm) wcsncpy(t, nm, 110);
                if (!strcmp(role, "text box")) {         /* and what is written in it */
                    VARIANT v; memset(&v, 0, sizeof v); IUIAutomationElement_GetCachedPropertyValue(e, UIA_ValueValuePropertyId, &v);
                    if (!t[0]) wcscpy(t, L"text box");
                    t[50] = 0; if (v.vt == VT_BSTR && v.bstrVal && v.bstrVal[0]) { wcscat(t, L" (contains: "); wcsncat(t, v.bstrVal, 80); wcscat(t, L")"); } else wcscat(t, L" (empty)");
                    if (v.vt == VT_BSTR && v.bstrVal && v.bstrVal[0] && typed++ < 5) {         /* the end of it: what was typed last */
                        size_t l = wcslen(v.bstrVal); wchar_t b[602]; const wchar_t *s = v.bstrVal + (l > 600 ? l - 600 : 0); if (*s >= 0xDC00 && *s < 0xE000) s++;
                        wcsncpy(b, s, 601); b[601] = 0; for (wchar_t *c = b; *c; c++) if (*c < 32) *c = ' ';
                        ui_add(&u, "T\t"); ai_w8(&u, b); ui_add(&u, "\n");
                    }
                    if (v.vt == VT_BSTR) sfree(v.bstrVal);
                }
                if (!t[0] && more[0] && bare < 60) { bare++; wchar_t w[90]; ai_u2w(more, w, 70); wcscpy(t, L"(no name) "); wcscat(t, w); }
                for (wchar_t *c = t; *c; c++) if (*c < 32) *c = ' ';
                if (t[wcsspn(t, L" ")] && !(ct == UIA_TextControlTypeId && !wcscmp(t, last))) {
                    ui_add(&u, "E\t%s\t", role); ai_w8(&u, t); ui_add(&u, "\t%ld\t%ld\t%ld\t%ld\t%s\n", r.left, r.top, r.right - r.left, r.bottom - r.top, more); out++; wcscpy(last, t);
                }
                if (nm) sfree(nm);
            }
            IUIAutomationElement_Release(e);
        }
    }
    if (all) IUIAutomationElementArray_Release(all);
    if (root) IUIAutomationElement_Release(root);
    if (cv) IUIAutomationCondition_Release(cv);
    if (cr) IUIAutomationCacheRequest_Release(cr);
    if (ui) IUIAutomation_Release(ui);
    done();
    ai_post(AW_LOOK, 0, (int)rq.n, u.s);
    return 0;
}
static void plat_ai_look(int content)
{
    UiStr u = { NULL, 0, 0 }; ui_raw(&u, "", 0);
    g_target = NULL; g_nwins = g_nmins = 0; memset(&g_look_m, 0, sizeof g_look_m); EnumWindows(look_enum, (LPARAM)&u); g_ai_app = g_target ? (long)g_target_pid : 0;
    if (g_look_m.s) ui_raw(&u, g_look_m.s, g_look_m.n);
    free(g_look_m.s);
    for (int i = 0; i < g_nmins && g_nwins < AI_WINS; i++) g_wins[g_nwins++] = g_mins[i];
    RECT r;
    if (g_target && GetWindowRect(g_target, &r)) {
        ui_add(&u, "R\t%ld\t%ld\t%ld\t%ld\n", r.left, r.top, r.right - r.left, r.bottom - r.top);
        HWND v = FindWindowExW(g_target, NULL, L"MSPaintView", NULL), c = v ? GetWindow(v, GW_CHILD) : NULL; RECT q, both;      /* Paint: the picture itself */
        if (v && GetWindowRect(v, &r) && (!c || (GetWindowRect(c, &q) && IntersectRect(&both, &r, &q)))) { if (c) r = both; ui_add(&u, "C\t%ld\t%ld\t%ld\t%ld\n", r.left, r.top, r.right - r.left, r.bottom - r.top); }
    }
    free(g_look_w); g_look_w = u.s;
    if (!content || !g_target) { ai_seen(g_look_w); return; }
    if ((g_ai.sw & AI_ACT) && !ai_quiet()) aw_front(g_target);
    LookReq *q = (LookReq *)malloc(sizeof *q); q->h = g_target; q->n = ++g_look_n;
    aw_thread(look_thread, q);
}
static void plat_ai_shot(void)
{
    Pet *p = ai_pet(); int x = p ? p->mon_l : 0, y = p ? p->mon_t : 0, w = p ? p->mon_r - x : 0, h = p ? p->mon_b - y : 0; void *px = NULL;
    HDC s = GetDC(NULL), m = CreateCompatibleDC(s);
    BITMAPINFO bi; memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    HBITMAP b = w > 0 && h > 0 ? CreateDIBSection(s, &bi, DIB_RGB_COLORS, &px, NULL, 0) : NULL;
    HGDIOBJ old = b ? SelectObject(m, b) : NULL;
    int ok = b && px && BitBlt(m, 0, 0, w, h, s, x, y, SRCCOPY | CAPTUREBLT);
    GdiFlush();
    ai_shot(ok ? (uint32_t *)px : NULL, w, h, x, y, w, h);
    if (old) SelectObject(m, old);
    if (b) DeleteObject(b);
    DeleteDC(m); ReleaseDC(NULL, s);
}
static int plat_ai_save(const unsigned char *png, size_t n, const char *name, char *where, size_t cap)
{
    wchar_t w[MAX_PATH + 16]; char d[900], p[1000];
    if (FAILED(SHGetFolderPathW(NULL, 0x27 /* CSIDL_MYPICTURES */ | 0x8000 /* made if missing */, NULL, 0, w))) return 0;
    wcscat(w, L"\\Clockwise"); CreateDirectoryW(w, NULL);
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, d, sizeof d, NULL, NULL)) return 0;
    snprintf(p, sizeof p, "%s\\%s", d, name); snprintf(where, cap, "%s", d);
    return png_put(p, png, n);
}
static void ai_message(AiMsg *m)
{
    if (m->kind == AW_HTTP) cw_http_done(m->tag, m->status, m->text);
    else if (m->kind == AW_LOOK) { if ((unsigned)m->status == g_look_n) { UiStr u = { NULL, 0, 0 }; ui_raw(&u, g_look_w ? g_look_w : "", g_look_w ? strlen(g_look_w) : 0); ui_raw(&u, m->text, strlen(m->text)); ai_seen(u.s); free(u.s); } }
    else { g_up.st = m->status ? UP_READY : UP_FAILED; }
    free(m->text); free(m);
}

/* ------------------------------------------------------------------ doing */
static HWND g_box, g_box_edit; static int g_box_who, g_box_plan; static WNDPROC g_edit_old;
static int aw_shuts(int x, int y)                        /* is the X or the minimize button of a window there right now? (it may have moved since it was looked at) */
{
    POINT pt = { x, y }; HWND h = WindowFromPoint(pt); if (h) h = GetAncestor(h, GA_ROOT);
    DWORD_PTR r = 0;
    return h && SendMessageTimeoutW(h, WM_NCHITTEST, 0, MAKELPARAM(x, y), SMTO_ABORTIFHUNG, 150, &r) && (r == HTCLOSE || r == HTMINBUTTON);
}
/* Clicks go through the pets. A program that is slow, or that looks which window is under the pointer when it gets round to the
 * click (Windows Forms), must still find them out of the way, so they stay like that for a moment: win_click_tick ends it */
static ULONGLONG g_glass_until;
static void pets_glass(int on)
{
    for (int k = 0; k < WHO_COUNT; k++) if (g_pets[k].alive && g_pets[k].pdat) {
        HWND h = PW(&g_pets[k])->wnd; LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE); SetWindowLongPtrW(h, GWL_EXSTYLE, on ? ex | WS_EX_TRANSPARENT : ex & ~(LONG_PTR)WS_EX_TRANSPARENT);
    }
}
static void win_click_tick(void) { if (g_glass_until && GetTickCount64() > g_glass_until) { g_glass_until = 0; pets_glass(0); } }
static void plat_ai_click(int i, int x, int y)
{
    (void)i;
    if ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) return;      /* never while the user is holding a button */
    pets_glass(1);                                       /* the pet is right on it: let the click through */
    POINT was; GetCursorPos(&was);
    if (!ai_wants_shut() && aw_shuts(x, y)) snprintf(g_ai.note, sizeof g_ai.note, "Did not click a window's close button, because you did not ask for that.");
    else {
    SetCursorPos(x, y);
    INPUT in[2]; memset(in, 0, sizeof in); in[0].type = in[1].type = INPUT_MOUSE;
    int swap = !!GetSystemMetrics(SM_SWAPBUTTON) ^ g_ai_right; in[0].mi.dwFlags = swap ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN; in[1].mi.dwFlags = swap ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP;
    SendInput(1, in, sizeof *in); Sleep(25); SendInput(1, in + 1, sizeof *in); Sleep(25);
    SetCursorPos(was.x, was.y);
    }
    g_glass_until = GetTickCount64() + 500;
}
static int typing_ok(void);
static int plat_ai_pen(int how, int x, int y)
{
    INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_MOUSE; int swap = GetSystemMetrics(SM_SWAPBUTTON);
    if (!g_glass_until) pets_glass(1);                   /* see-through from the first line to the last: Elite Octagon is under the pen most of the time, and Paint asks who is there on every move */
    g_glass_until = GetTickCount64() + 500;
    if (how == PEN_DOWN) {
        if (((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) || !typing_ok() || aw_shuts(x, y)) return 0;
    }
    SetCursorPos(x, y);                                  /* and a move that programs which only listen to the mouse itself notice too */
    in.mi.dwFlags = how == PEN_DOWN ? (swap ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN) : how == PEN_UP ? (swap ? MOUSEEVENTF_RIGHTUP : MOUSEEVENTF_LEFTUP) : MOUSEEVENTF_MOVE;
    SendInput(1, &in, sizeof in);
    if (how == PEN_DOWN || how == PEN_UP) Sleep(25);
    return 1;
}
static void plat_ai_front(int i, const char *name)
{
    (void)name; if (i < 0 || i >= g_nwins || !IsWindow(g_wins[i])) return;
    HWND h = g_wins[i]; if (IsIconic(h)) ShowWindow(h, SW_RESTORE);
    aw_front(h); if (GetForegroundWindow() != h) SwitchToThisWindow(h, TRUE);
    g_target = h; GetWindowThreadProcessId(h, &g_target_pid);
}
static int typing_ok(void) { HWND f = GetForegroundWindow(); DWORD pid = 0; if (f) GetWindowThreadProcessId(f, &pid); return f && !aw_ours(f) && (f == g_target || pid == g_target_pid); }      /* only into the program they were looking at */
static void aw_key(WORD vk, WORD uni)
{
    INPUT in[2]; memset(in, 0, sizeof in); in[0].type = in[1].type = INPUT_KEYBOARD;
    in[0].ki.wVk = in[1].ki.wVk = vk; in[0].ki.wScan = in[1].ki.wScan = uni ? uni : (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC);
    DWORD f = uni ? KEYEVENTF_UNICODE : (vk >= VK_PRIOR && vk <= VK_DOWN) ? KEYEVENTF_EXTENDEDKEY : 0;
    in[0].ki.dwFlags = f; in[1].ki.dwFlags = f | KEYEVENTF_KEYUP;
    SendInput(2, in, sizeof *in);
}
static void plat_ai_type(const char *t)
{
    if (!typing_ok()) { snprintf(g_ai.note, sizeof g_ai.note, "Stopped typing: another window came to the front."); ai_end(); return; }
    wchar_t *w = aw_wide(t);
    for (wchar_t *c = w; *c; c++) { if (*c == '\n') aw_key(VK_RETURN, 0); else if (*c == '\t') aw_key(VK_TAB, 0); else if (*c >= 32) aw_key(0, (WORD)*c); }
    free(w);
}
static int plat_ai_hold(const char *k, int down)
{
    if (!k) return typing_ok();
    if (down && !typing_ok()) return 0;
    static const WORD V[] = { VK_RETURN, VK_TAB, VK_ESCAPE, VK_BACK, VK_SPACE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_PRIOR, VK_NEXT, VK_DELETE, VK_LSHIFT, VK_LCONTROL };
    WORD v = k[1] ? 0 : (WORD)(k[0] >= 'a' ? k[0] - 32 : k[0]);
    for (size_t i = 0; i < sizeof V / sizeof *V; i++) if (!strcmp(HOLD_NAME[i], k)) v = V[i];
    if (!v) return 1;
    INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_KEYBOARD; in.ki.wVk = v; in.ki.wScan = (WORD)MapVirtualKeyW(v, MAPVK_VK_TO_VSC);
    in.ki.dwFlags = (down ? 0 : KEYEVENTF_KEYUP) | ((v >= VK_PRIOR && v <= VK_DOWN) || v == VK_DELETE ? KEYEVENTF_EXTENDEDKEY : 0);
    SendInput(1, &in, sizeof in); return 1;
}
static void plat_ai_key(const char *k)
{
    static const WORD V[] = { VK_RETURN, VK_TAB, VK_ESCAPE, VK_BACK, VK_SPACE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_PRIOR, VK_NEXT, VK_DELETE };
    if (!typing_ok()) return;
    static const struct { const char *k; WORD v; } ED[] = { { "copy", 'C' }, { "cut", 'X' }, { "paste", 'V' }, { "selectall", 'A' } };
    for (int i = 0; i < 4; i++) if (!strcmp(ED[i].k, k)) {
        wchar_t c[64] = L""; GetClassNameW(GetForegroundWindow(), c, 64);
        int con = !wcscmp(c, L"ConsoleWindowClass") || !wcscmp(c, L"CASCADIA_HOSTING_WINDOW_CLASS");       /* there Ctrl+C would stop the program */
        WORD mod = con && i == 2 ? VK_SHIFT : VK_CONTROL, v = con && i < 3 ? VK_INSERT : ED[i].v;
        INPUT in; memset(&in, 0, sizeof in); in.type = INPUT_KEYBOARD; in.ki.wVk = mod; in.ki.wScan = (WORD)MapVirtualKeyW(mod, MAPVK_VK_TO_VSC); SendInput(1, &in, sizeof in);
        if (v == VK_INSERT) { INPUT q[2]; memset(q, 0, sizeof q); q[0].type = q[1].type = INPUT_KEYBOARD; q[0].ki.wVk = q[1].ki.wVk = v; q[0].ki.dwFlags = KEYEVENTF_EXTENDEDKEY; q[1].ki.dwFlags = KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP; SendInput(2, q, sizeof *q); }
        else aw_key(v, 0);
        in.ki.dwFlags = KEYEVENTF_KEYUP; SendInput(1, &in, sizeof in);
        return;
    }
    for (size_t i = 0; i < sizeof V / sizeof *V; i++) if (!strcmp(AI_KEYS[i], k)) aw_key(V[i], 0);
}

/* ------------------------------------------------------------------ the box you write to a pet in, and the one that asks */
/* the menu and the box take the keyboard: the window that had it gets it back */
static HWND g_was_front;
static void front_tick(void) { HWND f = GetForegroundWindow(); DWORD pid = 0; if (f) GetWindowThreadProcessId(f, &pid); if (f && pid != GetCurrentProcessId() && !g_box) g_was_front = f; }
static void box_kill(void)
{
    HWND b = g_box; int mine = b && GetForegroundWindow() == b; g_box = g_box_edit = NULL;
    if (mine && IsWindow(g_was_front) && IsWindowVisible(g_was_front)) aw_front(g_was_front);        /* (before it goes: only who is in front may pass it on) */
    if (b) DestroyWindow(b);
}
static void box_done(int yes)
{
    if (!g_box) return;
    wchar_t w[900] = L""; int who = g_box_who, plan = g_box_plan;
    if (g_box_edit) GetWindowTextW(g_box_edit, w, 900);
    box_kill();
    if (plan) { if (yes) aw_front(g_target); ai_confirm(yes); }
    else { if (!yes) w[0] = 0; UiStr u = { NULL, 0, 0 }; ai_w8(&u, w); ai_talk(who, u.s ? u.s : ""); free(u.s); }
}
static LRESULT CALLBACK edit_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_KEYDOWN && wp == VK_RETURN) { box_done(1); return 0; }
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) { box_done(0); return 0; }
    if (m == WM_CHAR && (wp == '\r' || wp == 27)) return 0;
    return CallWindowProcW(g_edit_old, h, m, wp, lp);
}
/* the text box is a speech bubble with its tail on the pet */
#define BUB_W 290
#define BUB_H 47
static HRGN bub_rgn(int W, int H, int dpi)
{
    int T = MulDiv(9, dpi, 96), r = MulDiv(22, dpi, 96), c = W / 2; POINT p[3] = { { c - MulDiv(7, dpi, 96), H - T - 2 }, { c + MulDiv(5, dpi, 96), H - T - 2 }, { c - MulDiv(2, dpi, 96), H } };
    HRGN a = CreateRoundRectRgn(0, 0, W + 1, H - T + 1, r, r), b = CreatePolygonRgn(p, 3, WINDING);
    CombineRgn(a, a, b, RGN_OR); DeleteObject(b); return a;
}
static int bub_dpi(void) { RECT r; GetClientRect(g_box, &r); return MulDiv(r.right, 96, BUB_W); }
static void box_tick(void)
{
    front_tick();
    if (!g_box) return;
    if (g_box_plan) { if (g_ai.phase != AP_CONFIRM) box_kill(); return; }
    RECT r; GetWindowRect(g_box, &r); int x, y;           /* the box stays above him */
    if (!ai_box_at(g_box_who, r.right - r.left, r.bottom - r.top, &x, &y)) box_kill();
    else if (abs(x - r.left) + abs(y - r.top) > 2) SetWindowPos(g_box, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    static int n;
    if (g_box && ++n % 12 == 0) SetWindowPos(g_box, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);        /* over what the others say */
}
static LRESULT CALLBACK box_proc(HWND h, UINT m, WPARAM wp, LPARAM lp)
{
    if (h == g_box && !g_box_plan) {
        if (m == WM_PAINT) {
            PAINTSTRUCT ps; HDC dc = BeginPaint(h, &ps); RECT r; GetClientRect(h, &r); int dpi = bub_dpi();
            HRGN g = bub_rgn(r.right, r.bottom, dpi); HBRUSH ink = CreateSolidBrush(RGB(44, 40, 56));
            FillRgn(dc, g, (HBRUSH)GetStockObject(WHITE_BRUSH)); FrameRgn(dc, g, ink, MulDiv(2, dpi, 96), MulDiv(2, dpi, 96)); DeleteObject(ink); DeleteObject(g);
            HFONT old = (HFONT)SelectObject(dc, (HFONT)SendMessageW(g_box_edit, WM_GETFONT, 0, 0)); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(112, 112, 120));
            r.left = r.right - MulDiv(30, dpi, 96); r.bottom -= MulDiv(9, dpi, 96); DrawTextW(dc, L"\x00D7", 1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            SelectObject(dc, old); EndPaint(h, &ps); return 0;
        }
        if (m == WM_ERASEBKGND) return 1;
        if (m == WM_LBUTTONDOWN) { RECT r; GetClientRect(h, &r); if ((short)LOWORD(lp) > r.right - MulDiv(30, bub_dpi(), 96)) box_done(0); else SetFocus(g_box_edit); return 0; }
        if (m == WM_SETFOCUS || (m == WM_ACTIVATE && LOWORD(wp) != WA_INACTIVE)) { SetFocus(g_box_edit); return 0; }
    }
    if (m == WM_COMMAND && (LOWORD(wp) == 1 || LOWORD(wp) == 2) && HIWORD(wp) == BN_CLICKED) { box_done(LOWORD(wp) == 1); return 0; }
    if (m == WM_CLOSE) { box_done(0); return 0; }
    if (m == WM_CTLCOLORSTATIC) { SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); }
    return DefWindowProcW(h, m, wp, lp);
}
static void box_open(Pet *p, const char *plan)
{
    static ATOM cls; static HFONT font; static int fdpi;
    if (!cls) { WNDCLASSW c; memset(&c, 0, sizeof c); c.lpfnWndProc = box_proc; c.hInstance = g_inst; c.hCursor = LoadCursor(NULL, IDC_ARROW); c.hbrBackground = GetSysColorBrush(COLOR_WINDOW); c.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1)); c.lpszClassName = L"ClockwiseTalk"; cls = RegisterClassW(&c); }
    if (g_box) { HWND b = g_box; g_box = g_box_edit = NULL; DestroyWindow(b); }
    int dpi = (int)PW(p)->dpi; if (dpi < 96) dpi = 96;
#define DX(v) MulDiv(v, dpi, 96)
    if (fdpi != dpi) { if (font) DeleteObject(font); font = CreateFontW(-DX(15), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI"); fdpi = dpi; }
    if (!plan) {
        int W = DX(BUB_W), H = DX(BUB_H), x, y; wchar_t t[160]; swprintf(t, 160, L"Say something to %ls", CHARS[p->who].name);
        if (!ai_box_at(p->who, W, H, &x, &y)) return;
        g_box_who = p->who; g_box_plan = 0;
        g_box = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"ClockwiseTalk", t, WS_POPUP | WS_CLIPCHILDREN, x, y, W, H, NULL, NULL, g_inst, NULL);
        if (!g_box) { g_ai.writing = 0; return; }
        SetWindowRgn(g_box, bub_rgn(W, H, dpi), FALSE);
        g_box_edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, DX(12), DX(9), W - DX(42), DX(21), g_box, NULL, g_inst, NULL);
        SendMessageW(g_box_edit, EM_SETLIMITTEXT, 880, 0); SendMessageW(g_box_edit, WM_SETFONT, (WPARAM)font, TRUE);
        SendMessageW(g_box_edit, 0x1501 /* EM_SETCUEBANNER */, TRUE, (LPARAM)t);
        g_edit_old = (WNDPROC)SetWindowLongPtrW(g_box_edit, GWLP_WNDPROC, (LONG_PTR)edit_proc);
        ShowWindow(g_box, SW_SHOW); aw_front(g_box); SetFocus(g_box_edit);
        return;
    }
    int lines = 1; for (const char *c = plan; *c; c++) lines += *c == '\n';
    int W = DX(420), H = DX(92) + lines * DX(22); DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU, ex = WS_EX_TOPMOST | WS_EX_DLGMODALFRAME;
    RECT r = { 0, 0, W, H }; AdjustWindowRectEx(&r, st, FALSE, ex); int ww = r.right - r.left, wh = r.bottom - r.top, x = (int)p->px - ww / 2, y = (int)(p->py - stand_height(p)) - wh - DX(60);
    if (x < p->work_l + 8) x = p->work_l + 8;
    if (x + ww > p->work_r - 8) x = p->work_r - 8 - ww;
    if (y < p->work_t + 8) y = p->work_t + 8;
    wchar_t t[160]; swprintf(t, 160, L"%ls wants to do this for you", CHARS[p->who].name);
    g_box = CreateWindowExW(ex, L"ClockwiseTalk", t, st, x, y, ww, wh, NULL, NULL, g_inst, NULL);
    if (!g_box) return;
    g_box_who = p->who; g_box_plan = 1; HWND k[3]; int n = 0; wchar_t *w = aw_wide(plan);
    k[n++] = CreateWindowExW(0, L"STATIC", w, WS_CHILD | WS_VISIBLE | SS_NOPREFIX | SS_LEFTNOWORDWRAP, DX(16), DX(14), W - DX(32), lines * DX(22), g_box, NULL, g_inst, NULL);
    k[n++] = CreateWindowExW(0, L"BUTTON", L"No", WS_CHILD | WS_VISIBLE | WS_TABSTOP, W - DX(204), H - DX(42), DX(90), DX(30), g_box, (HMENU)2, g_inst, NULL);
    k[n++] = CreateWindowExW(0, L"BUTTON", L"Do it", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, W - DX(106), H - DX(42), DX(90), DX(30), g_box, (HMENU)1, g_inst, NULL);
    for (int i = 0; i < n; i++) SendMessageW(k[i], WM_SETFONT, (WPARAM)font, TRUE);
    free(w);
    ShowWindow(g_box, SW_SHOW); aw_front(g_box); SetFocus(k[n - 1]);
#undef DX
}
static void plat_ai_talk(Pet *p) { box_open(p, NULL); }
static void plat_ai_confirm(const char *plan) { Pet *p = ai_pet(); if (p) box_open(p, plan); }
static void plat_ai_settings(void) { g_ui_front++; open_studio(); }
