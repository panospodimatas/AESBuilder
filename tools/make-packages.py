"""AESBuilder's packages: AESBuilder with its own system's compilers, and one zip per other system, for AESBuilder's
Tools > Options > Compilers to download (src/packages.c) from AES-X's GitHub releases.
    py tools\\make-packages.py [--from FOLDER] [--ada FOLDER] [--exe FILE] [--to FOLDER] [--only NAME ...] [--version V]
--from: a full bundle (tools\\make-dist.ps1 -Targets all); --ada: gxAda's folder.  Nothing in them is changed.
What no build needs is left out (LEFT); each package has its parts' licences (tools\\licences.py).
Makes, in --to:
    AESBuilder-windows-x64-V.zip    AESBuilder and Windows x64's compilers: C, C++, Basic, Pascal, Ada -- and the web's, with
                                    the packages web's and python's files in it: nothing to download for this PC itself
    NAME-V.zip                      a system's files for the same languages, unpacked over AESBuilder's folder
    llvm-all-V.zip, python-V.zip    what several systems share (packages.txt's "needs")
    packages.txt                    the list AESBuilder reads: title, file, size, unpacked, sha256, needs
A package whose files are as they were is not made again.
SPDX-License-Identifier: GPL-2.0-or-later
"""
import argparse, fnmatch, hashlib, json, os, re, subprocess, sys, tempfile, time, zipfile
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import licences  # noqa: E402

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# GNU make, gendef and GemX's build tools (AESBuilder never runs them); Python's own packages; Hatari's reader of IPF
# floppy images (its terms are not free: tools\capsimg.c in its place); GemX's programs' plug-ins, that no program links;
# pages built with the web kit where it was tried; what Emscripten kept of earlier links (it makes it again; it names the
# maker's own folders); Emscripten's tests, its Python's own packages, npm and the Closure compiler, which AES-X's web\build.py
# does not ask for
LEFT = ['llvm/bin/mingw32-make.exe', 'llvm/bin/gendef.exe', 'llvm/bin/gemx-host*', 'llvm/share/make/*', 'llvm/share/gendef/*',
        'llvm/share/widl/*', 'python/Lib/site-packages/*', 'python/Scripts/*', '*/hatari-*/capsimg.dll',
        'targets/web/top/out/obj/page_*'] + [f'targets/web/emsdk/{x}/*' for x in (
        'python/*/Lib/site-packages', 'python/*/Lib/ensurepip', 'python/*/Scripts', 'test', 'bazel', 'docker', 'upstream/emscripten/test', 'upstream/emscripten/docs', 'upstream/emscripten/cache/js_output',
        'upstream/emscripten/node_modules/google-closure-compiler*', 'node/*/node_modules/npm')] + [
        f'targets/gemx-*/sysroot/usr/lib/{d}/*' for d in ('claws-mail', 'geany', 'gnumeric', 'goffice', 'enchant-2', 'gtk-3.0',
        'gstreamer-1.0', 'gio', 'gbm', 'dri', 'gdk-pixbuf-2.0', 'engines-3', 'ossl-modules', 'slang', 'wpe-webkit-2.0', 'libxo', 'bash')]
# Emscripten's programs that its emcc runs; the rest are clang and lld again by other names, and tools for people
WEBBIN = {'clang', 'clang++', 'wasm-ld', 'llvm-ar', 'llvm-dwarfdump', 'llvm-nm', 'llvm-objcopy', 'llvm-ranlib', 'llvm-strip', 'wasm-as', 'wasm-dis',
          'wasm-emscripten-finalize', 'wasm-metadce', 'wasm-opt', 'wasm-split', 'wasm2js'}
