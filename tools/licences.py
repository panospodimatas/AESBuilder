"""The licences and the sources of AESBuilder's packages (tools/make-packages.py puts the licences into each).
    py -I tools\\licences.py check            each package's parts, with every licence text found (else it fails)
    py -I tools\\licences.py sources [--fetch] [--to F]
        the source archives that go beside the packages, in F\\GROUP: those of this PC copied, the others listed with
        their addresses (--fetch: downloaded); each one's sha256 kept in sources.tsv at first and checked from then on;
        with all there, F\\sources-GROUP.tar and F\\sources.txt
In a package: licences\\NAME\\PARTS.txt (each part, its version, licence, and the archive with its source) and the
texts, licences\\NAME\\PART\\...  A part under the GPL or LGPL names its source archive; the others need none.
SPDX-License-Identifier: GPL-2.0-or-later
"""
import argparse, functools, glob, hashlib, io, os, re, shutil, subprocess, sys, tarfile

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = 'D:/claudelocal/'
DL, GEMX, XSRC = D + 'sysroots/dl/', D + 'gemx/', D + 'sysroots/dl/x11src/'
AESX, ADA, ALL = D + 'wt/AES-X-gxada', D + 'gxada', D + 'dist/AESBuilder-all'
PLACE = 'https://github.com/panospodimatas/AES-X/releases/tag/kits-1'
TEXT = re.compile(r'^(copying|copyright|licen[cs]es?|notice|ofl|gpl|lgpl|ftl)([-._0-9].*)?$', re.I)
SUM = f'{HERE}/tools/sources.tsv'               # group, file, address, sha256 (- until it is fetched)


@functools.cache
def sources():
    """{file: (group, address, sha256)}"""
    rows = [l.rstrip('\n').split('\t') for l in open(SUM, encoding='utf-8') if l.strip() and l[0] != '#']
    return {f: (g, u, s) for g, f, u, s in rows}


def tar(path):
    if path.endswith('.deb'):
        b, i = open(path, 'rb').read(), 8
        while i < len(b):
            n, s = b[i:i + 16].decode().strip().rstrip('/'), int(b[i + 48:i + 58])
            if n.startswith('data.tar'):
                return tarfile.open(fileobj=io.BytesIO(b[i + 60:i + 60 + s]))
            i += 60 + s + (s & 1)
    return tarfile.open(path)


@functools.cache
def inside(path, want=None, depth=2):
    """{name: bytes}: the licence texts in an archive"""
    out = {}
    with tar(path) as t:
        for m in t:
            p = m.name.lstrip('./').split('/')
            if m.isfile() and (re.search(want, m.name) if want else len(p) <= depth and TEXT.match(p[-1])):
                out['/'.join(p[-2:]) if want else p[-1]] = t.extractfile(m).read()
    return out


def folder(top):
    """the licence texts at the top of a source folder, else one folder down"""
    out = {n: open(f'{top}/{n}', 'rb').read() for n in sorted(os.listdir(top)) if TEXT.match(n) and os.path.isfile(f'{top}/{n}')}
    for p in glob.glob(f'{top}/LICENSES/**', recursive=True) + ([] if out else glob.glob(f'{top}/*/*')):
        if os.path.isfile(p) and ('LICENSES' in p or TEXT.match(os.path.basename(p))):
            out[os.path.relpath(p, top).replace('\\', '/')] = open(p, 'rb').read()
    return out


def files(*paths):
    return {os.path.basename(p): open(p, 'rb').read() for p in paths}


@functools.cache
def pins():
    """{GemX's part: (version's file, address)}, tools/pins.txt's last for each"""
    out = {}
    for l in open(D + 'wt/GemX-x28/tools/pins.txt', encoding='utf-8'):
        f = l.split()
        if len(f) >= 3 and f[0].startswith('pkg/'):
            n, b = f[0][4:], os.path.basename(f[1])
            out[n] = (b if b.startswith(n) else f'{n}-{b.lstrip("v")}', f[1])
        elif len(f) >= 3 and f[0] == 'host' and '/e2fsprogs-' in f[1]:
            out['e2fsprogs'] = (os.path.basename(f[1]), f[1])
    return out


