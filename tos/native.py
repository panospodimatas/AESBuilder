# native.py: the Atari's own compiler for AESBuilder on TOS (B13c) -- FreeMiNT's native GCC 13.5 and binutils 2.42
# for the 68020-60 (their GitHub releases gcc-13_5_0-mintelf, binutils-2_42-mintelf-2: m68k programs, run on the
# Atari), MiNTLib, gemlib and fdlibm (the cross toolchain's 68000 libraries and headers: the same 68k code) and the
# kit's AESXCL for TOS, as one /usr: the native target's SDK (AESBuilder's AESB_SDK "/usr": /usr/bin/aesxcl-cc).  The
# programs are 68000 code, as the Windows target's (targets\tos-m68k.ini's cflags).
#   py -I tos\native.py make [--pkgs DIR] [--mint DIR] [--kit DIR] [--sdk DIR] [--out DIR]
#       DIR\usr from the two packages (unpacked into --pkgs\x), C++ and LTO left out (AESBuilder builds C on TOS);
#       B13e: AES-X's gxbasic.ttp and gxpascal.ttp (the kit's native\) in /usr/bin with their wrappers gxbasic and
#       gxpascal (the Windows SDK's .cmd's arguments), the kit's headers in /usr/share/gx/include, Pascal's units in
#       /usr/share/gx/pascal; their object cache's seeds (tos\seed\pascal's programs' objects, made with --sdk's
#       gxpascal.exe and --mint's cross GCC) in /usr/share/gx/cache
#       and beside it AESBUILD.PRG and examples\ (the bundle's Atari: targets\tos-atari.py)
#   py -I tos\native.py extras [--out DIR]
#       those two again only (a newer AESBUILD.PRG)
#   py -I tos\native.py zip [--out DIR] [--zip FILE]
#       the Atari zip: AESBUILD\ (AESBUILD.PRG, README.TXT, examples\, licences\, usr\), unzipped into a folder on the Atari's C:
#       (C:\AESBUILD); usr\ found beside AESBUILD.PRG, its wrappers' paths their own -- no /usr link (default
#       out-tos\AESBuilder-Atari.zip)
#   py -I tos\native.py install TT [--out DIR]
#       into an Atari TT machine of AES-X's tos\hatari\run.py (out\targets\tos-m68k\tt, made by its first run):
#       its C:'s FreeMiNT sys-root\usr, mint.cnf's "sln ... u:/usr" and TPA_INITIALMEM, C: written again when they change
# SPDX-License-Identifier: GPL-2.0-or-later
import argparse
import concurrent.futures
import hashlib
import importlib.util
import os
import shutil
import subprocess
import sys
import tarfile
import zipfile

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


def ini(key):
    """targets\\tos-m68k.ini's KEY, its words: Windows's and the Atari's flags are the same"""
    with open(os.path.join(ROOT, 'targets', 'tos-m68k.ini'), encoding='utf-8') as f:
        return [x for x in f if x.split('=')[0].strip() == key][0].split('=', 1)[1].split()


CPU = ini('cflags')             # (the programs' CPU: -m68000, every Atari; GCC itself wants a 68020 and an FPU)

# aesxcl-cc on the Atari: the kit's link line (lib\aesxcl.txt), the Windows SDK's wrapper's name; LF, bash's
AESXCL_CC = '''#!/bin/bash
# aesxcl-cc (AESBuilder on TOS, B13c): FreeMiNT's GCC with AESXCL for TOS, for every Atari from the 68000 -- the usr folder this
# script is in, wherever it is (/usr, or the zip's AESBUILD/usr): its GCC, headers and libraries
U=$(cd "${0%/*}/.." && pwd)
PATH=$U/bin:$PATH
# (GCC's built-in /usr/include and /usr/lib are not moved with it: this usr's given, after GCC's own headers)
exec "$U/bin/gcc" @CPU@ -B"$U/lib/" -idirafter "$U/include" -I"$U/include/aesxcl" "$@" -L"$U/lib" \\
    -laesxcl -lscintilla -lstdc++ -lgem -lm
'''.replace('@CPU@', ' '.join(CPU))

