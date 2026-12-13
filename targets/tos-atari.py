# tos-atari.py - AESBuilder on an Atari (B13e, 2026-12-13): an Atari TT in Hatari with AESBuilder and its compiler
#
# SPDX-License-Identifier: GPL-2.0-or-later
#
#   python tos-atari.py [--dir DIR] [--hatari EXE] [--update] [--fresh] [--check]
#       The machine, DIR (default Atari\ beside AESBuilder.exe), made by the first start: AESBuilder-TT.img (SCSI 0:
#       C: 384 MB -- EmuTOS boots FreeMiNT 1.19 and XaAES; AESBuilder in C:\AESBUILD, started by XaAES; FreeMiNT's
#       native GCC 13.5 and binutils 2.42 for the 68020-60, MiNTLib, gemlib, AESXCL and gx's run times in its /usr --
#       and D: 128 MB, your drive: the example projects HELLO, a console program, and FORMS, a form), etos512us.img
#       (EmuTOS 1.4) and hatari.cfg (Hatari's own settings, its file here: the user's other Hatari configs untouched).
#       Then Hatari starts in a window: the TT is a 68030 with a 68882, 10 MB ST-RAM, 512 MB TT-RAM and a VGA monitor.
#       The image is the Atari's disk: what you save on D: (or C:) stays in it between starts.
#   --hatari EXE  another Hatari (2.5 or later: SCSI on a TT), e.g. your own; default this bundle's Hatari 2.6.0
#                 (or AESB_HATARI)
#   --update      C: made again from this bundle (a newer AESBuilder or compiler); D: kept as it is
#   --fresh       the machine made again, D: too (your files on D: lost)
#   --check       the machine's first start tested without a window: AESBuilder builds HELLO with the Atari's GCC
#                 (its trace by the TT's console, Hatari's --conout), then this ends; exit code 0 when it did
#
# Everything comes from tos-m68k\ beside this script: tos\ (Hatari 2.6.0 for Windows, EmuTOS -- tt\etos512us.img --
# FreeMiNT with XaAES, c\), hatari\tos-disk.py (AES-X's: the image's FAT16 drives), native\ (AESBUILD.PRG, usr\ and
# examples\: AESBuilder's tos\native.py make).  Why SCSI: EmuTOS's ACSI driver takes a transfer's sector count as
# signed, so a read of 16 MB or more -- FreeMiNT loading cc1, 23.5 MB -- does nothing (AES-X's tos\hatari\run.py).
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.join(HERE, 'tos-m68k')
TOS = os.path.join(KIT, 'tos')
NATIVE = os.path.join(KIT, 'native')
SYSDIR = os.path.join('mint', '1-19-154')
IMG = 'AESBuilder-TT.img'
C_MB, D_MB = 384, 128
STAMP = 'AESBNATV.TXT'                  # (native\usr's: tos\native.py's, which compiler)
RUNLINE = r'run u:\c\aesbuild\aesbuild.prg'
NOFOCUS = b'# focus = shell    (AESBuilder, tos-atari.py: no first focus, the programs\' menu bars shown)'
SLN = b'sln ${SYSDIR}sys-root/usr      u:/usr'
TPA = b'TPA_INITIALMEM=65536'           # (KB beside a new program: cc1's stack and heap; the default 1024 is too few)
CHECK = 'open:/d/HELLO/Hello.axproj;cmd:Build;waitbuild;wait:3000;quit'


def die(msg):
    print('tos-atari: ' + msg, flush=True)
    sys.exit(2)


