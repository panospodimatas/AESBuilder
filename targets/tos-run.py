# tos-run.py - AESBuilder's Run for Atari TOS (2026-12-12): a program run on an Atari TT in Hatari, on this PC
#
# SPDX-License-Identifier: GPL-2.0-or-later
#
#   python tos-run.py PROG [--gui] [--secs N]
#       PROG (a .PRG or .TOS) put on the TT's drive D: and run there by AES-X's tos\hatari\run.py: Hatari boots
#       EmuTOS, FreeMiNT and XaAES, XaAES starts AUTORUN.PRG, which runs PROG (a GEM program by the AES), waits for
#       it to end (N seconds at most, default a day) and ends Hatari.  PROG's output (stdout and stderr) is printed
#       here, then this script ends with PROG's exit code.  Hatari's window is shown (SDL's windows driver), the TT
#       at its own speed (AXL_TOS_FAST=off), unless AXL_TOS_VIDEO says otherwise (the tests: dummy, no window,
#       fast-forwarding).  Closing the window ends the run.
#   --gui  a forms program (said in the first line only: XaAES starts any .PRG as a GEM program)
#
# AESBuilder runs it from targets\tos-m68k.ini's runlocal.  Everything is in tos-m68k\ beside this script:
# hatari\run.py and tos-disk.py (AES-X's), out\AUTORUN.PRG, tos\ (Hatari, EmuTOS, FreeMiNT with XaAES); the machine,
# tt\ (C: and D: in disk.img), is made by the first run (about 300 MB) and kept.
import contextlib
import importlib.util
import io
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.join(HERE, 'tos-m68k')


def main():
    # AESBuilder reads the output as UTF-8; a Python before 3.15 writes a pipe in the ANSI code page (cp1252), which
    # fails on Greek and the like
    for s in (sys.stdout, sys.stderr):
        s.reconfigure(encoding='utf-8', errors='replace')
    args = sys.argv[1:]
    gui = '--gui' in args
    secs = 86400
    if '--secs' in args:
        i = args.index('--secs')
        secs = int(args[i + 1])
        del args[i:i + 2]
    args = [a for a in args if a != '--gui']
    if len(args) != 1:
        print('tos-run: python tos-run.py PROG [--gui] [--secs N]', flush=True)
        return 2
    prog = os.path.abspath(args[0])
    if not os.path.isfile(prog):
        print('tos-run: no program %s' % prog, flush=True)
        return 2
    runpy = os.path.join(KIT, 'hatari', 'run.py')
    for need in (runpy, os.path.join(KIT, 'out', 'AUTORUN.PRG'),
                 os.path.join(KIT, 'tos', 'hatari-2.6.0_windows64', 'hatari.exe'), os.path.join(KIT, 'tos', 'c')):
        if not os.path.exists(need):
            print('tos-run: Atari TOS cannot be run here: %s is missing' % need, flush=True)
            return 2
    # (run.py reads these as it is loaded: the machine's parts in tos\, AUTORUN.PRG in tos-m68k\out)
    os.environ['AXL_TOS'] = os.path.join(KIT, 'tos')
    os.environ['AXL_CROSS'] = HERE
    os.environ.setdefault('AXL_TOS_VIDEO', 'windows')
    if os.environ['AXL_TOS_VIDEO'] != 'dummy':      # (a window: the TT's own speed, the program's timers as they are)
        os.environ.setdefault('AXL_TOS_FAST', 'off')
    spec = importlib.util.spec_from_file_location('tosrun', runpy)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    name = os.path.basename(prog).upper()
    tt = os.path.join(KIT, 'tt')
    if not os.path.exists(os.path.join(tt, 'disk.img')):
        print('Making the Atari TT\'s disk (once) ...', flush=True)
    print('Starting the Atari TT in Hatari (EmuTOS, FreeMiNT, XaAES): %s%s' % (name, ' (a GEM program)' if gui else ''),
          flush=True)
    work = tempfile.mkdtemp(prefix='aesb-tos-')
    try:
        script = os.path.join(work, 'AUTORUN.TXT')
        with open(script, 'w', newline='\r\n') as f:
            f.write('run %d %s\n' % (secs, name))
        local = os.path.join(work, name)
        shutil.copyfile(prog, local)        # (by its TOS name: upper case, as GEMDOS shows it)
        outdir = os.path.join(work, 'out')
        said = io.StringIO()
        try:
            with contextlib.redirect_stdout(said):
                m.run(script, outdir, [local], tt=tt, timeout=secs + 120)
        except SystemExit:
            print(said.getvalue().strip(), flush=True)
            return 1
        for line in said.getvalue().splitlines():
            if 'did not end' in line:
                print(line, flush=True)
        out = os.path.join(outdir, '1.TXT')
        if os.path.exists(out):
            with open(out, 'rb') as f:
                text = f.read().decode('utf-8', 'replace').replace('\r\n', '\n')
            sys.stdout.write(text if text.endswith('\n') or not text else text + '\n')
            sys.stdout.flush()
        code = None
        res = os.path.join(outdir, 'RESULT.TXT')
        if os.path.exists(res):
            with open(res) as f:
                for line in f:
                    w = line.split()
                    if len(w) >= 3 and w[0] == '1':
                        code = int(w[2])
        if code is None:
            print('tos-run: the program did not end in the Atari (Hatari closed first)', flush=True)
            return 1
        if code == -3:
            print('tos-run: the Atari could not start %s' % name, flush=True)
            return 1
        if code == -1:
            print('tos-run: %s did not end in %d s: it was stopped' % (name, secs), flush=True)
            return 1
        if code <= -100:
            print('tos-run: %s ended by signal %d' % (name, -code - 100), flush=True)
            return 1
        return code
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == '__main__':
    sys.exit(main())
