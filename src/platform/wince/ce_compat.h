/*
 * Forced-include header (-include ce_compat.h) for Windows CE (mingw32ce).
 *
 * arm-mingw32ce always defines __COREDLL__, and the CRT in coredll.dll lacks
 * many C/C++ library functions (errno, strerror, remove, getenv, fenv, ...).
 * libstdc++ was built without C99 stdio/stdlib/fenv support, so std::to_string,
 * std::stoi, <cfenv> etc. are missing as well.
 *
 * This header declares the replacements; implementations are in ce_compat.c
 * (libcecompat.a).  Only functions that the *device* coredll.dll does not
 * export belong here -- see tools/check-imports.py.
 */
#ifndef DOSBOX_WINCE_CE_COMPAT_H
#define DOSBOX_WINCE_CE_COMPAT_H

#if defined(_WIN32_WCE) || defined(__COREDLL__)

/* <stdint.h> only defines the limit/constant macros for C++ when asked */
#ifndef __STDC_LIMIT_MACROS
#define __STDC_LIMIT_MACROS 1
#endif
#ifndef __STDC_CONSTANT_MACROS
#define __STDC_CONSTANT_MACROS 1
#endif

#include <stdio.h>
#include <stddef.h>
#include <errno.h>
#include <wchar.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>

/* ---- 64-bit stat structures (MSVCRT only in the toolchain headers) ---- */
#ifndef _STATI64_DEFINED_CECOMPAT
#define _STATI64_DEFINED_CECOMPAT
struct _stati64 {
    _dev_t st_dev; _ino_t st_ino; unsigned short st_mode;
    short st_nlink; short st_uid; short st_gid; _dev_t st_rdev;
    __int64 st_size; time_t st_atime; time_t st_mtime; time_t st_ctime;
};
struct __stat64 {
    _dev_t st_dev; _ino_t st_ino; unsigned short st_mode;
    short st_nlink; short st_uid; short st_gid; _dev_t st_rdev;
    __int64 st_size; __time64_t st_atime; __time64_t st_mtime; __time64_t st_ctime;
};
#endif

/* ---- <fenv.h>: the toolchain's fenv.h is x86-only.  ARM926EJ-S has no FPU
 * (soft-float), so there are no exception flags and only round-to-nearest. */
#ifndef FE_ALL_EXCEPT
#define FE_INVALID      0x01
#define FE_DENORMAL     0x02
#define FE_DIVBYZERO    0x04
#define FE_OVERFLOW     0x08
#define FE_UNDERFLOW    0x10
#define FE_INEXACT      0x20
#define FE_ALL_EXCEPT   (FE_INVALID | FE_DENORMAL | FE_DIVBYZERO | FE_OVERFLOW | FE_UNDERFLOW | FE_INEXACT)
#define FE_TONEAREST    0x0000
#define FE_DOWNWARD     0x0400
#define FE_UPWARD       0x0800
#define FE_TOWARDZERO   0x0c00
typedef unsigned short fexcept_t;
typedef struct { unsigned int __cecompat_dummy; } fenv_t;
#define FE_DFL_ENV ((const fenv_t *)0)
#define DOSBOX_WINCE_OWN_FENV 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* string.h / stdio.h */
char *strerror(int errnum);
size_t strnlen(const char *s, size_t maxlen);   /* device coredll export (libcecoredllx) */
size_t wcsnlen(const wchar_t *s, size_t maxlen); /* device coredll export (libcecoredllx) */
int remove(const char *path);
void rewind(FILE *f);
void setbuf(FILE *f, char *buf);

/* ANSI (CP_ACP) -> wide conversion for passing char* host paths to W APIs.
   Returns one of 8 rotating static buffers (MAX_PATH): not thread-safe, use
   the result immediately. */
const wchar_t *ce_a2w(const char *s);
/* wide -> ANSI, same buffer rules */
const char *ce_w2a(const wchar_t *s);

FILE *_fdopen(int fd, const char *mode); /* libmingwex (wince/fdopen.c) */

/* ShellExecute(NULL, verb, file, params, NULL, show) via ShellExecuteEx (W).
   Returns nonzero on success. */
