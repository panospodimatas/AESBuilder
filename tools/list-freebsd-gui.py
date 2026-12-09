# Lists the FreeBSD ports packages (with their dependencies) that AESXCL's GUI libraries need, from each CPU's
# packagesite.pkg (untrusted data: only read as JSON).   py -I fbsd-gui.py <dl folder> <out.tsv>
import io, json, sys, tarfile
want = ['cairo', 'freetype2', 'fribidi', 'fontconfig', 'libX11', 'libXext', 'libXrender']
out = open(sys.argv[2], 'w', newline='\n')
out.write('set\tpackage\tversion\tcpu\tbytes\turl\n')
for cpu in ['amd64', 'i386', 'aarch64', 'armv7']:
    with tarfile.open(sys.argv[1] + '/' + cpu + '/packagesite.pkg', 'r:zst') as t:
        y = t.extractfile('packagesite.yaml').read().decode('utf-8')
    pk = {}
    for line in y.splitlines():
        if line.strip():
            j = json.loads(line)
            pk[j['name']] = j
    need, todo = [], list(want)
    while todo:
        n = todo.pop(0)
        if n in need:
            continue
        if n not in pk:
            print(cpu, 'missing', n)
            continue
        need.append(n)
        todo += list((pk[n].get('deps') or {}).keys())
    tot = 0
    for n in sorted(need, key=str.lower):
        j = pk[n]
        tot += j['pkgsize']
        out.write('freebsd-gui\t%s\t%s\t%s\t%d\thttps://pkg.freebsd.org/FreeBSD:14:%s/quarterly/%s\n'
                  % (n, j['version'], cpu, j['pkgsize'], cpu, j['repopath']))
    print('%s: %d packages, %.1f MB: %s' % (cpu, len(need), tot / 1048576, ' '.join(sorted(need, key=str.lower))))