def common(*names):
    """whole licence texts, for the parts that only name theirs"""
    ports = sorted(glob.glob(DL + 'amd64/gui/*.pkg'))
    where = {'GPL-2': ('lzo2', 'GPLv2$'), 'GPL-3': ('libiconv', 'GPLv3$'), 'LGPL-2': ('glib', 'LGPL20$'), 'LGPL-2.1': ('fribidi', 'LGPL21$'),
             'MPL-1.1': ('cairo', 'MPL11$')}
    out = {}
    for n in names:
        pkg, want = where[n]
        p = next(p for p in ports if os.path.basename(p).startswith(pkg + '-'))
        out[n + '.txt'] = next(iter(inside(p, '/licenses/.*/' + want).values()))
    return out


GCC = lambda: files(f'{ADA}/src/gcc/COPYING3', f'{ADA}/src/gcc/COPYING.RUNTIME')
GCCL = 'GPL-3.0-or-later WITH GCC-exception-3.1'


def own():
    """AES-X's and AESBuilder's, in every package"""
    rev = lambda d, *of: subprocess.run(['git', '-C', d, 'log', '-1', '--format=%H', '--', *of], capture_output=True, text=True, check=True).stdout.strip()
    # (AESX_COMMIT: the one the bundle was built from, when AES-X's folder is further on)
    return [('AES-X', os.environ.get('AESX_COMMIT') or rev(AESX), 'GPL-2.0-or-later', files(f'{AESX}/LICENSE'), 'https://github.com/panospodimatas/AES-X (that commit)'),
            ('AESBuilder', rev(HERE, 'src', 'targets'), 'GPL-2.0-or-later', files(f'{HERE}/LICENSE'), 'https://github.com/panospodimatas/AESBuilder (that commit)')]


def gemx(part, spdx='its text', src=None):
    f, _ = pins()[part]
    return (part, re.sub(r'(\.orig)?\.(tar\.\w+|tgz|zip)$', '', f), spdx, folder(f'{GEMX}src/pkg/{part}'), src)


FONTS = lambda: [('Noto Sans, Fira Code, GNU Unifont', '', 'OFL-1.1', files(*glob.glob(f'{ALL}/targets/linux-x64/fonts/OFL-*.TXT')), None)]
EDITOR = lambda: [('Scintilla, Lexilla', '', 'HPND', {**{'Scintilla.txt': next(iter(folder(GEMX + 'src/pkg/scintilla').values()))},
                                                      **{'Lexilla.txt': next(iter(folder(GEMX + 'src/pkg/lexilla').values()))}}, None)]
FPC = lambda at='sdk/pascal': [("Free Pascal's units", '3.2.2', 'LGPL-2.1-or-later WITH its linking exception',
                files(D + 'ref/fpc-3.2.2-src/COPYING.LGPL', D + 'ref/fpc-3.2.2-src/COPYING.FPC'), at + " and AES-X's lang folder: they are given as source")]