int ce_ShellExecuteA(const char *verb, const char *file, const char *params, int show);

/* exec*: launches via ShellExecuteEx and exits on success */
int execlp(const char *file, const char *arg0, ...);

/* Placeholder for ANSI WIN32_FIND_DATA in dead fallback branches (CE has no
   FindFirstFileA): only the members those branches touch. */
typedef struct { unsigned long dwFileAttributes; char cFileName[260]; } WIN32_FIND_DATAA_CE;

/* GetDiskFreeSpace emulation (device coredll only has GetDiskFreeSpaceExW).
   path may be NULL (object store root).  Reports 512-byte sectors, 8/cluster. */
int ce_GetDiskFreeSpaceA(const char *path, unsigned long *sectorsPerCluster, unsigned long *bytesPerSector,
                         unsigned long *freeClusters, unsigned long *totalClusters);
/* GetDiskFreeSpaceExA emulation via GetDiskFreeSpaceExW */
int ce_GetDiskFreeSpaceExA(const char *path, unsigned long long *freeToCaller, unsigned long long *total,
                           unsigned long long *totalFree);

/* stdlib.h */
int putenv(const char *str);
char *_fullpath(char *abs, const char *rel, size_t maxlen);
wchar_t *_wfullpath(wchar_t *abs, const wchar_t *rel, size_t maxlen);

/* direct.h / io.h / sys/stat.h: wide-char & 64-bit variants (Win32 W APIs) */
int _wmkdir(const wchar_t *path);
int _wrmdir(const wchar_t *path);
int _rmdir(const char *path);
int _wunlink(const wchar_t *path);
int _wrename(const wchar_t *from, const wchar_t *to);
int _waccess(const wchar_t *path, int mode);
int _wchdir(const wchar_t *path);
int _chdir(const char *path);
/* note: io.h defines static inline chdir()/getcwd() that always fail on CE;
   use _chdir()/_getcwd() for the emulated current directory. */
char *_getcwd(char *buf, int size);
wchar_t *_wgetcwd(wchar_t *buf, int size);
/* the watchdog thread keeps the device awake and exits on low memory; the crash handler logs a fatal
   exception to dosbox-x-ce.log and exits instead of resetting the device (see ce_compat.c) */
void ce_watchdog_start(void);
void ce_install_crash_handler(void);
/* route every chdir()/getcwd() to the emulated current directory (io.h is included first so that
   its own always-failing definitions are not renamed) */
#include <io.h>
#define chdir(p) _chdir(p)
#define getcwd(b, n) _getcwd((b), (int)(n))
int _chmod(const char *path, int mode);
int _isatty(int fd);
int _wstat(const wchar_t *path, struct _stat *st);
int _wstati64(const wchar_t *path, struct _stati64 *st);
int _wstat64(const wchar_t *path, struct __stat64 *st);
int _stati64(const char *path, struct _stati64 *st);
int _stat64(const char *path, struct __stat64 *st);
int _fstat64(int fd, struct __stat64 *st);
int _fstati64(int fd, struct _stati64 *st);

/* mingw32ce: a CRT file descriptor *is* the Win32 HANDLE (fileno() returns it
   as int, _fileno() as void*; libmingwex read/write/lseek use it as a HANDLE). */
long _get_osfhandle(int fd);                /* returns fd */
int _open_osfhandle(long osfhandle, int flags); /* returns osfhandle */

/* 64-bit stdio / time (CE has 32-bit file offsets for the CRT; files > 2GB unsupported) */
int _fseeki64(FILE *f, __int64 off, int whence);
__int64 _filelengthi64(int fd);
__int64 _ftelli64(FILE *f);
struct tm *_localtime64(const __time64_t *t);
struct tm *_gmtime64(const __time64_t *t);
__time64_t _time64(__time64_t *t);
__time64_t _mktime64(struct tm *tm);

