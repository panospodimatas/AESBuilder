# AESBuilder's tests: out\aesbuilder.exe driven by AESB_SCRIPT (its own steps, src\script.c) and AESW_INJECT (the
# AES shell's: keys as a user types them), its trace on stdout checked line by line.  Run after build.ps1.
# The projects are made in out\t\; Hello.exe started by Run is ended by the test.
#   .\tests\test.ps1 [-Exe <an AESBuilder.exe: the bundle's, tests\dist.ps1>]
param([string]$Exe = '')
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out'
$t = Join-Path $out 't'
if (-not $Exe) { $Exe = "$out\aesbuilder.exe" }
$failed = 0

. "$PSScriptRoot\common.ps1"             # Invoke-Case

function New-Project($dir, $main)
{
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $dir | Out-Null
    Set-Content "$dir\Hello.axproj" "; AESBuilder project`r`nname = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 1`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$dir\main.c" $main.Replace("`r`n", "`n").Replace("`n", "`r`n") -NoNewline -Encoding ascii
}

New-Item -ItemType Directory -Force $t | Out-Null
$env:AESB_SETTINGS = "$t\AESBUILD.INF"   # (B14c: the tests' own settings, never the person's)
Remove-Item $env:AESB_SETTINGS -ErrorAction SilentlyContinue

# xfm.c: Delphi's text forms read and written
$d = & "$out\xfmtest.exe" | Out-String
if ($LASTEXITCODE -eq 0 -and $d.Contains('all passed')) { Write-Host 'PASS xfm' } else { Write-Host 'FAIL xfm'; Write-Host $d; $failed++ }
$good = @'
#include "aesxcl.h"

int main(int argc, char **argv)
{
    if (ax_init(argc, argv))
        return 1;
    AxControl *f = ax_create(AX_FORM, NULL, "Form1");
    ax_set_caption(f, "Hello");
    ax_run();
    ax_done();
    return 0;
}
'@

# a project opened, built: its program made
New-Project "$t\p1" $good
Invoke-Case 'build' "open:$t\p1\Hello.axproj;state;cmd:Build;waitbuild;state;quit" @(
    'project: Hello, 1 files', 'open: main.c, 12 lines', 'build: started Hello.exe', 'build: ok, 0 warnings',
    'state: project Hello, 1 files, 1 pages, shown main.c 1:1, modified 0', 'ended')
if (Test-Path "$t\p1\Hello.exe") { Write-Host 'PASS build-output' } else { Write-Host 'FAIL build-output'; $failed++ }

# an error: the build fails, the editor shows the error's line; the text fixed, built again and run
New-Project "$t\p2" ($good.Replace('    ax_run();', '    ax_run(f, undefined_name);'))
Invoke-Case 'errors' "open:$t\p2\Hello.axproj;cmd:Build;waitbuild;state;replace:f, undefined_name|;state;cmd:Run;waitbuild;wait:1500;state;quit" @(
    'build: failed, 1 errors, 0 warnings', 'goto: main.c 9:15',
    'state: project Hello, 1 files, 1 pages, shown main.c 9:15, modified 0', 'replaced: 1',
    '~shown main.c 9:12 *, modified 1', 'saved: main.c', 'build: ok, 0 warnings', 'debug: started Hello.exe', 'ended')

# the keys from inside the editor (Scintilla's window): a space typed, then F9 (Run: saved, built, run) and Ctrl+S
New-Project "$t\p3" $good
Invoke-Case 'keys' "open:$t\p3\Hello.axproj;wait:3500;state;wait:4000;state;quit" @(
    'command: Run', 'saved: main.c', 'build: ok, 0 warnings', 'debug: started Hello.exe', 'command: Save',
    '~shown main.c 1:3, modified 0', 'ended') 'wait:1800;ntype: ;nkey:78,0,4300;wait:4000;ntype:x;nkey:53,4,1F13'

# a changed file when AESBuilder closes: the alert (Windows's message box) asks; Save chosen, the file is saved
New-Project "$t\p4" $good
Invoke-Case 'ask-save' "open:$t\p4\main.c;type:/* changed */;quit" @(
    'open: main.c, 12 lines', 'ask save: main.c -> 1', 'saved: main.c', 'close query: 1', 'ended') 'dlgshot:ask-save.png;dlg:6'
if ((Get-Content "$t\p4\main.c" -TotalCount 1).StartsWith('/* changed */')) { Write-Host 'PASS ask-save-file' } else { Write-Host 'FAIL ask-save-file'; $failed++ }

# ---- B3: the form designer ----
function New-Form($dir)
{
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $dir | Out-Null
    Set-Content "$dir\Form1.xfm" "object Form1: TForm1`r`n  Left = 0`r`n  Top = 0`r`n  Caption = 'Form1'`r`n  ClientHeight = 240`r`n  ClientWidth = 360`r`nend`r`n" -NoNewline -Encoding ascii
}

# drop, move, size (a grip), drop into a panel, properties and their errors, a double click (the handler's name),
# copy and paste into a panel, Delete, undo, redo, a page control's new page and a drop onto it, saved
New-Form "$t\f1"
$s = "open:$t\f1\Form1.xfm;tool:TButton;dz:click:100,100;dz:down:110,110;dz:move:150,140;dz:up:150,140;" +
     "dz:down:216,158;dz:move:230,165;dz:move:240,170;dz:up:240,170;tool:TPanel;dz:click:200,20;tool:TCheckBox;dz:click:210,30;" +
     "obj:CheckBox1;sel:Button1;prop:Caption=&OK;prop:Default=True;insp:Caption;dz:dbl;open:$t\f1\Form1.xfm;insp:OnClick;" +
     "prop:Name=1bad;prop:Left=abc;prop:Align=alWrong;sel:Panel1;cmd:Copy;cmd:Paste;obj:Panel2;obj:CheckBox2;" +
     "dz:key:53;obj:Panel2;cmd:Undo;obj:Panel2;cmd:Redo;obj:Panel2;tool:TPageControl;dz:click:16,176;cmd:NewPage;" +
     "tool:TLabel;dz:click:40,224;state;cmd:SaveAll;quit"
Invoke-Case 'designer' $s @(
    '~open: Form1.xfm, the form Form1 with 0 components, its client at 311,', 'drop: Button1 at 104,104 in Form1',
    'moved: Button1 to 144,136', 'sized: Button1 to 144,136 96x40', 'drop: Panel1 at 200,24 in Form1',
    'drop: CheckBox1 at 8,8 in Panel1', 'obj: CheckBox1 TCheckBox in Panel1 at 8,8 size 97x17', "set: Caption = '&OK'",
    'set: Default = True', 'insp: Caption = &OK', 'handler: Button1.OnClick = Button1Click', 'insp: OnClick = Button1Click',
    "inspector: '1bad' is not a valid component name", "inspector: 'abc' is not a number",
    "inspector: 'alWrong' is not a value of Align", 'pasted: Panel2 in Panel1',
    'obj: Panel2 TPanel in Panel1 at 200,24 size 185x41', 'obj: CheckBox2 TCheckBox in Panel2 at 8,8 size 97x17',
    'deleted: Panel2', 'obj: no Panel2', 'undo: 9 left', 'redo: 0 left', 'drop: PageControl1 at 16,176 in Form1',
    'page: TabSheet1 in PageControl1', '~in TabSheet1', 'saved: Form1.xfm', 'ended')
$f = Get-Content "$t\f1\Form1.xfm" -Raw
$want = @('OnClick = Button1Click', "Caption = '&OK'", 'object TabSheet1: TTabSheet', 'object Label1: TLabel', 'Width = 96')
$bad = @($want | Where-Object { -not $f.Contains($_) })
if (-not $bad.Count -and -not $f.Contains('Panel2')) { Write-Host 'PASS designer-file' } else { Write-Host "FAIL designer-file: $($bad -join ', ')"; $failed++ }

# (the form's client's place, from the case above: under the designed form's title, as high as the screen's scale has
# it -- 98 at 100 %, 102 at 125 %)
$cy = [int][regex]::Match((Get-Content "$t\designer.out" -Raw), 'its client at 311,(\d+)').Groups[1].Value; $dy = $cy - 98
if ($cy -lt 90 -or $cy -gt 130) { Write-Host "FAIL designer-client: at 311,$cy"; $failed++ }

# the real mouse on the overlay (the AES shell's clicks): a drop, a drag, Delete (the overlay has the keys), undo
New-Form "$t\f2"
Invoke-Case 'designer-mouse' "open:$t\f2\Form1.xfm;tool:TButton;wait:11000;obj:Button1;cmd:Save;quit" @(
    'drop: Button1 at 64,152 in Form1', 'moved: Button1 to 104,176', 'deleted: Button1', 'undo: 2 left',
    'obj: Button1 TButton in Form1 at 104,176 size 75x25', 'saved: Form1.xfm', 'ended') "wait:2200;clickw:371,$(248 + $dy);wait:600;downw:412,$(262 + $dy);wait:250;movew:432,$(274 + $dy);wait:250;movew:452,$(286 + $dy);wait:400;upw:452,$(286 + $dy);wait:800;key:5300;wait:600;key:2C1A,4"

# Alt+F12: the form as its text (Scintilla, .xfm colours), changed there, back to the form
New-Form "$t\f3"
Invoke-Case 'form-text' "open:$t\f3\Form1.xfm;cmd:ToggleForm;state;replace:'Form1'|'Hello';cmd:ToggleForm;state;insp:Caption;quit" @(
    'view: Form1.xfm as text', 'state: project -, 0 files, 1 pages, shown Form1.xfm 1:1, modified 0', 'replaced: 1',
    'saved: Form1.xfm', 'view: Form1.xfm as form', 'insp: Caption = Hello', 'ended')
# Delphi's own text form (.dfm) opens in the designer too
New-Item -ItemType Directory -Force "$t\f4" | Out-Null
Set-Content "$t\f4\Unit1.dfm" "object Form1: TForm1`r`n  Caption = 'From Delphi'`r`n  ClientHeight = 200`r`n  ClientWidth = 300`r`n  object Button1: TButton`r`n    Left = 8`r`n    Top = 8`r`n    Width = 75`r`n    Height = 25`r`n    Caption = 'OK'`r`n    TabOrder = 0`r`n  end`r`nend`r`n" -NoNewline -Encoding ascii
Invoke-Case 'delphi-dfm' "open:$t\f4\Unit1.dfm;insp:Caption;quit" @(
    "open: Unit1.dfm, the form Form1 with 1 components, its client at 311,$cy", 'insp: Caption = From Delphi', 'ended')

# fonts and colours (A6b): a button's bold 12 pt, an edit's ground and ink and its TextHint, a check box's font
# name, the form's Color; ParentFont = False written beside an own font, as Delphi does; a colour that is not one
# refused; the .xfm saved, the form built as C (each set by its name)
Remove-Item "$t\f5" -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item "$root\tests\forms" "$t\f5" -Recurse
Invoke-Case 'designer-fonts' ("open:$t\f5\Hello.axproj;open:$t\f5\Form1.xfm;sel:Button1;prop:Font.Style=[fsBold];prop:Font.Size=12;" +
    "insp:ParentFont;sel:Edit1;prop:Color=clYellow;prop:Font.Color=`$000000FF;prop:TextHint=Type here;prop:Color=pink;insp:Color;" +
    "sel:CheckBox1;prop:Font.Name=Consolas;sel:Form1;prop:Color=clInfoBk;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    'set: Font.Style = [fsBold]', 'set: Font.Size = 12', 'insp: ParentFont = False', 'set: Color = clYellow',
    'set: Font.Color = $000000FF', "set: TextHint = 'Type here'",
    "inspector: 'pink' is not a colour (clRed, clBtnFace ... or `$00BBGGRR)", 'insp: Color = clYellow',
    "set: Font.Name = 'Consolas'", 'set: Color = clInfoBk', 'saved: Form1.xfm', 'build: ok, 0 warnings', 'ended')
$f = Get-Content "$t\f5\Form1.xfm" -Raw
$g = Get-Content "$t\f5\gen\Form1_xfm.c" -Raw -ErrorAction SilentlyContinue
$want = @("Color = clYellow`r`n    Font.Color = `$000000FF`r`n    ParentFont = False`r`n    TextHint = 'Type here'", "Font.Style = [fsBold]",
    "Font.Size = 12", "Font.Name = 'Consolas'", "  Color = clInfoBk")
$bad = @($want | Where-Object { -not $f.Contains($_) })
if (-not $bad.Count -and $g -and $g.Contains('ax_member_set(Form1.Button1, "Font.Style", NULL, 0, &v)')) { Write-Host 'PASS designer-fonts-file' }
else { Write-Host "FAIL designer-fonts-file: $($bad -join ' | ')"; $failed++ }

