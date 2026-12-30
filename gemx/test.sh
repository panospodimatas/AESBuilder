#!/bin/sh
# AESBuilder's tests on GemX (B10): each a script (AESB_SCRIPT) run under GEM (GEM.PRG /X, ended with AESBuilder),
# its trace checked for the lines it must have.  Run in the folder of AESBuilder.prg:  sh test.sh [WORKDIR]
# (AESB_PRG=/Applications/AESBuilder.axf/AESBuilder.prg: the installed one; B10d's cases then check it is)
# SPDX-License-Identifier: GPL-2.0-or-later
cd "$(dirname "$0")" || exit 1
ab="${AESB_PRG:-$PWD/AESBuilder.prg}"
t=${1:-/tmp/abtest}
rm -rf "$t" && mkdir -p "$t" || exit 1
gem=/System/GEM/libexec/GEM.PRG
failed=0 passed=0

# case NAME SCRIPT LINE...: the trace must hold each LINE (a leading ~: anywhere in a line)
case_() {
    name=$1 script=$2
    shift 2
    AESB_SCRIPT=$script timeout 240 "$gem" /X "$ab" > "$t/$name.out" 2> "$t/$name.err"
    bad=
    for want in "$@"; do
        case $want in
        "~"*) grep -qF -- "${want#\~}" "$t/$name.out" || bad="$bad | $want" ;;
        *) grep -qxF -- "$want" "$t/$name.out" || bad="$bad | $want" ;;
        esac
    done
    if [ -z "$bad" ]; then
        echo "PASS $name"; passed=$((passed + 1))
    else
        echo "FAIL $name:$bad"; grep -v '^GEM:' "$t/$name.out" | sed 's/^/    /'; failed=$((failed + 1))
    fi
}

check() {                               # check NAME CONDITION...
    name=$1
    shift
    if "$@"; then echo "PASS $name"; passed=$((passed + 1)); else echo "FAIL $name"; failed=$((failed + 1)); fi
}

# a new C project (a forms program), built with the system's aesxcl-cc
case_ new-project "newproject:$t/p1|Hello;state;cmd:Build;waitbuild;quit" \
    'project: Hello, 3 files' 'forms: 1 made as C in gen' 'build: started Hello' 'build: ok, 0 warnings' 'ended'
check new-project-gen grep -q 'typedef struct TForm1 {' "$t/p1/gen/Form1.h"
check new-project-elf sh -c "head -c 4 '$t/p1/Hello' | grep -q ELF"

# the program it built runs (a GUI program: still up after 4 s, then ended)
( cd "$t/p1" && timeout 4 "$gem" /X ./Hello > "$t/hello.out" 2>&1 ); code=$?
check hello-runs test "$code" = 124

# the Object Inspector's two tabs whole on the screen's own width, and narrow as an Atari's
case_ inspector-tabs "wait:1000;insptabs;leftpane:190;wait:500;insptabs;quit" \
    '~inspector tabs: both shown' 'inspector tabs: both shown, the search narrower' 'ended'
check inspector-tabs-whole sh -c "! grep -q 'cut off' '$t/inspector-tabs.out'"

# the designer: drops, a property, a panel's child, saved
printf "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = 'Form1'\r\n  ClientHeight = 240\r\n  ClientWidth = 360\r\nend\r\n" > "$t/Form1.xfm"
case_ designer "open:$t/Form1.xfm;tool:TButton;dz:click:100,100;sel:Button1;prop:Caption=&OK;insp:Caption;tool:TPanel;dz:click:200,20;tool:TCheckBox;dz:click:210,30;obj:CheckBox1;cmd:Save;quit" \
    '~drop: Button1 at' "set: Caption = '&OK'" 'insp: Caption = &OK' '~drop: Panel1 at' '~drop: CheckBox1 at 8,8 in Panel1' \
    'saved: Form1.xfm' 'ended'
check designer-file grep -q "Caption = '&OK'" "$t/Form1.xfm"

