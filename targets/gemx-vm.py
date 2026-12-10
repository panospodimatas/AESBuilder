# gemx-vm.py - AESBuilder's GemX machine in QEMU (B9f): a GemX disk booted for Run, its SSH on a local port
#
# SPDX-License-Identifier: GPL-2.0-or-later
#
#   python gemx-vm.py start --disk DISK [--port 2240] [--key KEY] [--dir DIR] [--qemu QEMUDIR] [--headless | --display gtk]
#                         [--arch x86_64|aarch64]
#       boots DISK (GemX's base0 disk: tools\mkdisk.py base0 makes it) unless the machine answers already; returns
#       once its SSH does.  The disk is only read: QEMU's snapshot=on keeps the machine's writes in a temporary
#       file, gone when it stops, so every start is the disk as made.  DIR (default: vm\ beside this script) holds
#       the firmware's variables, the serial console's log and the QEMU process's id -- nothing of GemX's folders.
#       A window shows GEM's screen (QEMU's own; --headless: none).
#   python gemx-vm.py stop [--port 2240] [--dir DIR]
#       ends that QEMU (its writes are thrown away: nothing to save).
#
# AESBuilder runs these from targets\gemx-x64.remote's vm and vmstop (see target.c): Run starts the machine if it
# is not up, copies the program over SSH and runs it -- a forms program under GEM.PRG /X (guirun), which ends
# when the program does.
import argparse, os, shutil, socket, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))


def answers(port, secs=2.0):
    """the machine's SSH there: its banner read"""
    try:
        with socket.create_connection(('127.0.0.1', port), secs) as s:
            s.settimeout(secs)
            return s.recv(64).startswith(b'SSH-')
    except OSError:
        return False


