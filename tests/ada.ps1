# AESBuilder's tests for Ada: projects, forms, handlers, builds with gxAda (GXADA_HOME, else build.ps1's -GxAda), the
# debugger.  Run after build.ps1; test.ps1 runs them too.  The projects are made in out\t\.
#   .\tests\ada.ps1 [-Exe <an AESBuilder.exe>]
param([string]$Exe = '')
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'out'
$t = Join-Path $out 't'
if (-not $Exe) { $Exe = "$out\aesbuilder.exe" }
$failed = 0
New-Item -ItemType Directory -Force $t | Out-Null
$env:AESB_SETTINGS = "$t\AESBUILD.INF"
. "$PSScriptRoot\common.ps1"

function Test-That($name, $ok, $what)
{
    if ($ok) { Write-Host "PASS $name" } else { Write-Host "FAIL ${name}: [$what]"; $script:failed++ }
}

# a program run with AESXCL's own test steps; what it wrote
function Invoke-Program($dir, $inject)
{
    $env:AESW_INJECT = $inject
    $p = Start-Process "$dir\Hello.exe" -PassThru -WorkingDirectory $dir -RedirectStandardOutput "$dir.run" -RedirectStandardError "$dir.err"
    $ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
    Remove-Item Env:AESW_INJECT
    $o = [IO.File]::ReadAllText("$dir.run")
    if ($ended) { $o } else { "not ended: $o" }
}

function New-AdaProject($dir, $files, $gui = 1, $flags = '-O1')
{
    Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $dir | Out-Null
    foreach ($f in $files.Keys) { [IO.File]::WriteAllText("$dir\$f", $files[$f].Replace("`r`n", "`n").Replace("`n", "`r`n")) }
    $list = -join ($files.Keys | ForEach-Object { "file = $_`r`n" })
    [IO.File]::WriteAllText("$dir\Hello.axproj", "name = Hello`r`noutput = Hello.exe`r`ncflags = $flags`r`ngui = $gui`r`n$list")
}

# File > New has Ada only where its compiler is
Invoke-Case 'ada-menu' 'menu:NewProjectAda;menu:NewProjectPascal;quit' @('menu: NewProjectAda is there', 'menu: NewProjectPascal is there', 'ended')
Invoke-Case 'ada-menu-none' 'menu:NewProjectAda;menu:NewProjectPascal;quit' @('menu: NewProjectAda is not there', 'menu: NewProjectPascal is there', 'ended') -env @{ GXADA_HOME = "$t\no-gxada" }

# a new project: its four files, its specification made from the form; built, run without its .xfm, its button clicked
Remove-Item "$t\ada1", "$t\ada1run" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ada-project' ("newproject:$t\ada1|Hello|ada;state;open:$t\ada1\unit1.adb;" +
    "replace:Form1.Label1.Set_Caption (`"Hello from Hello`")\;|Ada.Text_IO.Put_Line (`"clicked: `" & Component'Class (Sender).Name & `", `" & Form1.Label1.Caption)\; Form1.Close\;;" +
    "replace:package body Unit1 is|with Ada.Text_IO\; package body Unit1 is;cmd:Build;waitbuild;quit") @(
    'unit: unit1.ads, 1 handlers', 'project: Hello, 4 files', 'open: hello.adb, 9 lines', 'open: unit1.adb, 9 lines',
    'state: project Hello, 4 files, 1 pages, shown hello.adb 1:1, modified 0', 'replaced: 1', 'saved: unit1.adb',
    'forms: 1 made as Ada in gen\ada', 'build: started Hello.exe', 'build: ok, 0 warnings', 'ended')
New-Item -ItemType Directory "$t\ada1run" | Out-Null       # (the program, AESXCL's DLL and its fonts: no .xfm)
Copy-Item "$t\ada1\Hello.exe", "$t\ada1\aesxcl.dll", "$t\ada1\fonts" "$t\ada1run" -Recurse
$o = Invoke-Program "$t\ada1run" 'wait:1500;clickw:160,94;wait:800;close'
Test-That 'ada-run' $o.Contains('clicked: Button1, Press the button.') $o

