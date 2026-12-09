# Unpacks downloaded Debian .deb and FreeBSD .pkg files into one sysroot folder, for B9c (doc/b9c-downloads.md).
#   py -I tools\unpack-sysroot.py [--objcopy <llvm-objcopy.exe>] <sysroot folder> <package files...>
# --objcopy: the debug sections of every .o and .a under usr\lib are removed (FreeBSD's are zlib-compressed,
# which llvm-mingw's lld cannot read: "is compressed with ELFCOMPRESS_ZLIB, but lld is not built with zlib").
# The files are untrusted data: tarfile's "data" filter keeps every path inside the folder.  Symbolic links
# (Windows makes them only with a privilege) become copies of what they point to, an absolute target taken
# inside the sysroot; links to links are followed; a link whose target is not there is reported and skipped.
import os, sys, io, shutil, tarfile, posixpath

def ar_members(data):
    if data[:8] != b'!<arch>\n':
        raise ValueError('not an ar archive')
    i = 8
    while i + 60 <= len(data):
        name = data[i:i + 16].decode('ascii').strip().rstrip('/')
        size = int(data[i + 48:i + 58].decode('ascii').strip())
        yield name, data[i + 60:i + 60 + size]
        i += 60 + size + (size & 1)

def tar_of(path):
    data = open(path, 'rb').read()
    if path.endswith('.deb'):
        for name, body in ar_members(data):
            if name.startswith('data.tar'):
                return tarfile.open(fileobj=io.BytesIO(body), mode='r:*')
        raise ValueError(path + ': no data.tar')
    return tarfile.open(fileobj=io.BytesIO(data), mode='r:zst')

def main():
    args = sys.argv[1:]
    objcopy = None
    if args[:1] == ['--objcopy']:
        objcopy, args = args[1], args[2:]
    root = os.path.abspath(args[0])
    os.makedirs(root, exist_ok=True)
    links = {}                                  # link path (posix, relative to root) -> its target
    nfiles = 0
    for pkg in args[1:]:
        with tar_of(pkg) as t:
            files = []
            for m in t.getmembers():
                name = m.name.lstrip('./').lstrip('/')
                if not name or name.startswith('+'):    # (FreeBSD's +MANIFEST, +COMPACT_MANIFEST)
                    continue
                if m.issym():
                    links[posixpath.normpath(name)] = m.linkname
                    continue
                if m.islnk():                   # (FreeBSD's hard links name their target from /: a copy too)
                    links[posixpath.normpath(name)] = '/' + m.linkname.lstrip('./').lstrip('/')
                    continue
                files.append(m)
            t.extractall(root, members=files, filter='data')
            nfiles += sum(1 for m in files if m.isfile())

    def resolve(rel, depth=0):                  # a link's final target, relative to root, or None
        if depth > 16:
            return None
        if rel in links:
            tgt = links[rel]
            nxt = tgt.lstrip('/') if tgt.startswith('/') else posixpath.join(posixpath.dirname(rel), tgt)
            return resolve(posixpath.normpath(nxt), depth + 1)
        parts = rel.split('/')                  # a link on a parent folder (Debian's /lib64 and the like)
        for i in range(len(parts) - 1, 0, -1):
            head = '/'.join(parts[:i])
            if head in links:
                r = resolve(head, depth + 1)
                return r and resolve(posixpath.normpath(r + '/' + '/'.join(parts[i:])), depth + 1)
        if rel.startswith('..') or not os.path.exists(os.path.join(root, rel)):
            return None
        return rel

    made = missing = 0
    for rel in sorted(links):
        dst = os.path.join(root, rel)
        if os.path.lexists(dst):
            continue
        src = resolve(rel)
        if src is None:
            missing += 1
            print('link: no target for /%s -> %s' % (rel, links[rel]))
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        s = os.path.join(root, src)
        if os.path.isdir(s):
            shutil.copytree(s, dst)
        else:
            shutil.copyfile(s, dst)
        made += 1
    stripped = 0
    if objcopy:
        import subprocess
        for d, _, names in os.walk(os.path.join(root, 'usr', 'lib')):
            for n in names:
                with open(os.path.join(d, n), 'rb') as f:   # (not a linker script: libcurses.a's INPUT(-lncurses))
                    magic = f.read(8)
                if n.endswith(('.o', '.a')) and magic[:4] == b'\x7fELF' or magic == b'!<arch>\n':
                    r = subprocess.run([objcopy, '--strip-debug', os.path.join(d, n)], capture_output=True, text=True)
                    if r.returncode:
                        print('strip: %s: %s' % (os.path.join(d, n), r.stderr.strip()))
                    else:
                        stripped += 1
    print('%s: %d files, %d links copied, %d links without a target, %d stripped of debug sections'
          % (root, nfiles, made, missing, stripped))

main()
