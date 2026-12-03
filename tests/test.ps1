# AESBuilder's tests: out\aesbuilder.exe driven by AESB_SCRIPT (its own steps, src\script.c) and AESW_INJECT (the
# AES shell's: keys as a user types them), its trace on stdout checked line by line.  Run after build.ps1.
# The projects are made in out\t\; Hello.exe started by Run is ended by the test.
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out'
$t = Join-Path $out 't'
$failed = 0

function Invoke-Case($name, $script, [string[]]$expect, [string]$inject = '', [string[]]$argv = @())
{
    $env:AESB_SCRIPT = $script
    if ($inject) { $env:AESW_INJECT = $inject }
    $more = @{}; if ($argv.Count) { $more.ArgumentList = $argv }
    $p = Start-Process "$out\aesbuilder.exe" @more -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\$name.out" -RedirectStandardError "$t\$name.err"
    $done = $p.WaitForExit(60000)
    if (-not $done) { $p.Kill() }
    Remove-Item Env:AESB_SCRIPT, Env:AESW_INJECT -ErrorAction SilentlyContinue
    Get-Process Hello -ErrorAction SilentlyContinue | Stop-Process -Force
    $got = @(Get-Content "$t\$name.out")
    $missing = @($expect | Where-Object { $e = $_; -not ($got | Where-Object { $_ -eq $e -or ($e.StartsWith('~') -and $_.Contains($e.Substring(1))) }) })
    if ($done -and $missing.Count -eq 0) {
        Write-Host "PASS $name"
    } else {
        Write-Host "FAIL $name (ended: $done)"
        $missing | ForEach-Object { Write-Host "   missing: $_" }
        $script:failed++
    }
}

function New-Project($dir, $main)
{
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $dir | Out-Null
    Set-Content "$dir\Hello.axproj" "; AESBuilder project`r`nname = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 1`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
    Set-Content "$dir\main.c" $main.Replace("`r`n", "`n").Replace("`n", "`r`n") -NoNewline -Encoding ascii
}

New-Item -ItemType Directory -Force $t | Out-Null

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
    '~shown main.c 9:12 *, modified 1', 'saved: main.c', 'build: ok, 0 warnings', 'run: Hello.exe', 'ended')

# the keys from inside the editor (Scintilla's window): a space typed, then F9 (Run: saved, built, run) and Ctrl+S
New-Project "$t\p3" $good
Invoke-Case 'keys' "open:$t\p3\Hello.axproj;wait:3500;state;wait:4000;state;quit" @(
    'command: Run', 'saved: main.c', 'build: ok, 0 warnings', 'run: Hello.exe', 'command: Save',
    '~shown main.c 1:3, modified 0', 'ended') 'wait:1800;ntype: ;nkey:78,0,4300;wait:4000;ntype:x;nkey:53,4,1F13'

# a changed file when AESBuilder closes: GEM's alert asks (Return: Save), the file is saved
New-Project "$t\p4" $good
Invoke-Case 'ask-save' "open:$t\p4\main.c;type:/* changed */;quit" @(
    'open: main.c, 12 lines', 'ask save: main.c -> 1', 'saved: main.c', 'close query: 1', 'ended') 'wait:2500;key:1C0D'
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
     "obj:CheckBox1;sel:Button1;prop:Caption=&OK;prop:Default=True;insp:Caption;dz:dbl;insp:OnClick;" +
     "prop:Name=1bad;prop:Left=abc;prop:Align=alWrong;sel:Panel1;cmd:Copy;cmd:Paste;obj:Panel2;obj:CheckBox2;" +
     "dz:key:53;obj:Panel2;cmd:Undo;obj:Panel2;cmd:Redo;obj:Panel2;tool:TPageControl;dz:click:16,176;cmd:NewPage;" +
     "tool:TLabel;dz:click:40,224;state;cmd:Save;quit"
Invoke-Case 'designer' $s @(
    'open: Form1.xfm, the form Form1 with 0 components, its client at 271,101', 'drop: Button1 at 104,104 in Form1',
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

# the real mouse on the overlay (the AES shell's clicks): a drop, a drag, Delete (the overlay has the keys), undo
New-Form "$t\f2"
Invoke-Case 'designer-mouse' "open:$t\f2\Form1.xfm;tool:TButton;wait:11000;obj:Button1;cmd:Save;quit" @(
    'drop: Button1 at 64,152 in Form1', 'moved: Button1 to 104,176', 'deleted: Button1', 'undo: 2 left',
    'obj: Button1 TButton in Form1 at 104,176 size 75x25', 'saved: Form1.xfm', 'ended') 'wait:2200;clickw:331,251;wait:600;downw:372,265;wait:250;movew:392,277;wait:250;movew:412,289;wait:400;upw:412,289;wait:800;key:5300;wait:600;key:2C1A,4'

# Alt+F12: the form as its text (Scintilla, .xfm colours), changed there, back to the form
New-Form "$t\f3"
Invoke-Case 'form-text' "open:$t\f3\Form1.xfm;cmd:ToggleForm;state;replace:'Form1'|'Hello';cmd:ToggleForm;state;insp:Caption;quit" @(
    'view: Form1.xfm as text', 'state: project -, 0 files, 1 pages, shown Form1.xfm 1:1, modified 0', 'replaced: 1',
    'saved: Form1.xfm', 'view: Form1.xfm as form', 'insp: Caption = Hello', 'ended')
# Delphi's own text form (.dfm) opens in the designer too
New-Item -ItemType Directory -Force "$t\f4" | Out-Null
Set-Content "$t\f4\Unit1.dfm" "object Form1: TForm1`r`n  Caption = 'From Delphi'`r`n  ClientHeight = 200`r`n  ClientWidth = 300`r`n  object Button1: TButton`r`n    Left = 8`r`n    Top = 8`r`n    Width = 75`r`n    Height = 25`r`n    Caption = 'OK'`r`n    TabOrder = 0`r`n  end`r`nend`r`n" -NoNewline -Encoding ascii
Invoke-Case 'delphi-dfm' "open:$t\f4\Unit1.dfm;insp:Caption;quit" @(
    'open: Unit1.dfm, the form Form1 with 1 components, its client at 271,101', 'insp: Caption = From Delphi', 'ended')

if ($failed) { Write-Host "$failed failed"; exit 1 }
Write-Host 'all passed'