# handlers named by the designer: both files, a key press's parameters on a line of their own, a panel's field, the
# form's OnCreate; the unit's own declarations kept; a second form, made by the program too; F12; then it builds
Remove-Item "$t\ada2" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ada-stubs' ("newproject:$t\ada2|Hello|ada;open:$t\ada2\unit1.ads;replace:--  The unit's own declarations|Count : Natural := 0\;;" +
    "open:$t\ada2\Unit1.xfm;sel:Label1;dz:dbl;line;open:$t\ada2\Unit1.xfm;tool:TEdit;dz:click:24,50;prop:OnKeyPress=Edit1_Key_Press;" +
    "open:$t\ada2\Unit1.xfm;tool:TPanel;dz:click:200,10;sel:Button1;dz:dbl;state;cmd:ToggleUnit;sel:Form1;dz:dbl;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    'open: Unit1.xfm, the form Form1 with 2 components, its client at 311,98', 'set: OnClick = Label1_Click',
    'stub: Label1_Click made in unit1.adb, line 8', 'goto: unit1.adb 10:7', 'line: 10 [      null;]',
    'stub: Edit1_Key_Press made in unit1.adb, line 13', 'drop: Panel1 at 200,8 in Form1', 'stub: Button1_Click there in unit1.adb, line 3',
    'toggle: Design', 'set: OnCreate = Form_Create', '~stub: Form_Create made in unit1.adb', 'saved: Unit1.xfm', 'saved: unit1.adb',
    'saved: unit1.ads', 'build: ok, 0 warnings', 'ended')
$u = Get-Content "$t\ada2\unit1.ads" -Raw
Test-That 'ada-stubs-spec' ($u.Contains("      Label1  : Controls.Label;`r`n") -and $u.Contains("      Panel1  : Controls.Panel;`r`n") -and
    $u.Contains('procedure Edit1_Key_Press (Sender : in out Component''Class; Key : in out Wide_Wide_Character);') -and
    $u.Contains('procedure Form_Create (Sender : in out Component''Class);') -and $u.Contains('   Count : Natural := 0;') -and
    ([regex]::Matches($u, 'AESBuilder: made from').Count -eq 1)) $u

# every component of the Palette, names Ada does not take as they are, texts with quotes and Greek, more lines than one
# constant takes, a handler of each kind; TCodeEdit and two events that Ada has not: said, the rest works
$kinds = 'TLabel TButton TEdit TMemo TCheckBox TRadioButton TListBox TComboBox TScrollBar TGroupBox TPanel TMainMenu TPopupMenu ' +
    'TCheckListBox TBevel TSplitter TStringGrid TPaintBox TTimer TTrackBar TProgressBar TUpDown TStatusBar TTreeView TListView ' +
    'TOpenDialog TSaveDialog TBitBtn TSpeedButton TMaskEdit TRichEdit TImage TShape TDrawGrid TColorBox TDateTimePicker TMonthCalendar ' +
    'TRadioGroup TStaticText TLabeledEdit TScrollBox TToolBar THeaderControl TTabControl TColorDialog TFontDialog'
$x = "object Form1: TForm1`n  Caption = 'Say `"hi`" '#915#949#953#940`n  ClientHeight = 400`n  ClientWidth = 600`n  KeyPreview = True`n" +
    "  OnCreate = Form_Create`n  OnDestroy = Form_Destroy`n  OnClose = Form_Close`n  OnCloseQuery = Form_Close_Query`n  OnKeyPress = Form_Key_Press`n  OnKeyDown = Form_Key_Down`n"
$y = 0
foreach ($k in $kinds.Split(' ')) {
    $x += "  object $($k.Substring(1))1: $k`n"
    if ($k -notmatch 'Menu|Dialog|Timer') { $x += "    Left = 8`n    Top = $y`n    Width = 80`n    Height = 20`n"; $y += 8 }
    if ($k -eq 'TPaintBox') { $x += "    OnMouseDown = Mouse`n    OnMouseUp = Mouse`n" }
    $x += "  end`n"
}
$x += "  object PageControl1: TPageControl`n    Left = 300`n    Top = 8`n    Width = 200`n    Height = 90`n    object Sheet_1: TTabSheet`n      Caption = 'One'`n      object Exit: TButton`n" +
    "        Left = 4`n        Top = 4`n        Width = 60`n        Height = 20`n        OnClick = Accept`n      end`n    end`n  end`n" +
    "  object Controls: TButton`n    Left = 300`n    Top = 110`n    Width = 60`n    Height = 20`n    OnClick = Accept`n  end`n" +
    "  object opt_1: TRadioButton`n    Left = 300`n    Top = 140`n    Width = 60`n    Height = 20`n    Tag = 7`n  end`n" +
    "  object Code: TCodeEdit`n    Left = 300`n    Top = 200`n    Width = 100`n    Height = 90`n  end`nend`n"