. "$PSScriptRoot\pascalctls.ps1"         # frames, and gxPascal's units' components
. "$PSScriptRoot\drawn.ps1"              # the components seen on the designer's form, in the window's picture
. "$PSScriptRoot\lines.ps1"              # TLine: the designer, a program of each language

# ---- B4: forms as C ----
# a new project (a forms program: main.c, Form1.xfm, Form1.c), built: its form made as C in gen
Remove-Item "$t\p5" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'new-project' "newproject:$t\p5|Hello;state;cmd:Build;waitbuild;quit" @(
    'project: Hello, 3 files', 'open: main.c, 13 lines', 'forms: 1 made as C in gen', 'build: ok, 0 warnings', 'ended')
$h = Get-Content "$t\p5\gen\Form1.h" -Raw -ErrorAction SilentlyContinue
if ($h -and $h.Contains('typedef struct TForm1 {') -and $h.Contains('void Form1_Button1Click(AxControl *Sender, void *data);') -and
    (Test-Path "$t\p5\Hello.exe")) { Write-Host 'PASS new-project-gen' } else { Write-Host 'FAIL new-project-gen'; $failed++ }
# in a folder whose name has a space: cmd.exe runs the SDK's .cmd files, and the gen folder is on their line
Remove-Item "$t\my files" -Recurse -Force -ErrorAction SilentlyContinue
foreach ($l in @('c', ''), @('cpp', '|c++'), @('basic', '|basic'), @('pascal', '|pascal')) {
    Invoke-Case "spaces-$($l[0])" "newproject:$t\my files\a $($l[0])|Hello$($l[1]);cmd:Build;waitbuild;quit" @('build: ok, 0 warnings', 'ended')
}
if (Test-Path "$(Split-Path -Parent $Exe)\targets\web\emsdk") {       # (the web's compiler has that folder before its sources)
    Invoke-Case 'spaces-web' "open:$t\my files\a c\Hello.axproj;platform:web;cmd:Build;waitbuild;quit" @('platform: web', 'build: ok, 0 warnings', 'ended') -timeout 110000
} else { Write-Host 'SKIP spaces-web (no targets\web)' }
# ---- B14c: the editor's font and colour scheme, AESBuilder's settings (AESBUILD.INF) ----
# set, applied to the open editor (its Font), kept; read again by the next start; the Options dialog shows them
# (Escape: nothing changed) and keeps them (Enter: OK)
Invoke-Case 'options-set' "open:$t\p5\main.c;setting:editor.font=Courier New;setting:editor.size=12;setting:editor.colors=night;codefont;savesettings;quit" @(
    'setting: editor.font set', 'setting: editor.colors set', 'codefont: Courier New 12, colors night', 'settings: kept', 'ended')
Invoke-Case 'options-kept' "open:$t\p5\main.c;codefont;quit" @('codefont: Courier New 12, colors night', 'ended')
Invoke-Case 'options-cancel' "cmd:Options;wait:6000;quit" @('command: Options', 'options: cancelled', 'ended') 'wait:3000;key:011B;wait:500'
if ((Get-Content "$t\options-cancel.out") -match '^options: font') { Write-Host 'FAIL options-cancel-kept'; $failed++ } else { Write-Host 'PASS options-cancel-kept' }
Invoke-Case 'options-ok' "cmd:Options;wait:6000;quit" @('command: Options', 'options: font Courier New 12, colors night', 'ended') 'wait:3000;clickw:280,274;wait:500'
Remove-Item $env:AESB_SETTINGS -ErrorAction SilentlyContinue


# a designed form's program (tests\forms): built, then run and its button clicked; its own output says what the
# form holds (a quoted and a Greek text, a check box, a label in a panel)
Remove-Item "$t\p6" -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item "$root\tests\forms" "$t\p6" -Recurse
Invoke-Case 'form-program-build' "open:$t\p6\Hello.axproj;cmd:Build;waitbuild;quit" @('forms: 1 made as C in gen', 'build: ok, 0 warnings', 'ended')
$env:AESW_INJECT = 'wait:1200;clickw:64,78;wait:800'
$p = Start-Process "$t\p6\Hello.exe" -PassThru -WorkingDirectory "$t\p6" -RedirectStandardOutput "$t\p6.out" -RedirectStandardError "$t\p6.err"
if (-not $p.WaitForExit(20000)) { $p.Kill() }
Remove-Item Env:AESW_INJECT
$o = [IO.File]::ReadAllText("$t\p6.out", [Text.Encoding]::UTF8)
$greek = [string]::new([char[]](922, 945, 955, 951, 956, 941, 961, 945))
if ($o.Contains("clicked: Button1, It's #1, $greek, checked 1, label In it in Panel1") -and $o.Contains("ended: It's #1, $greek")) {
    Write-Host 'PASS form-program-run'
} else { Write-Host "FAIL form-program-run: [$o]"; $failed++ }

# the designer names handlers: a double click (a stub made in Form1.c, shown at its body), the Events (a handler
# shared: there already); then it builds
Remove-Item "$t\p7" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'stubs' "newproject:$t\p7|Hello;open:$t\p7\Form1.xfm;sel:Label1;dz:dbl;state;open:$t\p7\Form1.xfm;sel:Label1;prop:OnDblClick=Button1Click;state;cmd:Build;waitbuild;quit" @(
    'handler: Label1.OnClick = Label1Click', 'stub: Form1_Label1Click made in Form1.c, line 10',
    '~shown Form1.c 12:5 *', 'set: OnDblClick = Button1Click', 'stub: Form1_Button1Click there in Form1.c, line 5',
    'saved: Form1.c', 'saved: Form1.xfm', 'build: ok, 0 warnings', 'ended')

# ---- the C++Builder layout: a unit's code and design in one tab (F12), the Inspector's grid, the panes ----
Remove-Item "$t\p11" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ui' ("newproject:$t\p11|Hello;open:$t\p11\Form1.xfm;state;cmd:ToggleUnit;state;cmd:ToggleUnit;sel:Button1;" +
    "prop:Default=False;insp:Default;prop:Visible=False;insp:Visible;cmd:ViewStructure;cmd:SaveAll;cmd:ViewMessages;quit") @(
    'open: Form1.c, 9 lines', "open: Form1.xfm, the form Form1 with 2 components, its client at 311,$cy",
    'state: project Hello, 3 files, 2 pages, shown - 0:0, modified 0', 'toggle: Form1.c',
    'state: project Hello, 3 files, 2 pages, shown Form1.c 1:1, modified 0', 'toggle: Design',
    'set: Default = (default)', 'insp: Default = False', 'set: Visible = False', 'insp: Visible = False',
    'saved: Form1.xfm', 'pane: Messages shown', 'ended')
$f = Get-Content "$t\p11\Form1.xfm" -Raw
if ($f.Contains('Visible = False') -and -not $f.Contains('Default = True')) { Write-Host 'PASS ui-file' } else { Write-Host 'FAIL ui-file'; $failed++ }

# the Inspector's two tabs whole at every width: the search box gives way (1024 x 768: 247 wide; an Atari's 640: 190)
Invoke-Case 'inspector-tabs' ("insptabs;leftpane:247;wait:200;insptabs;ctl:InspFindIcon;leftpane:190;wait:200;insptabs;" +
    "leftpane:290;wait:200;insptabs;ctl:InspFind;quit") @(
    'inspector tabs: both shown, the search full', 'inspector tabs: both shown, the search narrower',
    '~ctl: InspFind at ', 'ended')
$cut = @(Get-Content "$t\inspector-tabs.out" | Where-Object { $_ -like 'inspector tabs: *' })
if ($cut.Count -eq 4 -and -not ($cut -like '*cut off*') -and $cut[3] -like '*full') { Write-Host 'PASS inspector-tabs-widths' }
else { Write-Host 'FAIL inspector-tabs-widths'; $cut | Write-Host; $failed++ }

# the same with the splitter dragged by the mouse: 90 pixels to the left, then back
Invoke-Case 'inspector-tabs-drag' "wait:3000;insptabs;ctl:LeftPanel;wait:3500;insptabs;ctl:LeftPanel;quit" @(
    'inspector tabs: both shown, the search narrower', '~ctl: LeftPanel at 0,', '~size 200x', 'inspector tabs: both shown, the search full',
    '~size 290x', 'ended') ('wait:1500;downw:292,300;wait:200;movew:240,300;wait:200;movew:202,300;wait:200;upw:202,300;' +
    'wait:2500;downw:202,300;wait:200;movew:250,300;wait:200;movew:292,300;wait:200;upw:292,300')

# the Inspector's value field follows its panel's width, and keeps what is typed in it and not set yet
New-Form "$t\f6"
Invoke-Case 'inspector-resize' "open:$t\f6\Form1.xfm;prop:Caption=Hi;wait:3500;leftpane:320;wait:300;ctl:InspEdit;wait:4500;insp:Caption;cmd:SaveAll;quit" @(
    'ctl: InspEdit at 122,21 size 180x20, visible 1, in InspGridPanel', "set: Caption = 'HiXY'", 'insp: Caption = HiXY', 'ended') (
    'wait:2500;clickw:200,371;wait:200;key:4F00;wait:200;key:2D58,1;key:1559,1;wait:3500;key:1C0D')