def debian(cpu, suite):
    """Debian's packages, as downloaded: each with its own copyright file"""
    src = {'libc6': 'glibc', 'libgcc': 'gcc', 'libstdc++': 'gcc', 'libcairo2': 'cairo', 'libfribidi': 'fribidi', 'libcrypt': 'libxcrypt'}
    lic = {'glibc': 'LGPL-2.1-or-later', 'gcc': GCCL, 'cairo': 'LGPL-2.1 OR MPL-1.1', 'fribidi': 'LGPL-2.1-or-later', 'libxcrypt': 'LGPL-2.1-or-later'}
    for p in sorted(glob.glob(f'{DL}{cpu}/*.deb')):
        name, ver, _ = os.path.basename(p)[:-4].split('_')
        s = next((v for k, v in src.items() if name.startswith(k)), None)
        texts = {'copyright.txt': b for b in inside(p, r'/doc/.*/copyright$').values()}
        if s == 'gcc':
            texts = GCC()
        a = f'debian-{suite}-{s}.tar' if s else None
        spdx = lic.get(s, 'GPL-2.0-only WITH Linux-syscall-note (headers)' if name.startswith('linux-') else 'its text')
        yield name, ver, spdx, texts, a
    yield 'whole texts', '', '', common('GPL-2', 'GPL-3', 'LGPL-2', 'LGPL-2.1', 'MPL-1.1'), None


def buildroot():
    import csv
    top = D + 'dist/sources/linux-riscv32/'
    keep = re.compile(r'^(gcc-final|glibc|linux-headers|libopenssl|libzlib|libxcrypt|cairo|fontconfig|expat|freetype|libpng|pixman|libxcb|xcb-proto|xorgproto|libdrm|libpthread-stubs|libfribidi|libpciaccess|xlib_.*)$')
    for r in csv.DictReader(open(top + 'manifest.csv', encoding='utf-8')):
        if keep.match(r['PACKAGE']):
            d = f'{top}licenses/{r["PACKAGE"]}-{r["VERSION"]}'
            t = {os.path.relpath(p, d).replace('\\', '/'): open(p, 'rb').read() for p in glob.glob(d + '/**', recursive=True) if os.path.isfile(p)}
            yield r['PACKAGE'], r['VERSION'], r['LICENSE'], t, 'buildroot-riscv32.tar'


def upstream(name, ver):
    """the source archive of a port's or pkgsrc's LGPL or GPL library: its version without their own numbers"""
    f = {'cairo': 'cairo-%s.tar.xz', 'fribidi': 'fribidi-%s.tar.xz', 'glib': 'glib-%s.tar.xz', 'gettext-runtime': 'gettext-%s.tar.xz',
         'libiconv': 'libiconv-%s.tar.gz', 'lzo2': 'lzo-%s.tar.gz', 'lzo': 'lzo-%s.tar.gz'}.get(name)
    return f and f % re.match(r'[\d.]+', ver).group()


def freebsd(cpu, base=None):
    t = inside(f'{DL}{cpu}/FreeBSD-runtime-14.5p5.pkg', r'^/?COPYRIGHT$')
    yield 'FreeBSD', '14.5', 'BSD-2-Clause and others in the text', {'COPYRIGHT.txt': next(iter(t.values()))}, None
    yield 'dialog (FreeBSD\'s libdialog)', '1.3-20210117', 'LGPL-2.1-only', common('LGPL-2.1'), 'dialog-1.3-20210117.tgz'
    for p in sorted(glob.glob(f'{DL}{cpu}/gui/*.pkg')):
        name, ver = re.match(r'(.+?)-(\d[^~]*?)(?:~.*)?\.pkg$', os.path.basename(p)).groups()
        yield name, ver, 'its text', {k.split('/')[-1]: v for k, v in inside(p, '/licenses/(?!.*catalog)').items()}, upstream(name, ver)


def x11(names):
    for p in sorted(glob.glob(XSRC + '*.tar.gz')):
        n, v = os.path.basename(p).split('.orig')[0].split('_')
        if n in names:
            yield n, v, 'MIT and others in the text', inside(p), None


def crossed(*parts):
    for n in parts:
        yield gemx(n, {'cairo': 'LGPL-2.1 OR MPL-1.1', 'fribidi': 'LGPL-2.1-or-later'}.get(n, 'its text'), pins()[n][0] if n in ('cairo', 'fribidi') else None)


