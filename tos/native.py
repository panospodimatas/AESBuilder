# native.py: the Atari's own compiler for AESBuilder on TOS (B13c) -- FreeMiNT's native GCC 13.5 and binutils 2.42
# for the 68020-60 (their GitHub releases gcc-13_5_0-mintelf, binutils-2_42-mintelf-2: m68k programs, run on the
# Atari), MiNTLib, gemlib and fdlibm (the cross toolchain's m68020-60 libraries and headers: the same 68k code) and the
# kit's AESXCL for TOS, as one /usr: the native target's SDK (AESBuilder's AESB_SDK "/usr": /usr/bin/aesxcl-cc).
#   py -I tos\native.py make [--pkgs DIR] [--mint DIR] [--kit DIR] [--out DIR]
#       DIR\usr from the two packages (unpacked into --pkgs\x), C++ and LTO left out (AESBuilder builds C on TOS)
#       and beside it AESBUILD.PRG and examples\ (the bundle's Atari: targets\tos-atari.py)
#   py -I tos\native.py extras [--out DIR]
#       those two again only (a newer AESBUILD.PRG)
#   py -I tos\native.py install TT [--out DIR]
#       into an Atari TT machine of AES-X's tos\hatari\run.py (out\targets\tos-m68k\tt, made by its first run):
#       its C:'s FreeMiNT sys-root\usr, mint.cnf's "sln ... u:/usr" and TPA_INITIALMEM, C: written again when they change
# SPDX-License-Identifier: GPL-2.0-or-later
import argparse
import importlib.util
import os
import shutil
import sys
import tarfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PKGS = r'D:\claudelocal\dl\mint-native'
GCC = 'gcc-13.5.0-m68020-60mint.tar.bz2'
BINUTILS = 'binutils-2.42-m68020-60mint.tar.bz2'
TRIPLE = 'm68k-atari-mintelf'
VER = '13.5.0'
SYSDIR = os.path.join('mint', '1-19-154')
SLN = 'sln ${SYSDIR}sys-root/usr      u:/usr'
TPA = 'TPA_INITIALMEM=65536'    # (KB beside a new program: cc1's stack and heap)
STAMP = 'AESBNATV.TXT'          # (in /usr: which make it is -- install writes C: again when it differs)

# aesxcl-cc on the Atari: the kit's link line (lib\aesxcl.txt), the Windows SDK's wrapper's name; LF, bash's
AESXCL_CC = '''#!/bin/bash
# aesxcl-cc (AESBuilder on TOS, B13c): FreeMiNT's GCC for the 68020-60 with AESXCL for TOS
exec gcc -m68020-60 -I/usr/include/aesxcl "$@" -L/usr/lib -laesxcl -lscintilla -lstdc++ -lgem -lm
'''

DROP_BIN = ('c++', 'g++', TRIPLE + '-c++', TRIPLE + '-g++', 'lto-dump', 'gcov', 'gcov-dump', 'gcov-tool')
DROP_LIBEXEC = ('cc1plus', 'lto1', 'g++-mapper-server', 'plugin', 'install-tools')
KEEP_GCCLIB = ('include', 'include-fixed')          # (the default multilib's, the 68020-60: the folders the others)


def unpack(pkgs):
    x = os.path.join(pkgs, 'x')
    if not os.path.isdir(os.path.join(x, 'usr', 'libexec')):
        os.makedirs(x, exist_ok=True)
        for p in (GCC, BINUTILS):
            with tarfile.open(os.path.join(pkgs, p)) as t:
                t.extractall(x, filter='data')
    return os.path.join(x, 'usr')


def copy(src, dst):
    if os.path.isdir(src):
        shutil.copytree(src, dst, dirs_exist_ok=True)
    else:
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)


def make(a):
    src = unpack(a.pkgs)
    usr = os.path.join(a.out, 'usr')
    shutil.rmtree(a.out, ignore_errors=True)
    os.makedirs(usr)
    for d in ('bin', os.path.join(TRIPLE, 'bin'), os.path.join(TRIPLE, 'lib')):
        copy(os.path.join(src, d), os.path.join(usr, d))
    for f in DROP_BIN:
        p = os.path.join(usr, 'bin', f)
        if os.path.exists(p):
            os.remove(p)
    lx = os.path.join(src, 'libexec', 'gcc', TRIPLE, VER)
    for f in os.listdir(lx):
        if f not in DROP_LIBEXEC:
            copy(os.path.join(lx, f), os.path.join(usr, 'libexec', 'gcc', TRIPLE, VER, f))
    gl = os.path.join(src, 'lib', 'gcc', TRIPLE, VER)
    for f in os.listdir(gl):
        p = os.path.join(gl, f)
        if (os.path.isdir(p) and f in KEEP_GCCLIB) or (os.path.isfile(p) and not f.endswith(('.la', '.py'))):
            copy(p, os.path.join(usr, 'lib', 'gcc', TRIPLE, VER, f))
    # MiNTLib, gemlib, fdlibm: the cross toolchain's 68020-60 libraries, its headers (include = sys-include)
    m = os.path.join(a.mint, TRIPLE)
    for f in ('crt0.o', 'gcrt0.o', 'libc.a', 'libgem.a', 'libiio.a', 'libm.a'):
        copy(os.path.join(m, 'lib', 'm68020-60', f), os.path.join(usr, 'lib', f))
    for f in os.listdir(os.path.join(m, 'include')):
        if f != 'c++':
            copy(os.path.join(m, 'include', f), os.path.join(usr, 'include', f))
    # the kit: AESXCL for TOS (and Scintilla's TCodeEdit), gx's run times
    for f in os.listdir(os.path.join(a.kit, 'lib')):
        if f.endswith('.a'):
            copy(os.path.join(a.kit, 'lib', f), os.path.join(usr, 'lib', f))
    copy(os.path.join(a.kit, 'include', 'aesxcl'), os.path.join(usr, 'include', 'aesxcl'))
    with open(os.path.join(usr, 'bin', 'aesxcl-cc'), 'w', newline='\n') as f:
        f.write(AESXCL_CC)
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(usr) for f in fs)
    stamp = '%s %s %d' % (GCC, BINUTILS, size)
    with open(os.path.join(usr, STAMP), 'w', newline='\n') as f:
        f.write(stamp + '\n')
    print('native: %s (%.0f MB)' % (usr, size / 1e6))
    return extras(a)


