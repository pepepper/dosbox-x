/*
 * Windows CE replacement for src/libs/tinyfiledialogs/tinyfiledialogs.c.
 *
 * The real tinyfiledialogs needs desktop Win32 (comdlg32 GetOpenFileName,
 * SHBrowseForFolder, consoles, _popen ...), none of which exist on CE.
 * Message boxes go to MessageBoxW, file dialogs to GetOpenFileNameW/GetSaveFileNameW (folders are
 * picked with the save dialog); input and color dialogs behave as if Cancel was pressed (NULL).
 */
#include <windows.h>
#include <commdlg.h>
#include <string.h>
#include "../../libs/tinyfiledialogs/tinyfiledialogs.h"

char tinyfd_version[8] = "ce-stub";
char tinyfd_needs[] = "Windows CE: dialogs are not available";
int tinyfd_verbose = 0;
int tinyfd_silent = 1;
int tinyfd_allowCursesDialogs = 0;
int tinyfd_forceConsole = 0;
int tinyfd_assumeGraphicDisplay = 0;
int tinyfd_winUtf8 = 0;
char tinyfd_response[1024];

static wchar_t *a2w(const char *s, wchar_t *buf, int n)
{
    if (!s) { buf[0] = 0; return buf; }
    if (!MultiByteToWideChar(CP_ACP, 0, s, -1, buf, n)) buf[0] = 0;
    buf[n - 1] = 0;
    return buf;
}

char *tinyfd_utf8toMbcs(char const *s) { (void)s; return NULL; }
char *tinyfd_utf16toMbcs(wchar_t const *s) { (void)s; return NULL; }
wchar_t *tinyfd_mbcsTo16(char const *s) { (void)s; return NULL; }
char *tinyfd_mbcsTo8(char const *s) { (void)s; return NULL; }
wchar_t *tinyfd_utf8to16(char const *s) { (void)s; return NULL; }
char *tinyfd_utf16to8(wchar_t const *s) { (void)s; return NULL; }

char const *tinyfd_getGlobalChar(char const *name)
{
    if (name && !strcmp(name, "tinyfd_version")) return tinyfd_version;
    if (name && !strcmp(name, "tinyfd_needs")) return tinyfd_needs;
    if (name && !strcmp(name, "tinyfd_response")) return tinyfd_response;
    return NULL;
}

int tinyfd_getGlobalInt(char const *name)
{
    if (!name) return -1;
    if (!strcmp(name, "tinyfd_verbose")) return tinyfd_verbose;
    if (!strcmp(name, "tinyfd_silent")) return tinyfd_silent;
    if (!strcmp(name, "tinyfd_allowCursesDialogs")) return tinyfd_allowCursesDialogs;
    if (!strcmp(name, "tinyfd_forceConsole")) return tinyfd_forceConsole;
    if (!strcmp(name, "tinyfd_assumeGraphicDisplay")) return tinyfd_assumeGraphicDisplay;
    if (!strcmp(name, "tinyfd_winUtf8")) return tinyfd_winUtf8;
    return -1;
}

int tinyfd_setGlobalInt(char const *name, int v)
{
    if (!name) return -1;
    if (!strcmp(name, "tinyfd_verbose")) { tinyfd_verbose = v; return v; }
    if (!strcmp(name, "tinyfd_silent")) { tinyfd_silent = v; return v; }
    if (!strcmp(name, "tinyfd_allowCursesDialogs")) { tinyfd_allowCursesDialogs = v; return v; }
    if (!strcmp(name, "tinyfd_forceConsole")) { tinyfd_forceConsole = v; return v; }
    if (!strcmp(name, "tinyfd_assumeGraphicDisplay")) { tinyfd_assumeGraphicDisplay = v; return v; }
    if (!strcmp(name, "tinyfd_winUtf8")) { tinyfd_winUtf8 = v; return v; }
    return -1;
}

void tinyfd_beep(void) { MessageBeep(MB_OK); }

static UINT msgbox_flags_w(const wchar_t *type, const wchar_t *icon, int def)
{
    UINT f = MB_OK;
    if (type) {
        if (!wcscmp(type, L"okcancel")) f = MB_OKCANCEL;
        else if (!wcscmp(type, L"yesno")) f = MB_YESNO;
        else if (!wcscmp(type, L"yesnocancel")) f = MB_YESNOCANCEL;
    }
    if (icon) {
        if (!wcscmp(icon, L"warning")) f |= MB_ICONWARNING;
        else if (!wcscmp(icon, L"error")) f |= MB_ICONERROR;
        else if (!wcscmp(icon, L"question")) f |= MB_ICONQUESTION;
        else f |= MB_ICONINFORMATION;
    }
    /* tinyfd: default button 0 = cancel/no, 1 = ok/yes, 2 = no (yesnocancel) */
    if (def == 0 && f != MB_OK) f |= MB_DEFBUTTON2;
    return f | MB_TOPMOST | MB_SETFOREGROUND;
}