# ---- B6: the debugger (lldb-dap) ----
function New-Twice($dir)
{
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $dir | Out-Null
    Set-Content "$dir\Twice.axproj" "name = Twice`r`noutput = Twice.exe`r`ncflags = -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$dir\main.c" ("#include <stdio.h>`r`nstatic int twice(int v)`r`n{`r`n    return v * 2;`r`n}`r`n`r`nint main(void)`r`n{`r`n" +
        "    struct point { int x, y; } p = { 3, 4 };`r`n    int x = p.x;`r`n    x = twice(x);`r`n    x += p.y;`r`n" +
        "    printf(`"x = %d\n`", x);`r`n    return 0;`r`n}`r`n") -NoNewline -Encoding ascii
}

# a breakpoint, Run (built with -O0 -g, under lldb-dap): stopped there, the locals (a struct opened), Trace Into,
# Run Until Return (the return value), Step Over, Run to the end (the program's own output in the Messages)
New-Twice "$t\g1"
Invoke-Case 'debug' ("open:$t\g1\Twice.axproj;goto:11;cmd:ToggleBreakpoint;cmd:Run;waitbuild;waitstop;wait:500;expand:p;wait:800;" +
    "cmd:TraceInto;waitstop;wait:500;cmd:RunUntilReturn;waitstop;wait:500;cmd:StepOver;waitstop;wait:500;cmd:Run;waitend;quit") @(
    'breakpoint: main.c:11 on', 'build: ok, 0 warnings', 'debug: started Twice.exe', 'debug: stopped, breakpoint',
    'stack: main (main.c:11)', 'debug: at main.c:11', 'locals: p = point, x = 3', 'members: x = 3, y = 4',
    'debug: at main.c:4', 'locals: v = 3', '~locals: (Return Value) = 6', 'debug: at main.c:12', 'locals: p = point, x = 6',
    'output: x = 10', 'debug: exited 0', 'debug: ended', 'ended')

# a GUI program running under the debugger: Program Pause, then Program Reset
Remove-Item "$t\g2" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'debug-pause' "newproject:$t\g2|Hello;cmd:Run;waitbuild;wait:4000;cmd:Pause;waitstop;wait:500;cmd:Stop;waitend;quit" @(
    'debug: started Hello.exe', 'debug: stopped, pause', 'debug: reset', 'debug: ended', 'ended')

# Pause while the program is still starting (lldb-dap refuses it then): held until the launch is configured
Remove-Item "$t\g2e" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'debug-pause-early' "newproject:$t\g2e|Hello;cmd:Run;waitbuild;cmd:Pause;waitstop;wait:500;cmd:Stop;waitend;quit" @(
    'debug: started Hello.exe', 'debug: pause held until the program runs', 'debug: stopped, pause', 'debug: reset',
    'debug: ended', 'ended')

# the keys from inside the editor (Scintilla's window): F5 (a breakpoint), F9 (Run), F8 (Step Over), Ctrl+F2 (Reset)
New-Twice "$t\g3"
Invoke-Case 'debug-keys' "open:$t\g3\Twice.axproj;goto:11;wait:27000;quit" @(
    'command: ToggleBreakpoint', 'breakpoint: main.c:11 on', 'command: Run', 'debug: stopped, breakpoint',
    'command: StepOver', 'debug: at main.c:12', 'command: Stop', 'debug: ended', 'ended') ('wait:3000;nkey:74,0,3F00;wait:400;nkey:78,0,4300;' +
    'wait:9000;nkey:77,0,4200;wait:6000;nkey:77,0,4200;wait:2500;nkey:71,4,3C00;wait:1000')
# (F8 twice: the injected keys keep their own clock, and one F8 now and then came while Step Over was still off -- the
# stop later than usual -- and was lost (2026-12-10); the second steps from 11 to 12 then, or else from 12 to 13)

# ---- B5: code intelligence (clangd) ----
# a new project's form unit: completion (Search > Complete the Word) and the word chosen, the call's parameters,
# errors as typed (one found through the form's generated header), the definition of a word (into aesxcl.h)
Remove-Item "$t\p8" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'intel' ("newproject:$t\p8|Hello;waitintel;open:$t\p8\Form1.c;waitintel;goto:8;type:    ax_set_ena;cmd:Complete;" +
    "waitintel;wait:300;autocomplete;line;type:(;cmd:Parameters;waitintel;type:Form1.Nothing, 1);;wait:600;waitintel;" +
    "goto:8,9;cmd:FindDeclaration;waitintel;state;cmd:SaveAll;quit") @(
    'intel: clangd started, for windows-x64', 'intel: clangd ready', 'diagnostics: main.c 0 errors, 0 warnings',
    'diagnostics: Form1.c 0 errors, 0 warnings', '~items: ax_set_enabled', 'line: 8 [    ax_set_enabled}]',
    'signature: ax_set_enabled(AxControl *c, int on) -> void, parameter 1',
    "diagnostics: Form1.c 2 errors, 0 warnings: 8:26 No member named 'Nothing' in 'struct TForm1'",
    '~definition: aesxcl.h:', '~shown aesxcl.h', 'saved: Form1.c', 'ended')

# the keys from inside Scintilla: Ctrl+Space (completion) and Alt+Up (Find Declaration, Delphi's key) reach the IDE's menu
Remove-Item "$t\p9" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'intel-keys' "newproject:$t\p9|Hello;open:$t\p9\Form1.c;waitintel;goto:7,10;wait:6000;state;quit" @(
    'command: Complete', '~completion:', 'command: FindDeclaration', '~definition: aesxcl.h:', 'ended') 'wait:4500;nkey:20,4,3920;wait:1200;nkey:1B,0,011B;wait:300;nkey:26,8,4800;wait:800'

# ---- B7a: C++ (C++Builder's units on AESXCL's C++ layer) ----
# a new C++ project (Hello.cpp, Unit1.cpp/.h/.xfm), its header's __published section made from the form, built
# with aesxcl-c++; its handler changed to say what it sees and close the form, run and its button clicked
Remove-Item "$t\c1" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'cpp-project' ("newproject:$t\c1|Hello|c++;state;open:$t\c1\Unit1.cpp;" +
    'replace:Label1->Caption = "Hello from Hello"\;|printf("clicked: Button1, Label1 %s\n", Label1->Caption.c_str())\; fflush(stdout)\; Close()\;;' +
    "cmd:Build;waitbuild;quit") @(
    'header: Unit1.h, 1 handlers', 'project: Hello, 4 files', 'open: Hello.cpp, 26 lines',
    'state: project Hello, 4 files, 1 pages, shown Hello.cpp 1:1, modified 0', 'replaced: 1', 'saved: Unit1.cpp',
    'build: started Hello.exe', 'build: ok, 0 warnings', 'ended')
$h = Get-Content "$t\c1\Unit1.h" -Raw -ErrorAction SilentlyContinue
if ($h -and $h.Contains("__published:`t// IDE-managed Components`r`n    TLabel *Label1;`r`n    TButton *Button1;`r`n    void __fastcall Button1Click(TObject *Sender);`r`nprivate:") -and
    $h.Contains('AX_PUBLISHED(TForm1, AX_FIELD(Label1) AX_FIELD(Button1) AX_HANDLER(Button1Click))')) {
    Write-Host 'PASS cpp-header' } else { Write-Host "FAIL cpp-header: [$h]"; $failed++ }
$env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:800'
$p = Start-Process "$t\c1\Hello.exe" -PassThru -WorkingDirectory "$t\c1" -RedirectStandardOutput "$t\c1.run" -RedirectStandardError "$t\c1.err"
$ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
Remove-Item Env:AESW_INJECT
$o = Get-Content "$t\c1.run" -Raw
if ($ended -and $o -and $o.Contains('clicked: Button1, Label1 Press the button.')) { Write-Host 'PASS cpp-run' } else { Write-Host "FAIL cpp-run: [$o]"; $failed++ }

# the designer names C++ handlers: TForm1::Label1Click's stub in Unit1.cpp (the caret in its body), a key press's
# parameters, a component dropped; the header follows (__published, AX_PUBLISHED), the unit's page has its three
# parts (Unit1.cpp | Unit1.h | Design); then it builds
Remove-Item "$t\c2" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'cpp-stubs' ("newproject:$t\c2|Hello|c++;open:$t\c2\Unit1.xfm;sel:Label1;dz:dbl;line;open:$t\c2\Unit1.xfm;" +
    "tool:TEdit;dz:click:24,50;prop:OnKeyPress=Edit1KeyPress;open:$t\c2\Unit1.xfm;sel:Button1;dz:dbl;state;open:$t\c2\Unit1.h;" +
    "state;cmd:ToggleUnit;state;cmd:Build;waitbuild;quit") @(
    "open: Unit1.xfm, the form Form1 with 2 components, its client at 311,$cy", 'header: Unit1.h, 2 handlers',
    'stub: TForm1::Label1Click made in Unit1.cpp, line 22', 'goto: Unit1.cpp 24:5', 'line: 24 [    ]',
    'drop: Edit1 at 24,48 in Form1', 'stub: TForm1::Edit1KeyPress made in Unit1.cpp, line 27',
    'stub: TForm1::Button1Click there in Unit1.cpp, line 17', 'state: project Hello, 4 files, 2 pages, shown Unit1.cpp 19:5 *, modified 2',
    'open: Unit1.h, 26 lines', '~shown Unit1.h 1:1', 'toggle: Design', 'saved: Unit1.xfm', 'saved: Unit1.cpp',
    'build: ok, 0 warnings', 'ended')
$h = Get-Content "$t\c2\Unit1.h" -Raw
$u = Get-Content "$t\c2\Unit1.cpp" -Raw
if ($h.Contains('    TEdit *Edit1;') -and $h.Contains('    void __fastcall Edit1KeyPress(TObject *Sender, WideChar &Key);') -and
    $h.Contains('AX_FIELD(Edit1) AX_HANDLER(Label1Click) AX_HANDLER(Button1Click) AX_HANDLER(Edit1KeyPress))') -and
    $u.Contains("void __fastcall TForm1::Edit1KeyPress(TObject *Sender, WideChar &Key)`r`n{`r`n    `r`n}")) {
    Write-Host 'PASS cpp-stubs-files' } else { Write-Host "FAIL cpp-stubs-files: [$h] [$u]"; $failed++ }

# a handler of an event whose parameters AESBuilder does not know (a grid's OnDrawCell): its declaration as it is written, or,
# when it says (TObject *Sender) alone, as its body has it
$x = [IO.File]::ReadAllText("$t\c2\Unit1.xfm").TrimEnd()
[IO.File]::WriteAllText("$t\c2\Unit1.xfm", $x.Substring(0, $x.LastIndexOf('end')) + ("  object Grid: TStringGrid`n    Left = 8`n    Top = 80`n    Width = 90`n    Height = 50`n" +
    "    TabOrder = 3`n    OnDrawCell = GridDraw`n  end`nend`n").Replace("`n", "`r`n"))
[IO.File]::AppendAllText("$t\c2\Unit1.cpp", "void __fastcall TForm1::GridDraw(TObject *Sender, int ACol, int ARow,`r`n    TRect &Rect, TGridDrawState State)`r`n{`r`n}`r`n")
$ok = @()
foreach ($want in "(TObject *Sender, int ACol, int ARow,`r`n    TRect &Rect, TGridDrawState State)", '(TObject *, int, int, TRect &, TGridDrawState)') {
    Invoke-Case "cpp-other-$($ok.Count)" "open:$t\c2\Hello.axproj;open:$t\c2\Unit1.xfm;sel:Grid;dz:key:4D,4;cmd:SaveAll;cmd:Build;waitbuild;quit" @(
        'saved: Unit1.xfm', 'build: ok, 0 warnings', 'ended') -timeout 90000
    $h = [IO.File]::ReadAllText("$t\c2\Unit1.h")
    $ok += $h.Contains("    void __fastcall GridDraw$want;`r`n")
    [IO.File]::WriteAllText("$t\c2\Unit1.h", $h.Replace("GridDraw$want;", 'GridDraw(TObject *, int, int, TRect &, TGridDrawState);'))     # (the second time: a header without names)
}
if (-not ($ok -contains $false)) { Write-Host 'PASS cpp-other-files' } else { Write-Host "FAIL cpp-other-files: [$ok] [$h]"; $failed++ }

# clangd on C++: a member's completion (through the header's TButton *), an error as typed, Find Declaration into
# the header's part of the unit's page
Remove-Item "$t\c3" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'cpp-intel' ("newproject:$t\c3|Hello|c++;waitintel;open:$t\c3\Unit1.cpp;waitintel;goto:20;type:    Button1->Capt;" +
    "cmd:Complete;waitintel;wait:300;autocomplete;line;type: = Edit1;;wait:600;waitintel;goto:19,6;cmd:FindDeclaration;waitintel;state;cmd:SaveAll;quit") @(
    'diagnostics: Unit1.cpp 0 errors, 0 warnings', '~completion: 3 items:', 'line: 20 [    Button1->Caption}]',
    "diagnostics: Unit1.cpp 1 errors, 0 warnings: 20:24 Use of undeclared identifier 'Edit1'", 'definition: Unit1.h:10',
    'state: project Hello, 4 files, 2 pages, shown Unit1.h 10:13, modified 1', 'saved: Unit1.cpp', 'ended')

# the debugger on C++: a breakpoint in the form's constructor, its locals (this, Owner, n), Step Over, Program
# Reset; the program's unbuffered stderr in the Messages as whole lines.  (The steps are over plain statements:
# lldb-dap now and then loses a Step Over across LoadForm -- the program goes on, no stop comes; lldb's own
# command line does not.  Known, doc/plan.md.)
Remove-Item "$t\c4" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'cpp-debug-new' "newproject:$t\c4|Hello|c++;quit" @('project: Hello, 4 files', 'ended')
$u = (Get-Content "$t\c4\Unit1.cpp" -Raw).Replace("{`r`n    LoadForm(this,", "{`r`n    int n = 21;`r`n    n = n * 2;`r`n    LoadForm(this,")
Set-Content "$t\c4\Unit1.cpp" $u -NoNewline -Encoding ascii
Invoke-Case 'cpp-debug' ("open:$t\c4\Hello.axproj;open:$t\c4\Unit1.cpp;goto:15;cmd:ToggleBreakpoint;cmd:Run;waitbuild;" +
    "waitstop;wait:800;cmd:StepOver;waitstop;wait:800;cmd:Stop;waitend;quit") @(
    'breakpoint: Unit1.cpp:15 on', 'build: ok, 0 warnings', 'debug: started Hello.exe', '~output: theme: no ',
    'debug: stopped, breakpoint', 'stack: TForm1::TForm1(TComponent*) (Unit1.cpp:15)', '~locals: this = 0x',
    '~, n = 21', 'debug: at Unit1.cpp:16', '~, n = 42', 'debug: reset', 'debug: ended', 'ended')

# ---- B7b: Basic (VB6's code in Form1.frm beside Form1.xfm, gxBasic) ----
# a new Basic project (Form1.frm, Form1.xfm), its handler changed to say what it sees and end, built with gxbasic
# and clang, run and its button clicked
Remove-Item "$t\v1" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'basic-project' ("newproject:$t\v1|Hello|basic;state;" +
    'replace:Label1.Caption = "Hello from Hello"|Debug.Print "clicked: Button1, Label1 "\; Label1.Caption: End;' +
    "cmd:Build;waitbuild;quit") @(
    'project: Hello, 2 files', 'open: Form1.frm, 7 lines', 'state: project Hello, 2 files, 1 pages, shown Form1.frm 1:1, modified 0',
    'replaced: 1', 'saved: Form1.frm', 'build: started Hello.exe', 'build: ok, 0 warnings', 'ended')
$env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:800'
$p = Start-Process "$t\v1\Hello.exe" -PassThru -WorkingDirectory "$t\v1" -RedirectStandardOutput "$t\v1.run" -RedirectStandardError "$t\v1.err"
$ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
Remove-Item Env:AESW_INJECT
$o = Get-Content "$t\v1.run" -Raw
if ($ended -and $o -and $o.Contains('clicked: Button1, Label1 Press the button.')) { Write-Host 'PASS basic-run' } else { Write-Host "FAIL basic-run: [$o]"; $failed++ }

# the designer names VB6's handlers: Label1_Click, Edit1_KeyPress(KeyAscii As Integer), Form_Load (the form's
# double click), Button1_Click there already; the Subs in Form1.frm, the caret in each; then it builds
Remove-Item "$t\v2" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'basic-stubs' ("newproject:$t\v2|Hello|basic;open:$t\v2\Form1.xfm;sel:Label1;dz:dbl;line;open:$t\v2\Form1.xfm;" +
    "tool:TEdit;dz:click:24,50;prop:OnKeyPress=Edit1_KeyPress;open:$t\v2\Form1.xfm;sel:Button1;dz:dbl;state;cmd:ToggleUnit;" +
    "sel:Form1;dz:dbl;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    "open: Form1.xfm, the form Form1 with 2 components, its client at 311,$cy", 'set: OnClick = Label1_Click',
    'stub: Label1_Click made in Form1.frm, line 8', 'goto: Form1.frm 9:5', 'line: 9 [    ]',
    'stub: Edit1_KeyPress made in Form1.frm, line 12', 'stub: Button1_Click there in Form1.frm, line 4',
    'state: project Hello, 2 files, 1 pages, shown Form1.frm 5:5 *, modified 2', 'toggle: Design',
    'set: OnCreate = Form_Load', 'stub: Form_Load made in Form1.frm, line 16', 'saved: Form1.xfm', 'saved: Form1.frm',
    'build: ok, 0 warnings', 'ended')
$u = Get-Content "$t\v2\Form1.frm" -Raw
if ($u.Contains("Private Sub Edit1_KeyPress(KeyAscii As Integer)`r`n    `r`nEnd Sub") -and $u.Contains("Private Sub Form_Load()") -and
    $u.Contains("Private Sub Label1_Click()")) { Write-Host 'PASS basic-stubs-file' } else { Write-Host "FAIL basic-stubs-file: [$u]"; $failed++ }

# the debugger on Basic (gxbasic's #line): a breakpoint on a .frm line, the Sub's locals, Step Over, the
# program's Debug.Print in the Messages, its end
$d = "$t\v3"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $d | Out-Null
Copy-Item "$t\v1\Form1.xfm" $d
Set-Content "$d\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1`r`ngui = 1`r`nfile = Form1.frm`r`nfile = Form1.xfm`r`n" -NoNewline -Encoding ascii
Set-Content "$d\Form1.frm" ("Attribute VB_Name = `"Form1`"`r`nOption Explicit`r`n`r`nPrivate Sub Form_Load()`r`n    Dim n As Integer`r`n" +
    "    n = 21`r`n    n = n * 2`r`n    Debug.Print `"n =`"; n`r`n    End`r`nEnd Sub`r`n") -NoNewline -Encoding ascii
Invoke-Case 'basic-debug' ("open:$d\Hello.axproj;goto:7;cmd:ToggleBreakpoint;cmd:Run;waitbuild;waitstop;wait:800;cmd:StepOver;" +
    "waitstop;wait:800;cmd:Run;waitend;quit") @(
    'breakpoint: Form1.frm:7 on', 'build: ok, 0 warnings', 'debug: started Hello.exe', 'debug: stopped, breakpoint',
    'stack: Form1_Form_Load (Form1.frm:7)', '~, n = 21', 'debug: at Form1.frm:8', '~, n = 42', 'output: n = 42 ',
    'debug: exited 0', 'debug: ended', 'ended')

# ---- B7c: Pascal (Delphi's units on gxPascal: Unit1.pas beside Unit1.xfm, the program Hello.dpr) ----
# a new Pascal project, its unit's class and uses made from the form, built with gxpascal and clang; its handler
# changed to say what it sees and end, run and its button clicked
Remove-Item "$t\q1" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pascal-project' ("newproject:$t\q1|Hello|pascal;state;open:$t\q1\Unit1.pas;" +
    "replace:Label1.Caption := 'Hello from Hello'\;|WriteLn('clicked: Button1, Label1 ', Label1.Caption)\; Halt(0)\;;" +
    "cmd:Build;waitbuild;quit") @(
    'unit: Unit1.pas, 1 handlers', 'project: Hello, 3 files', 'open: Hello.dpr, 12 lines',
    'state: project Hello, 3 files, 1 pages, shown Hello.dpr 1:1, modified 0', 'replaced: 1', 'saved: Unit1.pas',
    'build: started Hello.exe', 'build: ok, 0 warnings', 'ended')
$u = Get-Content "$t\q1\Unit1.pas" -Raw -ErrorAction SilentlyContinue
if ($u -and $u.Contains("  SysUtils, Classes, Graphics, Controls, Forms, Dialogs, StdCtrls;") -and
    $u.Contains("  TForm1 = class(TForm)`r`n    Label1: TLabel;`r`n    Button1: TButton;`r`n    procedure Button1Click(Sender: TObject);`r`n  private")) {
    Write-Host 'PASS pascal-unit' } else { Write-Host "FAIL pascal-unit: [$u]"; $failed++ }
$env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:800'
$p = Start-Process "$t\q1\Hello.exe" -PassThru -WorkingDirectory "$t\q1" -RedirectStandardOutput "$t\q1.run" -RedirectStandardError "$t\q1.err"
$ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
Remove-Item Env:AESW_INJECT
$o = Get-Content "$t\q1.run" -Raw
if ($ended -and $o -and $o.Contains('clicked: Button1, Label1 Press the button.')) { Write-Host 'PASS pascal-run' } else { Write-Host "FAIL pascal-run: [$o]"; $failed++ }

# the designer names Delphi's handlers: TForm1.Label1Click's body in the implementation (the caret in it), a key
# press's parameters, FormCreate (the form's double click), Button1Click there already; a panel dropped adds
# ExtCtrls to the uses; the class's published part follows the form; then it builds
Remove-Item "$t\q2" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pascal-stubs' ("newproject:$t\q2|Hello|pascal;open:$t\q2\Unit1.xfm;sel:Label1;dz:dbl;line;open:$t\q2\Unit1.xfm;" +
    "tool:TEdit;dz:click:24,50;prop:OnKeyPress=Edit1KeyPress;open:$t\q2\Unit1.xfm;tool:TPanel;dz:click:200,10;sel:Button1;dz:dbl;" +
    "state;cmd:ToggleUnit;sel:Form1;dz:dbl;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    "open: Unit1.xfm, the form Form1 with 2 components, its client at 311,$cy", 'set: OnClick = Label1Click',
    'stub: TForm1.Label1Click made in Unit1.pas, line 32', 'goto: Unit1.pas 34:3', 'line: 34 [  ]',
    'stub: TForm1.Edit1KeyPress made in Unit1.pas, line 39', 'drop: Panel1 at 200,8 in Form1',
    'stub: TForm1.Button1Click there in Unit1.pas, line 30', 'state: project Hello, 3 files, 2 pages, shown Unit1.pas 32:3 *, modified 2',
    'toggle: Design', 'set: OnCreate = FormCreate', 'stub: TForm1.FormCreate made in Unit1.pas, line 46', 'saved: Unit1.xfm',
    'saved: Unit1.pas', 'build: ok, 0 warnings', 'ended')
