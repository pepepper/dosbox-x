#!/bin/sh
# Build libcecompat.a for arm-mingw32ce.  Usage: build-cecompat.sh <outdir>
# Link the program with $(cat wrap-ldflags.txt) so that ce_wrap.c sees every path API call.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
OUT=${1:?outdir}
mkdir -p "$OUT/lib"
objs=
for src in ce_compat.c ce_tinyfd.c ce_wrap.c; do
  o="$OUT/${src%.c}.o"
  arm-mingw32ce-gcc -O2 -mcpu=arm926ej-s -marm -D_WIN32_WCE=0x600 -Wall \
    -idirafter "$HERE/include" -include "$HERE/ce_compat.h" -c "$HERE/$src" -o "$o"
  objs="$objs $o"
done
rm -f "$OUT/lib/libcecompat.a" "$OUT/lib/libcecoredllx.a"
arm-mingw32ce-ar rcs "$OUT/lib/libcecompat.a" $objs
# import library for coredll exports missing from the toolchain's libcoredll.a
arm-mingw32ce-dlltool -d "$HERE/coredll_extra.def" -l "$OUT/lib/libcecoredllx.a"