README = """AESBuilder: an IDE in the manner of C++Builder for AESXCL programs (the VCL's components on the AES, in each
system's own look) -- C, C++ (C++Builder's units), Basic (VB6's code), Pascal (Delphi's units) and Ada on the
same .xfm forms.

Unpack the zip into a folder of your own and start AESBuilder.exe.  Nothing to install and nothing to download:
the compilers for Windows x64 (C, C++, Basic, Pascal, Ada) and for the web (C, C++, Basic, Pascal) are in it.
Choose the system to build for in the tool bar's platform list.

Other systems (GemX, Linux, FreeBSD, NetBSD, Windows x86 and arm64, Atari TOS): Tools > Options > Compilers
downloads and installs their compilers into this folder, from AES-X's page on GitHub.

From a command line: sdk\\bin\\aesxcl-cc.cmd, aesxcl-c++.cmd, gxbasic.cmd, gxpascal.cmd, gxada.cmd.
To run a program on another machine: a file targets\\NAME.remote (host = ..., user = ..., key = ..., dir = ...; it
uses Windows's OpenSSH).

Licences: AESBuilder and AESXCL are GPL-2.0-or-later.  Each part's name, version, licence and where its source is:
licences\\windows-x64\\PARTS.txt, licences\\web\\PARTS.txt and licences\\python\\PARTS.txt.
"""
INSIDE = ('web', 'python')     # (packages that are in AESBuilder's own zip too)
ARCH = {'windows-x86': ('i686', 'i386'), 'windows-arm64': ('aarch64', 'aarch64')}


def walk(top, under=''):
    """each file below top: its name in the package, its path"""
    for d, _, files in os.walk(top):
        r = os.path.relpath(d, top).replace('\\', '/')
        for f in sorted(files):
            yield '/'.join(x for x in (under, '' if r == '.' else r, f) if x), os.path.join(d, f)


def ada_cfg(text):
    """gxAda's settings with the bundle's own folders: a system's files are targets\\NAME\\sysroot, Windows x86's
    and arm64's are llvm-mingw's"""
    text = re.sub(r'D:/claudelocal/sysroots/([\w-]+)', r'${home}/../../targets/\1/sysroot', text)
    for cpu, name in (('x86_64', 'x64'), ('aarch64', 'arm64'), ('arm', 'arm32'), ('i386', 'x32'), ('riscv32', 'riscv32'), ('riscv64', 'riscv64')):
        text = re.sub(rf'D:/claudelocal/gemx/sysroot/{cpu}(?![\w])', f'${{home}}/../../targets/gemx-{name}/sysroot', text)
    text = text.replace('${home}/mingw-llvm/', '${home}/../../llvm/')
    left = [l for l in text.splitlines() if 'claudelocal' in l and not l.startswith('#')]
    if left:
        raise SystemExit(f'a folder of this PC is left in gxAda\'s settings: {left}')
    return text


def left_out(k, pattern=re.compile('|'.join(fnmatch.translate(x) for x in LEFT))):
    at, name = k.rpartition('/')[::2]
    return pattern.match(k) or at == 'targets/web/emsdk/upstream/bin' and name.removesuffix('.exe') not in WEBBIN


def capsimg(src):
    """tools/capsimg.c as a DLL: Hatari does not start without one"""
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([f'{src}/llvm/bin/clang.exe', '--target=x86_64-w64-mingw32', '-shared', '-Os', '-s', '-Wall', '-Wl,--no-insert-timestamp',
                        f'{HERE}/tools/capsimg.c', '-o', f'{d}/capsimg.dll'], check=True)
        with open(f'{d}/capsimg.dll', 'rb') as f:
            return f.read()