def start(a):
    if answers(a.port):
        print('gemx-vm: up at 127.0.0.1:%d' % a.port)
        return 0
    if not a.disk or not os.path.isfile(a.disk):
        sys.exit('gemx-vm: no disk %s (GemX: py -I tools\\mkdisk.py base0)' % (a.disk or '(--disk)'))
    os.makedirs(a.dir, exist_ok=True)
    f = lambda p: p.replace(os.sep, '/')
    log = os.path.join(a.dir, 'serial.log')
    if a.arch == 'x86_64':
        qemu = os.path.join(a.qemu, 'qemu-system-x86_64.exe')
        vars_ = os.path.join(a.dir, 'efivars.fd')
        shutil.copyfile(os.path.join(a.qemu, 'share', 'edk2-i386-vars.fd'), vars_)
        machine = ['-M', 'q35', '-accel', 'whpx,kernel-irqchip=off', '-accel', 'tcg', '-cpu', 'host',
                   '-drive', 'if=pflash,format=raw,readonly=on,file=%s' % f(os.path.join(a.qemu, 'share', 'edk2-x86_64-code.fd')),
                   '-drive', 'if=pflash,format=raw,file=%s' % f(vars_)]
        disk = ['-drive', 'file=%s,format=raw,if=virtio,snapshot=on' % f(a.disk)]
        net = ['-device', 'virtio-net-pci,netdev=n0', '-device', 'virtio-rng-pci']
        gpu = ['-vga', 'none', '-device', 'virtio-gpu-pci,xres=1024,yres=768', '-device', 'virtio-keyboard-pci',
               '-device', 'virtio-mouse-pci', '-device', 'virtio-tablet-pci']
    else:                                   # (GemX on ARM64: QEMU's virt board under TCG, as GemX's gates)
        qemu = os.path.join(a.qemu, 'qemu-system-aarch64.exe')
        machine = ['-M', 'virt', '-accel', 'tcg,thread=multi', '-cpu', 'max,pauth-impdef=on',
                   '-bios', f(os.path.join(a.qemu, 'share', 'edk2-aarch64-code.fd'))]
        disk = ['-drive', 'file=%s,format=raw,if=virtio,snapshot=on' % f(a.disk)]
        net = ['-device', 'virtio-net-pci,netdev=n0', '-device', 'virtio-rng-pci']
        gpu = ['-device', 'virtio-gpu-pci,xres=1024,yres=768', '-device', 'virtio-keyboard-pci',
               '-device', 'virtio-mouse-pci', '-device', 'virtio-tablet-pci']
    if not os.path.isfile(qemu):
        sys.exit('gemx-vm: no QEMU at %s (--qemu)' % qemu)
    args = ([qemu, '-name', 'aesbuilder-gemx'] + machine + ['-smp', '4', '-m', '2G'] + disk +
            ['-netdev', 'user,id=n0,hostfwd=tcp:127.0.0.1:%d-:22' % a.port] + net + gpu +
            ['-chardev', 'file,id=s0,path=%s' % f(log), '-serial', 'chardev:s0', '-no-reboot',
             '-display', 'none' if a.headless else a.display])
    # (out of AESBuilder's job for the run, which Program Reset ends: the machine stays up for the next run)
    flags = getattr(subprocess, 'DETACHED_PROCESS', 0) | getattr(subprocess, 'CREATE_NEW_PROCESS_GROUP', 0)
    try:
        p = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                             creationflags=flags | getattr(subprocess, 'CREATE_BREAKAWAY_FROM_JOB', 0))
    except OSError:                         # (a job that does not let it go: QEMU in it, then)
        p = subprocess.Popen(args, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                             creationflags=flags)
    with open(os.path.join(a.dir, 'qemu-%d.pid' % a.port), 'w') as fp:
        fp.write(str(p.pid))
    print('gemx-vm: starting %s at 127.0.0.1:%d ...' % (os.path.basename(a.disk), a.port), flush=True)
    end = time.time() + a.wait
    while time.time() < end:
        if p.poll() is not None:
            sys.exit('gemx-vm: QEMU ended (%s)' % log)
        if answers(a.port):
            time.sleep(1)                   # (sshd's first answer: its keys may still be read)
            print('gemx-vm: up at 127.0.0.1:%d (%d s)' % (a.port, time.time() - end + a.wait))
            return 0
        time.sleep(1)
    sys.exit('gemx-vm: no SSH after %d s (%s)' % (a.wait, log))


def stop(a):
    pid = os.path.join(a.dir, 'qemu-%d.pid' % a.port)
    if not os.path.exists(pid):
        print('gemx-vm: not started here')
        return 0
    n = open(pid).read().strip()
    r = subprocess.run(['taskkill', '/f', '/pid', n], capture_output=True)
    os.remove(pid)
    print('gemx-vm: stopped' if r.returncode == 0 else 'gemx-vm: was not running')
    return 0


def main():
    ap = argparse.ArgumentParser(prog='gemx-vm')
    ap.add_argument('what', choices=('start', 'stop'))
    ap.add_argument('--disk')
    ap.add_argument('--port', type=int, default=2240)
    ap.add_argument('--key')                # (accepted for the .remote file's one line; ssh is given it, not QEMU)
    ap.add_argument('--dir', default=os.path.join(HERE, 'vm'))
    ap.add_argument('--qemu', default=os.path.join(os.environ.get('ProgramFiles', r'C:\Program Files'), 'qemu'))
    ap.add_argument('--arch', default='x86_64', choices=('x86_64', 'aarch64'))
    ap.add_argument('--headless', action='store_true')
    ap.add_argument('--display', default='gtk')     # (QEMU's window: gtk; sdl stalled GemX's boot here, 2026-12-10)
    ap.add_argument('--wait', type=int, default=180)
    a = ap.parse_args()
    a.headless = a.headless or os.environ.get('GEMX_VM_HEADLESS') == '1'      # (AESBuilder's tests: no window)
    return start(a) if a.what == 'start' else stop(a)


if __name__ == '__main__':
    sys.exit(main())