# gxbasic and gxpascal on the Atari (B13e): AES-X's compilers for TOS (the kit's native\gxbasic.ttp, gxpascal.ttp: C
# from Basic and Pascal, as -T tos-m68k on Windows), then GCC with gx's run times -- the Windows SDK's gxbasic.cmd and
# gxpascal.cmd's arguments (AESBuilder's lang_command: -g, -console or -windows, -gen DIR, the sources, -o PROG), the
# target's gxflags and gxlibs (targets\tos-m68k.ini).  The kit's headers in /usr/share/gx/include (gxcompat's are
# system headers' stand-ins: not in /usr/include), Pascal's units in /usr/share/gx/pascal.
# GCC on a 68030 takes minutes a file, and a form program is fifteen of them (Classes, Controls, Forms ... : 35 minutes),
# so the wrappers keep objects: a C file is compiled only when no reference has it and the gen headers it includes
# (all the way down) byte for byte with an object -- the last build's (the same flags, the same /usr: cache/STAMP) and
# /usr/share/gx/cache/<language>/<O1 or g>/*/'s, the seeds (make's, on Windows: the same C, the same GCC 13.5, the
# Release flags -O1 and Debug's -g -O0: AESBuilder's Debug, its default, passes -g).  One more unit numbers the types of
# nearly all the others anew, so forms with ExtCtrls (a panel, a timer, a line) have seeds of their own: formx
# GX_FLAGS: the flags GCC needs for their C (gxflags' -f ones)
GX_FLAGS = [x for x in ini('gxflags') if x.startswith('-f')]
GX_CFLAGS = r'''cflags=(''' + ' '.join(CPU) + r''' -B"$U/lib/" -idirafter "$U/include" -std=gnu11 $opt -fwrapv -ffp-contract=off -w -D_GNU_SOURCE -D__NO_MATH_INLINES -include gxtls.h
        ''' + ' '.join(GX_FLAGS) + r'''
        -I$G/include -I$G/include/aesxcl -I$G/include/gxcompat)
'''
GX_ARGS = r'''U=$(cd "${0%/*}/.." && pwd)        # (the usr folder this script is in: /usr, or the zip's)
G=$U/share/gx
PATH=$U/bin:$PATH
abs() {         # $1 as a full path (the compilers run in $G: their units' paths the same wherever usr is)
    case "$1" in /*|[A-Za-z]:*) printf '%s' "$1" ;; *) printf '%s' "$PWD/$1" ;; esac
}
src=(); pflags=(); extra=(); out=; gen=; opt=-O1
while [ $# -gt 0 ]; do
    case "$1" in
    -o) out=$2; shift 2 ;;
    -gen) gen=$2; shift 2 ;;
    -g) opt="-g -O0"; shift ;;
    -console|-windows) shift ;;             # (on TOS a Basic or Pascal program is a GEM one always)
    -D|-U) pflags+=("$1" "$2"); shift 2 ;;
    -I|-F|-M) pflags+=("$1" "$(abs "$2")"); shift 2 ;;
    *.bas|*.BAS|*.cls|*.CLS|*.frm|*.FRM|*.dpr|*.DPR|*.pas|*.PAS|*.pp|*.lpr) src+=("$(abs "$1")"); shift ;;
    *) extra+=("$1"); shift ;;
    esac
done
if [ ${#src[@]} -eq 0 ]; then
    echo "usage: ${0##*/} [-o program.prg] [-g] [-gen dir] sources ... [C files, objects, libraries]" >&2
    exit 2
fi
first=${src[0]}
name=${first##*/}; name=${name%.*}
dir=.; case "$first" in */*) dir=${first%/*} ;; esac
[ -n "$out" ] || out="$dir/$name.PRG"
[ -n "$gen" ] || gen="$dir/gen/$name"
gen=$(abs "$gen")
new=$gen/.new
rm -rf "$new"
mkdir -p "$new" || exit 1
'''
GX_BUILD = GX_CFLAGS + r'''key="$opt $(cat $G/cache/STAMP 2>/dev/null)"
declare -A sum incl
sums() {        # sum[$2/name]: the md5 of each C file and header in $1
    local h n
    ( cd "$1" && md5sum *.c *.h 2>/dev/null ) > "$new/.sums"
    while read -r h n; do sum[$2/$n]=$h; done < "$new/.sums"
}
incs() {        # incl[$1]: the "..." includes of $new/$1 (bash's read is a byte a call on MiNT: one read, a regex)
    local s l=
    s=$(< "$new/$1")
    while [[ $s =~ \#include\ \"([^\"]+)\" ]]; do l="$l ${BASH_REMATCH[1]}"; s=${s#*"${BASH_REMATCH[0]}"}; done
    incl[$1]=$l
}
deps() {        # D: $1 and the gen headers it includes, all the way down
    local todo=("$1") d=" $1 " f h
    while [ ${#todo[@]} -gt 0 ]; do
        f=${todo[0]}; todo=("${todo[@]:1}")
        [ -n "${incl[$f]+x}" ] || incs "$f"
        for h in ${incl[$f]}; do
            case "$d" in *" $h "*) ;; *) [ -f "$new/$h" ] && { d="$d$h "; todo+=("$h"); } ;; esac
        done
    done
    D=$d
}
same() {        # all of $2... in reference $1, byte for byte (their md5s)
    local p=$1 f; shift
    for f; do [ -n "${sum[$p/$f]}" ] && [ "${sum[$p/$f]}" = "${sum[new/$f]}" ] || return 1; done
}
sums "$new" new
refs=()
if [ -f "$gen/.key" ] && [ "$(cat "$gen/.key")" = "$key" ]; then sums "$gen" r0; refs+=("r0:$gen"); fi
fl=O1; [ "$opt" = -O1 ] || fl=g
for s in $G/cache/$lang/$fl/*/; do [ -d "$s" ] && { p=r${#refs[@]}; sums "$s" $p; refs+=("$p:${s%/}"); }; done
nc=0; nk=0
for f in "$new"/*.c; do
    b=${f##*/}; o=${b%.c}.o; got=
    deps "$b"
    for r in "${refs[@]}"; do
        if [ -f "${r#*:}/$o" ] && same "${r%%:*}" $D; then cp "${r#*:}/$o" "$new/$o" && got=1 && break; fi
    done
    if [ -n "$got" ]; then nk=$((nk + 1)); continue; fi
    echo "$b"
    gcc "${cflags[@]}" -fdebug-prefix-map="$new"="$gen" -c "$f" -o "$new/$o" || exit 1
    nc=$((nc + 1))
done
echo "${0##*/}: $nc C files compiled, $nk objects kept"
rm -f "$gen"/*.c "$gen"/*.h "$gen"/*.o "$new/.sums"
mv "$new"/* "$gen"/ && rm -rf "$new" || exit 1
echo "$key" > "$gen/.key"
exec gcc "${cflags[@]}" -I"$gen" "$gen"/*.o "${extra[@]}" -o "$out" -L"$U/lib" \
    -Wl,--wrap=nanosleep,--wrap=usleep -Wl,--start-group -lgxpgui -lgxbasic -lgx -lnprt -lgxrt -lbgi \
    -laesxcl -lscintilla -lstdc++ -lgem -lm -Wl,--end-group
'''
GXBASIC = ('#!/bin/bash\n# gxbasic (AESBuilder on TOS, B13e): a gxBasic program (.bas, .frm, .cls) into a GEM program\n' +
           GX_ARGS + 'lang=basic\n( cd "$G" && "$U/bin/gxbasic.ttp" -o "$new" -T tos-m68k "${src[@]}" ) || exit 1\n' + GX_BUILD)
