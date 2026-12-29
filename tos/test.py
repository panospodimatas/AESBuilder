# test.py: AESBuilder on Atari TOS (B13a) -- out-tos\AESBUILD.PRG (tools\build-tos.ps1) run on an Atari TT in Hatari
# (EmuTOS, FreeMiNT, XaAES) by AES-X's tos\hatari\run.py, as targets\tos-run.py runs a program: each case's script
# (AESB_SCRIPT) played in AESBuilder, its trace read back from the program's output, a screen kept (OUT\CASE\main.png).
#   py -I tos\test.py [--zip] [--jobs N] [CASE ...]
#   --zip
#       the Atari zip (tos\native.py zip: out-tos\AESBuilder-Atari.zip) unzipped into C:\AESBUILD of a TT of its own
#       (tt-zip: FreeMiNT's C: as it comes, no /usr link, MINT.CNF's TPA_INITIALMEM as the zip's README says),
#       AESBuilder started there (LAUNCH.TTP, tos\launch.c: autorun starts D:'s programs only): ZIP_CASES
#   --jobs N: N Hatari at once, each with a copy of the machine (about 0.6 GB of memory and 0.5 GB of disk each)
# The machine is the staged kit's (out\targets\tos-m68k: tools\stage-targets.ps1), its TT's disk made once in tt\.
# Each case waits 30 s before it quits: the screen is kept 25 s after the start.
# SPDX-License-Identifier: GPL-2.0-or-later
import concurrent.futures
import importlib.util
import io
import os
import shutil
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
TARGETS = os.path.join(ROOT, 'out', 'targets')
KIT = os.path.join(TARGETS, 'tos-m68k')
PRG = os.path.join(ROOT, 'out-tos', 'AESBUILD.PRG')
OUT = os.path.join(ROOT, 'out-tos', 'test')
ZIP = os.path.join(ROOT, 'out-tos', 'AESBuilder-Atari.zip')
LAUNCH = os.path.join(ROOT, 'out-tos', 'LAUNCH.TTP')
MINT_CC = r'D:\claudelocal\m68k-mint\bin\m68k-atari-mintelf-gcc.exe'
g_zip = False

FORM = "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = 'Form1'\r\n  ClientHeight = 240\r\n" \
       "  ClientWidth = 360\r\nend\r\n"

MAIN = "#include <stdio.h>\r\n\r\nint main(void)\r\n{\r\n    printf(\"hello\\n\");\r\n    return 0;\r\n}\r\n"

PROJ = "; AESBuilder project\r\nname = Hello\r\noutput = Hello.exe\r\ncflags = -O1 -Wall\r\ngui = 0\r\nfile = main.c\r\n"

RAN = ("#include <stdio.h>\r\n\r\nint main(void)\r\n{\r\n    FILE *f = fopen(\"/d/OUT/RAN.TXT\", \"w\");\r\n"
       "    fprintf(f, \"ran natively %d\\n\", 6 * 7);\r\n    fclose(f);\r\n    return 0;\r\n}\r\n")


BAS_PROJ = "; AESBuilder project\r\nname = Hello\r\noutput = Hello.exe\r\ncflags = -O1 -Wall\r\ngui = 0\r\nfile = Module1.bas\r\n"
BAS = ("Attribute VB_Name = \"Module1\"\r\nSub Main()\r\n    Dim d As New Dictionary\r\n"
       "    d(\"a\") = 1: d(\"b\") = 2\r\n    Open \"d:\\OUT\\BAS.TXT\" For Output As #1\r\n"
       "    Print #1, \"hello from Basic \" & CStr(Sqr(16)) & \" \" & d.Count\r\n    Close #1\r\nEnd Sub\r\n")
