/*
 * Minimal CRT compatibility layer for Windows CE (mingw32ce / coredll.dll).
 */
#include <windows.h>
#include <shellapi.h>
#include <stdarg.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <time.h>
#include <math.h>
#include <sys/stat.h>
#include "ce_compat.h"

/* TODO: make per-thread (TlsAlloc) if threads start relying on errno. */
static int cecompat_errno_value;

int *__cecompat_errno(void)
{
    return &cecompat_errno_value;
}

int *_errno(void)
{
    return &cecompat_errno_value;
}

char *strerror(int errnum)
{
    static char buf[32];
    switch (errnum) {
    case 0:            return (char *)"No error";
    case EPERM:        return (char *)"Operation not permitted";
    case ENOENT:       return (char *)"No such file or directory";
    case EINTR:        return (char *)"Interrupted function call";
    case EIO:          return (char *)"Input/output error";
    case EBADF:        return (char *)"Bad file descriptor";
    case EAGAIN:       return (char *)"Resource temporarily unavailable";
    case ENOMEM:       return (char *)"Not enough space";
    case EACCES:       return (char *)"Permission denied";
    case EEXIST:       return (char *)"File exists";
    case ENOTDIR:      return (char *)"Not a directory";
    case EISDIR:       return (char *)"Is a directory";
    case EINVAL:       return (char *)"Invalid argument";
    case EMFILE:       return (char *)"Too many open files";
    case ENOSPC:       return (char *)"No space left on device";
    case ESPIPE:       return (char *)"Invalid seek";
    case EROFS:        return (char *)"Read-only file system";
    case EDOM:         return (char *)"Domain error";
    case ERANGE:       return (char *)"Result too large";
    case ENAMETOOLONG: return (char *)"Filename too long";
    case ENOSYS:       return (char *)"Function not implemented";
    case ENOTEMPTY:    return (char *)"Directory not empty";
    default: {
        /* coredll has no wsprintfA / sprintf-family ANSI helpers we want here */
        char tmp[12];
        unsigned int v = (unsigned int)(errnum < 0 ? -errnum : errnum);
        int n = 0, i = 0;
        const char *pfx = "Unknown error ";
        while (pfx[i]) { buf[i] = pfx[i]; i++; }
        if (errnum < 0) buf[i++] = '-';
        do { tmp[n++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (n) buf[i++] = tmp[--n];
        buf[i] = 0;
        return buf;
    }
    }
}

/* ---- ANSI path helpers: CE file APIs are wide-char only ---- */

static int ce_to_wide(const char *src, wchar_t *dst, int dstlen)
{
    if (!MultiByteToWideChar(CP_ACP, 0, src, -1, dst, dstlen)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

static void ce_set_errno_from_win32(DWORD e)
{
    switch (e) {
    case ERROR_FILE_NOT_FOUND:
    case ERROR_PATH_NOT_FOUND:  errno = ENOENT; break;
    case ERROR_ACCESS_DENIED:   errno = EACCES; break;
    case ERROR_ALREADY_EXISTS:
    case ERROR_FILE_EXISTS:     errno = EEXIST; break;
    case ERROR_DIR_NOT_EMPTY:   errno = ENOTEMPTY; break;
    case ERROR_DISK_FULL:       errno = ENOSPC; break;
    case ERROR_NOT_ENOUGH_MEMORY:
    case ERROR_OUTOFMEMORY:     errno = ENOMEM; break;
    default:                    errno = EINVAL; break;
    }
}

int remove(const char *path)
{
    wchar_t w[MAX_PATH];
    DWORD attr;
    if (ce_to_wide(path, w, MAX_PATH) < 0) return -1;
    attr = GetFileAttributesW(w);
    if (attr != 0xFFFFFFFF && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        if (RemoveDirectoryW(w)) return 0;
    } else {
        if (DeleteFileW(w)) return 0;
    }
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

/* ---- stdio ---- */

void rewind(FILE *f)
{
    fseek(f, 0, SEEK_SET);
    clearerr(f);
}

void setbuf(FILE *f, char *buf)
{
    /* coredll has no setbuf/setvbuf; buffering stays as is */
    (void)f; (void)buf;
}

/* ---- stdlib ---- */

int putenv(const char *str)
{
    /* CE has no process environment (getenv() is an inline returning NULL
       in the toolchain's stdlib.h); accept and ignore. */
    (void)str;
    return 0;
}

/* ---- fenv: soft-float, no exception flags, round-to-nearest only ---- */
#ifdef DOSBOX_WINCE_OWN_FENV
int feclearexcept(int e) { (void)e; return 0; }
int fetestexcept(int e) { (void)e; return 0; }
int feraiseexcept(int e) { (void)e; return 0; }
int fegetexceptflag(fexcept_t *f, int e) { (void)e; if (f) *f = 0; return 0; }
int fesetexceptflag(const fexcept_t *f, int e) { (void)f; (void)e; return 0; }
int fegetround(void) { return FE_TONEAREST; }
int fesetround(int m) { return m == FE_TONEAREST ? 0 : -1; }
int fegetenv(fenv_t *env) { if (env) env->__cecompat_dummy = 0; return 0; }
int fesetenv(const fenv_t *env) { (void)env; return 0; }
int feholdexcept(fenv_t *env) { return fegetenv(env); }
int feupdateenv(const fenv_t *env) { (void)env; return 0; }
#endif

/* ---- current directory emulation ----
 * Windows CE has no per-process current directory; every path given to the
 * file APIs must be absolute.  We keep one here (initially the directory of
 * the executable) and resolve relative paths against it in the functions
 * below.  Note: the toolchain's own open()/stat()/fopen() do NOT use it. */

static wchar_t ce_cwd[MAX_PATH];

static void ce_init_cwd(void)
{
    if (ce_cwd[0]) return;
    if (GetModuleFileNameW(NULL, ce_cwd, MAX_PATH)) {
        wchar_t *p = wcsrchr(ce_cwd, L'\\');
        if (p) { if (p == ce_cwd) p[1] = 0; else *p = 0; }
    } else {
        ce_cwd[0] = L'\\'; ce_cwd[1] = 0;
    }
}

/* Resolve `in` (absolute or relative, '/' or '\\') into a normalized absolute path. */
int ce_abs_w(const wchar_t *in, wchar_t *out, size_t outlen)
{
    wchar_t tmp[MAX_PATH * 2];
    size_t n = 0, i;
    const wchar_t *s;
    if (!in) { errno = EINVAL; return -1; }
    if (in[0] == L'\\' || in[0] == L'/') {
        tmp[0] = 0;
    } else {
        ce_init_cwd();
        wcscpy(tmp, ce_cwd);
    }
    n = wcslen(tmp);
    if (n + wcslen(in) + 2 >= sizeof(tmp) / sizeof(tmp[0])) { errno = ENAMETOOLONG; return -1; }
    if (n && tmp[n - 1] != L'\\') tmp[n++] = L'\\';
    wcscpy(tmp + n, in);
    for (i = 0; tmp[i]; i++) if (tmp[i] == L'/') tmp[i] = L'\\';

    /* normalize: collapse "\\\\", ".", ".." */
    n = 0;
    s = tmp;
    while (*s) {
        const wchar_t *e;
        size_t len;
        while (*s == L'\\') s++;
        if (!*s) break;
        e = s;
        while (*e && *e != L'\\') e++;
        len = (size_t)(e - s);
        if (len == 1 && s[0] == L'.') {
            /* skip */
        } else if (len == 2 && s[0] == L'.' && s[1] == L'.') {
            while (n > 0 && out[n - 1] != L'\\') n--;
            if (n > 0) n--; /* drop the separator */
        } else {
            if (n + 1 + len + 1 > outlen) { errno = ENAMETOOLONG; return -1; }
            out[n++] = L'\\';
            memcpy(out + n, s, len * sizeof(wchar_t));
            n += len;
        }
        s = e;
    }
    if (n == 0) out[n++] = L'\\';
    out[n] = 0;
    return 0;
}

static int ce_abs_a2w(const char *in, wchar_t *out, size_t outlen)
{
    wchar_t w[MAX_PATH];
    if (ce_to_wide(in, w, MAX_PATH) < 0) return -1;
    return ce_abs_w(w, out, outlen);
}

static int ce_w2a_buf(const wchar_t *in, char *out, int outlen)
{
    if (!WideCharToMultiByte(CP_ACP, 0, in, -1, out, outlen, NULL, NULL)) {
        errno = ERANGE;
        return -1;
    }
    return 0;
}

wchar_t *_wgetcwd(wchar_t *buf, int size)
{
    ce_init_cwd();
    if (!buf) { errno = EINVAL; return NULL; }
    if ((int)wcslen(ce_cwd) + 1 > size) { errno = ERANGE; return NULL; }
    wcscpy(buf, ce_cwd);
    return buf;
}

char *_getcwd(char *buf, int size)
{
    ce_init_cwd();
    if (!buf) { errno = EINVAL; return NULL; }
    return ce_w2a_buf(ce_cwd, buf, size) < 0 ? NULL : buf;
}

int _wchdir(const wchar_t *path)
{
    wchar_t a[MAX_PATH];
    DWORD attr;
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    attr = GetFileAttributesW(a);
    if (attr == 0xFFFFFFFF) { ce_set_errno_from_win32(GetLastError()); return -1; }
    if (!(attr & FILE_ATTRIBUTE_DIRECTORY)) { errno = ENOTDIR; return -1; }
    wcscpy(ce_cwd, a);
    return 0;
}

int _chdir(const char *path)
{
    wchar_t w[MAX_PATH];
    if (ce_to_wide(path, w, MAX_PATH) < 0) return -1;
    return _wchdir(w);
}

wchar_t *_wfullpath(wchar_t *abs, const wchar_t *rel, size_t maxlen)
{
    wchar_t a[MAX_PATH];
    if (ce_abs_w(rel, a, MAX_PATH) < 0) return NULL;
    if (!abs) {
        abs = (wchar_t *)malloc((wcslen(a) + 1) * sizeof(wchar_t));
        if (!abs) { errno = ENOMEM; return NULL; }
    } else if (wcslen(a) + 1 > maxlen) {
        errno = ERANGE;
        return NULL;
    }
    wcscpy(abs, a);
    return abs;
}

char *_fullpath(char *abs, const char *rel, size_t maxlen)
{
    wchar_t a[MAX_PATH];
    char tmp[MAX_PATH * 2];
    if (ce_abs_a2w(rel, a, MAX_PATH) < 0) return NULL;
    if (ce_w2a_buf(a, tmp, sizeof(tmp)) < 0) return NULL;
    if (!abs) {
        abs = _strdup(tmp);
        if (!abs) { errno = ENOMEM; return NULL; }
    } else if (strlen(tmp) + 1 > maxlen) {
        errno = ERANGE;
        return NULL;
    }
    strcpy(abs, tmp);
    return abs;
}

/* ---- wide-char file operations ---- */

int _wmkdir(const wchar_t *path)
{
    wchar_t a[MAX_PATH];
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    if (CreateDirectoryW(a, NULL)) return 0;
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

int _wrmdir(const wchar_t *path)
{
    wchar_t a[MAX_PATH];
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    if (RemoveDirectoryW(a)) return 0;
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

int _rmdir(const char *path)
{
    wchar_t w[MAX_PATH];
    if (ce_to_wide(path, w, MAX_PATH) < 0) return -1;
    return _wrmdir(w);
}

int _wunlink(const wchar_t *path)
{
    wchar_t a[MAX_PATH];
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    if (DeleteFileW(a)) return 0;
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

int _wrename(const wchar_t *from, const wchar_t *to)
{
    wchar_t a[MAX_PATH], b[MAX_PATH];
    if (ce_abs_w(from, a, MAX_PATH) < 0 || ce_abs_w(to, b, MAX_PATH) < 0) return -1;
    if (MoveFileW(a, b)) return 0;
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

int _waccess(const wchar_t *path, int mode)
{
    wchar_t a[MAX_PATH];
    DWORD attr;
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    attr = GetFileAttributesW(a);
    if (attr == 0xFFFFFFFF) { ce_set_errno_from_win32(GetLastError()); return -1; }
    if ((mode & 2) && (attr & FILE_ATTRIBUTE_READONLY) && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
        errno = EACCES;
        return -1;
    }
    return 0;
}

int _chmod(const char *path, int mode)
{
    wchar_t a[MAX_PATH];
    DWORD attr;
    if (ce_abs_a2w(path, a, MAX_PATH) < 0) return -1;
    attr = GetFileAttributesW(a);
    if (attr == 0xFFFFFFFF) { ce_set_errno_from_win32(GetLastError()); return -1; }
    if (mode & 0x0080 /* _S_IWRITE */) attr &= ~FILE_ATTRIBUTE_READONLY;
    else attr |= FILE_ATTRIBUTE_READONLY;
    if (SetFileAttributesW(a, attr)) return 0;
    ce_set_errno_from_win32(GetLastError());
    return -1;
}

int _isatty(int fd)
{
    (void)fd;
    return 0;
}

/* ---- stat family ---- */

static __int64 ce_filetime_to_unix(const FILETIME *ft)
{
    __int64 v = ((__int64)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
    if (v == 0) return 0;
    return (v - 116444736000000000LL) / 10000000LL;
}

static int ce_wstat_core(const wchar_t *path, struct __stat64 *st)
{
    wchar_t a[MAX_PATH];
    WIN32_FILE_ATTRIBUTE_DATA d;
    size_t n;
    if (ce_abs_w(path, a, MAX_PATH) < 0) return -1;
    /* stat("C:\\dir\\") style: strip trailing separator (but not root) */
    n = wcslen(a);
    if (n > 1 && a[n - 1] == L'\\') a[n - 1] = 0;
    memset(st, 0, sizeof(*st));
    if (a[0] == L'\\' && a[1] == 0) {
        /* root of the object store */
        st->st_mode = _S_IFDIR | 0555;
        st->st_nlink = 1;
        return 0;
    }
    if (!GetFileAttributesExW(a, GetFileExInfoStandard, &d)) {
        ce_set_errno_from_win32(GetLastError());
        return -1;
    }
    if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        st->st_mode = _S_IFDIR | 0555;
    else
        st->st_mode = _S_IFREG | 0444;
    if (!(d.dwFileAttributes & FILE_ATTRIBUTE_READONLY))
        st->st_mode |= 0222;
    st->st_nlink = 1;
    st->st_size = ((__int64)d.nFileSizeHigh << 32) | d.nFileSizeLow;
    st->st_atime = ce_filetime_to_unix(&d.ftLastAccessTime);
    st->st_mtime = ce_filetime_to_unix(&d.ftLastWriteTime);
    st->st_ctime = ce_filetime_to_unix(&d.ftCreationTime);
    return 0;
}

int _wstat64(const wchar_t *path, struct __stat64 *st)
{
    return ce_wstat_core(path, st);
}

int _wstati64(const wchar_t *path, struct _stati64 *st)
{
    struct __stat64 s;
    if (ce_wstat_core(path, &s) < 0) return -1;
    memset(st, 0, sizeof(*st));
    st->st_mode = s.st_mode; st->st_nlink = s.st_nlink; st->st_size = s.st_size;
    st->st_atime = (time_t)s.st_atime; st->st_mtime = (time_t)s.st_mtime; st->st_ctime = (time_t)s.st_ctime;
    return 0;
}

int _wstat(const wchar_t *path, struct _stat *st)
{
    struct __stat64 s;
    if (ce_wstat_core(path, &s) < 0) return -1;
    memset(st, 0, sizeof(*st));
    st->st_mode = s.st_mode; st->st_nlink = s.st_nlink; st->st_size = (_off_t)s.st_size;
    st->st_atime = (time_t)s.st_atime; st->st_mtime = (time_t)s.st_mtime; st->st_ctime = (time_t)s.st_ctime;
    return 0;
}

int _stat64(const char *path, struct __stat64 *st)
{
    wchar_t w[MAX_PATH];
    if (ce_to_wide(path, w, MAX_PATH) < 0) return -1;
    return ce_wstat_core(w, st);
}

int _stati64(const char *path, struct _stati64 *st)
{
    wchar_t w[MAX_PATH];
    if (ce_to_wide(path, w, MAX_PATH) < 0) return -1;
    return _wstati64(w, st);
}

int _fstat64(int fd, struct __stat64 *st)
{
    struct _stat s;
    if (_fstat(fd, &s) < 0) return -1;
    memset(st, 0, sizeof(*st));
    st->st_mode = s.st_mode; st->st_nlink = s.st_nlink; st->st_size = (unsigned long)s.st_size;
    st->st_atime = s.st_atime; st->st_mtime = s.st_mtime; st->st_ctime = s.st_ctime;
    return 0;
}

int _fstati64(int fd, struct _stati64 *st)
{
    struct _stat s;
    if (_fstat(fd, &s) < 0) return -1;
    memset(st, 0, sizeof(*st));
    st->st_mode = s.st_mode; st->st_nlink = s.st_nlink; st->st_size = (unsigned long)s.st_size;
    st->st_atime = s.st_atime; st->st_mtime = s.st_mtime; st->st_ctime = s.st_ctime;
    return 0;
}

/* ---- 64-bit stdio / time ---- */

int _fseeki64(FILE *f, __int64 off, int whence)
{
    if (off > 0x7FFFFFFFLL || off < -0x7FFFFFFFLL - 1) { errno = EINVAL; return -1; }
    return fseek(f, (long)off, whence);
}

__int64 _ftelli64(FILE *f)
{
    long v = ftell(f);
    return v < 0 ? -1 : (__int64)(unsigned long)v;
}

struct tm *_localtime64(const __time64_t *t)
{
    time_t v = (time_t)*t;
    return localtime(&v);
}

struct tm *_gmtime64(const __time64_t *t)
{
    time_t v = (time_t)*t;
    return gmtime(&v);
}

__time64_t _time64(__time64_t *t)
{
    __time64_t v = (__time64_t)time(NULL);
    if (t) *t = v;
    return v;
}

__time64_t _mktime64(struct tm *tm)
{
    return (__time64_t)mktime(tm);
}

/* ---- LockFile/UnlockFile: the device coredll only has the Ex variants ---- */

BOOL WINAPI LockFile(HANDLE h, DWORD offLow, DWORD offHigh, DWORD nLow, DWORD nHigh)
{
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    ov.Offset = offLow;
    ov.OffsetHigh = offHigh;
    return LockFileEx(h, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, nLow, nHigh, &ov);
}

BOOL WINAPI UnlockFile(HANDLE h, DWORD offLow, DWORD offHigh, DWORD nLow, DWORD nHigh)
{
    OVERLAPPED ov;
    memset(&ov, 0, sizeof(ov));
    ov.Offset = offLow;
    ov.OffsetHigh = offHigh;
    return UnlockFileEx(h, 0, nLow, nHigh, &ov);
}

/* ---- conversion helpers for call sites ---- */

const wchar_t *ce_a2w(const char *s)
{
    static wchar_t bufs[8][MAX_PATH];
    static unsigned int idx;
    wchar_t *b = bufs[idx++ & 7];
    if (!s) return NULL;
    if (!MultiByteToWideChar(CP_ACP, 0, s, -1, b, MAX_PATH)) b[0] = 0;
    b[MAX_PATH - 1] = 0;
    return b;
}

const char *ce_w2a(const wchar_t *s)
{
    static char bufs[8][MAX_PATH * 2];
    static unsigned int idx;
    char *b = bufs[idx++ & 7];
    if (!s) return NULL;
    if (!WideCharToMultiByte(CP_ACP, 0, s, -1, b, MAX_PATH * 2, NULL, NULL)) b[0] = 0;
    b[MAX_PATH * 2 - 1] = 0;
    return b;
}

/* ---- disk free space ---- */

int ce_GetDiskFreeSpaceExA(const char *path, unsigned long long *freeToCaller, unsigned long long *total,
                           unsigned long long *totalFree)
{
    ULARGE_INTEGER a, b, c;
    const wchar_t *w = (path && *path) ? ce_a2w(path) : L"\\";
    if (!GetDiskFreeSpaceExW(w, &a, &b, &c)) return 0;
    if (freeToCaller) *freeToCaller = a.QuadPart;
    if (total) *total = b.QuadPart;
    if (totalFree) *totalFree = c.QuadPart;
    return 1;
}

int ce_GetDiskFreeSpaceA(const char *path, unsigned long *spc, unsigned long *bps,
                         unsigned long *freec, unsigned long *totalc)
{
    unsigned long long fr, tot;
    const unsigned long long cl = 512ULL * 8ULL;
    if (!ce_GetDiskFreeSpaceExA(path, &fr, &tot, NULL)) return 0;
    if (spc) *spc = 8;
    if (bps) *bps = 512;
    if (freec) *freec = (unsigned long)((fr / cl) > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : (fr / cl));
    if (totalc) *totalc = (unsigned long)((tot / cl) > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : (tot / cl));
    return 1;
}

/* ---- fd <-> HANDLE (identical on mingw32ce) ---- */
long _get_osfhandle(int fd) { return (long)fd; }
int _open_osfhandle(long osfhandle, int flags) { (void)flags; return (int)osfhandle; }

/* ---- ShellExecute ---- */
int ce_ShellExecuteA(const char *verb, const char *file, const char *params, int show)
{
    SHELLEXECUTEINFO sei;
    wchar_t wv[32], wf[MAX_PATH], wp[MAX_PATH];
    memset(&sei, 0, sizeof(sei));
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS;
    if (verb) { MultiByteToWideChar(CP_ACP, 0, verb, -1, wv, 32); sei.lpVerb = wv; }
    if (!file || !MultiByteToWideChar(CP_ACP, 0, file, -1, wf, MAX_PATH)) return 0;
    sei.lpFile = wf;
    if (params) { MultiByteToWideChar(CP_ACP, 0, params, -1, wp, MAX_PATH); sei.lpParameters = wp; }
    sei.nShow = show;
    if (!ShellExecuteEx(&sei)) return 0;
    if (sei.hProcess) CloseHandle(sei.hProcess);
    return 1;
}

/* ---- execlp: start the program with ShellExecuteEx and exit on success
 * (CE has no exec*; this mimics "replace the current process"). */
int execlp(const char *file, const char *arg0, ...)
{
    char params[1024];
    size_t len = 0;
    const char *a;
    va_list ap;
    (void)arg0;
    params[0] = 0;
    va_start(ap, arg0);
    while ((a = va_arg(ap, const char *)) != NULL) {
        size_t al = strlen(a);
        if (len + al + 4 >= sizeof(params)) break;
        if (len) params[len++] = ' ';
        params[len++] = '"';
        memcpy(params + len, a, al);
        len += al;
        params[len++] = '"';
        params[len] = 0;
    }
    va_end(ap);
    if (!ce_ShellExecuteA("open", file, params, SW_SHOWNORMAL)) {
        errno = ENOENT;
        return -1;
    }
    exit(0);
    return 0;
}

/* ---- Win32 user/kernel APIs the device coredll lacks ---- */

BOOL WINAPI GetKeyboardState(PBYTE ks)
{
    int vk;
    if (!ks) return FALSE;
    for (vk = 0; vk < 256; vk++) {
        BYTE v = (GetAsyncKeyState(vk) & 0x8000) ? 0x80 : 0;
        if (vk == VK_CAPITAL || vk == VK_NUMLOCK || vk == VK_SCROLL)
            v |= (BYTE)(GetKeyState(vk) & 1);
        ks[vk] = v;
    }
    return TRUE;
}

BOOL WINAPI IsZoomed(HWND hwnd) { (void)hwnd; return FALSE; }
BOOL WINAPI SetPriorityClass(HANDLE h, DWORD cls) { (void)h; (void)cls; return TRUE; }
BOOL WINAPI Beep(DWORD freq, DWORD dur) { (void)freq; (void)dur; return MessageBeep(MB_OK); }

/* CE has no process environment */
static char *ce_empty_environ[1] = { NULL };
char **environ = ce_empty_environ;

/* ---- libc / libgcc pieces ---- */

/* ARMv5 has no LDREX/STREX; GCC emits a libcall for __atomic/__sync ops */
unsigned int __sync_fetch_and_add_4(volatile void *p, unsigned int v)
{
    return (unsigned int)InterlockedExchangeAdd((LONG *)p, (LONG)v);
}

__int64 _filelengthi64(int fd)
{
    DWORD hi = 0, lo = GetFileSize((HANDLE)fd, &hi);
    if (lo == 0xFFFFFFFF && GetLastError() != NO_ERROR) { errno = EBADF; return -1; }
    return ((__int64)hi << 32) | lo;
}

double exp2(double x) { return pow(2.0, x); }

/* round to nearest, ties to even (the only rounding mode on this soft-float target) */
double nearbyint(double x)
{
    double r, d;
    if (!(x == x)) return x;                     /* NaN */
    if (x >= 4503599627370496.0 || x <= -4503599627370496.0) return x; /* |x| >= 2^52: integral (or inf) */
    r = floor(x);
    d = x - r;
    if (d > 0.5) r += 1.0;
    else if (d == 0.5 && fmod(r, 2.0) != 0.0) r += 1.0;
    if (r == 0.0 && x < 0.0) r = -0.0;           /* keep sign of zero */
    return r;
}

unsigned short ntohs(unsigned short v) { return (unsigned short)((v >> 8) | (v << 8)); }
unsigned short htons(unsigned short v) { return (unsigned short)((v >> 8) | (v << 8)); }

int strcmpi(const char *a, const char *b) { return _stricmp(a, b); }

/* ---- log ----
 * ce_logf() appends one line to dosbox-x-ce.log next to the executable. Only the crash handler and the
 * low memory watchdog write to it, so the file appears only when something went wrong. It is truncated
 * by the first line of a run and closed after every line so that it survives a reset of the device. */
#include <stdarg.h>
static void ce_logf(const char *fmt, ...)
{
    static int first = 1;
    wchar_t path[MAX_PATH], *p;
    char line[300];
    va_list ap;
    HANDLE h;
    DWORD n;
    int k;
    if (!GetModuleFileNameW(NULL, path, MAX_PATH)) return;
    p = wcsrchr(path, L'\\');
    if (!p || (size_t)(p - path) + 20 >= MAX_PATH) return;
    wcscpy(p + 1, L"dosbox-x-ce.log");
    h = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, first ? CREATE_ALWAYS : OPEN_ALWAYS,
                    FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    first = 0;
    SetFilePointer(h, 0, NULL, FILE_END);
    va_start(ap, fmt);
    k = _vsnprintf(line, sizeof(line) - 3, fmt, ap);
    va_end(ap);
    if (k < 0) k = (int)sizeof(line) - 3;
    line[k++] = '\r'; line[k++] = '\n'; line[k] = 0;
    WriteFile(h, line, (DWORD)k, &n, NULL);
    CloseHandle(h);
}

/* Keep the device awake: SystemIdleTimerReset() alone does not stop the Brain's auto power-off,
 * which also uses Sharp's own activity timers (registry Power\\ActivityTimers\\EdUserActivity and
 * EdSystemActivity). An activity timer is reset by setting its named event. */
static void ce_keep_awake(void)
{
    static const wchar_t *const names[] = {
        L"PowerManager/ActivityTimer/UserActivity", L"PowerManager/ActivityTimer/SystemActivity",
        L"PowerManager/ActivityTimer/EdUserActivity", L"PowerManager/ActivityTimer/EdSystemActivity" };
    static HANDLE ev[4];
    int i;
    SystemIdleTimerReset();
    for (i = 0; i < 4; i++) {
        if (!ev[i]) ev[i] = CreateEventW(NULL, FALSE, FALSE, names[i]);
        if (ev[i]) SetEvent(ev[i]);
    }
}

/* ---- watchdog thread ----
 * Once a second: every 10 s keep the device awake (the emulator often runs without user input), and
 * exit when the free physical memory stays below 3MB for 5 s. Out of memory, the device stops
 * answering and has to be reset by hand. */
static DWORD WINAPI ce_watchdog_thread(LPVOID arg)
{
    unsigned n = 0;
    int low = 0;
    (void)arg;
    for (;; n++) {
        MEMORYSTATUS mst;
        Sleep(1000);
        if (n % 10 == 0) ce_keep_awake();
        mst.dwLength = sizeof(mst);
        GlobalMemoryStatus(&mst);
        if (mst.dwAvailPhys < 3u * 1024 * 1024) low++; else low = 0;
        if (low >= 5) {
            ce_logf("low memory: %luK of physical memory free for 5 s, exiting", (unsigned long)(mst.dwAvailPhys / 1024));
            TerminateProcess(GetCurrentProcess(), 3);
        }
    }
    return 0;
}
void ce_watchdog_start(void)
{
    HANDLE h = CreateThread(NULL, 0, ce_watchdog_thread, NULL, 0, NULL);
    if (h) CloseHandle(h);
}

/* ---- crash handler ----
 * An unhandled exception on the Sharp Brain goes to \Windows\MyJITDebugger.exe, which resets the
 * device. ce_install_crash_handler() adds a vectored exception handler that writes the exception,
 * the registers and a scan of the stack for return addresses into the executable to
 * dosbox-x-ce.log, and then terminates the process itself (so no JIT debugger / no reset).
 * The executable is loaded at 0x10000; map the addresses with arm-mingw32ce-nm of the unstripped exe. */
typedef LONG (WINAPI *ce_veh_t)(PEXCEPTION_POINTERS);
PVOID WINAPI AddVectoredExceptionHandler(ULONG first, ce_veh_t h);

static int ce_is_fatal_exception(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_DATATYPE_MISALIGNMENT:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_STACK_OVERFLOW:
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:
    case EXCEPTION_IN_PAGE_ERROR:
    case EXCEPTION_NONCONTINUABLE_EXCEPTION:
        return 1;
    default:
        return 0;
    }
}

/* range of the executable image. Do not read the PE header: on CE 6 the header page of the EXE is not
   necessarily mapped, and an access violation before the handler is in place resets the whole device. */
static DWORD ce_text_lo, ce_text_hi;

static LONG WINAPI ce_crash_handler(PEXCEPTION_POINTERS ep)
{
    static volatile LONG busy;
    const EXCEPTION_RECORD *er = ep->ExceptionRecord;
    const CONTEXT *c = ep->ContextRecord;
    const DWORD *sp;
    int i, n;
    if (!ce_is_fatal_exception(er->ExceptionCode)) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedExchange((LONG *)&busy, 1)) return EXCEPTION_CONTINUE_SEARCH;
    ce_logf("CRASH code=%08lx flags=%lx addr=%08lx info=%lx,%08lx thread=%lx",
            (unsigned long)er->ExceptionCode, (unsigned long)er->ExceptionFlags,
            (unsigned long)er->ExceptionAddress,
            er->NumberParameters > 0 ? (unsigned long)er->ExceptionInformation[0] : 0ul,
            er->NumberParameters > 1 ? (unsigned long)er->ExceptionInformation[1] : 0ul,
            (unsigned long)GetCurrentThreadId());
    ce_logf("  pc=%08lx lr=%08lx sp=%08lx psr=%08lx", (unsigned long)c->Pc, (unsigned long)c->Lr,
            (unsigned long)c->Sp, (unsigned long)c->Psr);
    ce_logf("  r0=%08lx r1=%08lx r2=%08lx r3=%08lx r4=%08lx r5=%08lx r6=%08lx",
            (unsigned long)c->R0, (unsigned long)c->R1, (unsigned long)c->R2, (unsigned long)c->R3,
            (unsigned long)c->R4, (unsigned long)c->R5, (unsigned long)c->R6);
    ce_logf("  r7=%08lx r8=%08lx r9=%08lx r10=%08lx r11=%08lx r12=%08lx",
            (unsigned long)c->R7, (unsigned long)c->R8, (unsigned long)c->R9, (unsigned long)c->R10,
            (unsigned long)c->R11, (unsigned long)c->R12);
    /* words on the stack that point into the executable: likely return addresses */
    sp = (const DWORD *)(c->Sp & ~3ul);
    for (i = 0, n = 0; i < 2048 && n < 24; i++) {
        DWORD v;
        if (IsBadReadPtr(sp + i, 4)) break;
        v = sp[i];
        if (v >= ce_text_lo && v < ce_text_hi) {
            ce_logf("  stack+%03x %08lx", i * 4, (unsigned long)v);
            n++;
        }
    }
    TerminateProcess(GetCurrentProcess(), er->ExceptionCode);
    return EXCEPTION_CONTINUE_SEARCH;
}

void ce_install_crash_handler(void)
{
    ce_text_lo = 0x10000;
    ce_text_hi = ce_text_lo + 0x02000000;
    AddVectoredExceptionHandler(1, ce_crash_handler);
}