int tinyfd_messageBoxW(wchar_t const *title, wchar_t const *msg, wchar_t const *type,
                       wchar_t const *icon, int def)
{
    int r = MessageBoxW(NULL, msg ? msg : L"", title ? title : L"", msgbox_flags_w(type, icon, def));
    /* tinyfd return: 0 cancel/no, 1 ok/yes, 2 no in yesnocancel */
    switch (r) {
    case IDOK: case IDYES: return 1;
    case IDNO: return (type && !wcscmp(type, L"yesnocancel")) ? 2 : 0;
    default: return 0;
    }
}

int tinyfd_messageBox(char const *title, char const *msg, char const *type,
                      char const *icon, int def)
{
    wchar_t wt[256], wm[1024], wty[32], wi[32];
    return tinyfd_messageBoxW(a2w(title, wt, 256), a2w(msg, wm, 1024),
                              type ? a2w(type, wty, 32) : NULL,
                              icon ? a2w(icon, wi, 32) : NULL, def);
}

int tinyfd_notifyPopupW(wchar_t const *title, wchar_t const *msg, wchar_t const *icon)
{
    return tinyfd_messageBoxW(title, msg, L"ok", icon, 1);
}

int tinyfd_notifyPopup(char const *title, char const *msg, char const *icon)
{
    return tinyfd_messageBox(title, msg, "ok", icon, 1);
}

char *tinyfd_inputBox(char const *t, char const *m, char const *d) { (void)t; (void)m; (void)d; return NULL; }
wchar_t *tinyfd_inputBoxW(wchar_t const *t, wchar_t const *m, wchar_t const *d) { (void)t; (void)m; (void)d; return NULL; }

/* ---- file dialogs ----
 * The device's coredll has GetOpenFileNameW/GetSaveFileNameW (the standard CE file dialog), but no
 * SHBrowseForFolder: a folder is picked with the save dialog (open the folder, press OK). Only one
 * file can be picked ("multiple" is ignored). Paths are returned in the ANSI code page, which is
 * what the rest of the CE port passes to the wrapped file APIs. */
static wchar_t fd_result_w[MAX_PATH * 2];
static char fd_result[MAX_PATH * 2];

/* "desc\0pat;pat\0All files (*.*)\0*.*\0\0"; patterns that differ only in case are dropped */
static void fd_filter(wchar_t *out, int outn, int n, wchar_t const *const *pats, const wchar_t *desc)
{
    int len = 0, i, j;
    out[0] = 0;
    if (n > 0 && pats) {
        const wchar_t *d = (desc && desc[0]) ? desc : L"Files";
        int k = (int)wcslen(d);
        if (k > outn / 2) k = outn / 2;
        wcsncpy(out, d, k); len = k; out[len++] = 0;
        for (i = 0; i < n; i++) {
            if (!pats[i] || !pats[i][0]) continue;
            for (j = 0; j < i; j++) if (pats[j] && !_wcsicmp(pats[j], pats[i])) break;
            if (j < i) continue;
            k = (int)wcslen(pats[i]);
            if (len + k + 2 >= outn - 32) break;
            if (out[len - 1] != 0) out[len++] = L';';
            wcscpy(out + len, pats[i]); len += k;
        }
        out[len++] = 0;
    }
    wcscpy(out + len, L"All files (*.*)"); len += 15 + 1;
    wcscpy(out + len, L"*.*"); len += 3 + 1;
    out[len] = 0;
}

/* split a default path into an initial folder and a file name (relative paths: the current folder) */
static void fd_split(const wchar_t *p, wchar_t *dir, wchar_t *file)
{
    wchar_t buf[MAX_PATH], *s;
    DWORD a;
    char cwd[MAX_PATH];
    dir[0] = file[0] = 0;
    if (!p || !p[0]) {
        if (_getcwd(cwd, sizeof(cwd))) a2w(cwd, dir, MAX_PATH);
        return;
    }
    wcsncpy(buf, p, MAX_PATH - 1); buf[MAX_PATH - 1] = 0;
    for (s = buf; *s; s++) if (*s == L'/') *s = L'\\';
    if (buf[0] != L'\\' && _getcwd(cwd, sizeof(cwd))) {
        wchar_t c[MAX_PATH];
        a2w(cwd, c, MAX_PATH);
        if (wcslen(c) + wcslen(buf) + 2 < MAX_PATH) {
            if (c[0] && c[wcslen(c) - 1] != L'\\') wcscat(c, L"\\");
            wcscat(c, buf);
            wcscpy(buf, c);
        }
    }
    a = GetFileAttributesW(buf);
    if (a != 0xFFFFFFFF && (a & FILE_ATTRIBUTE_DIRECTORY)) { wcscpy(dir, buf); return; }
    s = wcsrchr(buf, L'\\');
    if (s) { *s = 0; wcscpy(dir, buf[0] ? buf : L"\\"); wcscpy(file, s + 1); }
    else wcscpy(file, buf);
}