PAS_PROJ = "; AESBuilder project\r\nname = Hello\r\noutput = Hello.exe\r\ncflags = -O1 -Wall\r\ngui = 0\r\nfile = Hello.dpr\r\n"
PAS = ("program Hello;\r\n{$APPTYPE CONSOLE}\r\nuses SysUtils;\r\nvar F: TextFile;\r\nbegin\r\n"
       "  AssignFile(F, 'd:\\OUT\\PAS.TXT');\r\n  Rewrite(F);\r\n"
       "  WriteLn(F, 'hello from Pascal ', SizeOf(Pointer) * 8, ' ', Format('%.1f', [Sqrt(2.0)]));\r\n"
       "  CloseFile(F);\r\nend.\r\n")


def forms():
    """the repo's test form (tests/forms) with a line on it, its main.c one that writes the form's caption and the line's
    ends to D:/OUT and ends (a timer)"""
    d = os.path.join(ROOT, 'tests', 'forms')
    files = {f: open(os.path.join(d, f), encoding='utf-8', newline='').read() for f in os.listdir(d)}
    x = files['Form1.xfm'].replace('\r\n', '\n').rstrip()
    assert x.endswith('\nend')
    files['Form1.xfm'] = (x[:-3] + '  object Line1: TLine\n    X1 = 8\n    Y1 = 180\n    X2 = 200\n    Y2 = 150\n'
                          '    Pen.Width = 3\n  end\nend\n').replace('\n', '\r\n')
    files['main.c'] = ("#include <stdio.h>\r\n#include \"forms.h\"\r\n\r\nstatic void Quit(AxControl *s, void *d)\r\n{\r\n"
                       "    FILE *f = fopen(\"/d/OUT/FORM.TXT\", \"w\");\r\n    (void)s, (void)d;\r\n"
                       "    static const char *const n[] = { \"X1\", \"Y1\", \"X2\", \"Y2\", \"Pen.Width\" };\r\n"
                       "    fprintf(f, \"shown: %s, %s\\n\", ax_caption(Form1.Self), ax_text(Form1.Edit1));\r\n"
                       "    fprintf(f, \"line:\");\r\n    for (int i = 0; i < 5; i++) {\r\n"
                       "        AxValue v = { AXV_NONE, 0, 0, NULL };\r\n"
                       "        ax_member_get(Form1.Line1, n[i], NULL, 0, &v);\r\n"
                       "        fprintf(f, \" %d\", v.type == AXV_REAL ? (int)v.r : (int)v.i);\r\n    }\r\n"
                       "    fprintf(f, \"\\n\");\r\n"
                       "    fclose(f);\r\n    ax_close(Form1.Self);\r\n}\r\n\r\nint main(int argc, char **argv)\r\n{\r\n"
                       "    if (ax_init(argc, argv))\r\n        return 1;\r\n    Application_CreateForms();\r\n"
                       "    AxControl *t = ax_create(AX_TIMER, Form1.Self, \"Quit\");\r\n    ax_set_interval(t, 3000);\r\n"
                       "    ax_on_timer(t, Quit, NULL);\r\n    ax_run();\r\n    ax_done();\r\n    return 0;\r\n}\r\n")
    return files