GXPASCAL = ('#!/bin/bash\n# gxpascal (AESBuilder on TOS, B13e): a gxPascal program (.dpr) into a GEM program\n' + GX_ARGS +
            'lang=pascal\n( cd "$G" && "$U/bin/gxpascal.ttp" -o "$new" -T tos-m68k -I pascal/rtl -F pascal/fpc/objects \\\n'
            '    -F pascal/fpc/fv -I pascal/fpc/rtl-console "${pflags[@]}" "${src[@]}" ) || exit 1\n' + GX_BUILD)
# the seeds (make): tos\seed\pascal\<name>\'s program into usr\share\gx\cache\pascal\<O1, g>\<name>\, its C (the units' paths
# the Atari's: relative, pascal/rtl/..., the wrapper running gxpascal.ttp in usr/share/gx wherever usr is) and objects; cache\STAMP the kit's (its libraries, headers, compilers: a last build's objects are kept
# only while it is the same)
SEED_PASCAL = ('-I', '{P}/rtl', '-F', '{P}/fpc/objects', '-F', '{P}/fpc/fv', '-I', '{P}/fpc/rtl-console')
SEED_CFLAGS = (*CPU, '-std=gnu11', '-fwrapv', '-ffp-contract=off', '-w', '-D_GNU_SOURCE',
               '-D__NO_MATH_INLINES', '-include', 'gxtls.h', '-I{G}/include', '-I{G}/include/aesxcl',
               '-I{G}/include/gxcompat', *GX_FLAGS)