def netbsd(cpu):
    yield ('NetBSD', '11.1', 'BSD-2-Clause and others in the text', files(f'{HERE}/tools/licences/NetBSD.txt'), None)
    yield ("NetBSD's GCC and binutils libraries", '11.1', GCCL + '; GPL-3.0-or-later', GCC(), 'netbsd-11.1-gnusrc.tgz')
    yield ("NetBSD's device mapper library", '11.1', 'LGPL-2.1-only', common('LGPL-2.1', 'GPL-2'), 'netbsd-11.1-gnusrc.tgz')
    yield from x11(('libx11', 'libxau', 'libxcb', 'libxdmcp', 'libxext', 'libxrender', 'xorgproto'))
    if not cpu:
        yield from crossed('libpng', 'fribidi', 'cairo', 'freetype', 'fontconfig', 'pixman', 'expat')
        return
    for n, own, spdx in (('cairo', 'cairo', 'LGPL-2.1 OR MPL-1.1'), ('fribidi', 'fribidi', 'LGPL-2.1-or-later'),
                         ('glib', 'glib2', 'LGPL-2.1-or-later'), ('lzo', 'lzo', 'GPL-2.0-or-later')):
        v = os.path.basename(glob.glob(f'{DL}netbsd/{cpu}/{own}-[0-9]*.tgz')[0])[len(own) + 1:-4]
        yield n, v, spdx, common('GPL-2') if n == 'lzo' else folder(f'{GEMX}src/pkg/{n}'), upstream(n, v)
    yield from crossed('brotli', 'fontconfig', 'freetype', 'libffi', 'pcre2', 'libpng', 'pixman', 'expat')