# name, script, the lines its trace must have (~: a part of a line; file:NAME=TEXT a line of D:\\OUT\\NAME), the folders put on D: beside it, and what AES-X's
# injector plays (AESW_INJECT: dlg:N answers an alert)
CASES = [
    ('start', 'menu:NewProjectPascal;wait:5000;insptabs;wait:25000;quit',
     ['menu: NewProjectPascal is there', 'ready: build SDK /usr, llvm ', '~targets: /System/share/aesxcl/targets, remotes /',
      '~layout: ', '~inspector tabs: both shown', 'close query: 1', 'ended'], {}),
    ('designer', 'open:/d/f1/Form1.xfm;tool:TButton;dz:click:100,100;tool:TPanel;dz:click:200,20;tool:TCheckBox;'
                 'dz:click:210,30;obj:CheckBox1;sel:Button1;prop:Caption=&OK;insp:Caption;prop:Name=1bad;state;'
                 'cmd:SaveAll;wait:30000;quit',
     ['~open: Form1.xfm, the form Form1 with 0 components', 'drop: Button1 at 104,104 in Form1',
      'drop: Panel1 at 200,24 in Form1', 'drop: CheckBox1 at 8,8 in Panel1',
      '~obj: CheckBox1 TCheckBox in Panel1 at 8,8', "set: Caption = '&OK'", 'insp: Caption = &OK',
      "inspector: '1bad' is not a valid component name", 'saved: Form1.xfm', 'close query: 1', 'ended'],
     {'f1': {'Form1.xfm': FORM}}),
    # a TLine: drawn from end to end, taken near itself only, moved, its second end dragged, its pen, saved
    ('line', 'open:/d/f1/Form1.xfm;tool:TLine;dz:down:40,40;dz:move:100,80;dz:up:200,121;obj:Line1;dz:click:60,110;selected;'
             'dz:down:103,71;dz:move:113,81;dz:up:119,87;dz:down:216,136;dz:move:230,100;dz:up:240,57;obj:Line1;'
             'prop:Pen.Width=3;insp:X2;live:Line1;xfm;cmd:SaveAll;wait:30000;quit',
     ['drop: Line1 at 40,40 in Form1', 'obj: Line1 TLine in Form1 from 40,40 to 200,120', 'selected: 1, first Form1',
      'moved: Line1 to 56,56', 'line: Line1 from 56,56 to 240,56', 'obj: Line1 TLine in Form1 from 56,56 to 240,56',
      'insp: X2 = 240', '~live: Line1 at 55,55 size 187x3', 'xfm:     Pen.Width = 3', 'saved: Form1.xfm', 'ended'],
     {'f1': {'Form1.xfm': FORM}}),
    # TCodeEdit on TOS (B13b): a file opened, a caret moved, typed, its colouring (the C lexer: printf an identifier,
    # 11), a word replaced, saved
    ('editor', 'open:/d/p/main.c;goto:5,5;type:/* changed */;style;state;replace:hello|world;cmd:Save;state;'
               'wait:30000;quit',
     ['open: main.c, 8 lines', 'goto: main.c 5:5', 'style: 11', '~shown main.c 5:18 *, modified 1', 'replaced: 1',
      'saved: main.c', '~shown main.c 5:18, modified 0', 'close query: 1', 'ended'], {'p': {'main.c': MAIN}}),
    # a changed file when AESBuilder closes: the alert asks, Save chosen (the injector's dlg:1, its first button)
    ('ask-save', 'open:/d/p/main.c;type:/* changed */;quit',
     ['open: main.c, 8 lines', 'ask save: main.c -> 1', 'saved: main.c', 'close query: 1', 'ended'],
     {'p': {'main.c': MAIN}}, 'dlg:1'),
    # the zip's (--zip): AESBuilder in C:\AESBUILD, its SDK the usr beside it
    ('zip-start', 'wait:20000;quit', ['~AESBUILD/usr, llvm', 'close query: 1', 'ended'], {}),
    # B13c: built on the Atari by its own GCC (tos\native.py's /usr on the TT's C:): /usr/bin/aesxcl-cc, a console
    # program's .TOS
    ('native-build', 'open:/d/n/Hello.axproj;platform:tos-m68k;cmd:Build;waitbuild;wait:20000;quit',
     ['project: Hello, 1 files', 'build: started Hello.TOS', 'build: ok, 0 warnings', 'close query: 1', 'ended'],
     {'n': {'Hello.axproj': PROJ, 'main.c': MAIN}}),
    # Run on the Atari (no debugger there): the program built and started on its own, what it wrote read back
    ('native-run', 'open:/d/n/Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:20000;quit',
     ['build: started Hello.TOS', 'build: ok, 0 warnings', 'run: Hello.TOS', 'file:RAN.TXT=ran natively 42', 'ended'],
     {'n': {'Hello.axproj': PROJ, 'main.c': RAN}}),
    # a forms project built on the Atari: its form made as C there, a GEM program (.PRG: it uses AESXCL), run
    ('native-forms', 'open:/d/f/Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:30000;quit',
     ['forms: 1 made as C in gen', 'build: started Hello.PRG', 'build: ok, 0 warnings', 'run: Hello.PRG',
      "file:FORM.TXT=~shown: Made from a form, It's #1",
      'file:FORM.TXT=line: 8 180 200 150 3', 'ended'], {'f': forms()}),
    # B13e: Basic and Pascal on the Atari -- AES-X's gxbasic.ttp and gxpascal.ttp there (/usr/bin/gxbasic, gxpascal:
    # their C, then GCC with gx's run times), the program a GEM one (.PRG), run: what it wrote read back
    ('native-basic', 'open:/d/b/Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:20000;quit',
     ['build: started Hello.PRG', 'build: ok, 0 warnings', 'run: Hello.PRG', 'file:BAS.TXT=hello from Basic 4 2', 'ended'],
     {'b': {'Hello.axproj': BAS_PROJ, 'Module1.bas': BAS}}),
    ('native-pascal', 'open:/d/p/Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:20000;quit',
     ['build: started Hello.PRG', 'build: ok, 0 warnings', 'run: Hello.PRG', 'file:PAS.TXT=hello from Pascal 32 1.4',
      'ended'], {'p': {'Hello.axproj': PAS_PROJ, 'Hello.dpr': PAS}}),
    # new forms projects in Basic and in Pascal, a line drawn on each one's form, made and built on the Atari
    ('native-basic-form', 'newproject:/d/fb|Hello|basic;open:/d/fb/Form1.xfm;tool:TLine;dz:down:24,120;dz:move:60,125;dz:up:200,136;cmd:SaveAll;'
     'platform:tos-m68k;cmd:Build;waitbuild;quit',
     ['drop: Line1 at 24,120 in Form1', 'build: started Hello.PRG', 'build: ok, 0 warnings', 'ended'], {}),
    ('native-pascal-form', 'newproject:/d/fp|Hello|pascal;open:/d/fp/Unit1.xfm;tool:TLine;dz:down:24,120;dz:move:60,125;dz:up:200,136;cmd:SaveAll;'
     'platform:tos-m68k;cmd:Build;waitbuild;quit',
     ['drop: Line1 at 24,120 in Form1', 'build: started Hello.PRG', 'build: ok, 0 warnings', 'ended'], {}),
]


