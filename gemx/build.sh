#!/bin/sh
# build.sh: AESBuilder built on GemX itself, with the system's aesxcl-cc (B10a), from the folder
# tools\build-gemx.ps1 -Src writes (out-gemx\src: AESBuilder's sources, sci\ Scintilla's headers); the code editor
# is the system's libaxcode (TCodeEdit, B10b).  ./build.sh [BUNDLE]  -- BUNDLE/AESBuilder.prg, AESBuilder.gbx beside this file by default.
# SPDX-License-Identifier: GPL-2.0-or-later
cd "$(dirname "$0")" || exit 1
out=${1:-AESBuilder.gbx}
mkdir -p "$out" || exit 1
echo '#define AESB_SDK "/System"' > sdkpath.h
src=$(ls *.c | grep -v '^proc_win\.c$')
aesxcl-cc -std=gnu11 -D_GNU_SOURCE -D__GEMX__ -O1 -g -Wall -Wno-unused-function -I. -Isci -I/System/GEM/include \
    -include port.h -include sdkpath.h $src -laxcode -lm -o "$out/AESBuilder.prg" || exit 1
cp -R gbx/. "$out/" 2>/dev/null     # (AESBuilder.inf, RESOURCE/: the bundle's, B10d)
echo "built $out/AESBuilder.prg"