static wchar_t *fd_run(int save, int folder, wchar_t const *title, wchar_t const *path, int n,
                       wchar_t const *const *pats, wchar_t const *desc)
{
    OPENFILENAMEW ofn;
    static wchar_t filter[1024];
    wchar_t dir[MAX_PATH];
    BOOL ok;
    fd_split(path, dir, fd_result_w);
    if (folder) {
        static const wchar_t ff[] = L"Folders\0*.~folder~\0"; /* matches no file; sizeof adds the final NUL */
        memcpy(filter, ff, sizeof(ff));
        wcscpy(fd_result_w, L"(this folder)");
    } else
        fd_filter(filter, 1024, n, pats, desc);
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fd_result_w;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = dir[0] ? dir : NULL;
    ofn.lpstrTitle = title;
    ofn.Flags = folder ? OFN_PATHMUSTEXIST : save ? (OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST)
                                                 : (OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST);
    ok = (save || folder) ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    if (!ok || !fd_result_w[0]) return NULL;
    if (folder) {
        wchar_t *s = wcsrchr(fd_result_w, L'\\');
        if (!s) return NULL;
        if (s == fd_result_w) s[1] = 0; else *s = 0;
    }
    return fd_result_w;
}

static wchar_t **fd_pats_w(int n, char const *const *f)
{
    static wchar_t buf[32][64];
    static wchar_t *ptr[32];
    int i;
    if (n > 32) n = 32;
    for (i = 0; i < n; i++) ptr[i] = a2w(f ? f[i] : NULL, buf[i], 64);
    return ptr;
}

static char *fd_to_a(wchar_t *w)
{
    if (!w) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, w, -1, fd_result, sizeof(fd_result), NULL, NULL)) return NULL;
    return fd_result;
}

char *tinyfd_saveFileDialog(char const *t, char const *p, int n, char const *const *f, char const *d)
{
    wchar_t tw[256], pw[MAX_PATH], dw[256];
    if (n > 32) n = 32;
    return fd_to_a(fd_run(1, 0, a2w(t, tw, 256), a2w(p, pw, MAX_PATH), n, (wchar_t const *const *)fd_pats_w(n, f), a2w(d, dw, 256)));
}
wchar_t *tinyfd_saveFileDialogW(wchar_t const *t, wchar_t const *p, int n, wchar_t const *const *f, wchar_t const *d)
{ return fd_run(1, 0, t, p, n, f, d); }

char *tinyfd_openFileDialog(char const *t, char const *p, int n, char const *const *f, char const *d, int m)
{
    wchar_t tw[256], pw[MAX_PATH], dw[256];
    (void)m;
    if (n > 32) n = 32;
    return fd_to_a(fd_run(0, 0, a2w(t, tw, 256), a2w(p, pw, MAX_PATH), n, (wchar_t const *const *)fd_pats_w(n, f), a2w(d, dw, 256)));
}
wchar_t *tinyfd_openFileDialogW(wchar_t const *t, wchar_t const *p, int n, wchar_t const *const *f, wchar_t const *d, int m)
{ (void)m; return fd_run(0, 0, t, p, n, f, d); }

char *tinyfd_selectFolderDialog(char const *t, char const *p)
{
    wchar_t tw[256], pw[MAX_PATH];
    return fd_to_a(fd_run(0, 1, a2w(t, tw, 256), a2w(p, pw, MAX_PATH), 0, NULL, NULL));
}
wchar_t *tinyfd_selectFolderDialogW(wchar_t const *t, wchar_t const *p) { return fd_run(0, 1, t, p, 0, NULL, NULL); }

char *tinyfd_colorChooser(char const *t, char const *h, unsigned char const d[3], unsigned char r[3])
{ (void)t; (void)h; (void)d; (void)r; return NULL; }
wchar_t *tinyfd_colorChooserW(wchar_t const *t, wchar_t const *h, unsigned char const d[3], unsigned char r[3])
{ (void)t; (void)h; (void)d; (void)r; return NULL; }