def atari():
    T = D + 'dist/sources/tos-toolchain/'
    for n, v, l, texts, a in (
        ('GNU binutils (m68k-atari-mintelf)', '2.42', 'GPL-3.0-or-later', GCC(), 'binutils.tar.gz'), ('GCC (m68k-atari-mintelf)', '13.5.0', GCCL, GCC(), 'gcc.tar.gz'),
        ('GMP', '6.2.1', 'LGPL-3.0-or-later OR GPL-2.0-or-later', inside(T + 'gmp-6.2.1.tar.bz2'), 'gmp-6.2.1.tar.bz2'),
        ('MPFR', '4.1.0', 'LGPL-3.0-or-later', inside(T + 'mpfr-4.1.0.tar.bz2'), 'mpfr-4.1.0.tar.bz2'), ('MPC', '1.2.1', 'LGPL-3.0-or-later', inside(T + 'mpc-1.2.1.tar.gz'), 'mpc-1.2.1.tar.gz'),
        ('isl', '0.24', 'MIT', inside(T + 'isl-0.24.tar.bz2'), 'isl-0.24.tar.bz2'),
        ('MiNTLib', 'ce66c743', 'LGPL-2.0-or-later and others in LICENSES', inside(T + 'mintlib.tar.gz'), 'mintlib.tar.gz'),
        ('fdlibm', '61c059fe', "Sun's, in each file", {'NOTICE.txt': b'Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.\n\nDeveloped at SunPro, a Sun Microsystems, Inc. business.\nPermission to use, copy, modify, and distribute this\nsoftware is freely granted, provided that this notice\nis preserved.\n'}, 'fdlibm.tar.gz'),
        ('gemlib', '68f94dab', 'public domain', {'NOTICE.txt': b'gemlib 0.44.0: "Copyright: Public Domain" (its gemlib.spec.in).\n'}, 'gemlib.tar.gz'),
        ("GCC on the Atari", '13.5.0', GCCL, GCC(), 'gcc.tar.gz'), ('GNU binutils on the Atari', '2.42', 'GPL-3.0-or-later', GCC(), 'binutils.tar.gz'),
        ("FreeMiNT, XaAES, TosWin2 and FreeMiNT's tools", '1.19 154de4db', 'GPL-2.0-or-later and others in its COPYING files', common('GPL-2', 'LGPL-2.1'), 'freemint-154de4db.tar.gz + libio-7a832b08.tar.gz'),
        ('TeraDesk', '8035b6e1', 'GPL-2.0-or-later', common('GPL-2'), 'teradesk-8035b6e1.tar.gz'), ('qed', 'f12055f7', 'GPL-2.0-or-later', common('GPL-2'), 'qed-f12055f7.tar.gz'),
        ('COPS', 'b9f1a47b', 'GPL-2.0-or-later', common('GPL-2'), 'cops-b9f1a47b.tar.gz'), ('GNU bash', '4.4.12', 'GPL-3.0-or-later', common('GPL-3'), 'bash-4.4.12.tar.gz'),
        ('GNU coreutils', '8.21, dd 9.12', 'GPL-3.0-or-later', common('GPL-3'), 'coreutils-8.21.tar.xz'), ('GNU coreutils for MiNT (dd)', '9.12', 'GPL-3.0-or-later', common('GPL-3'), 'coreutils-mint-9.12.tar.gz + gnulib-ba58165d.tar.gz'),
        ('e2fsprogs for MiNT', '1.47.4', 'GPL-2.0-only and LGPL-2.0-only', folder(GEMX + 'src/pkg/e2fsprogs'), 'e2fsprogs-56a474b9.tar.gz + libio-7a832b08.tar.gz'), ('dosfstools for MiNT', '4.2', 'GPL-3.0-or-later', common('GPL-3'), 'dosfstools-c002ba99.tar.gz + libio-6e754b99.tar.gz'),
        ('Hatari', '2.6.0', 'GPL-2.0-or-later', files(f'{ALL}/targets/tos-m68k/tos/hatari-2.6.0_windows64/gpl.txt'), 'hatari-v2.6.0.tar.bz2'),
        ('EmuTOS', '1.4', 'GPL-2.0-or-later', inside(GEMX + 'dl/pkg/emutos-src/emutos-src-1.4.tar.gz', r'doc/license\.txt$'), 'emutos-src-1.4.tar.gz'),
        ('GNU readline', '8.2', 'GPL-3.0-or-later', common('GPL-3'), 'readline-8.2.tar.gz'), ('GNU termcap', '1.3.1', 'GPL-2.0-or-later', common('GPL-2'), 'termcap-1.3.1.tar.gz'),
        ('SDL', '2', 'Zlib', files(f'{ALL}/targets/tos-m68k/tos/hatari-2.6.0_windows64/README-SDL.txt', *glob.glob(GEMX + 'src/pkg/sdl2-compat/LICENSE.txt')), None),
        ('PortMidi', '', 'MIT', files(f'{HERE}/tools/licences/PortMidi.txt'), None), ('libpng', '1.6', 'libpng-2.0', folder(GEMX + 'src/pkg/libpng'), None), ('zlib', '1', 'Zlib', folder(GEMX + 'src/pkg/zlib-ng'), None),
            ('winpthreads', '', 'MIT AND BSD-3-Clause', files(*glob.glob(f'{ALL}/llvm/x86_64-w64-mingw32/share/mingw32/COPYING.winpthreads*')), None)):
        yield n, v, l, texts, a


# what of those is in AESBuilder's zip for the Atari (tos\native.py zip): the compiler that runs there, its libraries
# (GMP to isl and zlib are linked into GCC's cc1) and AESXCL's with its editor
ON_ATARI = ('GCC on the Atari', 'GNU binutils on the Atari', 'GMP', 'MPFR', 'MPC', 'isl', 'zlib', 'MiNTLib', 'fdlibm', 'gemlib')


