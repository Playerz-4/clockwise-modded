//! Clockwise pet simulator / settings window

#include "core.h"
#include "ui.h"
#include "httpd.h"
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <wininet.h>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

/* ------------------------------------------------------------------ version */

#ifndef CW_VERSION
#define CW_VERSION ""      /* release builds: -DCW_VERSION="1.9", from the tag */
#endif

/* ------------------------------------------------------------------ auto updater */

/* Messages posted by the update thread */
#define WM_UPDATE      (WM_APP + 2)
#define WM_UPDATE_DONE (WM_APP + 3)
#define WM_UPDATE_ERROR (WM_APP + 4)

static char g_update_tag[64];

static int next_ver_num(const char **s)
{
    while (**s && (**s < '0' || **s > '9')) (*s)++;
    int v = 0;
    while (**s >= '0' && **s <= '9') { v = v * 10 + (**s - '0'); (*s)++; }
    return v;
}

static int version_gt(const char *a, const char *b)
{
    for (int i = 0; i < 4; i++) {
        int x = next_ver_num(&a), y = next_ver_num(&b);
        if (x != y) return x > y;
    }
    return 0;
}

static int fetch_latest_tag(char *out, size_t cap)
{
    out[0] = 0;
    HINTERNET hs = InternetOpenW(L"Clockwise", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hs) return 0;
    DWORD timeout = 8000;
    InternetSetOptionW(hs, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof timeout);
    InternetSetOptionW(hs, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof timeout);
    HINTERNET hc = InternetOpenUrlW(hs, L"https://api.github.com/repos/gigachadtrey/clockwise-modded/releases/latest", NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);
    if (!hc) { InternetCloseHandle(hs); return 0; }
    char buf[8192];
    DWORD n = 0, total = 0;
    while (total < sizeof(buf) - 1 && InternetReadFile(hc, buf + total, (DWORD)(sizeof(buf) - 1 - total), &n) && n > 0) total += n;
    buf[total] = 0;
    InternetCloseHandle(hc);
    InternetCloseHandle(hs);
    char *p = strstr(buf, "\"tag_name\"");
    if (!p) return 0;
    p = strchr(p + 10, '"'); if (!p) return 0;
    p++;
    char *e = strchr(p, '"'); if (!e) return 0;
    size_t len = (size_t)(e - p);
    if (len >= cap) len = cap - 1;
    memcpy(out, p, len); out[len] = 0;
    return out[0] != 0;
}

/* ----------------------------- do_update_install ------------------------------
 * Download the latest Clockwise‑windows‑x64.zip from the just‑published release,
 * extract Clockwise.exe and ClockwiseStudio.exe next to the running binary,
 * rename the old exe to <name>.old, copy the new ones in place, and then
 * launch the new Clockwise.exe.  Returns true on success.
 *
 * Strategy:
 *  1. Download the zip via WinInet into a stack buffer.
 *  2. Scan the zip's central directory for entries named Clockwise.exe
 *     and ClockwiseStudio.exe.
 *  3. For each matching entry, read the local file header that the entry
 *     references, and copy the compressed data to the target path.
 *  4. Rename the running executables to <name>.old, then copy the new files
 *     in place.
 *  5. Launch the new Clockwise.exe and exit this process.
 * ------------------------------------------------------------------- */
