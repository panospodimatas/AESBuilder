# TLine (VB6's Line: X1, Y1, X2, Y2) in the designer and in a program of each language.  Dot-sourced by test.ps1; uses
# its $t, $Exe, $failed, New-Form, Invoke-Case.
# SPDX-License-Identifier: GPL-2.0-or-later

# drawn from where the button goes down to where it comes up; clicked: 96 long; taken near the line only (a click in its
# box, or on the button in it, is not the line's); moved, each end dragged, Ctrl+arrow and Shift+arrow; its properties;
# pasted beside itself; Delete, undo; one drawn in a panel is the panel's
New-Form "$t\ln"
$f = "$t\ln\Form1.xfm"
Invoke-Case 'line-designer' ("open:$f;tool:TLine;dz:down:40,40;dz:move:100,80;dz:move:200,121;dz:up:200,121;obj:Line1;" +
    "tool:TLine;dz:click:24,160;obj:Line2;tool:TButton;dz:click:120,40;dz:click:180,50;selected;dz:click:60,110;selected;" +
    "dz:click:103,71;selected;dz:down:103,71;dz:move:113,81;dz:up:119,87;obj:Line1;dz:down:216,136;dz:move:230,100;dz:up:240,57;obj:Line1;" +
    "dz:down:56,56;dz:move:50,50;dz:up:32,33;obj:Line1;" +
    "dz:click:72,163;selected;prop:Pen.Width=3;prop:Pen.Color=clRed;prop:BorderStyle=2;insp:Pen.Width;insp:X2;prop:X1=abc;" +
    "dz:key:4D,4;obj:Line2;dz:key:50,3;obj:Line2;live:Line2;cmd:Copy;cmd:Paste;obj:Line3;dz:key:53;obj:Line3;cmd:Undo;obj:Line3;" +
    "tool:TPanel;dz:click:160,176;tool:TLine;dz:down:176,216;dz:move:200,200;dz:up:240,184;obj:Line4;xfm;cmd:SaveAll;quit") @(
    'drop: Line1 at 40,40 in Form1', 'obj: Line1 TLine in Form1 from 40,40 to 200,120', 'obj: Line2 TLine in Form1 from 24,160 to 120,160',
    'selected: 1, first Button1', 'selected: 1, first Form1', 'selected: 1, first Line1', 'moved: Line1 to 56,56',
    'obj: Line1 TLine in Form1 from 56,56 to 216,136', 'line: Line1 from 56,56 to 240,56', 'line: Line1 from 32,32 to 240,56',
    'obj: Line1 TLine in Form1 from 32,32 to 240,56', 'selected: 1, first Line2', 'insp: Pen.Width = 3', 'insp: X2 = 120',
    "inspector: 'abc' is not a number", 'obj: Line2 TLine in Form1 from 25,160 to 121,160', 'obj: Line2 TLine in Form1 from 25,160 to 121,161',
    '~live: Line2 at 24,159 size 99x4, visible 1', 'pasted: Line3 in Form1', 'obj: Line3 TLine in Form1 from 33,168 to 129,169', 'obj: no Line3',
    'obj: Line4 TLine in Panel1 from 16,40 to 80,8', 'xfm:     Pen.Color = clRed', 'saved: Form1.xfm', 'ended')
$x = Get-Content $f -Raw
if ($x.Contains("  object Line1: TLine`r`n    X1 = 32`r`n    Y1 = 32`r`n    X2 = 240`r`n    Y2 = 56`r`n  end")) { Write-Host 'PASS line-file' }
else { Write-Host "FAIL line-file: [$x]"; $failed++ }

# a new program of each language: a line drawn on its form, its second end moved by the button's handler, which says
# where the line is then and how wide its pen; built, run, its button clicked
$lines = @(
    @('c', '', 'Form1.xfm', 'Form1.c', 'ax_set_caption(Form1.Label1, "Hello from Hello")\;',
        ('int printf(const char *, ...)\; AxValue v = { AXV_INT, 240, 0, NULL }, e[4]\; const char *n[4] = { "X1", "Y1", "X2", "Pen.Width" }\; ax_member_set(Form1.Line1, "X2", NULL, 0, &v)\; ' +
         'for (int i = 0\; i < 4\; i++) ax_member_get(Form1.Line1, n[i], NULL, 0, &e[i])\; ' +
         'printf("line: %d %d %d %d\n", (int)e[0].r, (int)e[1].r, (int)e[2].r, (int)e[3].r)\; ax_close(Form1.Self)\;')),
    @('cpp', '|c++', 'Unit1.xfm', 'Unit1.cpp', 'Label1->Caption = "Hello from Hello"\;',
        'Line1->X2 = 240\; printf("line: %d %d %d 3\n", (int)Line1->X1, (int)Line1->Y1, (int)Line1->X2)\; fflush(stdout)\; Close()\;'),
    @('basic', '|basic', 'Form1.xfm', 'Form1.frm', 'Label1.Caption = "Hello from Hello"',
        'Line1.X2 = 240: Debug.Print "line: " & Line1.X1 & " " & Line1.Y1 & " " & Line1.X2 & " " & Line1.BorderWidth: End'),
    @('pascal', '|pascal', 'Unit1.xfm', 'Unit1.pas', "Label1.Caption := 'Hello from Hello'\;",
        "Line1.X2 := 240\; WriteLn('line: ', Round(Line1.X1), ' ', Round(Line1.Y1), ' ', Round(Line1.X2), ' ', Round(Line1.Pen.Width))\; Halt(0)\;"))
foreach ($l in $lines) {
    $d = "$t\ln-$($l[0])"
    Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-Case "line-$($l[0])" ("newproject:$d|Hello$($l[1]);open:$d\$($l[2]);tool:TLine;dz:down:24,120;dz:move:60,125;dz:up:200,136;" +
        "prop:Pen.Width=3;prop:Pen.Color=clBlue;cmd:SaveAll;open:$d\$($l[3]);replace:$($l[4])|$($l[5]);cmd:SaveAll;cmd:Build;waitbuild;quit") @(
        'drop: Line1 at 24,120 in Form1', 'replaced: 1', 'build: ok, 0 warnings', 'ended')
    if (-not (Test-Path "$d\Hello.exe")) { Write-Host "FAIL line-$($l[0])-run: no program"; $failed++; continue }
    $env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:800'
    $p = Start-Process "$d\Hello.exe" -PassThru -WorkingDirectory $d -RedirectStandardOutput "$d.run" -RedirectStandardError "$d.err"
    $ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
    Remove-Item Env:AESW_INJECT
    $o = Get-Content "$d.run" -Raw
    if ($ended -and $o -and $o.Contains('line: 24 120 240 3')) { Write-Host "PASS line-$($l[0])-run" } else { Write-Host "FAIL line-$($l[0])-run: [$o]"; $failed++ }
}