# a Pascal form: a frame on it kept as it is, gxPascal's own components in the Palette (a C form has them not), their unit
mkdir -p "$t/pf"
printf "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = 'Form1'\r\n  ClientHeight = 240\r\n  ClientWidth = 360\r\n  inline Part1: TPart\r\n    Left = 200\r\n    Top = 120\r\n    Width = 80\r\n    Height = 40\r\n    TabOrder = 0\r\n    inherited Edit1: TEdit [1]\r\n      Text = 'x'\r\n    end\r\n  end\r\nend\r\n" > "$t/pf/Unit1.xfm"
printf 'unit Unit1;\r\n\r\ninterface\r\n\r\nuses\r\n  SysUtils, Classes, Controls, Forms, Part;\r\n\r\ntype\r\n  TForm1 = class(TForm)\r\n  private\r\n  public\r\n  end;\r\n\r\nvar\r\n  Form1: TForm1;\r\n\r\nimplementation\r\n\r\n{$R *.xfm}\r\n\r\nend.\r\n' > "$t/pf/Unit1.pas"
case_ designer-pascal "open:$t/pf/Unit1.xfm;tool:TSpinEdit;dz:click:16,16;prop:MaxValue=9;tool:TDBNavigator;dz:click:16,48;tool:TDataSource;dz:click:16,80;sel:DBNavigator1;prop:DataSource=DataSource1;insp:DataSource;sel:Edit1;prop:Name=Mine;obj:Edit1;cmd:Save;open:$t/Form1.xfm;tool:TSpinEdit;quit" \
    '~drop: SpinEdit1 at 16,16' '~drop: DBNavigator1 at 16,48' '~drop: DataSource1 at' 'insp: DataSource = DataSource1' \
    '~a control of the frame' '~obj: Edit1 TEdit in Part1' 'saved: Unit1.xfm' 'palette: no TSpinEdit' 'ended'
check designer-pascal-form grep -q 'inherited Edit1: TEdit \[1\]' "$t/pf/Unit1.xfm"
check designer-pascal-frame grep -q '  inline Part1: TPart' "$t/pf/Unit1.xfm"
check designer-pascal-unit sh -c "grep -q 'Part, .*Spin' '$t/pf/Unit1.pas' && grep -q '    DataSource1: TDataSource;' '$t/pf/Unit1.pas'"

# ---- B10b: the code editor (TCodeEdit: the system's libaxcode, Scintilla drawn by AESXCL in the control) ----
project() {                             # project DIR [broken]: Hello.axproj and its main.c, 12 lines and a last newline
    # (0, not NULL: a disk's aesxcl.h before AES-X's of 2026-12-11 has no <stddef.h>, and musl's stdint.h no NULL)
    rm -rf "$1" && mkdir -p "$1" || return 1
    printf '; AESBuilder project\nname = Hello\noutput = Hello.exe\ncflags = -O1 -Wall\ngui = 1\nfile = main.c\n' > "$1/Hello.axproj"
    run='    ax_run();'
    [ -n "$2" ] && run='    ax_run(f, undefined_name);'
    printf '%s\n' '#include "aesxcl.h"' '' 'int main(int argc, char **argv)' '{' '    if (ax_init(argc, argv))' \
        '        return 1;' '    AxControl *f = ax_create(AX_FORM, 0, "Form1");' '    ax_set_caption(f, "Hello");' "$run" \
        '    ax_done();' '    return 0;' '}' > "$1/main.c"
}

# a file opened, its colours (C's lexer: a preprocessor line 9, a keyword 5, a string 6), typed into, undone, redone,
# saved
project "$t/e1"
case_ edit "open:$t/e1/main.c;line;style;goto:11,5;style;goto:8,24;style;goto:5,5;type:/* x */;line;state;cmd:Undo;line;cmd:Redo;cmd:Save;quit" \
    'open: main.c, 13 lines' 'line: 1 [#include "aesxcl.h"]' 'style: 9' 'style: 5' 'style: 6' \
    'line: 5 [    /* x */if (ax_init(argc, argv))]' '~shown main.c 5:12 *, modified 1' 'line: 5 [    if (ax_init(argc, argv))]' \
    'saved: main.c' 'ended'
check edit-file grep -qF '    /* x */if (ax_init(argc, argv))' "$t/e1/main.c"