def packages(src, ada, exe):
    """{name: (title, needs, {name in the zip: a path, or bytes})}"""
    p = {}
    inis = {f[:-4]: open(f'{HERE}/targets/{f}', encoding='utf-8').read() for f in os.listdir(f'{HERE}/targets') if f.endswith('.ini')}
    # AESBuilder and Windows x64
    n = {}
    llvm = dict(walk(f'{src}/llvm', 'llvm'))
    theirs = {}
    for name, (cpu, rt) in ARCH.items():
        for k in llvm:
            b = k.rsplit('/', 1)[-1]
            if k.startswith(f'llvm/{cpu}-') or b.startswith(f'{cpu}-') or (k.startswith('llvm/lib/clang/') and f'-{rt}.' in b):
                theirs[k] = name
    n.update((k, v) for k, v in llvm.items() if k not in theirs)
    n['AESBuilder.exe'] = exe
    n['README.txt'] = README.replace('\n', '\r\n').encode('ascii')
    n.update(walk(f'{src}/fonts', 'fonts'))
    n.update((k, v) for k, v in walk(f'{src}/sdk', 'sdk') if not k.startswith('sdk/ada/'))
    n.update((k, v) for k, v in walk(f'{HERE}/targets', 'targets') if not k.endswith('.remote'))
    for sub in ('bin', 'libexec', 'lldb', 'lsp', 'mingw', 'aesxcl/ada', 'rts/windows-x64', 'aesxcl/windows-x64'):
        n.update((k, v) for k, v in walk(f'{ada}/{sub}', f'sdk/ada/{sub}') if not k.endswith(('.old', '.new')))
    n['sdk/ada/targets/windows-x64.cfg'] = f'{ada}/targets/windows-x64.cfg'
    # gxAda's command, for this folder's own
    n['sdk/bin/gxada.cmd'] = b'@"%~dp0..\\ada\\bin\\gxada.exe" %*\r\n'
    p['windows-x64'] = ('AESBuilder for Windows x64', [], n)
    # the other systems
    for name, ini in sorted(inis.items()):
        if not re.search(r'^needs\s*=', ini, re.M):
            continue                            # (planned only)
        f = dict(walk(f'{src}/targets/{name}', f'targets/{name}'))
        if name in ARCH:
            f.update((k, llvm[k]) for k, v in theirs.items() if v == name)
        if not f:
            print(f'no files for {name} in {src}')
            continue
        if os.path.exists(f'{ada}/rts/{name}'):
            f.update(walk(f'{ada}/rts/{name}', f'sdk/ada/rts/{name}'))
            f.update(walk(f'{ada}/aesxcl/{name}', f'sdk/ada/aesxcl/{name}'))
            f[f'sdk/ada/targets/{name}.cfg'] = ada_cfg(open(f'{ada}/targets/{name}.cfg', encoding='utf-8').read()).encode()
        needs = (['llvm-all'] if '${llvmall}' in ini else []) + (['python'] if name in ('web', 'tos-m68k') else [])
        if name == 'tos-m68k':
            f.update(walk(f'{src}/Atari', 'Atari'))
            f['AESBuilder on the Atari.cmd'] = f'{src}/AESBuilder on the Atari.cmd'
            # (its machine's disk is made by a first Run, on the user's PC)
            f = {k: v for k, v in f.items() if not fnmatch.fnmatch(k, 'targets/tos-m68k/tt/*')}
        p[name] = (re.search(r'^title\s*=\s*(.+?)\s*$', ini, re.M).group(1), needs, f)
    p['llvm-all'] = ('LLVM for RISC-V', [], dict(walk(f'{src}/llvm-all', 'llvm-all')))
    p['python'] = ('Python', [], dict(walk(f'{src}/python', 'python')))
    for name in p:
        title, needs, f = p[name]
        p[name] = title, needs, {k: v for k, v in f.items() if not left_out(k)} | licences.texts(name)
        if name == 'tos-m68k':
            p[name][2][next(k for k in f if k.endswith('/capsimg.dll'))] = capsimg(src)
    for name in INSIDE:
        # (Emscripten runs on the package python there, by targets\web.ini; an AESBuilder of before that needs the web's own)
        p['windows-x64'][2].update((k, v) for k, v in p[name][2].items() if not k.startswith('targets/web/emsdk/python/'))
    return p