DROP_BIN = ('c++', 'g++', TRIPLE + '-c++', TRIPLE + '-g++', 'lto-dump', 'gcov', 'gcov-dump', 'gcov-tool')
DROP_LIBEXEC = ('cc1plus', 'lto1', 'g++-mapper-server', 'plugin', 'install-tools')
KEEP_GCCLIB = ('include', 'include-fixed')          # (the files beside them: the default multilib's, the 68020-60)
CPULIB = 'm68000'                                   # (the 68000's libgcc, libstdc++: CPU's; its folders the others)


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


def seed(a, usr):
    """usr\\share\\gx\\cache: the seeds -- each tos\\seed\\pascal\\<name>'s program's C (the Windows SDK's gxpascal.exe, -T
    tos-m68k, its units the Atari's paths: the Atari's gxpascal.ttp's C byte for byte) and objects (the cross GCC 13.5,
    the wrappers' -O1 flags), and STAMP"""
    gxp = os.path.join(a.sdk, 'bin', 'gxpascal.exe')
    cc = os.path.join(a.mint, 'bin', TRIPLE + '-gcc.exe')
    for p in (gxp, cc):
        if not os.path.exists(p):
            sys.exit('native: no %s (--sdk, --mint)' % p)
    g = os.path.join(usr, 'share', 'gx')
    P, G = os.path.join(g, 'pascal').replace('\\', '/'), g.replace('\\', '/')
    cache = os.path.join(g, 'cache')
    h = hashlib.md5((GXBASIC + GXPASCAL).encode())     # (the flags too: no older object is kept with others)
    for d in ('lib', 'native', 'include'):
        for r, ds, fs in os.walk(os.path.join(a.kit, d)):
            ds.sort()
            for f in sorted(fs):
                h.update(f.encode())
                with open(os.path.join(r, f), 'rb') as fh:
                    h.update(fh.read())
    os.makedirs(cache, exist_ok=True)
    with open(os.path.join(cache, 'STAMP'), 'w', newline='\n') as f:
        f.write(h.hexdigest() + '\n')
    seeds = os.path.join(HERE, 'seed', 'pascal')
    for name in sorted(os.listdir(seeds)):
        sd = os.path.join(seeds, name)
        dst = os.path.join(cache, 'pascal', 'c-' + name)
        tmp = os.path.join(a.out, 'seed-' + name)
        for d in (dst, tmp):
            shutil.rmtree(d, ignore_errors=True)
            os.makedirs(d)
        prog = [f for f in sorted(os.listdir(sd)) if f.lower().endswith('.dpr')][0]
        r = subprocess.run([gxp, '-o', tmp, '-T', 'tos-m68k'] + [x.format(P=P) for x in SEED_PASCAL] + [prog], cwd=sd)
        if r.returncode:
            sys.exit('native: gxpascal failed on %s' % os.path.join(sd, prog))
        for f in os.listdir(tmp):
            with open(os.path.join(tmp, f), 'rb') as fh:
                text = fh.read().replace(P.encode(), b'pascal')     # (the wrapper's: the ttp run in $G)
            with open(os.path.join(dst, f), 'wb') as fh:
                fh.write(text)
        shutil.rmtree(tmp)
        cs = [f for f in os.listdir(dst) if f.endswith('.c')]
        for fl, opt in (('O1', ['-O1']), ('g', ['-g', '-O0'])):
            fd = os.path.join(cache, 'pascal', fl, name)
            shutil.rmtree(fd, ignore_errors=True)
            shutil.copytree(dst, fd)
            atari = '/usr/share/gx/cache/pascal/%s/%s' % (fl, name)

            def one(f):
                return subprocess.run([cc] + [x.format(G=G) for x in SEED_CFLAGS] + opt +
                                      ['-fdebug-prefix-map=%s=%s' % (fd.replace('\\', '/'), atari),
                                       '-fdebug-prefix-map=%s=%s' % (fd, atari), '-c', f, '-o', f[:-2] + '.o'],
                                      cwd=fd).returncode
            with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as ex:
                if any(ex.map(one, cs)):
                    sys.exit('native: GCC failed on a seed of %s' % name)
        shutil.rmtree(dst)
        print('native: seed %s, %d objects -O1 and -g' % (name, len(cs)))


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
    for f in os.listdir(os.path.join(gl, CPULIB)):
        p = os.path.join(gl, CPULIB, f)
        if os.path.isfile(p) and not f.endswith(('.la', '.py')):
            copy(p, os.path.join(usr, 'lib', 'gcc', TRIPLE, VER, CPULIB, f))
    # MiNTLib, gemlib, fdlibm: the cross toolchain's 68000 libraries, its headers (include = sys-include)
    m = os.path.join(a.mint, TRIPLE)
    for f in ('crt0.o', 'gcrt0.o', 'libc.a', 'libgem.a', 'libiio.a', 'libm.a'):
        copy(os.path.join(m, 'lib', f), os.path.join(usr, 'lib', f))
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
    # gxBasic and gxPascal (B13e): AES-X's compilers for TOS, the kit's headers, Pascal's units, their wrappers
    nat = os.path.join(a.kit, 'native')
    for f in ('gxbasic.ttp', 'gxpascal.ttp'):
        copy(os.path.join(nat, f), os.path.join(usr, 'bin', f))
    copy(os.path.join(a.kit, 'include'), os.path.join(usr, 'share', 'gx', 'include'))
    copy(os.path.join(nat, 'pascal'), os.path.join(usr, 'share', 'gx', 'pascal'))
    for name, text in (('gxbasic', GXBASIC), ('gxpascal', GXPASCAL)):
        with open(os.path.join(usr, 'bin', name), 'w', newline='\n') as f:
            f.write(text)
    seed(a, usr)
    size = sum(os.path.getsize(os.path.join(r, f)) for r, _, fs in os.walk(usr) for f in fs)
    stamp = '%s %s gx %d' % (GCC, BINUTILS, size)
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