#ifdef DOSBOX_WINCE_OWN_FENV
int feclearexcept(int excepts);
int fetestexcept(int excepts);
int feraiseexcept(int excepts);
int fegetexceptflag(fexcept_t *flagp, int excepts);
int fesetexceptflag(const fexcept_t *flagp, int excepts);
int fegetround(void);
int fesetround(int mode);
int fegetenv(fenv_t *envp);
int fesetenv(const fenv_t *envp);
int feholdexcept(fenv_t *envp);
int feupdateenv(const fenv_t *envp);
#endif

#ifdef __cplusplus
} /* extern "C" */

#include <string>
#include <cstdlib>
#include <string.h>

/* _fileno() returns the HANDLE as void* on CE */
inline long _get_osfhandle(void *h) { return (long)h; }

/* GetFullPathName(char*) as used by DOSBox-X: CE has no GetFullPathNameW at
   all; resolve against the emulated current directory (see ce_compat.c). */
inline unsigned long GetFullPathNameW(const char *in, unsigned long n, char *out, char **filepart) {
    if (!_fullpath(out, in, n)) return 0;
    if (filepart) { char *p = ::strrchr(out, '\\'); *filepart = p ? p + 1 : out; }
    return (unsigned long)::strlen(out);
}

/* ---- <cmath> classification: libstdc++ was built without C99 math, so
 * isnan/isinf/... stay C macros (x86-only helpers, signbit missing on ARM)
 * and std::isnan(...) does not compile.  Replace them with bit-level
 * implementations.  This toolchain uses plain little-endian IEEE doubles
 * (__VFP_FP__, soft-float); long double == double. */
#include <cmath>
#include <cstring>
namespace __cecompat_fp {
    inline unsigned long long bits(double x) { unsigned long long u; std::memcpy(&u, &x, 8); return u; }
    inline unsigned int bitsf(float x) { unsigned int u; std::memcpy(&u, &x, 4); return u; }
    inline int classify(double x) {
        unsigned long long u = bits(x);
        unsigned int e = (unsigned int)((u >> 52) & 0x7ff);
        unsigned long long m = u & 0xfffffffffffffULL;
        if (e == 0x7ff) return m ? FP_NAN : FP_INFINITE;
        if (e == 0) return m ? FP_SUBNORMAL : FP_ZERO;
        return FP_NORMAL;
    }
    inline int classifyf(float x) {
        unsigned int u = bitsf(x);
        unsigned int e = (u >> 23) & 0xff, m = u & 0x7fffff;
        if (e == 0xff) return m ? FP_NAN : FP_INFINITE;
        if (e == 0) return m ? FP_SUBNORMAL : FP_ZERO;
        return FP_NORMAL;
    }
}
#undef fpclassify
#undef isnan
#undef isinf
#undef isfinite
#undef isnormal
#undef signbit
namespace std {
    inline int fpclassify(double x) { return __cecompat_fp::classify(x); }
    inline int fpclassify(float x) { return __cecompat_fp::classifyf(x); }
    inline int fpclassify(long double x) { return __cecompat_fp::classify((double)x); }
    inline bool isnan(double x) { return fpclassify(x) == FP_NAN; }
    inline bool isnan(float x) { return fpclassify(x) == FP_NAN; }
    inline bool isnan(long double x) { return fpclassify(x) == FP_NAN; }
    inline bool isinf(double x) { return fpclassify(x) == FP_INFINITE; }
    inline bool isinf(float x) { return fpclassify(x) == FP_INFINITE; }
    inline bool isinf(long double x) { return fpclassify(x) == FP_INFINITE; }
    inline bool isfinite(double x) { int c = fpclassify(x); return c != FP_NAN && c != FP_INFINITE; }
    inline bool isfinite(float x) { int c = fpclassify(x); return c != FP_NAN && c != FP_INFINITE; }
    inline bool isfinite(long double x) { int c = fpclassify(x); return c != FP_NAN && c != FP_INFINITE; }
    inline bool isnormal(double x) { return fpclassify(x) == FP_NORMAL; }
    inline bool isnormal(float x) { return fpclassify(x) == FP_NORMAL; }
    inline bool isnormal(long double x) { return fpclassify(x) == FP_NORMAL; }
    inline bool signbit(double x) { return (__cecompat_fp::bits(x) >> 63) != 0; }
    inline bool signbit(float x) { return (__cecompat_fp::bitsf(x) >> 31) != 0; }
    inline bool signbit(long double x) { return signbit((double)x); }
}
using std::fpclassify;
using std::isnan;
using std::isinf;
using std::isfinite;
using std::isnormal;
using std::signbit;