def gemx_kit():
    spdx = {'cairo': 'LGPL-2.1 OR MPL-1.1', 'fribidi': 'LGPL-2.1-or-later', 'e2fsprogs': 'GPL-2.0-only and LGPL-2.0-only', 'util-linux': 'LGPL-2.1-or-later (libblkid)'}
    yield 'GemX', subprocess.run(['git', '-C', D + 'wt/GemX-x28', 'rev-parse', 'HEAD'], capture_output=True, text=True).stdout.strip(), 'GPL-2.0-or-later', files(D + 'wt/GemX-x28/LICENSE'), 'https://github.com/panospodimatas/GemX (that commit)'
    yield 'musl', '1.2', 'MIT', inside(sorted(glob.glob(GEMX + 'dl/musl/*.tar.gz'))[-1]), None
    yield 'LLVM run times', '23.1.4', 'Apache-2.0 WITH LLVM-exception', files(f'{ADA}/src/llvm/LICENSE.TXT'), None
    for n in sorted(pins()):                    # (headers of GemX's other libraries too: every part's text)
        if os.path.isdir(f'{GEMX}src/pkg/{n}') and folder(f'{GEMX}src/pkg/{n}'):
            yield gemx(n, spdx.get(n, 'its text'), pins()[n][0] if n in spdx else None)


def ada():
    return [("gxAda's compiler: GCC's Ada front end and library", 'GCC 17 20261220', GCCL, GCC(), 'gcc-17-20261220.tar.xz'),
            ('GNAT-LLVM', "b471f14, with gxAda's changes", 'GPL-3.0-or-later', GCC(), 'gnat-llvm-gxada.tar.gz'),
            ('LLVM, Clang, LLD', '21.1.8', 'Apache-2.0 WITH LLVM-exception', files(f'{ADA}/src/llvm/LICENSE.TXT'), 'llvm-project-21.1.8.src.tar.xz'),
            ("GCC's libraries for Windows", '16.1.0', GCCL, GCC(), 'gcc-16.1.0.tar.xz'),
            ('Ada Language Server', '2027.0.202610121', 'GPL-3.0-or-later', common('GPL-3'), 'als-ada_language_server-2f2cf165.tar.gz')]


def mingw(*cpus):
    for c in cpus:
        yield 'mingw-w64 ' + c, '', 'ZPL-2.1 and others in the texts', files(*glob.glob(f'{ALL}/llvm/{c}-w64-mingw32/share/mingw32/COPYING*')), None


ADARTS = lambda: [("gxAda's run-time library", 'GCC 17 20261220', GCCL, GCC(), 'gcc-17-20261220.tar.xz')]
LLVMTEXT = lambda v: [('LLVM, Clang, LLD, LLDB', v, 'Apache-2.0 WITH LLVM-exception', files(f'{ALL}/llvm/LICENSE.TXT'), None)]