ZIP_README = """AESBuilder for the Atari (TT, Falcon: a 68020-60 or better, FreeMiNT 1.19 and XaAES)
==========================================================================================

Unzip into C:\\ (the folder AESBUILD, about 100 MB), or into any folder on a drive with long names.
Start AESBUILD.PRG.  It designs, builds and runs native TOS programs -- C, Basic and Pascal --
with its own compiler, GCC 13.5, in AESBUILD\\usr (nothing else to install).

The programs it makes run on every Atari from a plain 68000 ST to the TT, with FreeMiNT and XaAES
or with EmuTOS alone; AESBuilder and its compiler want the machine above.

The Atari needs, in FreeMiNT's MINT.CNF (C:\\MINT\\1-19-xxx\\MINT.CNF), then a restart:

  FS_VFAT=C               long file names on C: (FreeMiNT's own MINT.CNF has FS_VFAT=C,D already)
  TPA_INITIALMEM=65536    GCC's cc1 asks for more memory beside it than the default 1 MB

and bash at /bin/bash (FreeMiNT's sys-root has it).

  AESBUILD.PRG   AESBuilder
  examples\\      HELLO (a console program) and FORMS (a form); open the .axproj with File > Open Project
  licences\\     each part's name, version, licence and where its source is: PARTS.txt
  usr\\           GCC 13.5, binutils 2.42, MiNTLib, gemlib, fdlibm, AESXCL for TOS, gxBasic and gxPascal

A 68030 compiles slowly: a C file takes seconds to minutes, and a Pascal form program's run time is
kept ready-made (usr\\share\\gx\\cache), so only your own units are compiled.
AESBuilder's settings (Tools > Options) are kept in AESBUILD.INF beside AESBUILD.PRG.

AESBuilder and AESXCL are GPL-2.0-or-later.
"""