# completion (B10b: Scintilla's list and call tip drawn by AESXCL on GemX): a list shown, two rows down (SCI_LINEDOWN,
# as Down sends it), completed; a call tip shown, then cancelled (SCI_CANCEL: Escape's)
project "$t/e3"
case_ complete "open:$t/e3/main.c;goto:10,5;complist:ax_done,ax_init,ax_run;autoc;sci:2300;sci:2300;autoc;autocomplete;autoc;line;calltip:ax_run(void);autoc;sci:2325;autoc;cmd:Save;quit" \
    'autoc: list 1, row 0, tip 0' 'autoc: list 1, row 2, tip 0' 'autoc: list 0, row -1, tip 0' 'line: 10 [    ax_runax_done();]' \
    'autoc: list 0, row -1, tip 1' 'autoc: list 0, row -1, tip 0' 'saved: main.c' 'ended'

# an error: the build fails, the editor shows its line; the text fixed, built again
project "$t/e2" broken
case_ errors "open:$t/e2/Hello.axproj;cmd:Build;waitbuild;state;replace:f, undefined_name|;state;cmd:Build;waitbuild;quit" \
    'build: failed, 1 errors, 0 warnings' 'goto: main.c 9:15' \
    'state: project Hello, 1 files, 1 pages, shown main.c 9:15, modified 0' 'replaced: 1' \
    '~shown main.c 9:12 *, modified 1' 'saved: main.c' 'build: ok, 0 warnings' 'ended'

# Alt+F12: the form as its text (the .xfm's colours), changed there, back to the form
mkdir -p "$t/f3"
printf "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = 'Form1'\r\n  ClientHeight = 240\r\n  ClientWidth = 360\r\nend\r\n" > "$t/f3/Form1.xfm"
case_ form-text "open:$t/f3/Form1.xfm;cmd:ToggleForm;state;replace:'Form1'|'Hello';cmd:ToggleForm;state;insp:Caption;quit" \
    'view: Form1.xfm as text' 'state: project -, 0 files, 1 pages, shown Form1.xfm 1:1, modified 0' 'replaced: 1' \
    'saved: Form1.xfm' 'view: Form1.xfm as form' 'insp: Caption = Hello' 'ended'

# the designer names handlers: a double click makes a stub in Form1.c and shows its body, the Events share one; built
case_ stubs "newproject:$t/p7|Hello;open:$t/p7/Form1.xfm;sel:Label1;dz:dbl;state;open:$t/p7/Form1.xfm;sel:Label1;prop:OnDblClick=Button1Click;state;cmd:Build;waitbuild;quit" \
    'handler: Label1.OnClick = Label1Click' 'stub: Form1_Label1Click made in Form1.c, line 10' \
    '~shown Form1.c 12:5 *' 'set: OnDblClick = Button1Click' 'stub: Form1_Button1Click there in Form1.c, line 5' \
    'saved: Form1.c' 'saved: Form1.xfm' 'build: ok, 0 warnings' 'ended'

# C++ handlers: TForm1::Label1Click's stub in Unit1.cpp (the caret in its body), a key press's parameters, the header
# following (__published), the unit's page; built
case_ cpp-stubs "newproject:$t/c2|Hello|c++;open:$t/c2/Unit1.xfm;sel:Label1;dz:dbl;line;open:$t/c2/Unit1.xfm;tool:TEdit;dz:click:24,50;prop:OnKeyPress=Edit1KeyPress;open:$t/c2/Unit1.xfm;sel:Button1;dz:dbl;state;open:$t/c2/Unit1.h;state;cmd:ToggleUnit;state;cmd:Build;waitbuild;quit" \
    'header: Unit1.h, 2 handlers' 'stub: TForm1::Label1Click made in Unit1.cpp, line 22' 'goto: Unit1.cpp 24:5' \
    'line: 24 [    ]' 'drop: Edit1 at 24,48 in Form1' 'stub: TForm1::Edit1KeyPress made in Unit1.cpp, line 27' \
    'stub: TForm1::Button1Click there in Unit1.cpp, line 17' \
    'state: project Hello, 4 files, 2 pages, shown Unit1.cpp 19:5 *, modified 2' 'open: Unit1.h, 26 lines' \
    '~shown Unit1.h 1:1' 'toggle: Design' 'saved: Unit1.xfm' 'saved: Unit1.cpp' 'build: ok, 0 warnings' 'ended'
check cpp-stubs-header grep -qF '    void __fastcall Edit1KeyPress(TObject *Sender, WideChar &Key);' "$t/c2/Unit1.h"