/* libstdc++ for mingw32ce omits these from <cstring>, <cstdio>, <cfenv>, <string> */
namespace std {
    using ::strerror;
    using ::remove;
    using ::rewind;
    using ::setbuf;
    using ::_fseeki64;
    using ::_ftelli64;
#ifdef DOSBOX_WINCE_OWN_FENV
    using ::fenv_t;
    using ::fexcept_t;
    using ::feclearexcept;
    using ::fetestexcept;
    using ::feraiseexcept;
    using ::fegetexceptflag;
    using ::fesetexceptflag;
    using ::fegetround;
    using ::fesetround;
    using ::fegetenv;
    using ::fesetenv;
    using ::feholdexcept;
    using ::feupdateenv;
#endif

#if !_GLIBCXX_USE_C99_STDIO
    namespace __cecompat {
        template <typename T>
        inline string fmt(const char *f, T v) {
            char buf[64];
            int n = ::_snprintf(buf, sizeof(buf) - 1, f, v);
            if (n < 0) n = (int)sizeof(buf) - 1;
            buf[n] = 0;
            return string(buf, (size_t)n);
        }
    }
    inline string to_string(int v)                { return __cecompat::fmt("%d", v); }
    inline string to_string(unsigned v)           { return __cecompat::fmt("%u", v); }
    inline string to_string(long v)               { return __cecompat::fmt("%ld", v); }
    inline string to_string(unsigned long v)      { return __cecompat::fmt("%lu", v); }
    inline string to_string(long long v)          { return __cecompat::fmt("%I64d", v); }
    inline string to_string(unsigned long long v) { return __cecompat::fmt("%I64u", v); }
    inline string to_string(float v)              { return __cecompat::fmt("%f", (double)v); }
    inline string to_string(double v)             { return __cecompat::fmt("%f", v); }
    inline string to_string(long double v)        { return __cecompat::fmt("%f", (double)v); }

    /* No exceptions are thrown on bad input (unlike the standard). */
    inline int stoi(const string &s, size_t *idx = 0, int base = 10) {
        char *e; long r = ::strtol(s.c_str(), &e, base);
        if (idx) *idx = (size_t)(e - s.c_str());
        return (int)r;
    }
    inline long stol(const string &s, size_t *idx = 0, int base = 10) {
        char *e; long r = ::strtol(s.c_str(), &e, base);
        if (idx) *idx = (size_t)(e - s.c_str());
        return r;
    }
    inline unsigned long stoul(const string &s, size_t *idx = 0, int base = 10) {
        char *e; unsigned long r = ::strtoul(s.c_str(), &e, base);
        if (idx) *idx = (size_t)(e - s.c_str());
        return r;
    }
    inline long long stoll(const string &s, size_t *idx = 0, int base = 10) {
        char *e; long long r = ::strtoll(s.c_str(), &e, base);
        if (idx) *idx = (size_t)(e - s.c_str());
        return r;
    }
    inline unsigned long long stoull(const string &s, size_t *idx = 0, int base = 10) {
        char *e; unsigned long long r = ::strtoull(s.c_str(), &e, base);
        if (idx) *idx = (size_t)(e - s.c_str());
        return r;
    }
    inline double stod(const string &s, size_t *idx = 0) {
        char *e; double r = ::strtod(s.c_str(), &e);
        if (idx) *idx = (size_t)(e - s.c_str());
        return r;
    }
    inline float stof(const string &s, size_t *idx = 0) { return (float)stod(s, idx); }
#endif /* !_GLIBCXX_USE_C99_STDIO */
}
#endif /* __cplusplus */

#endif /* _WIN32_WCE || __COREDLL__ */
#endif /* DOSBOX_WINCE_CE_COMPAT_H */