$u = Get-Content "$t\q2\Unit1.pas" -Raw
if ($u.Contains('Dialogs, StdCtrls, ExtCtrls;') -and $u.Contains("    Edit1: TEdit;`r`n    Panel1: TPanel;") -and
    $u.Contains('    procedure Edit1KeyPress(Sender: TObject; var Key: Char);') -and
    $u.Contains("procedure TForm1.FormCreate(Sender: TObject);`r`nbegin`r`n  `r`nend;")) {
    Write-Host 'PASS pascal-stubs-file' } else { Write-Host "FAIL pascal-stubs-file: [$u]"; $failed++ }

# the debugger on Pascal (gxpascal's #line): a breakpoint in FormCreate, Self and n, Step Over, WriteLn's line in
# the Messages, its end
$d = "$t\q3"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $d | Out-Null
Copy-Item "$t\q2\Hello.dpr", "$t\q2\Unit1.xfm" $d
Set-Content "$d\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1`r`ngui = 1`r`nfile = Hello.dpr`r`nfile = Unit1.pas`r`nfile = Unit1.xfm`r`n" -NoNewline -Encoding ascii
$u = (Get-Content "$t\q2\Unit1.pas" -Raw).Replace("procedure TForm1.FormCreate(Sender: TObject);`r`nbegin`r`n  `r`nend;",
    "procedure TForm1.FormCreate(Sender: TObject);`r`nvar`r`n  n: Integer;`r`nbegin`r`n  n := 21;`r`n  n := n * 2;`r`n  WriteLn('n = ', n);`r`n  Halt(0);`r`nend;")
Set-Content "$d\Unit1.pas" $u -NoNewline -Encoding ascii
$line = (Select-String -Path "$d\Unit1.pas" -Pattern 'n := n \* 2').LineNumber
Invoke-Case 'pascal-debug' ("open:$d\Hello.axproj;open:$d\Unit1.pas;goto:$line;cmd:ToggleBreakpoint;cmd:Run;waitbuild;" +
    "waitstop;wait:800;cmd:StepOver;waitstop;wait:800;cmd:Run;waitend;quit") @(
    "breakpoint: Unit1.pas:$line on", 'build: ok, 0 warnings', 'debug: started Hello.exe', 'debug: stopped, breakpoint',
    "stack: Unit1__TForm1__FormCreate (Unit1.pas:$line)", '~, n = 21', "debug: at Unit1.pas:$($line + 1)", '~, n = 42',
    'output: n = 42', 'debug: exited 0', 'debug: ended', 'ended')

# gxlsp on Pascal and Basic (2026-12-12, AES-X's lang/tools/gxlsp): as clangd on C++ -- a clean file's diagnostics,
# a component's member completed (the form read: Pascal's by its unit, Basic's .xfm given), written as declared; an
# error as typed; Find Declaration (Basic's Label1: a component, in the .xfm).  With no gxlsp in the SDK the project
# opens saying so, and the rest is skipped
Remove-Item "$t\q5", "$t\v5" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pas-intel-new' "newproject:$t\q5|Hello|pascal;quit" @('project: Hello, 3 files', 'ended')
if (Select-String -Path "$t\pas-intel-new.out" -SimpleMatch 'intel: no gxlsp at' -Quiet) {
    Write-Host 'PASS pas-intel-nolsp'
    Write-Host 'SKIP pas-intel, bas-intel (no gxlsp in the SDK)'
} else {
    Invoke-Case 'pas-intel' ("open:$t\q5\Hello.axproj;waitintel;open:$t\q5\Unit1.pas;waitintel;goto:29;type:  button1.capt;" +
        "cmd:Complete;waitintel;wait:300;autocomplete;line;type: := Edit1;;wait:600;waitintel;goto:28,3;cmd:FindDeclaration;" +
        "waitintel;state;cmd:SaveAll;quit") @(
        'intel: gxlsp started, Pascal, for windows-x64', 'intel: gxlsp ready', 'diagnostics: Unit1.pas 0 errors, 0 warnings',
        'completion: 1 items: Caption', 'line: 29 [  button1.Captionend;]',
        "diagnostics: Unit1.pas 2 errors, 0 warnings: 29:22 unknown name 'Edit1end'",
        'definition: Unit1.pas:10', 'ended')
    Invoke-Case 'bas-intel-new' "newproject:$t\v5|Hello|basic;quit" @('project: Hello, 2 files', 'ended')
    Invoke-Case 'bas-intel' ("open:$t\v5\Hello.axproj;waitintel;open:$t\v5\Form1.frm;waitintel;goto:5;type:    button1.capt;" +
        "cmd:Complete;waitintel;wait:300;autocomplete;line;type: = Text9: ;wait:600;waitintel;goto:5,35;cmd:FindDeclaration;" +
        "waitintel;state;cmd:SaveAll;quit") @(
        'intel: gxlsp started, Basic, for windows-x64', 'intel: gxlsp ready', 'diagnostics: Form1.frm 0 errors, 0 warnings',
        'completion: 1 items: Caption', '~line: 5 [    button1.Caption', "diagnostics: Form1.frm 1 errors, 0 warnings: 5:23 variable not defined: 'Text9'",
        'definition: Form1.xfm:1', 'ended')
}