def runner():
    os.environ['AXL_TOS'] = os.path.join(KIT, 'tos')
    os.environ['AXL_CROSS'] = TARGETS
    os.environ.setdefault('AXL_TOS_VIDEO', 'dummy')
    spec = importlib.util.spec_from_file_location('tosrun', os.path.join(KIT, 'hatari', 'run.py'))
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


# the Atari's seconds a case may take (autorun's wait; default 600): a Pascal program's build is GCC on its run time's C
# (System, SysUtils: a Hello's 8 m 47 s of the TT's time; Forms more)
SLOW = {'native-pascal': 1200, 'native-pascal-form': 1200}


# the program a case built on the Atari, run again with EmuTOS alone (no MiNT) on a 68000 ST and a Falcon without an
# FPU (AES-X's hatari\\alone.py): it writes the same file there
ALONE = {'native-run': 'n/Hello.TOS', 'native-forms': 'f/Hello.PRG', 'native-basic': 'b/Hello.PRG',
         'native-pascal': 'p/Hello.PRG'}


def alone(m, name, tt, out, wants):
    """[what is missing] of case NAME's program, from the disk of the machine TT"""
    p = os.path.join(KIT, 'hatari', 'alone.py')
    if not os.path.exists(p):
        return ['the kit has no hatari\\alone.py']
    spec = importlib.util.spec_from_file_location('alone', p)
    a = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(a)
    r = m.disk().Reader(os.path.join(tt, 'disk.img'), 'D')
    try:
        (_, _, cluster, size), _ = r.find(ALONE[name])
    except SystemExit as e:
        return [str(e)]
    prg = os.path.join(out, os.path.basename(ALONE[name]).upper())
    with open(prg, 'wb') as h:
        h.write(r.chain(cluster)[:size])
    r.f.close()
    missing = []
    for machine in ('st', 'falcon'):
        d = os.path.join(out, 'alone-' + machine)
        code, said, _, note = a.run(d, machine, (), os.path.basename(prg), files=(prg,), seconds=90)
        if note or code != 0:
            missing.append('alone on %s: code %s %s %s' % (machine, code, note, said[:200]))
        for w in wants:
            f, text = w[5:].split('=', 1)
            p = os.path.join(d, 'hd', 'd', 'OUT', f)
            have = open(p, 'rb').read().decode('utf-8', 'replace') if os.path.exists(p) else ''
            if text.lstrip('~') not in have:
                missing.append('alone on %s: %s has %r' % (machine, f, have))
    return missing