# C++: a new project built with aesxcl-c++ (its header's __published section made from the form)
case_ cpp-project "newproject:$t/c1|Hello|c++;cmd:Build;waitbuild;quit" \
    'header: Unit1.h, 1 handlers' 'project: Hello, 4 files' 'build: ok, 0 warnings' 'ended'

# Run: built, then started (a GUI program, its own window), stopped when AESBuilder ends
case_ run "open:$t/p1/Hello.axproj;cmd:Run;waitbuild;wait:3000;quit" '~build: ok' 'run: no debugger' 'run: Hello' 'ended'

# B10e: Windows x64 cross-built on GemX (the system's windows-x64 kit, tools\stage-gemx-kits.ps1's): a C and a C++
# forms project, each a static PE for x86-64 (llvm-objdump -f) with the AES's font beside it; only where the kit is
kits=${AESB_TARGETS:-/System/share/aesxcl/targets}
if [ -f "$kits/windows-x64.ini" ]; then
    case_ win-c "newproject:$t/w1|Hello;platform:windows-x64;cmd:Build;waitbuild;quit" \
        'platform: windows-x64' 'build: started windows-x64/Debug/Hello.exe' 'build: ok, 0 warnings' 'ended'
    check win-c-pe sh -c "llvm-objdump -f '$t/w1/windows-x64/Debug/Hello.exe' | grep -q coff-x86-64"
    check win-c-font test -f "$t/w1/windows-x64/Debug/fonts/UNIFONT.OTF"
    case_ win-cpp "newproject:$t/w2|Hello|c++;platform:windows-x64;cmd:Build;waitbuild;quit" \
        'platform: windows-x64' 'build: ok, 0 warnings' 'ended'
    check win-cpp-pe sh -c "llvm-objdump -f '$t/w2/windows-x64/Debug/Hello.exe' | grep -q coff-x86-64"
fi

# B10e: Run on a Windows machine (kind pe: its ssh runs cmd.exe) -- ssh and scp here stand-ins that log what they are
# asked (a test folder of targets): the folder made with cmd's mkdir, the program and aesbrun.cmd sent (a forms
# program's fonts too, scp -r), aesbrun.cmd run (" gui": a forms program, on the person's desktop); Program Reset
# ends it there with taskkill
if [ -f "$kits/windows-x64.ini" ]; then
    wt="$t/win-targets"
    rm -rf "$wt" "$t/wr"
    mkdir -p "$wt" "$t/wr"
    sed "s|\${here}|$kits/windows-x64|g" "$kits/windows-x64.ini" > "$wt/windows-x64.ini"
    printf '#!/bin/sh\necho "ssh $*" >> "%s/calls.log"\ncase "$*" in *aesbrun.cmd*) echo hello from the target; [ -f "%s/long" ] && { echo still running; sleep 30; }; exit 3;; esac\nexit 0\n' \
        "$wt" "$wt" > "$wt/ssh"
    printf '#!/bin/sh\necho "scp $*" >> "%s/calls.log"\nexit 0\n' "$wt" > "$wt/scp"
    chmod +x "$wt/ssh" "$wt/scp"
    printf 'host = win.example\nuser = pat\nport = 2200\nkey = /k/id test\ndir = ab test\nssh = %s/ssh\nscp = %s/scp\n' "$wt" "$wt" \
        > "$wt/windows-x64.remote"
    printf 'name = Hello\noutput = Hello.exe\ncflags = -O1 -Wall\ngui = 0\nfile = main.c\n' > "$t/wr/Hello.axproj"
    printf 'int main(void) { return 0; }\n' > "$t/wr/main.c"
    export AESB_TARGETS="$wt"
    o='-o BatchMode=yes -o ConnectTimeout=15'
    case_ win-run "open:$t/wr/Hello.axproj;platform:windows-x64;cmd:RunNoDebug;waitbuild;wait:3000;quit" \
        'build: ok, 0 warnings' 'run: Hello.exe on windows-x64, pat@win.example' 'remote: hello from the target' \
        'run: ended, 3' 'ended'
    d="$t/wr/windows-x64/Debug"
    printf '%s\n' "ssh $o -p 2200 -i /k/id test pat@win.example if not exist \"ab test\" mkdir \"ab test\"" \
        "scp $o -P 2200 -i /k/id test $d/Hello.exe $d/aesbrun.cmd pat@win.example:ab test/" \
        "ssh $o -p 2200 -i /k/id test pat@win.example call \"ab test\\aesbrun.cmd\" Hello.exe" > "$t/win-want.log"
    check win-run-commands cmp -s "$wt/calls.log" "$t/win-want.log"
    check win-run-helper sh -c "grep -q 'schtasks /create' '$d/aesbrun.cmd' && [ \"\$(head -c 11 '$d/aesbrun.cmd' | od -An -c | tr -d ' ')\" = '@echooff\\r\\n' ]"
    rm -f "$wt/calls.log"
    : > "$wt/long"
    case_ win-run-reset "open:$t/wr/Hello.axproj;platform:windows-x64;cmd:RunNoDebug;waitbuild;wait:2500;cmd:Stop;wait:1500;quit" \
        'remote: still running' 'run: reset' '~run: ended' 'ended'
    check win-run-reset-taskkill grep -qF "pat@win.example taskkill /f /im \"Hello.exe\" >nul 2>&1 & schtasks /delete /f /tn \"AESBuilder Hello\" >nul 2>&1" "$wt/calls.log"
    rm -f "$wt/long" "$wt/calls.log"
    case_ win-run-forms "newproject:$t/wf|Hello;platform:windows-x64;cmd:RunNoDebug;waitbuild;wait:3000;quit" \
        'build: ok, 0 warnings' 'build: 1 beside the program' 'run: Hello.exe on windows-x64, pat@win.example' 'ended'
    d="$t/wf/windows-x64/Debug"
    check win-run-forms-commands sh -c "sed -n 2p '$wt/calls.log' | grep -qxF 'scp -r $o -P 2200 -i /k/id test $d/Hello.exe $d/aesbrun.cmd $d/fonts pat@win.example:ab test/' && sed -n 3p '$wt/calls.log' | grep -q 'aesbrun.cmd\" Hello.exe gui\$'"
    unset AESB_TARGETS