$main = "with AESXCL.Application;`nwith Ada.Text_IO;`nwith Unit1.Layout;`nprocedure Hello is`nbegin`n   Unit1.Layout.Load;`n" +
    "   Ada.Text_IO.Put_Line (Unit1.Form1.Caption & Unit1.Form1.Opt_1.Tag'Image);`n   AESXCL.Application.Run (Unit1.Form1);`nend Hello;`n"
New-AdaProject "$t\ada4" ([ordered]@{ 'hello.adb' = $main; 'Unit1.xfm' = $x })
Invoke-Case 'ada-components' ("open:$t\ada4\Hello.axproj;open:$t\ada4\Unit1.xfm;sel:Exit;dz:dbl;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    'open: Unit1.xfm, the form Form1 with 50 components, its client at 311,98', '~stub: Accept_Item there in unit1.adb',
    '~warning: Form1.OnDestroy: a form in Ada does not have this event', 'build: ok, 1 warnings', 'ended') -env @{ AESB_TRACE_CMD = '1' }
$o = Invoke-Program "$t\ada4" 'wait:1500;close'
Test-That 'ada-components-run' $o.Contains("Say `"hi`" $([char]0x393)$([char]0x3b5)$([char]0x3b9)$([char]0x3ac) 7") $o

# AESXCL's newer events, offered by the Object Inspector for Ada: a key let go, a form's window on top and not any more;
# each handler with its parameters, the program built and told of them
Remove-Item "$t\ada8" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ada-events' ("newproject:$t\ada8|Hello|ada;open:$t\ada8\Unit1.xfm;tool:TEdit;dz:click:24,50;insp:OnKeyUp;prop:OnKeyUp=Edit1_Key_Up;" +
    "open:$t\ada8\Unit1.xfm;sel:Form1;insp:OnActivate;insp:OnKeyUp;prop:OnActivate=Form_Activate;open:$t\ada8\Unit1.xfm;sel:Form1;" +
    "prop:OnDeactivate=Form_Deactivate;cmd:SaveAll;open:$t\ada8\unit1.adb;replace:package body Unit1 is|with Ada.Text_IO\; package body Unit1 is;" +
    "cmd:SaveAll;quit") @(
    'insp: OnKeyUp = ', 'insp: OnActivate = ', '~stub: Edit1_Key_Up made in unit1.adb', '~stub: Form_Activate made in unit1.adb',
    '~stub: Form_Deactivate made in unit1.adb', 'ended')
$u = Get-Content "$t\ada8\unit1.ads" -Raw
Test-That 'ada-events-spec' ($u.Contains("procedure Edit1_Key_Up (Sender : in out Component'Class; Key : in out Key_Code; Shift : Shift_State);") -and
    $u.Contains("procedure Form_Activate (Sender : in out Component'Class);") -and $u.Contains("procedure Form_Deactivate (Sender : in out Component'Class);")) $u
$b = [IO.File]::ReadAllText("$t\ada8\unit1.adb")            # (each handler says that it was called)
$b = [regex]::Replace($b, "(?s)(procedure (Edit1_Key_Up|Form_Activate|Form_Deactivate) .*?\r?\n   begin\r?\n)      null;", "`$1      Ada.Text_IO.Put_Line (`"`$2`");")
[IO.File]::WriteAllText("$t\ada8\unit1.adb", $b)
Invoke-Case 'ada-events-build' "open:$t\ada8\Hello.axproj;cmd:Build;waitbuild;quit" @('build: ok, 0 warnings', 'ended')
$o = Invoke-Program "$t\ada8" 'wait:1500;clickw:40,62;wait:300;type:a;wait:500;close'
Test-That 'ada-events-run' ($o.Contains('Form_Activate') -and $o.Contains('Edit1_Key_Up')) $o

# a compiler's error at its line, shown; put right and built again; the form file's own error at its line; a program
# without windows with a C file and its options; no program in the project
New-AdaProject "$t\ada5" ([ordered]@{ 'hello.adb' = "with Ada.Text_IO;`nprocedure Hello is`n   function Twice (N : Integer) return Integer with Import, Convention => C, External_Name => `"twice`";`nbegin`n" +
    "   Ada.Text_IO.Put_Line (Twice (21)'Image & Missing);`nend Hello;`n"; 'twice.c' = "int twice(int n) { return 2 * n; }`n" }) 0 '-O2 -gnatwa'