def case(m, c, tt):
    name, steps, expect, folders = c[:4]
    inject = c[4] if len(c) > 4 else ''
    out = os.path.join(OUT, name)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)
    tmp = tempfile.mkdtemp(prefix='abtos-')
    files = [LAUNCH] if g_zip else [PRG]
    start = 'LAUNCH.TTP c:\\AESBUILD\\AESBUILD.PRG' if g_zip else 'AESBUILD.PRG'
    for d, content in folders.items():
        os.makedirs(os.path.join(tmp, d))
        for f, text in content.items():
            with open(os.path.join(tmp, d, f), 'w', encoding='utf-8', newline='') as h:
                h.write(text)
        files.append(os.path.join(tmp, d))
    script = os.path.join(tmp, 'script.txt')
    with open(script, 'w', newline='\r\n') as h:          # (the screen kept while it runs: autorun's shot)
        if inject:
            h.write('env AESW_INJECT=%s\n' % inject)
        h.write('env AESB_SCRIPT=%s\nstart %s\nsleep 25\nshot main\nwait %d\n' % (steps, start, SLOW.get(name, 600)))
    m.run(script, out, files, tt=tt, timeout=SLOW.get(name, 600) + 300)
    shutil.rmtree(tmp, ignore_errors=True)
    got = []
    for f in sorted(os.listdir(out)):
        if f.endswith('.TXT') and f[:-4].isdigit():
            with open(os.path.join(out, f), 'rb') as h:
                got += h.read().decode('utf-8', 'replace').replace('\r\n', '\n').split('\n')
    def has(e, lines):
        return any(g == e or (e.startswith('~') and e[1:] in g) for g in lines)

    def file_has(e):
        name, text = e[5:].split('=', 1)
        p = os.path.join(out, name)
        return os.path.exists(p) and has(text, open(p, 'rb').read().decode('utf-8', 'replace').splitlines())
    missing = [e for e in expect if not (file_has(e) if e.startswith('file:') else has(e, got))]
    if name in ALONE and not missing:
        missing = alone(m, name, tt, out, [e for e in expect if e.startswith('file:')])
    return name, missing, got


# the zip's cases: AESBuilder in C:\AESBUILD finds its usr there (no /usr), builds C, a form, Basic and a Pascal form
# (its run time's objects from the cache: unzipped elsewhere than /usr, the same C)
ZIP_CASES = ('zip-start', 'native-run', 'native-forms', 'native-basic', 'native-pascal-form')