def parts(name):
    r = []
    if name not in ('llvm-all', 'python'):
        r += own() + FPC(*['usr/share/gx/pascal'] * (name == 'AESBuilder-Atari'))
    if name == 'windows-x64':
        r += [*FONTS(), *EDITOR(), *LLVMTEXT('llvm-mingw 20261020'), *mingw('x86_64'), *ada()]
    elif name in ('windows-x86', 'windows-arm64'):
        r += [*mingw({'windows-x86': 'i686', 'windows-arm64': 'aarch64'}[name]), *LLVMTEXT('llvm-mingw 20261020')]
    elif name == 'llvm-all':
        r += LLVMTEXT('23.1.4')
    elif name == 'python':
        r += [('Python', '3.13', 'PSF-2.0', files(f'{ALL}/python/LICENSE.txt'), None)]
    elif name == 'web':
        r += [*FONTS(), ('Emscripten, LLVM, Node.js, Python', '', "each one's, in targets/web/emsdk", files(f'{ALL}/targets/web/emsdk/LICENSE'), None), *crossed('cairo', 'fribidi', 'freetype', 'pixman', 'libpng', 'zlib-ng')]
    elif name == 'tos-m68k':
        r += atari()
    elif name == 'AESBuilder-Atari':
        t = {p[0]: p for p in atari()}
        r += [*EDITOR(), *(t[n] for n in ON_ATARI)]
    elif name.startswith('gemx-'):
        r += gemx_kit()
    elif name == 'linux-riscv32':
        r += [*FONTS(), *buildroot()]
    elif name.startswith('linux-'):
        r += [*FONTS(), *debian({'x64': 'amd64', 'x32': 'i386', 'arm64': 'arm64', 'arm32': 'armhf', 'riscv64': 'riscv64'}[name[6:]], '13' if 'riscv' in name else '12')]
    elif name == 'freebsd-riscv64':
        r += [*FONTS(), *(p for p in freebsd('riscv64-fbsd14')), *x11(('libx11', 'libxau', 'libxcb', 'libxdmcp', 'libxext', 'libxrender', 'xorgproto')), *crossed('expat', 'libpng', 'freetype', 'fontconfig', 'pixman', 'fribidi', 'cairo')]
    elif name.startswith('freebsd-'):
        r += [*FONTS(), *freebsd({'x64': 'amd64', 'x32': 'i386', 'arm64': 'aarch64', 'arm32': 'armv7'}[name[8:]])]
    elif name.startswith('netbsd-'):
        r += [*FONTS(), *netbsd({'x64': 'x86_64', 'x32': 'i386', 'arm64': 'aarch64', 'arm32': 'earmv7hf', 'riscv64': 'riscv64', 'riscv32': None}[name[7:]])]
    if os.path.exists(f'{ADA}/sdk/rts/{name}') and name != 'windows-x64':
        r += ADARTS()
    return r


def texts(name):
    """{its name in the zip: bytes}"""
    out, lines, groups = {}, [], set()
    for part, ver, spdx, t, src in parts(name):
        if not t:
            raise SystemExit(f'{name}: no licence text for {part}')
        where = f'licences/{name}/' + re.sub(r'[^\w.+-]+', '-', part).strip('-')
        for k, v in t.items():
            out[f'{where}/{k}'] = v
        if src and src.startswith(('http', 'sdk/', 'usr/')):
            s = src
        elif src:
            w = [(sources()[x][0], x) for x in src.split(' + ')]       # (a name that sources.tsv has not: an error here)
            s, _ = '; '.join(f'sources-{g}.tar: {x}' for g, x in w), groups.update(g for g, _ in w)
        else:
            s = '-'
        lines.append(f'{part} {ver}'.strip() + f'\n    licence: {spdx or "-"}\n    texts:   {where[len("licences/" + name) + 1:]}\n    source:  {s}\n')
    head = f'The parts of this package ({name}), their licences and where their sources are.\n\n'
    if groups:
        head += 'The source archives named below are given beside this package, at\n' + PLACE + '\n: ' + ', '.join(f'sources-{g}.tar' for g in sorted(groups)) + '\n\n'
    out[f'licences/{name}/PARTS.txt'] = (head + '\n'.join(lines)).replace('\n', '\r\n').encode()
    return out


def debian_source(dsc, to):
    """a Debian source package (its .dsc and the files that names, each checked) as one tar"""
    base, name = dsc.rsplit('/', 1)
    text = get(dsc)
    with tarfile.open(to, 'w') as t:
        for n, b in [(name, text)] + [(n, h) for h, n in re.findall(r'^ ([0-9a-f]{64}) \d+ (\S+)$', text.decode('utf-8', 'replace'), re.M)]:
            if isinstance(b, str):
                h, b = b, get(f'{base}/{n}')
                if hashlib.sha256(b).hexdigest() != h:
                    raise SystemExit(f'{n}: not the sha256 its .dsc gives')
            i = tarfile.TarInfo(n)
            i.size = len(b)
            t.addfile(i, io.BytesIO(b))


def get(url):
    import urllib.request
    with urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': 'curl/8'}), timeout=120) as r:
        return r.read()


