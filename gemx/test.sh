#!/bin/sh
# AESBuilder's tests on GemX (B10): each a script (AESB_SCRIPT) run under GEM (GEM.PRG /X, ended with AESBuilder),
# its trace checked for the lines it must have.  Run in the folder of AESBuilder.prg:  sh test.sh [WORKDIR]
# SPDX-License-Identifier: GPL-2.0-or-later
cd "$(dirname "$0")" || exit 1
ab="$PWD/AESBuilder.prg"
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

# the designer: drops, a property, a panel's child, saved
printf "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = 'Form1'\r\n  ClientHeight = 240\r\n  ClientWidth = 360\r\nend\r\n" > "$t/Form1.xfm"
case_ designer "open:$t/Form1.xfm;tool:TButton;dz:click:100,100;sel:Button1;prop:Caption=&OK;insp:Caption;tool:TPanel;dz:click:200,20;tool:TCheckBox;dz:click:210,30;obj:CheckBox1;cmd:Save;quit" \
    '~drop: Button1 at' "set: Caption = '&OK'" 'insp: Caption = &OK' '~drop: Panel1 at' '~drop: CheckBox1 at 8,8 in Panel1' \
    'saved: Form1.xfm' 'ended'
check designer-file grep -q "Caption = '&OK'" "$t/Form1.xfm"

# C++: a new project built with aesxcl-c++ (its header's __published section made from the form)
case_ cpp-project "newproject:$t/c1|Hello|c++;cmd:Build;waitbuild;quit" \
    'header: Unit1.h, 1 handlers' 'project: Hello, 4 files' 'build: ok, 0 warnings' 'ended'

# Run: built, then started (a GUI program, its own window), stopped when AESBuilder ends
case_ run "open:$t/p1/Hello.axproj;cmd:Run;waitbuild;wait:3000;quit" '~build: ok' 'run: no debugger' 'run: Hello' 'ended'

echo "PASS: $passed"
[ "$failed" = 0 ] && echo 'all passed' || echo "FAILED: $failed"
exit "$failed"
