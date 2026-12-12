/* Relative path support for Windows CE.
 *
 * CE has no current directory: a relative path given to the file APIs is taken
 * from the root of the object store.  The program is linked with
 * -Wl,--wrap=<name> for each function below (see WRAP_LDFLAGS in
 * build-cecompat.sh), so every call -- including the ones inside libstdc++
 * (std::ifstream -> fopen) and libmingwex (open/stat -> CreateFileW ...) --
 * comes here first, and a relative path is resolved against the emulated
 * current directory of ce_compat.c (_chdir/_getcwd; initially the folder of
 * the executable).
 *
 * Paths that are absolute ("\..." or "/..."), empty, or contain ':' (device
 * names such as "COM1:") are passed through unchanged. */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

int ce_abs_w(const wchar_t *in, wchar_t *out, size_t outlen);

static int ce_is_relative_w(const wchar_t *p)
{
    if (!p || !p[0] || p[0] == L'\\' || p[0] == L'/') return 0;
    return wcschr(p, L':') == NULL;
}

static int ce_is_relative_a(const char *p)
{
    if (!p || !p[0] || p[0] == '\\' || p[0] == '/') return 0;
    return strchr(p, ':') == NULL;
}

/* resolve into buf, or return the original path when it need not / cannot be resolved */
static const wchar_t *ce_fix_w(const wchar_t *p, wchar_t *buf)
{
    if (!ce_is_relative_w(p)) return p;
    return ce_abs_w(p, buf, MAX_PATH) < 0 ? p : buf;
}

static const char *ce_fix_a(const char *p, char *buf, int buflen)
{
    wchar_t w[MAX_PATH], a[MAX_PATH];
    if (!ce_is_relative_a(p)) return p;
    if (!MultiByteToWideChar(CP_ACP, 0, p, -1, w, MAX_PATH)) return p;
    if (ce_abs_w(w, a, MAX_PATH) < 0) return p;
    if (!WideCharToMultiByte(CP_ACP, 0, a, -1, buf, buflen, NULL, NULL)) return p;
    return buf;
}

#define WBUF wchar_t b1[MAX_PATH]
#define WBUF2 wchar_t b1[MAX_PATH], b2[MAX_PATH]

HANDLE WINAPI __real_CreateFileW(LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
HANDLE WINAPI __wrap_CreateFileW(LPCWSTR n, DWORD a, DWORD s, LPSECURITY_ATTRIBUTES sa, DWORD c, DWORD f, HANDLE t)
{ WBUF; return __real_CreateFileW(ce_fix_w(n, b1), a, s, sa, c, f, t); }

BOOL WINAPI __real_DeleteFileW(LPCWSTR);
BOOL WINAPI __wrap_DeleteFileW(LPCWSTR n)
{ WBUF; return __real_DeleteFileW(ce_fix_w(n, b1)); }

DWORD WINAPI __real_GetFileAttributesW(LPCWSTR);
DWORD WINAPI __wrap_GetFileAttributesW(LPCWSTR n)
{ WBUF; return __real_GetFileAttributesW(ce_fix_w(n, b1)); }

BOOL WINAPI __real_GetFileAttributesExW(LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID);
BOOL WINAPI __wrap_GetFileAttributesExW(LPCWSTR n, GET_FILEEX_INFO_LEVELS l, LPVOID d)
{ WBUF; return __real_GetFileAttributesExW(ce_fix_w(n, b1), l, d); }

BOOL WINAPI __real_SetFileAttributesW(LPCWSTR, DWORD);
BOOL WINAPI __wrap_SetFileAttributesW(LPCWSTR n, DWORD a)
{ WBUF; return __real_SetFileAttributesW(ce_fix_w(n, b1), a); }

HANDLE WINAPI __real_FindFirstFileW(LPCWSTR, LPWIN32_FIND_DATAW);
HANDLE WINAPI __wrap_FindFirstFileW(LPCWSTR n, LPWIN32_FIND_DATAW d)
{ WBUF; return __real_FindFirstFileW(ce_fix_w(n, b1), d); }

BOOL WINAPI __real_CreateDirectoryW(LPCWSTR, LPSECURITY_ATTRIBUTES);
BOOL WINAPI __wrap_CreateDirectoryW(LPCWSTR n, LPSECURITY_ATTRIBUTES sa)
{ WBUF; return __real_CreateDirectoryW(ce_fix_w(n, b1), sa); }

BOOL WINAPI __real_RemoveDirectoryW(LPCWSTR);
BOOL WINAPI __wrap_RemoveDirectoryW(LPCWSTR n)
{ WBUF; return __real_RemoveDirectoryW(ce_fix_w(n, b1)); }

BOOL WINAPI __real_MoveFileW(LPCWSTR, LPCWSTR);
BOOL WINAPI __wrap_MoveFileW(LPCWSTR a, LPCWSTR b)
{ WBUF2; return __real_MoveFileW(ce_fix_w(a, b1), ce_fix_w(b, b2)); }

FILE *__real__wfopen(const wchar_t *, const wchar_t *);
FILE *__wrap__wfopen(const wchar_t *n, const wchar_t *m)
{ WBUF; return __real__wfopen(ce_fix_w(n, b1), m); }

FILE *__real__wfreopen(const wchar_t *, const wchar_t *, FILE *);
FILE *__wrap__wfreopen(const wchar_t *n, const wchar_t *m, FILE *f)
{ WBUF; return __real__wfreopen(ce_fix_w(n, b1), m, f); }

FILE *__real_fopen(const char *, const char *);
FILE *__wrap_fopen(const char *n, const char *m)
{ char b[MAX_PATH * 2]; return __real_fopen(ce_fix_a(n, b, sizeof(b)), m); }

FILE *__real_freopen(const char *, const char *, FILE *);
FILE *__wrap_freopen(const char *n, const char *m, FILE *f)
{ char b[MAX_PATH * 2]; return __real_freopen(ce_fix_a(n, b, sizeof(b)), m, f); }