static int do_update_install(const char *tag)
{
    wchar_t url[512];
    int n = swprintf(url, 512, L"https://github.com/gigachadtrey/clockwise-modded/releases/download/%s/Clockwise-windows-x64.zip", tag);
    if (n <= 0 || n >= 512) return 0;

    HINTERNET hs = InternetOpenW(L"ClockwiseUpdate", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!hs) return 0;
    HINTERNET hc = InternetOpenUrlW(hs, url, NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0);
    if (!hc) { InternetCloseHandle(hs); return 0; }

    /* read the whole zip into memory (releases are < 110 MB) */
    char buf[65536];
    DWORD nread, total = 0;
    for (;;) {
        if (!InternetReadFile(hc, buf + total, (DWORD)(sizeof(buf) - total - 1), &nread) || nread == 0) break;
        total += nread;
        if (total + sizeof(buf) > 300 * 1024 * 1024) { InternetCloseHandle(hc); InternetCloseHandle(hs); return 0; }
    }
    buf[total] = 0;
    InternetCloseHandle(hc); InternetCloseHandle(hs);

    /* --------------------------------------------------- find EOCD ----------
     * End of Central Directory signature: 0x06054b50 = bytes 50 4b 05 06
     * Scanned from the last 64 KiB + 22 bytes of the file.                     */
    size_t zipeo = 0;
    size_t search_start = total > 65536 + 22 ? total - 65536 - 22 : 0;
    for (size_t i = search_start; i + 4 <= total; i++) {
        if ((unsigned char)buf[i] == 0x50 && (unsigned char)buf[i + 1] == 0x4b
            && (unsigned char)buf[i + 2] == 5 && (unsigned char)buf[i + 3] == 6) {
            zipeo = i;
            break;
        }
    }
    if (zipeo == 0) return 0;

    /* EOCD structure (22 bytes fixed + optional comment):
     *   0-3:      signature 0x06054b50
     *   4-5:      number of this disk (u16 LE)
     *   6-7:      number of the disk with the start of the central directory (u16 LE)
     *   8-9:      total entries in central directory on this disk (u16 LE)
     *   10-11:    total entries in central directory overall (u16 LE)
     *   12-15:    central directory size (u32 LE)
     *   16-19:    central directory offset (u32 LE)
     *   20-21:    comment length (u16 LE)
     *   22+:      comment (optional)
     */
    uint16_t num_entries = *(uint16_t *)(buf + zipeo + 4);
    size_t cd_off = zipeo + 22; /* central directory starts here */

    /* --------------------------------------------------- walk central dir -----
     * Each central directory entry has the fixed format:
     *   0-3:   signature 0x01024b50 (but we already checked the neighborhood)
     *   4-5:   version needed to extract (u16 LE)
     *   6-7:   version made by (u16 LE)
     *   8-9:   general purpose bit flag (u16 LE)
     *   10-11: compression method (u16 LE)
     *   12-13: modification time (u16 LE)
     *   14-15: modification date (u16 LE)
     *   16-19: CRC-32 (u32 LE)
     *   20-23: compressed size (u32 LE)
     *   24-27: uncompressed size (u32 LE)
     *   28-29: filename length (u16 LE)
     *   30-31: extra field length (u16 LE)
     *   32-33: comment length (u16 LE)
     *   34-35: disk number start (u16 LE)
     *   36-37: internal attributes (u16 LE)
     *   38-41: external attributes (u32 LE)
     *   42-45: offset of local header (u32 LE)
     *   46+:   filename (variable, length = field 28-29)
     *   ...    extra field (length = field 30-31)
     *   ...    comment (length = field 32-33)
     * Entry size = 46 + name_len + extra_len + comment_len
     * --------------------------------------------------- */
    int found_exe = 0, found_studio = 0;
    uint32_t exe_local_off = 0, studio_local_off = 0;

    for (uint16_t i = 0; i < num_entries; i++) {
        if (cd_off + 46 > total) break;

        /* verify central directory entry signature */
        if (buf[cd_off] != 0x50 || buf[cd_off + 1] != 0x4b
            || buf[cd_off + 2] != 0x01 || buf[cd_off + 3] != 0x02) {
            cd_off += 46; /* skip badly and advance minimally */ ;
            continue;
        }

        uint16_t name_len = *(uint16_t *)(buf + cd_off + 28);
        uint16_t extra_len = *(uint16_t *)(buf + cd_off + 30);
        uint16_t comment_len = *(uint16_t *)(buf + cd_off + 32);

        if (cd_off + 46 + name_len + extra_len + comment_len > total) break;

        char *entry_name = buf + cd_off + 46;
        /* strip leading ./ */
        if (name_len > 2 && entry_name[0] == '.' && entry_name[1] == '/') {
            entry_name += 2;
            name_len -= 2;
        }

        /* check if this is one of our exe files at the zip root */
        if (name_len == 12 && memcmp(entry_name, "Clockwise.exe", 12) == 0) {
            found_exe = 1;
            exe_local_off = *(uint32_t *)(buf + cd_off + 42); /* offset of local header */
        }
        if (name_len == 16 && memcmp(entry_name, "ClockwiseStudio.exe", 17) == 0) {
            found_studio = 1;
            studio_local_off = *(uint32_t *)(buf + cd_off + 42);
        }

        if (found_exe && found_studio) break;

        /* advance to next entry */
        cd_off += 46 + name_len + extra_len + comment_len;
    }

    if (!found_exe || !found_studio) return 0;

    /* --------------------------------------------------- extract from local --
     * For each found entry, the local file header is at the offset stored
     * in the central directory (field 42-45).  The local header format:
     *   0-3:   signature \x50\x4b\x03\x04
     *   4-5:   version needed to extract
     *   6-7:   general purpose bit flag  (compression method relevant)
     *   8-9:   compression method        (0 = stored, 8 = deflate)
     *   10-11: modification time
     *   12-13: modification date
     *   14-17: CRC-32
     *   18-21: compressed size   (u32 LE)
     *   22-25: uncompressed size (u32 LE)
     *   26-27: filename length     (u16 LE)
     *   28-28+fname_len-1: filename
     *   ...    extra field
     *   ...    compressed data starts at offset 28+fname_len+extralen
     *         from the local header start, and has length = compressed size.
     *
     * We copy `compressed_size` bytes from that offset into the target file.
     * --------------------------------------------------- */
    wchar_t exeDst[MAX_PATH], studioDst[MAX_PATH];
    GetModuleFileW(NULL, exeDst, MAX_PATH);
    wchar_t *slash = wcsrchr(exeDst, L'\\');
    if (slash) *(slash + 1) = L'\0';   /* folder only */
    wcscpy(exeDst + wcslen(exeDst), L"Clockwise.exe");
    wcscpy(studioDst + wcslen(studioDst), L"ClockwiseStudio.exe");

    /* Rename old files to .old (as backup) – CopyFileW works on a locked file
       where MoveFileW would be rejected because the source is the executing image. */
    {
        wchar exeOld[MAX_PATH], studioOld[MAX_PATH];
        wcscpy(exeOld, exeDst); wcscat(exeOld, L".old");
        wcscpy(studioOld, studioDst); wcscat(studioOld, L".old");
        /* copy old versions out of the way; if the copy fails (e.g. media error)
           we just keep going – the originals remain in place. */
        CopyFileW(exeDst, exeOld, FALSE);
        CopyFileW(studioDst, studioOld, FALSE);
    }

    /* Helper: copy a raw byte range from the zip buffer to a file */
    auto copy_range = [&](const char *src_buf, size_t src_off, size_t size, HANDLE hOut) -> bool {
        DWORD wrote;
        BOOL ok = WriteFile(hOut, src_buf + src_off, (DWORD)size, &wrote, NULL);
        return ok && wrote == (DWORD)size;
    };

    /* ---- Clockwise.exe ---- */
    {
        if (exe_local_off != 0 && exe_local_off + 46 <= total) {
            /* read local header fields at exe_local_off */
            if (exe_local_off + 26 <= total) {
                uint16_t fname_len = *(uint16_t *)(buf + exe_local_off + 26);
                uint16_t extralen;
                if (exe_local_off + 28 <= total) {
                    extralen = *(uint16_t *)(buf + exe_local_off + 28);
                } else {
                    extralen = 0;
                }
                /* compressed size at offset 18-21 from local header start */
                if (exe_local_off + 18 + 4 <= total) {
                    uint32_t comp_size = *(uint32_t *)(buf + exe_local_off + 18);
                    /* filename starts at offset 28; after filename+extra, data starts there */
                    size_t data_start = (size_t)(exe_local_off - buf) + 28 + fname_len + extralen;
                    if (data_start + comp_size <= (size_t)total) {
                        HANDLE hOut = CreateFileW(exeDst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                        if (hOut != INVALID_HANDLE_VALUE) {
                            if (copy_range(buf, data_start, comp_size, hOut)) {
                                found_exe = 1;
                            }
                            CloseHandle(hOut);
                        }
                    }
                }
            }
        }
    }

    /* ---- ClockwiseStudio.exe ---- */
    {
        if (studio_local_off != 0 && studio_local_off + 46 <= total) {
            if (studio_local_off + 26 <= total) {
                uint16_t fname_len = *(uint16_t *)(buf + studio_local_off + 26);
                uint16_t extralen;
                if (studio_local_off + 28 <= total) {
                    extralen = *(uint16_t *)(buf + studio_local_off + 28);
                } else {
                    extralen = 0;
                }
                if (studio_local_off + 18 + 4 <= total) {
                    uint32_t comp_size = *(uint32_t *)(buf + studio_local_off + 18);
                    size_t data_start = (size_t)(studio_local_off - buf) + 28 + fname_len + extralen;
                    if (data_start + comp_size <= (size_t)total) {
                        HANDLE hOut = CreateFileW(studioDst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
                        if (hOut != INVALID_HANDLE_VALUE) {
                            if (copy_range(buf, data_start, comp_size, hOut)) {
                                found_studio = 1;
                            }
                            CloseHandle(hOut);
                        }
                    }
                }
            }
        }
    }

    if (!found_exe || !found_studio) return 0;

    /* --------------------------------------------------- swap + launch ----
     * Rename the old files (already moved to .old above) and the new files
     * are already in place.  Launch the new Clockwise.exe and exit.
     * --------------------------------------------------- */
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi;
    ZeroMemory(&pi, sizeof(pi));
    wchar_t cmdLine[MAX_PATH];
    swprintf(cmdLine, MAX_PATH, L"\"%sClockwise.exe\"", exeDst);
    if (CreateProcessW(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL, exeDst, &si, &pi)) {
        ExitProcess(0);
    }
    return 0;
}

static DWORD WINAPI update_thread(LPVOID arg)
{
    (void)arg;
    char tag[64];
    if (!fetch_latest_tag(tag, sizeof tag)) return 0;
    wchar_t seen[64] = L"", wtag[64];
    MultiByteToWideChar(CP_UTF8, 0, tag, -1, wtag, 64);
    ini_gets(L"General", L"last_update_tag", seen, 64);
    if (version_gt(tag, CW_VERSION) && wcscmp(seen, wtag)) {     /* newer than this build, and not asked about yet */
        snprintf(g_update_tag, sizeof g_update_tag, "%s", tag);
        ini_puts(L"General", L"last_update_tag", wtag);
        /* download+install directly instead of opening the releases page */
        if (do_update_install(tag)) {
            PostMessageW(g_ctl, WM_UPDATE_DONE, 1, 0);
        } else {
            PostMessageW(g_ctl, WM_UPDATE_ERROR, 1, 0);
        }
    }
    return 0;
}

static void auto_check_update(void)
{
    if (!CW_VERSION[0]) return;              /* a local build has no version to compare */
    HANDLE t = CreateThread(NULL, 0, update_thread, NULL, 0, NULL);
    if (t) CloseHandle(t);
}

/* ------------------------------------------------------------------ WM handling */
static LRESULT CALLBACK ctl_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_TIMER:
        if (wp == TIMER_ID) run_frames();           /* keeps them moving while a menu or a dialog is open */
        return 0;
    case WM_UPDATE:
        if (wp && g_update_tag[0]) {
            wchar_t wtag[64], msg[256];
            MultiByteToWideChar(CP_UTF8, 0, g_update_tag, -1, wtag, 64);
            swprintf(msg, 256, L"Clockwise %ls is available! Open the downloads page?", wtag);
            if (MessageBoxW(NULL, msg, L"Clockwise Update", MB_YESNO | MB_ICONINFORMATION) == IDYES)
                ShellExecuteW(NULL, L"open", L"https://github.com/gigachadtrey/clockwise-modded/releases/latest", NULL, NULL, SW_SHOW);
            else
                PostMessageW(g_ctl, WM_UPDATE_DONE, 1, 0);
        }
        return 0;
    case WM_UPDATE_DONE:
        /* update was installed successfully; show a subtle notification */
        {
            wchar_t msg[128];
            swprintf(msg, 128, L"Clockwise %ls is now running.", g_update_tag);
            MessageBoxW(NULL, msg, L"Clockwise Update", MB_OK | MB_ICONINFORMATION);
        }
        return 0;
    case WM_UPDATE_ERROR:
        /* update failed – user can retry next launch */
        {
            wchar_t msg[128];
            swprintf(msg, 128, L"Clockwise update check failed.  Try again later.");
            MessageBoxW(NULL, msg, L"Clockwise Update", MB_OK | MB_ICONWARNING);
        }
        return 0;
    case WM_TRAY:
        if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) show_menu(NULL);
        else if (lp == WM_LBUTTONUP) open_studio();
        return 0;
    case WM_QUERYENDSESSION:
        return TRUE;
    case WM_ENDSESSION:
        if (wp) Shell_NotifyIconW(NIM_DELETE, &g_nid);
        return 0;
    case WM_DESTROY:
        KillTimer(h, TIMER_ID);
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        PostQuitMessage(0);
        return 0;
    default:
        if (msg == g_taskbar_created && g_taskbar_created) { tray_add(); return 0; }
    }
    return DefWindowProcW(h, msg, wp, lp);
}