def fetch(job):
    p, u = job
    try:
        os.makedirs(os.path.dirname(p), exist_ok=True)
        if u.endswith('.dsc'):
            debian_source(u, p + '.part')
        else:
            open(p + '.part', 'wb').write(get(u))
        os.replace(p + '.part', p)
        return f'{os.path.getsize(p) / 1e6:8.1f} MB  {os.path.basename(p)}'
    except Exception as e:
        return f'NOT FETCHED  {os.path.basename(p)}: {e}'


def local(f):
    """a source archive's file on this PC, if it is here"""
    for p in (f'{D}dist/sources/tos-toolchain/{f}', f'{ADA}/dl/{f}', f'{GEMX}dl/host/{f}', *glob.glob(f'{GEMX}dl/pkg/*/{f}'), f'{GEMX}dl/pkg/{f.split("-")[0]}/v{f.split("-", 1)[-1]}'):
        if os.path.exists(p):
            return p


if __name__ == '__main__':
    a = argparse.ArgumentParser()
    a.add_argument('what', choices=('check', 'sources'))
    a.add_argument('names', nargs='*')
    a.add_argument('--to', default=D + 'dist/sources')
    a.add_argument('--fetch', action='store_true')
    o = a.parse_args()
    if o.what == 'check':
        for n in o.names or [f[:-4] for f in sorted(os.listdir(HERE + '/targets')) if f.endswith('.ini')] + ['windows-x64', 'llvm-all', 'python', 'AESBuilder-Atari']:
            t = texts(n)
            print(f'{n}: {t[f"licences/{n}/PARTS.txt"].count(b"licence:")} parts, {len(t) - 1} texts, {sum(map(len, t.values())) / 1e6:.1f} MB', flush=True)
        sys.exit()
    left = []
    for f, (g, u, s) in sources().items():
        p = f'{o.to}/{g}/{f}'
        if not os.path.exists(p) and local(f):
            os.makedirs(os.path.dirname(p), exist_ok=True)
            shutil.copyfile(local(f), p)
        if not os.path.exists(p):
            left.append((p, u))
    if o.fetch and left:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(6) as ex:
            for r in ex.map(fetch, [x for x in left if x[1].startswith('https:')]):
                print(r, flush=True)
        left = [x for x in left if not os.path.exists(x[0])]
    rows, text = [], open(SUM, encoding='utf-8').read().splitlines()
    for l in text:
        c = l.split('\t')
        if len(c) == 4 and os.path.exists(p := f'{o.to}/{c[0]}/{c[1]}'):
            with open(p, 'rb') as f:
                h = hashlib.file_digest(f, 'sha256').hexdigest()
            if c[3] not in ('-', h):
                sys.exit(f'{p}: not the file sources.tsv names')
            c[3] = h
        rows.append('\t'.join(c))
    open(SUM, 'w', encoding='utf-8', newline='\n').write('\n'.join(rows) + '\n')
    print(f'{len(sources()) - len(left)} of {len(sources())} source archives are here')
    for p, u in left:
        print(f'  not here: {os.path.basename(p)}\t{u}')
    if left:
        sys.exit(1)
    sources.cache_clear()
    with open(f'{o.to}/sources.txt', 'w', encoding='utf-8', newline='\r\n') as f:
        f.write("The sources of the GPL and LGPL parts of AESBuilder's packages. Which part each is for: licences\\NAME\\PARTS.txt\n")
        for g in sorted({g for g, _, _ in sources().values()}):
            with tarfile.open(f'{o.to}/sources-{g}.tar', 'w') as t:
                f.write(f'\nsources-{g}.tar\n')
                for n, (h, u, s) in sources().items():
                    if h == g:
                        t.add(f'{o.to}/{g}/{n}', n)
                        f.write(f'  {n}\n    from   {u}\n    sha256 {s}\n')
            print(f'{os.path.getsize(f"{o.to}/sources-{g}.tar") / 1e6:8.1f} MB  sources-{g}.tar')
