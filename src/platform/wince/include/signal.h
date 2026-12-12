/* Windows CE: no C signals.  Target of the toolchain signal.h's include_next. */
#ifndef DOSBOX_WINCE_SIGNAL_H
#define DOSBOX_WINCE_SIGNAL_H
#define SIGINT   2
#define SIGILL   4
#define SIGFPE   8
#define SIGSEGV  11
#define SIGTERM  15
#define SIGBREAK 21
#define SIGABRT  22
typedef int sig_atomic_t;
typedef void (*__p_sig_fn_t)(int);
#define SIG_DFL ((__p_sig_fn_t)0)
#define SIG_IGN ((__p_sig_fn_t)1)
#define SIG_ERR ((__p_sig_fn_t)-1)
#ifdef __cplusplus
extern "C" {
#endif
static __inline __p_sig_fn_t signal(int sig, __p_sig_fn_t fn) { (void)sig; (void)fn; return SIG_DFL; }
static __inline int raise(int sig) { (void)sig; return -1; }
#ifdef __cplusplus
}
#endif
#endif