def zip_machine(m):
    """tt-zip: FreeMiNT's C: with the zip unzipped into C:\\AESBUILD and MINT.CNF's TPA_INITIALMEM (the README's), its
    /usr link left commented out; C: written again when the zip is newer.  LAUNCH.TTP built (the cross GCC)"""
    import zipfile
    tt = os.path.join(KIT, 'tt-zip')
    m.machine(m.disk(), tt)
    c = os.path.join(tt, 'c')
    if not os.path.exists(LAUNCH) or os.path.getmtime(LAUNCH) < os.path.getmtime(os.path.join(HERE, 'launch.c')):
        import subprocess
        if subprocess.run([MINT_CC, '-m68000', '-O2', os.path.join(HERE, 'launch.c'), '-o', LAUNCH]).returncode:
            sys.exit('tos: LAUNCH.TTP not built')
    stamp = os.path.join(tt, 'zip.stamp')
    have = open(stamp).read() if os.path.exists(stamp) else ''
    want = '%d %d' % (os.path.getsize(ZIP), os.path.getmtime(ZIP))
    if have == want:
        return
    shutil.rmtree(os.path.join(c, 'AESBUILD'), ignore_errors=True)
    with zipfile.ZipFile(ZIP) as z:
        z.extractall(c)
    cnf = os.path.join(c, 'mint', '1-19-154', 'mint.cnf')
    with open(cnf, 'rb') as f:
        text = f.read()
    nl = b'\r\n' if b'\r\n' in text else b'\n'
    lines = [l for l in text.split(nl) if not l.startswith(b'TPA_INITIALMEM=')]
    if any(l.startswith(b'sln') and b'sys-root/usr' in l for l in lines):
        sys.exit('tos: tt-zip has a /usr link')
    lines.append(b'TPA_INITIALMEM=65536')
    with open(cnf, 'wb') as f:
        f.write(nl.join(lines))
    m.disk().put(os.path.join(tt, 'disk.img'), 'C', c)
    with open(stamp, 'w') as f:
        f.write(want)
    print('tos: %s unzipped into tt-zip\'s C:\\AESBUILD' % ZIP, flush=True)


def lanes(tt, n):
    """N copies of the machine TT (a Hatari each: they write to their disks), a queue of them"""
    import queue
    q = queue.Queue()
    for i in range(n):
        d = '%s-lane%d' % (tt, i)
        shutil.rmtree(d, ignore_errors=True)
        shutil.copytree(tt, d)
        q.put(d)
    return q


def main():
    global g_zip
    want = sys.argv[1:]
    jobs = 1
    if '--jobs' in want:
        i = want.index('--jobs')
        jobs = int(want[i + 1])
        del want[i:i + 2]
    if '--zip' in want:
        want.remove('--zip')
        g_zip, want = True, want or list(ZIP_CASES)
    for f in (PRG, os.path.join(KIT, 'hatari', 'run.py'), os.path.join(KIT, 'out', 'AUTORUN.PRG')):
        if not os.path.exists(f):
            print('tos: no %s (tools\\build-tos.ps1, tools\\stage-targets.ps1)' % f)
            return 1
    cases = [c for c in CASES if (c[0] in want) if want] if want else [c for c in CASES if c[0] != 'zip-start']
    m = runner()
    if g_zip:
        if not os.path.exists(ZIP):
            print('tos: no %s (py -I tos\\native.py zip)' % ZIP)
            return 1
        zip_machine(m)
    elif os.path.exists(os.path.join(KIT, 'native', 'usr')):     # (B13c: the Atari's own compiler on its C:)
        m.machine(m.disk(), os.path.join(KIT, 'tt'))
        spec = importlib.util.spec_from_file_location('native', os.path.join(HERE, 'native.py'))
        n = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(n)
        n.install(type('A', (), {'tt': os.path.join(KIT, 'tt'), 'out': os.path.join(KIT, 'native'),
                                 'hatari': os.path.join(KIT, 'hatari')}))
    failed = 0
    tt = os.path.join(KIT, 'tt-zip' if g_zip else 'tt')
    q = lanes(tt, min(jobs, len(cases)))
    cases.sort(key=lambda c: -SLOW.get(c[0], 'native' in c[0]))     # (the long ones first)

    def one(c):
        d = q.get()
        t0 = time.time()
        try:
            return case(m, c, d) + (time.time() - t0,)
        finally:
            q.put(d)
    said, sys.stdout = sys.stdout, io.StringIO()                    # (run.py's own lines)
    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        for f in concurrent.futures.as_completed([ex.submit(one, c) for c in cases]):
            name, missing, got, took = f.result()
            print('%s %s (%.0f s)' % ('FAIL' if missing else 'PASS', name, took), file=said, flush=True)
            for e in missing:
                print('   missing: ' + e, file=said, flush=True)
            failed += bool(missing)
    sys.stdout = said
    while not q.empty():
        shutil.rmtree(q.get(), ignore_errors=True)
    print('%d failed' % failed if failed else 'all passed')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
