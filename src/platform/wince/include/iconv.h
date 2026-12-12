/* Windows CE: iconv API as implemented by src/misc/winiconv.c (Win32 backend).
   On desktop MinGW this header comes from libiconv; CE has none. */
#ifndef DOSBOX_WINCE_ICONV_H
#define DOSBOX_WINCE_ICONV_H
#include <stddef.h>
/* No extern "C": winiconv.c is #included into C++ translation units
   (dos_programs.cpp), so these have C++ linkage there. */
typedef void* iconv_t;
iconv_t iconv_open(const char *tocode, const char *fromcode);
int iconv_close(iconv_t cd);
size_t iconv(iconv_t cd, char **inbuf, size_t *inbytesleft, char **outbuf, size_t *outbytesleft);
#endif