Invoke-Case 'ada-errors' ("open:$t\ada5\Hello.axproj;cmd:Build;waitbuild;state;replace: & Missing|;cmd:Build;waitbuild;quit") @(
    'build: failed, 1 errors, 0 warnings', 'goto: hello.adb 5:45', 'replaced: 1', 'build: ok, 0 warnings', 'ended')
$o = & "$t\ada5\Hello.exe"
Test-That 'ada-console' ("$o" -eq ' 42') $o
New-AdaProject "$t\ada6" ([ordered]@{ 'unit1.ads' = "package Unit1 is`nend Unit1;`n"; 'Unit2.xfm' = "object Form2: TForm2`n  Caption = `n  oops`nend`n" })
Invoke-Case 'ada-bad-form' "open:$t\ada6\Hello.axproj;cmd:Build;waitbuild;quit" @('build: failed, a form', 'ended')
New-AdaProject "$t\ada7" ([ordered]@{ 'unit1.ads' = "package Unit1 is`nend Unit1;`n" })
Invoke-Case 'ada-no-program' "open:$t\ada7\Hello.axproj;cmd:Build;waitbuild;quit" @('build: nothing', 'ended')
$env:GXADA_HOME = "$t\nowhere"
Invoke-Case 'ada-no-gxada' "open:$t\ada7\Hello.axproj;cmd:Build;waitbuild;quit" @('build: no gxAda', 'ended')
Remove-Item Env:GXADA_HOME

# a project's name that Ada does not take; a form of a file name in mixed case beside it
Remove-Item "$t\ada8" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ada-names' "newproject:$t\ada8|2 My-App ``x``|ada;cmd:Build;waitbuild;quit" @('open: n2_my_app_x.adb, 9 lines', 'build: ok, 0 warnings', 'ended')

# for other systems: gxada's own kits; one gxAda has not
$h = "newproject:$t\ada9|Hello|ada"; $want = @()
Remove-Item "$t\ada9" -Recurse -Force -ErrorAction SilentlyContinue
$to = 'windows-x86', 'linux-x64', 'linux-arm64', 'freebsd-x64', 'netbsd-arm32', 'gemx-x64'
foreach ($n in $to) { $h += ";platform:$n;cmd:Build;waitbuild"; $want += "~build: started $n\Debug\Hello"; $want += 'build: ok, 0 warnings' }
Invoke-Case 'ada-targets' "$h;platform:tos-m68k;cmd:Build;waitbuild;quit" ($want + '~beside the program' + 'build: gxAda has no tos-m68k' + 'ended') -timeout 200000
$magic = @{ 'windows-x86' = 0x5a4d; 'linux-x64' = 62; 'linux-arm64' = 183; 'freebsd-x64' = 62; 'netbsd-arm32' = 40; 'gemx-x64' = 62 }
$bad = @(foreach ($n in $to) {
    $f = Get-ChildItem "$t\ada9\$n\Debug\Hello*" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if (-not $f) { "${n}: none"; continue }
    $b = [IO.File]::ReadAllBytes($f.FullName); $m = if ($b[0] -eq 0x7f) { $b[18] + 256 * $b[19] } else { $b[0] + 256 * $b[1] }
    if ($m -ne $magic[$n]) { "${n}: machine $m" }
    if ($n -notmatch 'gemx' -and -not (Test-Path "$t\ada9\$n\Debug\fonts")) { "${n}: no fonts" }
})
Test-That 'ada-targets-files' (-not $bad) ($bad -join ', ')

