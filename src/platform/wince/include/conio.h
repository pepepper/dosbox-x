/* Windows CE: no console I/O.  Target of the toolchain conio.h's include_next. */
#ifndef DOSBOX_WINCE_CONIO_H
#define DOSBOX_WINCE_CONIO_H
static __inline int _kbhit(void) { return 0; }
static __inline int _getch(void) { return -1; }
static __inline int _getche(void) { return -1; }
static __inline int _putch(int c) { return c; }
#endif
