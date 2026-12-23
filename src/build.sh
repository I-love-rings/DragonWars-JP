#!/bin/sh
# 使い方: sh build.sh [test]
cd "$(dirname "$0")"
export MSYS2_ARG_CONV_EXCL="*"
O=../build; mkdir -p $O; D=; [ "$1" = test ] && { D=-DDW_TEST; O=../build/test; mkdir -p $O; }
python -m ziglang rc /:auto-includes gnu /fo ../build/dw.res dw.rc || exit 1
python -m ziglang cc -target x86-windows-gnu -shared -O2 -std=gnu11 -fno-sanitize=all -s $D -Wall -Wno-deprecated-declarations -Wno-unknown-pragmas -Wno-missing-braces -o $O/winmm.dll main.c font.c text.c draw.c test.c winmm.def ../build/dw.res -luser32 && rm -f $O/winmm.lib $O/winmm.pdb && ls -la $O/winmm.dll