# a control array in a Pascal form (opt_0, opt_1 with Index): one array field opt: array[0..1] of TRadioButton, the
# elements' shared handler optClick; built and run, the button's handler reads opt[1]
Remove-Item "$t\q4" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pascal-arrays-new' "newproject:$t\q4|Hello|pascal;quit" @('project: Hello, 3 files', 'ended')
$x = (Get-Content "$t\q4\Unit1.xfm" -Raw).Replace("`r`nend`r`n", ("`r`n  object opt_0: TRadioButton`r`n    Left = 24`r`n    Top = 48`r`n    Width = 80`r`n    Height = 20`r`n" +
    "    Caption = 'Small'`r`n    Index = 0`r`n  end`r`n  object opt_1: TRadioButton`r`n    Left = 112`r`n    Top = 48`r`n    Width = 80`r`n" +
    "    Height = 20`r`n    Caption = 'Large'`r`n    Index = 1`r`n  end`r`nend`r`n"))
Set-Content "$t\q4\Unit1.xfm" $x -NoNewline -Encoding ascii
Invoke-Case 'pascal-arrays' ("open:$t\q4\Hello.axproj;open:$t\q4\Unit1.xfm;sel:opt_1;dz:dbl;open:$t\q4\Unit1.xfm;sel:opt_0;dz:dbl;" +
    "open:$t\q4\Unit1.pas;replace:Label1.Caption := 'Hello from Hello'\;|WriteLn('clicked: ', opt[1].Name, ' ', opt[1].Caption)\; Halt(0)\;;" +
    "cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    'set: OnClick = optClick', 'stub: TForm1.optClick made in Unit1.pas, line 33', 'handler: opt_0.OnClick = optClick',
    'stub: TForm1.optClick there in Unit1.pas, line 33', 'replaced: 1', 'saved: Unit1.xfm', 'saved: Unit1.pas',
    'build: ok, 0 warnings', 'ended')
$u = Get-Content "$t\q4\Unit1.pas" -Raw
if ($u.Contains("    opt: array[0..1] of TRadioButton;`r`n    procedure Button1Click(Sender: TObject);`r`n    procedure optClick(Sender: TObject);") -and
    -not $u.Contains('opt_0:')) { Write-Host 'PASS pascal-arrays-unit' } else { Write-Host "FAIL pascal-arrays-unit: [$u]"; $failed++ }
$env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:800'
$p = Start-Process "$t\q4\Hello.exe" -PassThru -WorkingDirectory "$t\q4" -RedirectStandardOutput "$t\q4.run" -RedirectStandardError "$t\q4.err"
$ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
Remove-Item Env:AESW_INJECT
$o = Get-Content "$t\q4.run" -Raw
if ($ended -and $o -and $o.Contains('clicked: opt1 Large')) { Write-Host 'PASS pascal-arrays-run' } else { Write-Host "FAIL pascal-arrays-run: [$o]"; $failed++ }

# ---- B9: target platforms (their folders beside the AESBuilder tested) ----
$tg = Join-Path (Split-Path -Parent $Exe) 'targets'
# an ELF program's CPU and loader (its PT_INTERP) read back: 'x86-64 /System/lib/ld-musl-x86_64.so.1' (else what
# is wrong)
function Get-Elf($path)
{
    if (-not (Test-Path $path)) { return 'no file' }
    $b = [IO.File]::ReadAllBytes($path)
    if ($b.Length -lt 64 -or $b[0] -ne 0x7f -or $b[1] -ne 0x45 -or $b[2] -ne 0x4c -or $b[3] -ne 0x46) { return 'not ELF' }
    $m = [BitConverter]::ToUInt16($b, 18)
    $wide = $b[4] -eq 2
    $cpu = @{ 0x3e = 'x86-64'; 0x03 = 'x86'; 0xb7 = 'arm64'; 0x28 = 'arm'; 0xf3 = $(if ($wide) { 'riscv64' } else { 'riscv32' }) }[[int]$m]
    $phoff = if ($wide) { [BitConverter]::ToUInt64($b, 32) } else { [BitConverter]::ToUInt32($b, 28) }
    $phsize = [BitConverter]::ToUInt16($b, $(if ($wide) { 54 } else { 42 }))
    $phnum = [BitConverter]::ToUInt16($b, $(if ($wide) { 56 } else { 44 }))
    $loader = 'no loader'
    for ($i = 0; $i -lt $phnum; $i++) {
        $h = [int]($phoff + $i * $phsize)
        if ([BitConverter]::ToUInt32($b, $h) -ne 3) { continue }           # PT_INTERP
        $off = if ($wide) { [BitConverter]::ToUInt64($b, $h + 8) } else { [BitConverter]::ToUInt32($b, $h + 4) }
        $len = if ($wide) { [BitConverter]::ToUInt64($b, $h + 32) } else { [BitConverter]::ToUInt32($b, $h + 16) }
        $loader = [Text.Encoding]::ASCII.GetString($b, [int]$off, [int]$len - 1)
    }
    "$cpu $loader"
}

# the targets: chosen (the project's active one, saved), a planned one not installed, Windows again
Remove-Item "$t\p1" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'platforms' ("newproject:$t\p1|Hello;platform:gemx-x64;platform:gemx-arm64;cmd:Build;platform:windows-x64;" +
    "platform:nowhere;quit") @(
    'platform: gemx-x64', 'platform: gemx-arm64, not installed: this target is not made yet', 'build: gemx-arm64 not installed',
    'platform: windows-x64', 'platform: no nowhere', 'ended')
$a = Get-Content "$t\p1\Hello.axproj" -Raw
if ($a.Contains("target = gemx-x64`r`ntarget = gemx-arm64`r`nfile = main.c") -and -not $a.Contains('active =')) {
    Write-Host 'PASS platforms-file' } else { Write-Host "FAIL platforms-file: [$a]"; $failed++ }

# every target on one project (2026-12-12: 24 beside Windows 64-bit, more than B9's 16): all kept in its file
$all = @(Get-ChildItem "$tg\*.ini" | ForEach-Object { $_.BaseName })
Remove-Item "$t\p-all" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'platforms-many' ("newproject:$t\p-all|Hello;" + (($all | ForEach-Object { "platform:$_" }) -join ';') + ";quit") @(
    "platform: $($all[-1])", 'ended')
$n = @(Get-Content "$t\p-all\Hello.axproj" | Where-Object { $_ -like 'target = *' }).Count
if ($n -eq $all.Count) { Write-Host "PASS platforms-many-file ($n)" } else { Write-Host "FAIL platforms-many-file: $n of $($all.Count)"; $failed++ }

if (Test-Path "$tg\gemx-x64\lib\libaesxcl.so") {
    # Build All Platforms: Windows 64-bit, GemX x64, GemX arm64 (not installed: counted as failed)
    Invoke-Case 'platforms-all' "open:$t\p1\Hello.axproj;cmd:BuildPlatforms;wait:500;waitbuild;wait:500;waitbuild;wait:1000;quit" @(
        'platforms: 3', 'build: started Hello.exe', 'build: started gemx-x64\Debug\Hello.PRG', 'build: gemx-arm64 not installed',
        'platforms: done, 1 of 3 failed', 'ended')
    $e = Get-Elf "$t\p1\gemx-x64\Debug\Hello.PRG"
    if ($e -eq 'x86-64 /System/lib/ld-musl-x86_64.so.1') { Write-Host 'PASS gemx-elf' } else { Write-Host "FAIL gemx-elf: $e"; $failed++ }
    # a C++Builder project for GemX x64; a Basic one (gx's run times for GemX are GemX's tools\aesxcl.py's to make: AES-X A11 G3)
    Remove-Item "$t\p2", "$t\p3" -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-Case 'gemx-cpp' "newproject:$t\p2|Hello|c++;platform:gemx-x64;cmd:Build;waitbuild;quit" @(
        'platform: gemx-x64', 'build: started gemx-x64\Debug\Hello.PRG', 'build: ok, 0 warnings', 'ended')
    $e = Get-Elf "$t\p2\gemx-x64\Debug\Hello.PRG"
    if ($e -eq 'x86-64 /System/lib/ld-musl-x86_64.so.1') { Write-Host 'PASS gemx-cpp-elf' } else { Write-Host "FAIL gemx-cpp-elf: $e"; $failed++ }
    if (Test-Path "$tg\gemx-x64\lib\libgxrt.a") {
        Invoke-Case 'gemx-basic' "newproject:$t\p3|Hello|basic;platform:gemx-x64;cmd:Build;waitbuild;wait:500;waitbuild;quit" @(
            'build: started gemx-x64\Debug\Hello.PRG', 'build: ok, 0 warnings', 'ended') -timeout 180000
        $e = Get-Elf "$t\p3\gemx-x64\Debug\Hello.PRG"
        if ($e -eq 'x86-64 /System/lib/ld-musl-x86_64.so.1') { Write-Host 'PASS gemx-basic-elf' } else { Write-Host "FAIL gemx-basic-elf: $e"; $failed++ }
    } else {
        Invoke-Case 'gemx-basic' "newproject:$t\p3|Hello|basic;platform:gemx-x64;cmd:Build;quit" @(
            'build: no gx run time for gemx-x64', 'ended')
    }
} else { Write-Host 'SKIP gemx (no out\targets\gemx-x64: tools\stage-targets.ps1)' }