# the debugger (LLDB): a breakpoint in what the form's OnCreate calls, its variables (a constant, a String made as it
# runs, an Unbounded_String, a record, a range type), a step, the stack with Ada's names, an exception's handler
Remove-Item "$t\adad" -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'ada-debug-new' "newproject:$t\adad|Hello|ada;open:$t\adad\Unit1.xfm;sel:Form1;dz:dbl;cmd:SaveAll;quit" @('project: Hello, 4 files', 'saved: unit1.adb', 'ended')
$body = @'
with Ada.Text_IO;
with Ada.Strings.Unbounded; use Ada.Strings.Unbounded;
with GNAT.OS_Lib;
package body Unit1 is

   type Percent is range 0 .. 100;
   type Point is record X, Y : Integer; end record;
   type Name_Ref is access String;

   procedure Work (N : Integer; What : String) is
      Text : constant String := What & "!";
      Long : Unbounded_String := To_Unbounded_String ("unbounded " & What);
      Ref  : Name_Ref := new String'("heap");
      P    : Point := (N, N + 1);
      Part : Percent := 55;
   begin
      P.X := P.X * 2;
      Ada.Text_IO.Put_Line (Text & P.X'Image & Part'Image & Ref.all & To_String (Long));
      raise Program_Error;
   exception
      when Program_Error =>
         Ada.Text_IO.Put_Line ("handled");
   end Work;

   procedure Button1_Click (Sender : in out Component'Class) is null;

   procedure Form_Create (Sender : in out Component'Class) is
   begin
      Work (21, "tea");
      GNAT.OS_Lib.OS_Exit (0);
   end Form_Create;

end Unit1;
'@
[IO.File]::WriteAllText("$t\adad\unit1.adb", $body)
$at = (Select-String -Path "$t\adad\unit1.adb" -Pattern 'P.X := P.X').LineNumber
$h = (Select-String -Path "$t\adad\unit1.adb" -Pattern '"handled"').LineNumber
Invoke-Case 'ada-debug' ("open:$t\adad\Hello.axproj;open:$t\adad\unit1.adb;goto:$at;cmd:ToggleBreakpoint;goto:$h;cmd:ToggleBreakpoint;cmd:Run;waitbuild;" +
    "waitstop;wait:800;cmd:StepOver;waitstop;wait:800;cmd:Run;waitstop;wait:800;cmd:Run;waitend;quit") @(
    "breakpoint: unit1.adb:$at on", 'build: ok, 0 warnings', 'debug: started Hello.exe', 'debug: stopped, breakpoint', "~stack: work (unit1.adb:$at)",
    '~n = 21, what = "tea", text = "tea!", long = "unbounded tea"', '~ref = "heap"', '~part = 55', "debug: at unit1.adb:$($at + 1)",
    "debug: at unit1.adb:$h", 'output: handled', 'debug: exited 0', 'debug: ended', 'ended')

# code help (AdaCore's Ada Language Server, in gxAda's lsp): a clean project; a component's and AESXCL's names after a
# dot, a call's parameters, a name of the program's own at a statement's start, an attribute; Find Declaration in the
# form's package and in AESXCL's; Format Source, undone in one step; an error as typed
$gx = if ($env:GXADA_HOME) { $env:GXADA_HOME } else { ([regex]'AESB_GXADA "(.*)"').Match((Get-Content "$out\sdkpath.h" -Raw)).Groups[1].Value.Replace('\\', '\') }
if (Test-Path "$gx\lsp\ada_language_server.exe") {
    $done = 'waitintel;wait:300;autocomplete;'; $checked = 'wait:700;waitintel;wait:300;'
    Remove-Item "$t\adai", "$t\adag" -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-Case 'ada-intel' ("newproject:$t\adai|Hello|ada;open:$t\adai\unit1.adb;waitintel;goto:6;type:`n;goto:6;type:Form1.Label1.Set_Cap;cmd:Complete;" +
        "$($done)type: (;cmd:Parameters;waitintel;type:Integer'Ima;cmd:Complete;$($done)type: (1))\;;" +
        "goto:7;type:For;cmd:Complete;$($done)type:.Clos;cmd:Complete;$($done)type:\;`n;$($checked)goto:7;line;goto:7,3;cmd:FindDeclaration;" +
        "waitintel;open:$t\adai\unit1.adb;goto:7,8;cmd:FindDeclaration;waitintel;open:$t\adai\unit1.adb;goto:6;cmd:FormatSource;waitintel;" +
        "goto:6;line;cmd:Undo;goto:6;line;goto:7,7;type:Wrong_;$($checked)state;cmd:SaveAll;quit") @(
        'intel: Ada Language Server ready', 'diagnostics: unit1.adb 0 errors, 0 warnings', 'completion: 1 items: Set_Caption',
        'signature: procedure Set_Caption (Self : in out Control; Value : String), parameter 2', 'completion: 1 items: Image',
        '~completion: 3 items: Form1 ', 'completion: 1 items: Close', 'line: 7 [Form1.Close;]', 'definition: unit1.ads:14',
        '~definition: aesxcl-forms.ads:', 'format: unit1.adb, 1 changes', "line: 6 [      Form1.Label1.Set_Caption (Integer'Image (1));]",
        "line: 6 [Form1.Label1.Set_Caption (Integer'Image (1));]", "diagnostics: unit1.adb 1 errors, 0 warnings: 7:7 cannot find name 'Wrong_Close'",
        'ended')

    # places after Greek letters (the server counts UTF-16 units, one letter here takes two); a component put on the form
    # while unit1.ads is not open: the body, with its name in it already, is right again
    New-AdaProject "$t\adag" ([ordered]@{ 'hello.adb' = "with Unit1;`nprocedure Hello is`nbegin`n   Unit1.Work;`nend Hello;`n"
        'unit1.ads' = "package Unit1 is`n   procedure Work;`nend Unit1;`n"
        'unit1.adb' = ("with Ada.Text_IO;`npackage body Unit1 is`n   procedure Work is`n      Total : Integer := 1;`n   begin`n" +
            "      Ada.Text_IO.Put_Line (`"$([char]0x393)$([char]0x3b5)$([char]0x3b9)$([char]::ConvertFromUtf32(0x1F600))`" & Wrong'Image & T);`n   end Work;`nend Unit1;`n") }) 0
    Invoke-Case 'ada-intel-greek' ("open:$t\adag\Hello.axproj;open:$t\adag\unit1.adb;$($checked)replace:Wrong'Image|Total'Image;$($checked)" +
        "replace: & T)| & Tot);$($checked)cmd:SaveAll;quit") @("~: 6:38 cannot find name 'Wrong'", "~: 6:52 cannot find name 'T'", 'ended')
    Remove-Item "$t\adaf" -Recurse -Force -ErrorAction SilentlyContinue
    Invoke-Case 'ada-intel-form' ("newproject:$t\adaf|Hello|ada;open:$t\adaf\unit1.adb;waitintel;goto:6;type:Edit1.Hide\;;$($checked)undo;" +
        "replace:Edit1.Hide|Form1.Edit1.Hide;$($checked)open:$t\adaf\Unit1.xfm;tool:TEdit;dz:click:24,50;cmd:SaveAll;open:$t\adaf\unit1.adb;$($checked)state;quit") @(
        "~cannot find name 'Edit1'", 'ended')
    $o = @(Get-Content "$t\ada-intel-form.out" | Where-Object { $_.StartsWith('diagnostics: unit1.adb') })
    Test-That 'ada-intel-form-known' ($o.Count -and $o[-1] -eq 'diagnostics: unit1.adb 0 errors, 0 warnings') ($o -join '; ')

    # a folder the server cannot open: said, nothing else changes
    $g = "$t\ada$([char]0xe9)"
    Remove-Item $g -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item "$t\adag" $g -Recurse
    Invoke-Case 'ada-intel-folder' 'state;quit' @('~intel: none, the folder', 'ended') -argv @("`"$g\Hello.axproj`"")
} else { Write-Host "SKIP ada-intel (no lsp in $gx)" }

if ($failed) { Write-Host "$failed failed (Ada)"; exit 1 }
Write-Host 'Ada: all passed'