def disk():
    spec = importlib.util.spec_from_file_location('tosdisk', os.path.join(KIT, 'hatari', 'tos-disk.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def edit(path, change):
    """a text file of the Atari's (CRLF or LF kept) changed line by line: change(lines) -> lines"""
    with open(path, 'rb') as f:
        text = f.read()
    nl = b'\r\n' if b'\r\n' in text else b'\n'
    with open(path, 'wb') as f:
        f.write(nl.join(change(text.split(nl))))


def xaaes(lines):
    """XaAES's config: no first focus on the desktop (its menu bar would refuse every program's) and AESBuilder started"""
    out = [NOFOCUS if l.split(b'#')[0].replace(b' ', b'').replace(b'\t', b'') == b'focus=shell' else l for l in lines]
    if NOFOCUS not in out:
        die('xaaes.cnf: no "focus = shell" line')
    while out and not out[-1].strip():
        out.pop()
    return out + [b'', b'# AESBuilder (tos-atari.py): started with XaAES', RUNLINE.encode(), b'']


def mint(env):
    def change(lines):
        """FreeMiNT's config: /usr linked (its line there, commented out), TPA_INITIALMEM, and env's setenv lines"""
        usr = [i for i, l in enumerate(lines) if b'sys-root/usr' in l and l.lstrip(b'#').lstrip().startswith(b'sln')]
        if usr:
            lines[usr[0]] = SLN
        else:
            lines.append(SLN)
        tpa = [i for i, l in enumerate(lines) if l.lstrip(b'#').startswith(b'TPA_INITIALMEM=')]
        if tpa:
            lines[tpa[0]] = TPA
        else:
            lines.append(TPA)
        return lines + [('setenv %s %s' % kv).encode() for kv in env.items()]
    return change


def drive_c(stage, env=None):
    """C:'s folder: FreeMiNT with XaAES as the bundle has it, /usr in its sys-root, AESBuilder in AESBUILD"""
    for need in (os.path.join(TOS, 'c'), os.path.join(NATIVE, 'usr', STAMP), os.path.join(NATIVE, 'AESBUILD.PRG')):
        if not os.path.exists(need):
            die('AESBuilder on the Atari is not in this bundle: %s is missing' % need)
    c = os.path.join(stage, 'c')
    shutil.copytree(os.path.join(TOS, 'c'), c)
    shutil.copytree(os.path.join(NATIVE, 'usr'), os.path.join(c, SYSDIR, 'sys-root', 'usr'))
    os.makedirs(os.path.join(c, 'aesbuild'))
    shutil.copyfile(os.path.join(NATIVE, 'AESBUILD.PRG'), os.path.join(c, 'aesbuild', 'AESBUILD.PRG'))
    os.makedirs(os.path.join(c, 'clipbrd'), exist_ok=True)     # (XaAES's clipboard)
    edit(os.path.join(c, SYSDIR, 'xaaes', 'xaaes.cnf'), xaaes)
    edit(os.path.join(c, SYSDIR, 'mint.cnf'), mint(env or {}))
    return c


def drive_d(stage):
    d = os.path.join(stage, 'd')
    shutil.copytree(os.path.join(NATIVE, 'examples'), d)
    return d


def make(dirn, td, update, env=None):
    img = os.path.join(dirn, IMG)
    os.makedirs(dirn, exist_ok=True)
    stage = tempfile.mkdtemp(prefix='aesb-atari-', dir=dirn)
    try:
        c = drive_c(stage, env)
        if update and os.path.exists(img):
            td.put(img, 'C', c)
            print('tos-atari: C: made again in %s (D: kept)' % img, flush=True)
        else:
            td.make(img, ['C=%d:%s' % (C_MB, c), 'D=%d:%s' % (D_MB, drive_d(stage))])
    finally:
        shutil.rmtree(stage, ignore_errors=True)
    shutil.copyfile(os.path.join(TOS, 'tt', 'etos512us.img'), os.path.join(dirn, 'etos512us.img'))
    cfg = os.path.join(dirn, 'hatari.cfg')
    if not os.path.exists(cfg):
        open(cfg, 'w').close()
    return img


def hatari_cmd(exe, dirn, window):
    img = os.path.join(dirn, IMG)
    cmd = [exe, '-c', os.path.join(dirn, 'hatari.cfg'), '--machine', 'tt', '--tos', os.path.join(dirn, 'etos512us.img'),
           '--cpulevel', '3', '--fpu', '68882', '--fpu-softfloat', 'on', '--memsize', '10', '--ttram', '512',
           '--addr24', 'off', '--scsi', '0=' + img, '--monitor', 'vga', '--confirm-quit', 'off']
    if window:
        return cmd + ['--statusbar', 'on', '--fast-forward', 'off']
    return cmd + ['--conout', '2', '--sound', 'off', '--statusbar', 'off', '--fast-forward', 'on', '--natfeats', 'on']


def check(exe, dirn, td):
    """the machine as made for you, in a folder of its own, with AESB_SCRIPT set (FreeMiNT's setenv): AESBuilder's
    trace on the TT's console, read from Hatari's --conout"""
    chk = os.path.join(dirn, 'check')
    shutil.rmtree(chk, ignore_errors=True)
    make(chk, td, False, {'AESB_SCRIPT': CHECK})
    env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy')
    log = os.path.join(chk, 'conout.txt')
    want = ['build: started hello.TOS', 'build: ok, 0 warnings', 'ended']
    t0 = time.time()
    with open(log, 'wb') as f:
        p = subprocess.Popen(hatari_cmd(exe, chk, False), cwd=chk, env=env, stdout=f, stderr=subprocess.STDOUT)
        try:
            while p.poll() is None and time.time() - t0 < 1500:
                time.sleep(5)
                with open(log, 'rb') as g:
                    got = g.read().decode('utf-8', 'replace')
                if 'ended' in got.splitlines() or 'build: failed' in got:
                    break
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
    lines = [l.strip() for l in open(log, 'rb').read().decode('utf-8', 'replace').splitlines()]
    missing = [w for w in want if not any(l.lower() == w.lower() for l in lines)]
    for l in lines:
        if l.startswith(('ready:', 'project:', 'build:', 'ended')):
            print(l, flush=True)
    print('tos-atari: check %s in %ds%s' % ('passed' if not missing else 'FAILED', time.time() - t0,
                                          '' if not missing else ' (missing: %s)' % '; '.join(missing)), flush=True)
    if not missing:
        shutil.rmtree(chk, ignore_errors=True)
    return 0 if not missing else 1


def main():
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding='utf-8', errors='replace')
    args = sys.argv[1:]

    def opt(name, default=None):
        if name in args:
            i = args.index(name)
            if i + 1 >= len(args):
                die('%s wants a value' % name)
            v = args[i + 1]
            del args[i:i + 2]
            return v
        return default
    dirn = os.path.abspath(opt('--dir', os.path.join(os.path.dirname(HERE), 'Atari')))
    exe = opt('--hatari', os.environ.get('AESB_HATARI') or os.path.join(TOS, 'hatari-2.6.0_windows64', 'hatari.exe'))
    flags = {a for a in args if a in ('--update', '--fresh', '--check')}
    if set(args) - flags:
        print('tos-atari: python tos-atari.py [--dir DIR] [--hatari EXE] [--update] [--fresh] '
              '[--check]', flush=True)
        return 2
    if not os.path.isfile(exe):
        die('no Hatari %s' % exe)
    td = disk()
    if '--check' in flags:
        return check(exe, dirn, td)
    img = os.path.join(dirn, IMG)
    if '--fresh' in flags or not os.path.exists(img):
        print('tos-atari: making the Atari\'s disk in %s (about %d MB)...' % (dirn, C_MB + D_MB), flush=True)
        make(dirn, td, False)
    elif '--update' in flags:
        make(dirn, td, True)
    env = dict(os.environ, SDL_VIDEODRIVER=os.environ.get('AESB_ATARI_VIDEO', 'windows'))
    print('tos-atari: starting Hatari on %s' % img, flush=True)
    return subprocess.call(hatari_cmd(exe, dirn, True), cwd=dirn, env=env)


if __name__ == '__main__':
    sys.exit(main())
