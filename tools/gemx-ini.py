"""gemx-ini.py: the GemX editions of AESBuilder's Unix target files (B10e), gemx/targets/NAME.ini from targets/NAME.ini
for the 17 Linux, FreeBSD and NetBSD targets (RISC-V's: ${llvmall} is GemX's own clang there): / paths, no .exe, $ORIGIN kept from the shell (\\$ORIGIN); for Linux
GCC's run times said (GemX's clang defaults to its own: compiler-rt, libunwind, libc++; the Linux sysroots have
libgcc and libstdc++), the BSDs' drivers choosing their own.  The recipe of AES-X's devvm.py (gemx_ini, EXTRA),
checked in the user's GemX VM.  Run it after changing a targets/NAME.ini:  py -I tools/gemx-ini.py"""
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAMES = ['%s-%s' % (o, a) for o in ('linux', 'freebsd', 'netbsd') for a in ('x64', 'x32', 'arm64', 'arm32')]
NAMES += ['linux-riscv64', 'linux-riscv32', 'freebsd-riscv64', 'netbsd-riscv64', 'netbsd-riscv32']     # (A12; GemX's clang has RISC-V)
EXTRA = {'linux': ('--rtlib=libgcc --unwindlib=libgcc', '-stdlib=libstdc++'), 'freebsd': ('', ''), 'netbsd': ('', '')}


def convert(src, out, cextra, cxxextra):
    lines = ['; GemX edition of AESBuilder\'s targets\\%s (tools\\gemx-ini.py made it: / paths, no .exe, \\$ORIGIN%s),'
             % (os.path.basename(src), ', GCC\'s run times' if cextra else ''),
             '; installed in /System/share/aesxcl/targets by GemX\'s Developer component (tools\\stage-gemx-kits.ps1).']
    for l in open(src, encoding='utf-8'):
        l = l.rstrip('\r\n')
        if not l.lstrip().startswith(';') and '=' in l:
            l = l.replace('\\', '/').replace('.exe', '').replace('$ORIGIN', '\\$ORIGIN')
            k = l.split('=', 1)[0].strip()
            if k == 'cflags' and cextra:
                l += ' ' + cextra
            elif k == 'cxxflags' and cxxextra:
                l += ' ' + cxxextra
        lines.append(l)
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')


for n in NAMES:
    convert(os.path.join(ROOT, 'targets', n + '.ini'), os.path.join(ROOT, 'gemx', 'targets', n + '.ini'),
            *EXTRA[n.split('-')[0]])
print('gemx-ini: %d target files in gemx/targets' % len(NAMES))