fi

# B10e: and on a real Windows machine (AESB_WIN_REMOTE: its windows-x64.remote, put in ~/Developer/Targets for the
# case; its OpenSSH server's key-only): a console program's output and exit code, a forms program on the desktop
if [ -n "$AESB_WIN_REMOTE" ] && [ -f "$kits/windows-x64.ini" ]; then
    mkdir -p "$HOME/Developer/Targets"
    cp "$AESB_WIN_REMOTE" "$HOME/Developer/Targets/windows-x64.remote"
    printf '#include <stdio.h>\nint main(void) { printf("hello from Windows\\n"); return 3; }\n' > "$t/wr/main.c"
    case_ win-real "open:$t/wr/Hello.axproj;platform:windows-x64;cmd:RunNoDebug;waitbuild;wait:8000;quit" \
        'build: ok, 0 warnings' 'remote: hello from Windows' 'run: ended, 3' 'ended'
    rm -rf "$t/wrf"
    case_ win-real-forms "newproject:$t/wrf|Hello;platform:windows-x64;cmd:RunNoDebug;waitbuild;wait:10000;quit" \
        'build: 1 beside the program' 'remote: Hello.exe started on the desktop' 'ended'
    check win-real-forms-running sh -c "! grep -q '^run: ended' '$t/win-real-forms.out'"
    rm -f "$HOME/Developer/Targets/windows-x64.remote"
fi

# B10e: a forms program built here for Linux x64 run on a Linux machine (AESB_LINUX_REMOTE: its NAME.remote, put in
# ~/Developer/Targets for the case): AESXCL's library and fonts sent with it (scp -r, / paths), the program still
# running when AESBuilder ends (no "run: ended" before: it would be a failed copy or start)
if [ -n "$AESB_LINUX_REMOTE" ] && [ -f "$kits/linux-x64.ini" ]; then
    mkdir -p "$HOME/Developer/Targets"
    cp "$AESB_LINUX_REMOTE" "$HOME/Developer/Targets/linux-x64.remote"
    case_ run-linux "newproject:$t/l1|Hello;platform:linux-x64;cmd:RunNoDebug;waitbuild;wait:15000;quit" \
        'build: ok, 0 warnings' 'build: 2 beside the program' '~run: Hello on linux-x64, ' 'ended'
    check run-linux-running sh -c "! grep -q '^run: ended' '$t/run-linux.out'"
    rm -f "$HOME/Developer/Targets/linux-x64.remote"