HELLO_PROJ = "; AESBuilder project: a console program (a .TOS)\r\nname = Hello\r\noutput = Hello.exe\r\ncflags = -O1 -Wall\r\n" \
             "gui = 0\r\nfile = main.c\r\n"
HELLO_MAIN = "#include <stdio.h>\r\n\r\nint main(void)\r\n{\r\n    printf(\"Hello from the Atari\\n\");\r\n    return 0;\r\n}\r\n"


def extras(a):
    """beside usr\\, for the bundle's Atari (targets\\tos-atari.py): AESBUILD.PRG (tools\\build-tos.ps1's) and examples\\,
    D:'s first files -- HELLO, a console program, and FORMS, the repo's test form (tests\\forms)"""
    prg = os.path.join(ROOT, 'out-tos', 'AESBUILD.PRG')
    if not os.path.exists(prg):
        sys.exit('native: no %s (tools\\build-tos.ps1)' % prg)
    shutil.copyfile(prg, os.path.join(a.out, 'AESBUILD.PRG'))
    ex = os.path.join(a.out, 'examples')
    shutil.rmtree(ex, ignore_errors=True)
    os.makedirs(os.path.join(ex, 'HELLO'))
    for name, text in (('Hello.axproj', HELLO_PROJ), ('main.c', HELLO_MAIN)):
        with open(os.path.join(ex, 'HELLO', name), 'w', newline='') as f:
            f.write(text)
    shutil.copytree(os.path.join(ROOT, 'tests', 'forms'), os.path.join(ex, 'FORMS'))
    print('native: %s and %s' % (prg, ex))
    return 0


def cnf_lines(c):
    """mint.cnf for the compiler: /usr linked (FreeMiNT's line, commented out, enabled) and TPA_INITIALMEM (cc1 asks
    for more than the default 1024 KB beside it: "Fatal error: insufficient memory"); True when it changed"""
    cnf = os.path.join(c, SYSDIR, 'mint.cnf')
    with open(cnf, 'rb') as f:
        text = f.read()
    nl = b'\r\n' if b'\r\n' in text else b'\n'
    lines = text.split(nl)
    usr = [i for i, l in enumerate(lines) if b'sys-root/usr' in l and l.lstrip(b'#').lstrip().startswith(b'sln')]
    if not any(not lines[i].lstrip().startswith(b'#') for i in usr):
        if usr:                                     # (FreeMiNT's mint.cnf has it, commented out)
            lines[usr[0]] = lines[usr[0]].lstrip().lstrip(b'#')
        else:
            at = next((i for i, l in enumerate(lines) if l.startswith(b'sln ${SYSDIR}sys-root/var')), len(lines))
            lines.insert(at, SLN.encode())
    tpa = [i for i, l in enumerate(lines) if l.lstrip(b'#').startswith(b'TPA_INITIALMEM=')]
    want = TPA.encode()
    if tpa:
        lines[tpa[0]] = want
    else:
        lines.append(want)
    out = nl.join(lines)
    if out == text:
        return False
    with open(cnf, 'wb') as f:
        f.write(out)
    return True


def install(a):
    tt = a.tt
    usr = os.path.join(a.out, 'usr')
    img = os.path.join(tt, 'disk.img')
    c = os.path.join(tt, 'c')
    if not os.path.exists(os.path.join(usr, STAMP)):
        sys.exit('native: no %s (native.py make)' % usr)
    if not os.path.exists(img):
        sys.exit('native: no %s (the machine: run.py makes it on its first run)' % img)
    want = open(os.path.join(usr, STAMP)).read()
    have = os.path.join(c, SYSDIR, 'sys-root', 'usr', STAMP)
    changed = False
    if not (os.path.exists(have) and open(have).read() == want):
        dst = os.path.join(c, SYSDIR, 'sys-root', 'usr')
        shutil.rmtree(dst, ignore_errors=True)
        shutil.copytree(usr, dst)
        changed = True
    if cnf_lines(c):
        changed = True
    if not changed:
        return 0
    spec = importlib.util.spec_from_file_location('tosdisk', os.path.join(a.hatari, 'tos-disk.py'))
    td = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(td)
    td.put(img, 'C', c)
    print('native: /usr on %s\'s C:' % tt)
    return 0


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    out = os.path.join(ROOT, 'out', 'targets', 'tos-m68k', 'native')
    m = sub.add_parser('make')
    m.add_argument('--pkgs', default=PKGS)
    m.add_argument('--mint', default=r'D:\claudelocal\m68k-mint')
    m.add_argument('--kit', default=r'D:\claudelocal\aesxcl-sdk\targets\tos-m68k')
    m.add_argument('--out', default=out)
    e = sub.add_parser('extras')
    e.add_argument('--out', default=out)
    i = sub.add_parser('install')
    i.add_argument('tt')
    i.add_argument('--out', default=out)
    i.add_argument('--hatari', default=os.path.join(ROOT, 'out', 'targets', 'tos-m68k', 'hatari'))
    a = ap.parse_args()
    return make(a) if a.cmd == 'make' else extras(a) if a.cmd == 'extras' else install(a)


if __name__ == '__main__':
    sys.exit(main())