def zip_(a):
    """the Atari zip: AESBUILD\\ -- AESBUILD.PRG, README.TXT, examples\\, usr\\ (make's and extras'), licences\\
    (tools\\licences.py: PARTS.txt and each part's texts)"""
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import licences
    usr = os.path.join(a.out, 'usr')
    prg = os.path.join(a.out, 'AESBUILD.PRG')
    for p in (os.path.join(usr, STAMP), prg):
        if not os.path.exists(p):
            sys.exit('native: no %s (native.py make)' % p)
    z = a.zip or os.path.join(ROOT, 'out-tos', 'AESBuilder-Atari.zip')
    tmp = z + '.tmp'
    n = 0
    with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
        zf.writestr('AESBUILD/README.TXT', ZIP_README.replace('\n', '\r\n'))
        zf.write(prg, 'AESBUILD/AESBUILD.PRG')
        for k, b in sorted(licences.texts('AESBuilder-Atari').items()):
            zf.writestr(k.replace('licences/AESBuilder-Atari/', 'AESBUILD/licences/', 1), b)
            n += 1
        for top in ('examples', 'usr'):
            for r, ds, fs in os.walk(os.path.join(a.out, top)):
                ds.sort()
                for f in sorted(fs):
                    full = os.path.join(r, f)
                    zf.write(full, 'AESBUILD/' + os.path.relpath(full, a.out).replace('\\', '/'))
                    n += 1
    os.replace(tmp, z)
    print('native: %s (%d files, %.0f MB)' % (z, n + 2, os.path.getsize(z) / 1e6))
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
    m.add_argument('--sdk', default=r'D:\claudelocal\wt\AES-X\spike\out\sdk')
    m.add_argument('--out', default=out)
    e = sub.add_parser('extras')
    e.add_argument('--out', default=out)
    z = sub.add_parser('zip')
    z.add_argument('--out', default=out)
    z.add_argument('--zip', default='')
    i = sub.add_parser('install')
    i.add_argument('tt')
    i.add_argument('--out', default=out)
    i.add_argument('--hatari', default=os.path.join(ROOT, 'out', 'targets', 'tos-m68k', 'hatari'))
    a = ap.parse_args()
    return {'make': make, 'extras': extras, 'zip': zip_, 'install': install}[a.cmd](a)


if __name__ == '__main__':
    sys.exit(main())