# ---- Atari TOS (AES-X's A12): FreeMiNT's GCC (C only), a console program's .TOS and a GEM one's .PRG (TOS's own
# format: 0x601A first); Run on an Atari TT in Hatari on this PC (targets\tos-run.py: no window here, AXL_TOS_VIDEO=dummy),
# the program's output in the Messages and its exit code; C++ refused; GCC's errors at their lines; Basic and Pascal
# (gx's run times for TOS, AES-X's: every program a GEM .PRG) built and run
function Get-Prg($path) { if (-not (Test-Path $path)) { return 'no file' }; $b = [IO.File]::ReadAllBytes($path); if ($b.Length -gt 28 -and $b[0] -eq 0x60 -and $b[1] -eq 0x1a) { 'prg' } else { 'not a TOS program' } }
if (Test-Path "$tg\tos-m68k\m68k-mint\bin\m68k-atari-mintelf-gcc.exe") {
    foreach ($k in 'tos-c', 'tos-err') { Remove-Item "$t\$k" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\$k" | Out-Null }
    Remove-Item "$t\tos-forms", "$t\tos-cpp", "$t\tos-fbas", "$t\tos-fpas", "$t\tos-bas", "$t\tos-pas" -Recurse -Force -ErrorAction SilentlyContinue
    Set-Content "$t\tos-c\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\tos-c\main.c" ("#include <stdio.h>`r`n#include <math.h>`r`nint main(void) { printf(`"hello from TOS, %f\n`", sqrt(2.0)); return 3; }`r`n") -NoNewline -Encoding ascii
    Set-Content "$t\tos-err\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\tos-err\main.c" "#include <stdio.h>`r`nint main(void)`r`n{`r`n    return nothere;`r`n}`r`n" -NoNewline -Encoding ascii
    Invoke-Case 'tos-console' "open:$t\tos-c\Hello.axproj;platform:tos-m68k;cmd:Build;waitbuild;quit" @(
        'platform: tos-m68k', 'build: started tos-m68k\Debug\Hello.TOS', 'build: ok, 0 warnings', 'ended')
    $e = Get-Prg "$t\tos-c\tos-m68k\Debug\Hello.TOS"; if ($e -eq 'prg') { Write-Host 'PASS tos-console-prg' } else { Write-Host "FAIL tos-console-prg: $e"; $failed++ }
    Invoke-Case 'tos-error' "open:$t\tos-err\Hello.axproj;platform:tos-m68k;cmd:Build;waitbuild;quit" @(
        'build: failed, 1 errors, 0 warnings', 'goto: main.c 4:12', 'ended')
    Invoke-Case 'tos-forms' "newproject:$t\tos-forms|Hello;platform:tos-m68k;cmd:Build;waitbuild;quit" @(
        'build: started tos-m68k\Debug\Hello.PRG', 'build: ok, 0 warnings', 'ended')
    $e = Get-Prg "$t\tos-forms\tos-m68k\Debug\Hello.PRG"; if ($e -eq 'prg') { Write-Host 'PASS tos-forms-prg' } else { Write-Host "FAIL tos-forms-prg: $e"; $failed++ }
    Invoke-Case 'tos-cpp' "newproject:$t\tos-cpp|Hello|c++;platform:tos-m68k;cmd:Build;quit" @('build: no C++ for tos-m68k', 'ended')
    $gxTos = Test-Path "$tg\tos-m68k\lib\libgxrt.a"
    if ($gxTos) {
        foreach ($k in 'tos-bas', 'tos-pas') { New-Item -ItemType Directory "$t\$k" | Out-Null }
        Set-Content "$t\tos-bas\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = Module1.bas`r`n" -NoNewline -Encoding ascii
        Set-Content "$t\tos-bas\Module1.bas" ("Attribute VB_Name = `"Module1`"`r`nSub Main()`r`n    Debug.Print `"hello from Basic`"; Sqr(16)`r`nEnd Sub`r`n") -NoNewline -Encoding ascii
        Set-Content "$t\tos-pas\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = Hello.dpr`r`n" -NoNewline -Encoding ascii
        Set-Content "$t\tos-pas\Hello.dpr" ("program Hello;`r`n{`$APPTYPE CONSOLE}`r`nuses SysUtils;`r`nbegin`r`n  WriteLn('hello from Pascal ', SizeOf(Pointer) * 8, ' ', " +
            "Format('%.1f', [Sqrt(2.0)]));`r`nend.`r`n") -NoNewline -Encoding ascii
        foreach ($k in @(@('tos-bas', "open:$t\tos-bas\Hello.axproj"), @('tos-pas', "open:$t\tos-pas\Hello.axproj"),
                         @('tos-fbas', "newproject:$t\tos-fbas|Hello|basic"), @('tos-fpas', "newproject:$t\tos-fpas|Hello|pascal"))) {
            Invoke-Case $k[0] "$($k[1]);platform:tos-m68k;cmd:Build;waitbuild;wait:300;waitbuild;quit" @(
                'build: started tos-m68k\Debug\Hello.PRG', 'build: ok, 0 warnings', 'ended') -timeout 300000
            $e = Get-Prg "$t\$($k[0])\tos-m68k\Debug\Hello.PRG"; if ($e -eq 'prg') { Write-Host "PASS $($k[0])-prg" } else { Write-Host "FAIL $($k[0])-prg: $e"; $failed++ }
        }
        # a Release build's C (-O1) of two long procedures with On Error: GCC's jump tables end at 32 KB of code, so
        # gxflags has -fno-jump-tables ("`switch'-statement too large" without it)
        $l = "$t\tos-long"; Remove-Item $l -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory $l | Out-Null
        $b = 'Attribute VB_Name = "Module1"', 'Sub Main()', '    Long1', 'End Sub'
        foreach ($n in 1, 2) { $b += "Sub Long$n()", '    Dim a As Long, s As String', '    On Error Resume Next'
            $b += 0..249 | ForEach-Object { "    a = a + ${_}: s = `"n`" & CStr(a)" }; $b += 'End Sub' }
        Set-Content "$l\Module1.bas" $b -Encoding ascii
        $sdk = if ($env:AESXCL_SDK) { $env:AESXCL_SDK } else { [regex]::Match([IO.File]::ReadAllText("$out\sdkpath.h"), '"(.*)"').Groups[1].Value.Replace('\\', '\') }
        $kit = "$tg\tos-m68k"; $cpu = (Select-String -Path "$tg\tos-m68k.ini" -Pattern '^cflags = (.*)').Matches[0].Groups[1].Value.Trim(); $fl = @((Select-String -Path "$tg\tos-m68k.ini" -Pattern '^gxflags = (.*)').Matches[0].Groups[1].Value -split ' ' | Where-Object { $_ -like '-f*' })
        & "$sdk\bin\gxbasic.exe" -o $l -T tos-m68k "$l\Module1.bas" > "$l\gx.out" 2>&1
        & "$kit\m68k-mint\bin\m68k-atari-mintelf-gcc.exe" $cpu -std=gnu11 -O1 -fwrapv -ffp-contract=off -w -D_GNU_SOURCE -D__NO_MATH_INLINES $fl -include gxtls.h "-I$kit\include" "-I$kit\include\aesxcl" "-I$kit\include\gxcompat" "-I$l" -c "$l\Module1.c" -o "$l\Module1.o" > "$l\cc.out" 2>&1
        if ($LASTEXITCODE -eq 0 -and (Test-Path "$l\Module1.o")) { Write-Host 'PASS tos-long-release' } else { Write-Host 'FAIL tos-long-release'; Get-Content "$l\cc.out" -TotalCount 3; $failed++ }
        # (the Atari's own gxbasic and gxpascal, tos\native.py's, compile with the same)
        foreach ($w in 'gxbasic', 'gxpascal') { $f = "$kit\native\usr\bin\$w"
            if (Test-Path $f) { $c = [IO.File]::ReadAllText($f); $miss = @(@($cpu) + $fl | Where-Object { -not $c.Contains($_) })
                if ($miss.Count) { Write-Host "FAIL tos-native-flags-${w}: no $miss"; $failed++ } else { Write-Host "PASS tos-native-flags-$w" } } }
    } else {
        Invoke-Case 'tos-basic' "newproject:$t\tos-bas|Hello|basic;platform:tos-m68k;cmd:Build;quit" @('build: no gx run time for tos-m68k', 'ended')
    }
    if ((Test-Path "$tg\tos-run.py") -and (Test-Path "$tg\tos-m68k\tos\hatari-2.6.0_windows64\hatari.exe")) {
        # a forms program that shows its form, says so and closes itself (a timer), then the console one
        Remove-Item "$t\tos-form" -Recurse -Force -ErrorAction SilentlyContinue
        Copy-Item "$root\tests\forms" "$t\tos-form" -Recurse
        Set-Content "$t\tos-form\main.c" ("#include <stdio.h>`r`n#include `"forms.h`"`r`n`r`nstatic void Quit(AxControl *s, void *d)`r`n{`r`n    (void)s, (void)d;`r`n" +
            "    printf(`"shown: %s, %s\n`", ax_caption(Form1.Self), ax_text(Form1.Edit1));`r`n    ax_close(Form1.Self);`r`n}`r`n`r`n" +
            "int main(int argc, char **argv)`r`n{`r`n    setvbuf(stdout, NULL, _IONBF, 0);`r`n    if (ax_init(argc, argv))`r`n        return 1;`r`n" +
            "    Application_CreateForms();`r`n    AxControl *t = ax_create(AX_TIMER, Form1.Self, `"Quit`");`r`n    ax_set_interval(t, 3000);`r`n" +
            "    ax_on_timer(t, Quit, NULL);`r`n    ax_run();`r`n    ax_done();`r`n    return 0;`r`n}`r`n") -NoNewline -Encoding utf8
        $env:AXL_TOS_VIDEO = 'dummy'
        Invoke-Case 'tos-run' ("open:$t\tos-c\Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:500;waitrun;" +
            "open:$t\tos-form\Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:500;waitrun;quit") @(
            'run: Hello.TOS on tos-m68k, here', 'remote: hello from TOS, 1.414214', 'run: ended, 3',
            'run: Hello.PRG on tos-m68k, here', "~remote: shown: Made from a form, It's #1", 'run: ended, 0', 'ended') -timeout 600000
        if ($gxTos) {
            Invoke-Case 'tos-run-gx' ("open:$t\tos-bas\Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:300;waitbuild;wait:500;waitrun;" +
                "open:$t\tos-pas\Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:300;waitbuild;wait:500;waitrun;quit") @(
                '~remote: hello from Basic 4', 'remote: hello from Pascal 32 1.4', 'run: ended, 0', 'ended') -timeout 600000
        }
        Remove-Item Env:AXL_TOS_VIDEO
        # the same programs with EmuTOS alone (no MiNT) on a 68000 ST, a Falcon without an FPU and a TT
        if (Test-Path "$tg\tos-m68k\hatari\alone.py") {
            $alone = @("c=$t\tos-c\tos-m68k\Debug\Hello.TOS=3=hello from TOS, 1.414214", "form=$t\tos-form\tos-m68k\Debug\Hello.PRG=0=shown: Made from a form, It's #1")
            if ($gxTos) { $alone += "basic=$t\tos-bas\tos-m68k\Debug\Hello.PRG=0=hello from Basic 4", "pascal=$t\tos-pas\tos-m68k\Debug\Hello.PRG=0=hello from Pascal 32 1.4" }
            & py -I -B "$root\tests\tos-alone.py" "$tg\tos-m68k" "$t\tos-alone" @alone | ForEach-Object { Write-Host $_; if ($_ -like 'FAIL*') { $failed++ } }
        } else { Write-Host 'SKIP tos-alone (no hatari\alone.py in the kit: tools\stage-targets.ps1)' }
    } else { Write-Host 'SKIP tos-run (no targets\tos-m68k\tos: tools\stage-targets.ps1)' }
} else { Write-Host 'SKIP tos (no targets\tos-m68k: tools\stage-targets.ps1)' }

# console programs (gui = 0: the target's compiler and sysroot alone) in C and C++ for Linux, FreeBSD and NetBSD on every
# CPU
$elf = [ordered]@{
    'linux-x64' = 'x86-64 /lib64/ld-linux-x86-64.so.2'; 'linux-x32' = 'x86 /lib/ld-linux.so.2'
    'linux-arm64' = 'arm64 /lib/ld-linux-aarch64.so.1'; 'linux-arm32' = 'arm /lib/ld-linux-armhf.so.3'
    'freebsd-x64' = 'x86-64 /libexec/ld-elf.so.1'; 'freebsd-x32' = 'x86 /libexec/ld-elf.so.1'
    'freebsd-arm64' = 'arm64 /libexec/ld-elf.so.1'; 'freebsd-arm32' = 'arm /libexec/ld-elf.so.1'
    'netbsd-x64' = 'x86-64 /libexec/ld.elf_so'; 'netbsd-x32' = 'x86 /libexec/ld.elf_so'
    'netbsd-arm64' = 'arm64 /libexec/ld.elf_so'; 'netbsd-arm32' = 'arm /libexec/ld.elf_so' }
# RISC-V (AES-X's A12), when staged with its compiler (llvm-all beside AESBuilder: LLVM with RISCV)
$riscv = [ordered]@{ 'linux-riscv64' = 'riscv64 /lib/ld-linux-riscv64-lp64d.so.1'; 'linux-riscv32' = 'riscv32 /lib/ld-linux-riscv32-ilp32d.so.1'
    'freebsd-riscv64' = 'riscv64 /libexec/ld-elf.so.1'
    'netbsd-riscv64' = 'riscv64 /libexec/ld.elf_so'; 'netbsd-riscv32' = 'riscv32 /libexec/ld.elf_so' }
foreach ($n in $riscv.Keys) {
    if ((Test-Path "$tg\$n\sysroot\usr\include\stdio.h") -and (Test-Path "$(Split-Path -Parent $Exe)\llvm-all\bin\clang.exe")) { $elf[$n] = $riscv[$n] }
    else { Write-Host "SKIP $n (not staged: tools\stage-targets.ps1)" }
}
if (Test-Path "$tg\linux-x64\sysroot\usr\include\stdio.h") {
    foreach ($k in 'b9-c', 'b9-cpp') { Remove-Item "$t\$k" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\$k" | Out-Null }
    Set-Content "$t\b9-c\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-c\main.c" "#include <stdio.h>`r`n#include <math.h>`r`nint main(void) { printf(`"%f`", sqrt(2.0)); return 0; }`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-cpp\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.cpp`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-cpp\main.cpp" ("#include <iostream>`r`n#include <thread>`r`n#include <vector>`r`nint main() { std::vector<int> v{1}; " +
        "std::thread th([&] { v.push_back(2); }); th.join(); std::cout << v.size() << std::endl; }`r`n") -NoNewline -Encoding ascii
    foreach ($k in 'b9-c', 'b9-cpp') {
        $s = "open:$t\$k\Hello.axproj"; $want = @()
        foreach ($n in $elf.Keys) { $s += ";platform:$n;cmd:Build;waitbuild"; $want += "build: started $n\Debug\Hello"; $want += 'build: ok, 0 warnings' }
        Invoke-Case "console-$k" "$s;quit" ($want + 'ended') -timeout 180000
        $bad = @(foreach ($n in $elf.Keys) { $e = Get-Elf "$t\$k\$n\Debug\Hello"; if ($e -ne $elf[$n]) { "${n}: $e" } })
        if (-not $bad) { Write-Host "PASS console-$k-elf" } else { Write-Host "FAIL console-$k-elf: $($bad -join ', ')"; $failed++ }
    }
    # code help per target (B9d): clangd again with the chosen target's flags, its macros and headers
    Remove-Item "$t\b9-intel" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\b9-intel" | Out-Null
    Set-Content "$t\b9-intel\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-intel\main.c" ("#include <stdio.h>`r`n#if defined(__linux__) && defined(__aarch64__)`r`n#error linux on arm64`r`n" +
        "#elif defined(__FreeBSD__) && defined(__i386__)`r`n#error freebsd on x86`r`n#endif`r`nint main(void) { return 0; }`r`n") -NoNewline -Encoding ascii
    Invoke-Case 'intel-target' ("open:$t\b9-intel\Hello.axproj;waitintel;wait:1500;waitintel;platform:linux-arm64;waitintel;wait:1500;waitintel;" +
        "platform:freebsd-x32;waitintel;wait:1500;waitintel;platform:windows-x64;waitintel;wait:1500;waitintel;quit") @(
        'intel: clangd started, for windows-x64', '~diagnostics: main.c 0 errors', 'intel: clangd started, for linux-arm64',
        'diagnostics: main.c 1 errors, 1 warnings: 3:2 Linux on arm64', 'intel: clangd started, for freebsd-x32',
        'diagnostics: main.c 1 errors, 1 warnings: 5:2 Freebsd on x86', 'ended')
    # gxPascal's {$IFDEF} names per target (B9d; B11 -T NAME): a Pascal program built as the target's; Linux arm64 and
    # FreeBSD x32 each meet their own unknown name, Windows's names undefined for the others
    Remove-Item "$t\b9-pas" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\b9-pas" | Out-Null
    Set-Content "$t\b9-pas\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = Hello.dpr`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-pas\Hello.dpr" ("program Hello;`r`n{`$APPTYPE CONSOLE}`r`nbegin`r`n{`$IFDEF LINUX}{`$IFDEF CPUARM64}`r`n  LinuxOnArm64;`r`n{`$ENDIF}{`$ENDIF}`r`n" +
        "{`$IFDEF FREEBSD}{`$IFDEF CPU32}`r`n  FreeBsdOn32;`r`n{`$ENDIF}{`$ENDIF}`r`n{`$IFDEF UNIX}{`$IFDEF MSWINDOWS}`r`n  BothNames;`r`n{`$ENDIF}{`$ENDIF}`r`n" +
        "  WriteLn('hello');`r`nend.`r`n") -NoNewline -Encoding ascii
    Invoke-Case 'pascal-target' ("open:$t\b9-pas\Hello.axproj;platform:linux-x64;cmd:Build;waitbuild;platform:linux-arm64;cmd:Build;waitbuild;" +
        "platform:freebsd-x32;cmd:Build;waitbuild;platform:windows-x64;cmd:Build;waitbuild;quit") @(
        'build: started linux-x64\Debug\Hello', 'build: ok, 0 warnings', 'build: failed, 1 errors, 0 warnings', 'goto: Hello.dpr 5:3',
        'build: failed, 1 errors, 0 warnings', 'goto: Hello.dpr 8:3', 'build: started Hello.exe', 'build: ok, 0 warnings', 'ended')
    # forms programs (B9e): AESXCL for each target (AES-X's, A8 L7) -- a C one and a C++Builder one (its forms read
    # at run time) built for all eight: its CPU and loader, libaesxcl.so needed and found by rpath $ORIGIN, and
    # beside it what Run sends with it (libaesxcl.so, fonts\, C++'s forms)
    $formsOk = Test-Path "$tg\linux-x64\lib\libaesxcl.so"
    if ($formsOk) {
        foreach ($k in @(@('b9-forms', ''), @('b9-forms-cpp', '|c++'))) {
            $p = $k[0]
            Remove-Item "$t\$p" -Recurse -Force -ErrorAction SilentlyContinue
            $s = "newproject:$t\$p|Hello$($k[1])"; $want = @()
            foreach ($n in $elf.Keys) { $s += ";platform:$n;cmd:Build;waitbuild"; $want += "build: started $n\Debug\Hello"; $want += 'build: ok, 0 warnings' }
            Invoke-Case "forms-$p" "$s;quit" ($want + '~beside the program' + 'ended') -timeout 300000
            $bad = @(foreach ($n in $elf.Keys) {
                $d = "$t\$p\$n\Debug"; $e = Get-Elf "$d\Hello"
                if ($e -ne $elf[$n]) { "${n}: $e" }
                $txt = if (Test-Path "$d\Hello") { [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes("$d\Hello")) } else { '' }
                if (-not $txt.Contains('libaesxcl.so') -or -not $txt.Contains('$ORIGIN')) { "${n}: no libaesxcl.so or `$ORIGIN" }
                if (-not (Test-Path "$d\libaesxcl.so") -or -not (Test-Path "$d\fonts\NOTOSANS.TTF")) { "${n}: nothing beside it" }
                if ($p -eq 'b9-forms-cpp' -and -not (Get-ChildItem "$d\*.?fm" -ErrorAction SilentlyContinue)) { "${n}: no form beside it" }
            })
            if (-not $bad) { Write-Host "PASS forms-$p-elf" } else { Write-Host "FAIL forms-$p-elf: $($bad -join ', ')"; $failed++ }
        }
    }
    # Basic and Pascal for every target (B11): gxbasic or gxpascal -T NAME (its C in NAME\Debug\gen), then the target's
    # compiler with gx's run times for it (AES-X's, A11: the kit's lib\libgx*.a) -- a console program of each and a forms
    # one of each, for all twelve: its CPU and loader; a forms one with libaesxcl.so and fonts\ beside it; then the
    # forms ones as web pages (aesxcl-cc.py --gx)
    if (Test-Path "$tg\linux-x64\lib\libgxrt.a") {
        foreach ($k in 'b11-bas', 'b11-pas') { Remove-Item "$t\$k" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\$k" | Out-Null }
        Set-Content "$t\b11-bas\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = Module1.bas`r`n" -NoNewline -Encoding ascii
        Set-Content "$t\b11-bas\Module1.bas" ("Attribute VB_Name = `"Module1`"`r`nSub Main()`r`n#If Unix Then`r`n    Debug.Print `"hello, Unix`"; Sqr(16)`r`n" +
            "#Else`r`n    Debug.Print `"hello`"`r`n#End If`r`nEnd Sub`r`n") -NoNewline -Encoding ascii
        Set-Content "$t\b11-pas\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = Hello.dpr`r`n" -NoNewline -Encoding ascii
        Set-Content "$t\b11-pas\Hello.dpr" ("program Hello;`r`n{`$APPTYPE CONSOLE}`r`nuses SysUtils;`r`nbegin`r`n  WriteLn('hello, ', {`$IFDEF UNIX}'Unix'{`$ELSE}'?'{`$ENDIF}, ' ', " +
            "SizeOf(Pointer) * 8, ' ', Format('%.1f', [Sqrt(2.0)]));`r`nend.`r`n") -NoNewline -Encoding ascii
        foreach ($k in 'b11-bas', 'b11-pas') {
            $s = "open:$t\$k\Hello.axproj"; $want = @()
            foreach ($n in $elf.Keys) { $s += ";platform:$n;cmd:Build;waitbuild;wait:300;waitbuild"; $want += "build: started $n\Debug\Hello"; $want += 'build: ok, 0 warnings' }
            Invoke-Case "console-$k" "$s;quit" ($want + 'ended') -timeout 600000
            $bad = @(foreach ($n in $elf.Keys) {
                $e = Get-Elf "$t\$k\$n\Debug\Hello"; if ($e -ne $elf[$n]) { "${n}: $e" }
                if (-not (Get-ChildItem "$t\$k\$n\Debug\gen\*.c" -ErrorAction SilentlyContinue)) { "${n}: no gen\*.c" } })
            if (-not $bad) { Write-Host "PASS console-$k-elf" } else { Write-Host "FAIL console-$k-elf: $($bad -join ', ')"; $failed++ }
        }
        if ($formsOk) {
            foreach ($k in @(@('b11-forms-bas', 'basic'), @('b11-forms-pas', 'pascal'))) {
                $p = $k[0]
                Remove-Item "$t\$p" -Recurse -Force -ErrorAction SilentlyContinue
                $s = "newproject:$t\$p|Hello|$($k[1])"; $want = @()
                foreach ($n in $elf.Keys) { $s += ";platform:$n;cmd:Build;waitbuild;wait:300;waitbuild"; $want += "build: started $n\Debug\Hello"; $want += 'build: ok, 0 warnings' }
                Invoke-Case "forms-$p" "$s;quit" ($want + '~beside the program' + 'ended') -timeout 900000
                $bad = @(foreach ($n in $elf.Keys) {
                    $d = "$t\$p\$n\Debug"; $e = Get-Elf "$d\Hello"
                    if ($e -ne $elf[$n]) { "${n}: $e" }
                    if (-not (Test-Path "$d\libaesxcl.so") -or -not (Test-Path "$d\fonts\NOTOSANS.TTF")) { "${n}: nothing beside it" } })
                if (-not $bad) { Write-Host "PASS forms-$p-elf" } else { Write-Host "FAIL forms-$p-elf: $($bad -join ', ')"; $failed++ }
            }
            if (Test-Path "$tg\web\top\out\lib\libgxrt.a") {
                foreach ($p in 'b11-forms-bas', 'b11-forms-pas') {
                    Invoke-Case "web-$p" "open:$t\$p\Hello.axproj;platform:web;cmd:Build;waitbuild;wait:300;waitbuild;quit" @(
                        'build: started web\Debug\index.html', 'build: ok, 0 warnings', 'ended') -timeout 600000
                    $d = "$t\$p\web\Debug"
                    if ((Test-Path "$d\index.html") -and (Test-Path "$d\index.wasm")) {
                        Write-Host "PASS web-$p-page" } else { Write-Host "FAIL web-$p-page: $(@(Get-ChildItem $d -Name) -join ', ')"; $failed++ }
                }
            }
        }
    } else { Write-Host 'SKIP basic, pascal for the targets (no gx run times in out\targets\linux-x64\lib: AES-X linux\cross.py, tools\stage-targets.ps1)' }

    # Run on the target (B9f): a machine in targets\NAME.remote; ssh and scp here stand-ins that log what they are
    # asked (a test folder of targets: AESB_TARGETS); the program's output in the Messages, its exit code; Program
    # Reset ends a program still running (with what its ssh started); a target with no machine says how to name one
    $r = Join-Path $t 'b9-remote'
    if (Test-Path $r) { Get-ChildItem $r -File | Remove-Item -Force } else { New-Item -ItemType Directory $r | Out-Null }
    (Get-Content "$tg\linux-x64.ini" -Raw).Replace('${here}', "$tg\linux-x64") |
        Set-Content "$r\linux-x64.ini" -NoNewline -Encoding ascii
    Set-Content "$r\ssh.cmd" ("@echo off`r`necho ssh %*>>`"%~dp0calls.log`"`r`necho %* | findstr /c:chmod >nul || exit /b 0`r`n" +
        "echo hello from the target`r`nif exist `"%~dp0long`" (echo still running& ping -n 30 127.0.0.1 >nul)`r`nexit /b 3`r`n") -NoNewline -Encoding ascii
    Set-Content "$r\scp.cmd" "@echo off`r`necho scp %*>>`"%~dp0calls.log`"`r`nexit /b 0`r`n" -NoNewline -Encoding ascii
    Set-Content "$r\linux-x64.remote" ("host = 10.0.0.9`r`nuser = pi`r`nport = 2222`r`nkey = C:\keys\id test`r`ndir = ab test`r`n" +
        "display = :0`r`nssh = `"$r\ssh.cmd`"`r`nscp = `"$r\scp.cmd`"`r`n") -NoNewline -Encoding ascii
    $pr = Join-Path $t 'b9-run'
    if (-not (Test-Path $pr)) { New-Item -ItemType Directory $pr | Out-Null }
    Set-Content "$pr\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$pr\main.c" "int main(void) { return 0; }`r`n" -NoNewline -Encoding ascii
    $env:AESB_TARGETS = $r
    Invoke-Case 'run-remote' "open:$pr\Hello.axproj;platform:linux-x64;cmd:RunNoDebug;waitbuild;wait:3000;quit" @(
        'build: ok, 0 warnings', 'run: Hello on linux-x64, pi@10.0.0.9', 'remote: hello from the target', 'run: ended, 3', 'ended')
    $c = Get-Content "$r\calls.log"
    $want = @("ssh -o BatchMode=yes -o ConnectTimeout=15 -p 2222 -i `"C:\keys\id test`" pi@10.0.0.9 `"mkdir -p 'ab test'`"",
        "scp -o BatchMode=yes -o ConnectTimeout=15 -P 2222 -i `"C:\keys\id test`" `"$pr\linux-x64\Debug\Hello`" `"pi@10.0.0.9:ab test/`"",
        "ssh -tt -o BatchMode=yes -o ConnectTimeout=15 -p 2222 -i `"C:\keys\id test`" pi@10.0.0.9 `"cd 'ab test' && chmod +x './Hello' && DISPLAY=:0 './Hello'`"")
    if (($c -join '|') -eq ($want -join '|')) { Write-Host 'PASS run-remote-commands' } else { Write-Host "FAIL run-remote-commands: [$($c -join '|')]"; $failed++ }
    Set-Content "$r\long" 'x'
    Invoke-Case 'run-reset' "open:$pr\Hello.axproj;platform:linux-x64;cmd:RunNoDebug;waitbuild;wait:2500;cmd:Stop;wait:1500;quit" @(
        'remote: still running', 'run: reset', 'run: ended, 1', 'ended')
    Remove-Item "$r\long"
    if ($formsOk) {     # a forms program: AESXCL's library and fonts sent with it (scp -r)
        Remove-Item "$r\calls.log" -ErrorAction SilentlyContinue
        Invoke-Case 'run-remote-forms' "open:$t\b9-forms\Hello.axproj;platform:linux-x64;cmd:RunNoDebug;waitbuild;wait:3000;quit" @(
            'build: ok, 0 warnings', 'build: 2 beside the program', 'run: Hello on linux-x64, pi@10.0.0.9', 'run: ended, 3', 'ended')
        $c = @(Get-Content "$r\calls.log")
        $d = "$t\b9-forms\linux-x64\Debug"
        $want = "scp -r -o BatchMode=yes -o ConnectTimeout=15 -P 2222 -i `"C:\keys\id test`" `"$d\Hello`" `"$d\libaesxcl.so`" `"$d\fonts`" `"pi@10.0.0.9:ab test/`""
        if ($c.Count -eq 3 -and $c[1] -eq $want) { Write-Host 'PASS run-remote-forms-commands' } else { Write-Host "FAIL run-remote-forms-commands: [$($c -join '|')]"; $failed++ }
    }
    $env:AESB_TARGETS = $null
    Invoke-Case 'run-no-machine' "open:$pr\Hello.axproj;platform:freebsd-arm64;cmd:RunNoDebug;waitbuild;quit" @(
        'build: ok, 0 warnings', 'run: no machine for freebsd-arm64', 'ended')
    # a forms program for a target without AESXCL: said so, nothing run (one without it staged)
    if (-not $formsOk) {
        Remove-Item "$t\b9-forms" -Recurse -Force -ErrorAction SilentlyContinue
        Invoke-Case 'linux-forms' "newproject:$t\b9-forms|Hello;platform:linux-x64;cmd:Build;quit" @(
            'platform: linux-x64', 'build: no AESXCL for linux-x64', 'ended')
    }
} else { Write-Host 'SKIP linux, freebsd (no out\targets\linux-x64\sysroot: tools\stage-targets.ps1)' }

# Windows x86 and arm64 (2026-12-12): a C and a C++ forms project built for each with llvm-mingw's clang and AES-X's
# SDK for it -- the program's CPU read from its PE header, the AES's font beside it; x86 Run on this PC (WOW64), Debug
# without the debugger (llvm-mingw's LLDB is 64-bit); arm64 Run wants a machine (windows-arm64.remote)
function Get-PeMachine($path)
{
    $b = [IO.File]::ReadAllBytes($path)
    $pe = [BitConverter]::ToInt32($b, 0x3C)
    switch ([BitConverter]::ToUInt16($b, $pe + 4)) { 0x14C { 'i386' } 0xAA64 { 'arm64' } 0x8664 { 'x64' } default { 'other' } }
}
if ((Test-Path "$tg\windows-x86\lib\libaesxcl.a") -and (Test-Path "$tg\windows-arm64\lib\libaesxcl.a")) {
    foreach ($w in @(@('x86', 'i386'), @('arm64', 'arm64'))) {
        $a = $w[0]
        foreach ($lang in @(@('c', ''), @('cpp', '|c++'))) {
            $d = "$t\win-$a-$($lang[0])"
            Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
            Invoke-Case "win-$a-$($lang[0])" "newproject:$d|Hello$($lang[1]);platform:windows-$a;cmd:Build;waitbuild;quit" @(
                "platform: windows-$a", "build: started windows-$a\Debug\Hello.exe", 'build: ok, 0 warnings', 'ended')
            $prog = "$d\windows-$a\Debug\Hello.exe"      # (not $exe: PowerShell's names ignore case -- $Exe is AESBuilder)
            $m = if (Test-Path $prog) { Get-PeMachine $prog } else { 'none' }
            if ($m -eq $w[1] -and (Test-Path "$d\windows-$a\Debug\fonts\UNIFONT.OTF")) { Write-Host "PASS win-$a-$($lang[0])-pe" }
            else { Write-Host "FAIL win-$a-$($lang[0])-pe: $m"; $failed++ }
        }
    }
    Invoke-Case 'win-x86-run' "open:$t\win-x86-c\Hello.axproj;platform:windows-x86;cmd:RunNoDebug;waitbuild;wait:3000;quit" @(
        'build: ok, 0 warnings', 'run: windows-x86\Debug\Hello.exe', 'ended')
    Invoke-Case 'win-x86-debug' "open:$t\win-x86-c\Hello.axproj;platform:windows-x86;cmd:Run;waitbuild;wait:3000;quit" @(
        'run: no debugger on windows-x86 yet', 'run: windows-x86\Debug\Hello.exe', 'ended')
    Invoke-Case 'win-arm64-run' "open:$t\win-arm64-c\Hello.axproj;platform:windows-arm64;cmd:RunNoDebug;waitbuild;quit" @(
        'build: ok, 0 warnings', 'run: no machine for windows-arm64', 'ended')
} else { Write-Host 'SKIP windows-x86, windows-arm64 (no out\targets\windows-x86\lib: tools\stage-targets.ps1, AES-X spike\build.ps1 -Arch)' }

# Run on GemX in QEMU (B9f): this PC's machine (out\targets\gemx-x64.remote, as targets\gemx-x64.remote.example:
# GemX's base0 disk, only read) started by Run, no window (GEMX_VM_HEADLESS); a console program, then a forms
# program under GEM.PRG /X that shows its form and closes it after 3 s (the forms test's, a timer added); the
# machine stopped as AESBuilder ends
if (Test-Path "$tg\gemx-x64.remote") {
    foreach ($k in 'b9-gemx-run') { Remove-Item "$t\$k" -Recurse -Force -ErrorAction SilentlyContinue; New-Item -ItemType Directory "$t\$k" | Out-Null }
    Set-Content "$t\b9-gemx-run\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$t\b9-gemx-run\main.c" ("#include <stdio.h>`r`n#include <sys/utsname.h>`r`nint main(void) { struct utsname u; uname(&u); " +
        "printf(`"hello from %s %s`\n`", u.sysname, u.machine); return 3; }`r`n") -NoNewline -Encoding ascii
    Remove-Item "$t\b9-gemx-form" -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item "$root\tests\forms" "$t\b9-gemx-form" -Recurse
    Set-Content "$t\b9-gemx-form\main.c" ("#include <stdio.h>`r`n#include `"forms.h`"`r`n`r`nstatic void Quit(AxControl *s, void *d)`r`n{`r`n    (void)s, (void)d;`r`n" +
        "    printf(`"shown: %s, %s`\n`", ax_caption(Form1.Self), ax_text(Form1.Edit1));`r`n    ax_close(Form1.Self);`r`n}`r`n`r`n" +
        "int main(int argc, char **argv)`r`n{`r`n    setvbuf(stdout, NULL, _IONBF, 0);`r`n    if (ax_init(argc, argv))`r`n        return 1;`r`n" +
        "    Application_CreateForms();`r`n    AxControl *t = ax_create(AX_TIMER, Form1.Self, `"Quit`");`r`n    ax_set_interval(t, 3000);`r`n" +
        "    ax_on_timer(t, Quit, NULL);`r`n    ax_run();`r`n    printf(`"ended: %s`\n`", ax_text(Form1.Edit1));`r`n    ax_done();`r`n    return 0;`r`n}`r`n") -NoNewline -Encoding utf8
    $env:GEMX_VM_HEADLESS = '1'
    $greek = [string]::new([char[]](922, 945, 955, 951, 956, 941, 961, 945))
    # (B11: B11's Basic and Pascal console programs too, built with GemX's gx run times)
    $lang = ''; $langWant = @()
    if ((Test-Path "$tg\gemx-x64\lib\libgxrt.a") -and (Test-Path "$t\b11-bas\Hello.axproj")) {
        $lang = "open:$t\b11-bas\Hello.axproj;platform:gemx-x64;cmd:RunNoDebug;waitbuild;wait:500;waitbuild;wait:500;waitrun;" +
            "open:$t\b11-pas\Hello.axproj;platform:gemx-x64;cmd:RunNoDebug;waitbuild;wait:500;waitbuild;wait:500;waitrun;"
        $langWant = @('~remote: hello, Unix 4', '~remote: hello, Unix 64 1.4')
    }
    Invoke-Case 'gemx-qemu' ("open:$t\b9-gemx-run\Hello.axproj;platform:gemx-x64;cmd:RunNoDebug;waitbuild;wait:500;waitrun;" +
        "open:$t\b9-gemx-form\Hello.axproj;platform:gemx-x64;cmd:RunNoDebug;waitbuild;wait:500;waitrun;" + $lang + "quit") (@(
        'run: Hello.PRG on gemx-x64, gate@127.0.0.1', '~remote: gemx-vm: up at 127.0.0.1:2240', 'remote: hello from Linux x86_64',
        'run: ended, 3', '~remote: GEM: the AES''s server on /run/gem/socket', "~remote: shown: Made from a form, It's #1, ",
        'remote: GEM: ended', 'run: ended, 0', 'run: machine stopped', 'ended') + $langWant) -timeout 600000
    $env:GEMX_VM_HEADLESS = $null
    if ([IO.File]::ReadAllText("$t\gemx-qemu.out", [Text.Encoding]::UTF8).Contains("shown: Made from a form, It's #1, $greek")) {
        Write-Host 'PASS gemx-qemu-text' } else { Write-Host 'FAIL gemx-qemu-text (the form''s Greek text)'; $failed++ }
    if (-not (Get-CimInstance Win32_Process -Filter "Name='qemu-system-x86_64.exe'" | Where-Object { $_.CommandLine -like '*aesbuilder-gemx*' })) {
        Write-Host 'PASS gemx-qemu-stopped' } else { Write-Host 'FAIL gemx-qemu-stopped: QEMU still running'; $failed++ }
} else { Write-Host 'SKIP gemx-qemu (no out\targets\gemx-x64.remote: this PC''s GemX machine)' }

if (Test-Path "$tg\web\top\out\lib\libaxxcl.a") {
    # a forms program as a web page (Emscripten: about a minute)
    Remove-Item "$t\p4" -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-Case 'web' "newproject:$t\p4|Hello;platform:web;cmd:Build;waitbuild;quit" @(
        'platform: web', 'build: started web\Debug\index.html', 'build: ok, 0 warnings', 'ended') -timeout 300000
    if ((Test-Path "$t\p4\web\Debug\index.wasm") -and (Test-Path "$t\p4\web\Debug\index.js")) { Write-Host 'PASS web-page' } else {
        Write-Host 'FAIL web-page'; $failed++ }
    # Run for the web (B9f): the page served on 127.0.0.1 (no browser in the tests), fetched while AESBuilder runs;
    # the server ended with AESBuilder
    $env:AESB_NO_BROWSER = '1'
    $env:AESB_SCRIPT = "open:$t\p4\Hello.axproj;platform:web;cmd:RunNoDebug;waitbuild;wait:6000;quit"
    $p = Start-Process $Exe -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\web-run.out" -RedirectStandardError "$t\web-run.err"
    $got = $null
    for ($i = 0; $i -lt 400 -and -not $p.HasExited; $i++) {
        Start-Sleep -Milliseconds 500
        try { $got = Invoke-WebRequest 'http://127.0.0.1:8765/index.html' -UseBasicParsing -TimeoutSec 2; if ($got.StatusCode -eq 200) { break } } catch { }
    }
    $null = $p.WaitForExit(60000)
    $env:AESB_SCRIPT = $null; $env:AESB_NO_BROWSER = $null
    Start-Sleep 1
    $after = $true; try { Invoke-WebRequest 'http://127.0.0.1:8765/index.html' -UseBasicParsing -TimeoutSec 2 | Out-Null } catch { $after = $false }
    $o = Get-Content "$t\web-run.out"
    if ($got -and $got.StatusCode -eq 200 -and $got.Content.Contains('index.js') -and ($o -contains 'run: web at http://127.0.0.1:8765/index.html') -and
        -not $after) { Write-Host 'PASS web-run' } else { Write-Host "FAIL web-run: fetched $($got.StatusCode), up after: $after"; $failed++ }
} else { Write-Host 'SKIP web (no out\targets\web: tools\stage-targets.ps1)' }

if ($failed) { Write-Host "$failed failed"; exit 1 }
Write-Host 'all passed'
