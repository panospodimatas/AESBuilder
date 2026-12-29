# tos-alone.py: programs AESBuilder built for Atari TOS run with EmuTOS alone (no MiNT, no XaAES), each on a plain
# 68000 ST, a Falcon without an FPU and a TT, in Hatari (AES-X's tos\hatari\alone.py and ALONE.PRG, staged in the kit)
#   py -I tests\tos-alone.py KIT WORK NAME=PROG=CODE=TEXT ...
#       KIT: out\targets\tos-m68k; WORK: a folder for the machines; PROG ends with CODE (*: any), TEXT in its output
# SPDX-License-Identifier: GPL-2.0-or-later
import concurrent.futures
import importlib.util
import os
import shutil
import sys

MACHINES = ('st', 'falcon', 'tt')


def main():
    kit, work = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    os.environ['AXL_TOS'] = os.path.join(kit, 'tos')
    os.environ['AXL_CROSS'] = os.path.dirname(kit)
    spec = importlib.util.spec_from_file_location('alone', os.path.join(kit, 'hatari', 'alone.py'))
    alone = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(alone)

    def one(job):
        (name, prog, code, text), machine = job
        if not os.path.exists(prog):
            return name, machine, 'no ' + prog
        d = os.path.join(work, '%s-%s' % (name, machine))
        got, out, err, note = alone.run(d, machine, (), os.path.basename(prog).upper(), files=(prog,), seconds=90)
        if note or got is None or (code != '*' and got != int(code)) or text not in out:
            return name, machine, 'code %s, output %r %r %s' % (got, out[:200], err[:200], note)
        shutil.rmtree(d, ignore_errors=True)
        return name, machine, ''
    jobs = [(a.split('=', 3), m) for a in sys.argv[3:] for m in MACHINES]
    failed = 0
    with concurrent.futures.ThreadPoolExecutor(4) as ex:
        for name, machine, why in ex.map(one, jobs):
            print('%s tos-alone-%s-%s%s' % ('FAIL' if why else 'PASS', name, machine, why and ': ' + why), flush=True)
            failed += bool(why)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
