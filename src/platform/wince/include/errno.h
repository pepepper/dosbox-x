/*
 * Windows CE (mingw32ce) errno.h replacement.
 *
 * The toolchain's <errno.h> does `#include_next <errno.h>` when __COREDLL__ is
 * defined (always, for arm-mingw32ce), because coredll.dll has no errno.
 * This directory is added with -idirafter so that include_next lands here.
 * Storage for errno lives in libcecompat (ce_compat.c).
 */
#ifndef DOSBOX_WINCE_ERRNO_H
#define DOSBOX_WINCE_ERRNO_H

#define EPERM		1
#define ENOFILE		2
#define ENOENT		2
#define ESRCH		3
#define EINTR		4
#define EIO		5
#define ENXIO		6
#define E2BIG		7
#define ENOEXEC		8
#define EBADF		9
#define ECHILD		10
#define EAGAIN		11
#define ENOMEM		12
#define EACCES		13
#define EFAULT		14
#define EBUSY		16
#define EEXIST		17
#define EXDEV		18
#define ENODEV		19
#define ENOTDIR		20
#define EISDIR		21
#define EINVAL		22
#define ENFILE		23
#define EMFILE		24
#define ENOTTY		25
#define EFBIG		27
#define ENOSPC		28
#define ESPIPE		29
#define EROFS		30
#define EMLINK		31
#define EPIPE		32
#define EDOM		33
#define ERANGE		34
#define EDEADLOCK	36
#define EDEADLK		36
#define ENAMETOOLONG	38
#define ENOLCK		39
#define ENOSYS		40
#define ENOTEMPTY	41
#define EILSEQ		42
#ifndef EOVERFLOW
#define EOVERFLOW	132
#endif
#ifndef ENOTSUP
#define ENOTSUP		129
#endif
#ifndef EWOULDBLOCK
#define EWOULDBLOCK	EAGAIN
#endif

#ifdef __cplusplus
extern "C" {
#endif

int *__cecompat_errno(void);
int *_errno(void); /* MSVCRT name, same storage */
#define errno (*__cecompat_errno())

#ifdef __cplusplus
}
#endif

#endif /* DOSBOX_WINCE_ERRNO_H */