def make(job):
    name, title, needs, files, to, version = job
    start = ('AESBuilder-' if name == 'windows-x64' else '') + name
    h, total = hashlib.sha256(), 0
    for k in sorted(files):
        v = files[k]
        if isinstance(v, bytes):
            h.update(f'{k}\0'.encode() + v); total += len(v)
        else:
            s = os.stat(v); h.update(f'{k}\0{s.st_size}\0{s.st_mtime_ns}\n'.encode()); total += s.st_size
    note = f'{to}/{name}.json'
    if os.path.exists(note):
        old = json.load(open(note, encoding='utf-8'))
        if old['sign'] == h.hexdigest() and os.path.exists(f'{to}/{old["file"]}'):
            return dict(old, needs=needs, title=title), 0
    t0, out = time.time(), f'{to}/{start}-{version}.zip'
    with zipfile.ZipFile(out + '.new', 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for k in sorted(files):
            v = files[k]
            z.writestr(k, v) if isinstance(v, bytes) else z.write(v, k)
    d = hashlib.sha256()
    with open(out + '.new', 'rb') as f:
        while b := f.read(1 << 22):
            d.update(b)
    os.replace(out + '.new', out)
    r = dict(name=name, title=title, file=os.path.basename(out), version=version, size=os.path.getsize(out), unpacked=total,
             files=len(files), sha256=d.hexdigest(), needs=needs, sign=h.hexdigest())
    json.dump(r, open(note, 'w', encoding='utf-8'))
    return r, time.time() - t0


if __name__ == '__main__':
    a = argparse.ArgumentParser()
    a.add_argument('--from', dest='src', default='D:/claudelocal/dist/AESBuilder-all')
    a.add_argument('--ada', default='D:/claudelocal/gxada/sdk')
    a.add_argument('--exe', default=f'{HERE}/out/aesbuilder.exe')
    a.add_argument('--to', default='D:/claudelocal/dist/packages')
    a.add_argument('--version', default=time.strftime('%Y.%m.%d'))
    a.add_argument('--only', nargs='*')
    a.add_argument('--jobs', type=int, default=6)
    o = a.parse_args()
    os.makedirs(o.to, exist_ok=True)
    p = packages(o.src.replace('\\', '/'), o.ada.replace('\\', '/'), o.exe)
    names = [n for n in p if not o.only or n in o.only]
    first = [n for n in INSIDE if n in names]
    # (as if AESBuilder had installed them: its window sees when a newer one is there.  One that --only leaves out is the
    # one made before: its PARTS.txt names a commit, which alone would make it a newer one)
    pkg = lambda r: p['windows-x64'][2].update({f'targets/{r["name"]}.pkg': f'{r["version"]}\n'.encode()})
    if 'windows-x64' in names:
        for n in set(INSIDE) - set(first):
            pkg(json.load(open(f'{o.to}/{n}.json', encoding='utf-8')))
    with ProcessPoolExecutor(o.jobs) as ex:
        def work(names):
            for r, s in ex.map(make, [(n, *p[n], o.to, o.version) for n in sorted(names, key=lambda n: -len(p[n][2]))]):
                print(f'{r["size"] / 1e6:8.1f} MB zipped {r["unpacked"] / 1e6:8.1f} unpacked {r["files"]:6} files {s:5.0f} s  {r["file"]}', flush=True)
                if r['name'] in INSIDE:
                    pkg(r)
        work(first)
        work([n for n in names if n not in first])
    made = [json.load(open(f'{o.to}/{n}.json', encoding='utf-8')) for n in p if os.path.exists(f'{o.to}/{n}.json')]
    with open(f'{o.to}/packages.txt', 'w', encoding='utf-8', newline='\n') as f:
        f.write('; AESBuilder\'s packages (tools/make-packages.py)\nformat = 1\n')
        for r in made:
            f.write(f'\n[{r["name"]}]\n')
            for k in ('title', 'version', 'file', 'size', 'unpacked', 'sha256'):
                f.write(f'{k} = {r[k]}\n')
            if r['needs']:
                f.write(f'needs = {" ".join(r["needs"])}\n')