fi

# B10e: Run over SSH from GemX -- GemX's own ssh and scp, to this machine itself (127.0.0.1) with a key that logs in
# here (AESB_SSH_KEY): a test target, gemx-self (the system's cc, kind elf) with its machine in gemx-self.remote; the
# program copied into a folder with a space in its name, run there, its output in the Messages, its exit code; Program
# Reset ends one still running (and what its ssh started there)
if [ -n "$AESB_SSH_KEY" ]; then
    st="$t/ssh-targets" sd="/tmp/ab ssh test"
    rm -rf "$st" "$sd"
    mkdir -p "$st" "$t/sr"
    printf 'title = GemX here\nkind = elf\ncc = cc\ncxx = c++\ncflags =\ncxxflags =\nldflags =\nlibs =\nsuffix =\nneeds = /System/bin/ssh\n' \
        > "$st/gemx-self.ini"
    printf 'host = 127.0.0.1\nuser = %s\nkey = %s\ndir = %s\noptions = -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR\n' \
        "$(id -un)" "$AESB_SSH_KEY" "$sd" > "$st/gemx-self.remote"
    printf 'name = Hello\noutput = Hello\ncflags = -O1 -Wall\ngui = 0\nfile = main.c\n' > "$t/sr/Hello.axproj"
    printf '#include <stdio.h>\n#include <stdlib.h>\n#include <unistd.h>\nint main(void)\n{\n    printf("hello from %%s\\n", getenv("SSH_CONNECTION") ? "ssh" : "here");\n    fflush(stdout);\n    if (access("long", F_OK) == 0) { printf("still running\\n"); fflush(stdout); sleep(30); }\n    return 3;\n}\n' \
        > "$t/sr/main.c"
    export AESB_TARGETS="$st"
    case_ run-ssh "open:$t/sr/Hello.axproj;platform:gemx-self;cmd:RunNoDebug;waitbuild;wait:4000;quit" \
        'build: ok, 0 warnings' "run: Hello on gemx-self, $(id -un)@127.0.0.1" 'remote: hello from ssh' 'run: ended, 3' 'ended'
    check run-ssh-copied test -x "$sd/Hello"
    : > "$sd/long"
    case_ run-ssh-reset "open:$t/sr/Hello.axproj;platform:gemx-self;cmd:RunNoDebug;waitbuild;wait:3000;cmd:Stop;wait:2000;quit" \
        'remote: still running' 'run: reset' '~run: ended' 'ended'
    sleep 1
    check run-ssh-reset-gone sh -c "! cat /proc/[0-9]*/cmdline 2>/dev/null | tr '\\000' '\\n' | grep -qx '[.]/Hello'"
    unset AESB_TARGETS
    rm -rf "$sd"
fi

# B10d: the installed bundle -- the system's kits (no targets folder beside it) and the person's machines in
# ~/Developer/Targets (a NAME.remote read over the target's .ini: here the kits' folder given by AESB_TARGETS)
case "$ab" in
/Applications/*)
    case_ installed "quit" 'targets: /System/share/aesxcl/targets, remotes '"$HOME"'/Developer/Targets' 'ended'
    mkdir -p "$t/kits" "$HOME/Developer/Targets"
    printf 'title = Linux x64\nkind = elf\nhost = ini.example\n' > "$t/kits/linux-x64.ini"
    printf 'host = remote.example\nuser = gate\n' > "$HOME/Developer/Targets/linux-x64.remote"
    export AESB_TARGETS="$t/kits"
    case_ remote "target:linux-x64:host;target:linux-x64:user;target:linux-x64:title;quit" \
        'target: linux-x64 host = remote.example' 'target: linux-x64 user = gate' 'target: linux-x64 title = Linux x64' 'ended'
    unset AESB_TARGETS
    rm -f "$HOME/Developer/Targets/linux-x64.remote"
    ;;
esac

echo "PASS: $passed"
[ "$failed" = 0 ] && echo 'all passed' || echo "FAILED: $failed"
exit "$failed"
