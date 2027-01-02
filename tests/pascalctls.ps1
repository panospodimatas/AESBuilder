# gxPascal's forms: frames on a form, and the components of its units (Spin, WinXCtrls, ExtDlgs, DBCtrls, DBGrids ...)
# in the palette, the inspector and a program.  Dot-sourced by test.ps1; uses its $t, $Exe, $failed, New-Form, Invoke-Case.
# SPDX-License-Identifier: GPL-2.0-or-later

function Write-Crlf($file, $text) { [IO.File]::WriteAllText($file, $text.Replace("`r`n", "`n").Replace("`n", "`r`n"), (New-Object Text.UTF8Encoding $false)) }
function Test-That($name, $ok, $got = '') { if ($ok) { Write-Host "PASS $name" } else { Write-Host "FAIL ${name}: [$got]"; $script:failed++ } }
function Invoke-Hello($d)       # its program run, its button clicked: what it says
{
    $env:AESW_INJECT = 'wait:1500;clickw:160,94;wait:1200'
    $p = Start-Process "$d\Hello.exe" -PassThru -WorkingDirectory $d -RedirectStandardOutput "$d.run" -RedirectStandardError "$d.err"
    $ended = $p.WaitForExit(20000); if (-not $ended) { $p.Kill() }
    Remove-Item Env:AESW_INJECT
    return ("$(Get-Content "$d.run" -Raw)" + $(if (-not $ended) { ' (not ended)' })).Trim()
}

# ---- frames ----
$d = "$t\frames"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'frames-new' "newproject:$d|Hello|pascal;cmd:SaveAll;quit" @('ended')
Write-Crlf "$d\Part.pas" @'
unit Part;

interface

uses
  SysUtils, Classes, Controls, StdCtrls, Forms;

type
  TPart = class(TFrame)
    Edit1: TEdit;
    Button1: TButton;
    procedure Button1Click(Sender: TObject);
  end;

implementation

{$R *.xfm}

procedure TPart.Button1Click(Sender: TObject);
begin
  WriteLn(Name, ' ', Edit1.Text, ' ', Edit1.Width);
end;

end.
'@
Write-Crlf "$d\Part.xfm" @'
object Part: TPart
  Left = 0
  Top = 0
  Width = 140
  Height = 30
  TabOrder = 0
  object Edit1: TEdit
    Left = 0
    Top = 4
    Width = 60
    Height = 22
    TabOrder = 0
    Text = 'text'
  end
  object Button1: TButton
    Left = 70
    Top = 4
    Width = 60
    Height = 22
    Caption = 'Go'
    TabOrder = 1
    OnClick = Button1Click
  end
end
'@
$own = @'
  inline First: TPart
    Left = 8
    Top = 40
    Width = 140
    Height = 30
    TabOrder = 1
  end
  inline Second: TPart
    Left = 160
    Top = 40
    Width = 140
    Height = 30
    TabOrder = 2
    inherited Edit1: TEdit [1]
      Width = 50
      Text = 'second'
      ExplicitWidth = 50
    end
    inherited Button1: TButton
      Caption = 'Start'
    end
  end
end
'@.Replace("`r`n", "`n").Replace("`n", "`r`n").TrimEnd() + "`r`n"
$x = [IO.File]::ReadAllText("$d\Unit1.xfm").TrimEnd()
$x = $x.Substring(0, $x.LastIndexOf('end')) + $own
[IO.File]::WriteAllText("$d\Unit1.xfm", $x)
$u = [IO.File]::ReadAllText("$d\Unit1.pas")
[IO.File]::WriteAllText("$d\Unit1.pas", $u.Replace('StdCtrls', 'StdCtrls, Part'))

# saved after a move: the same file but for its place; a frame's control keeps its name, is not deleted
Invoke-Case 'frames-designer' ("open:$d\Unit1.xfm;sel:First;dz:key:4D,4;sel:Edit1;prop:Name=Other;dz:key:53;obj:Edit1;cmd:SaveAll;quit") @(
    "~is a control of the frame's", 'obj: Edit1 TEdit in Second at 0,0 size 50x0', 'saved: Unit1.xfm', 'ended')
$y = [IO.File]::ReadAllText("$d\Unit1.xfm")
Test-That 'frames-file' ($y -ceq $x.Replace("inline First: TPart`r`n    Left = 8", "inline First: TPart`r`n    Left = 9")) $y

# copied and pasted: the copy has its own name, its controls the frame's; the form's handler for a frame's button; its unit
Invoke-Case 'frames-paste' ("open:$d\Unit1.xfm;sel:Second;cmd:Copy;cmd:Paste;obj:Part1;xfm;cmd:Undo;obj:Part1;sel:Button1;sel:Second;" +
    "tool:TEdit;dz:click:8,8;obj:Edit2;sel:Second;dz:key:53;obj:Second;cmd:Undo;obj:Second;cmd:Undo;cmd:SaveAll;quit") @(
    'pasted: Part1 in Form1', 'drop: Edit2 at 8,8 in Form1', '~obj: Part1 TPart in Form1', 'xfm:   inline Part1: TPart', 'obj: no Part1', 'deleted: Second', 'obj: no Second', 'ended')
$o = (Get-Content "$t\frames-paste.out") -join "`n"
Test-That 'frames-paste-names' ([regex]::Matches($o, 'xfm:     inherited Edit1: TEdit \[1\]').Count -eq 2) $o
Invoke-Case 'frames-build' ("open:$d\Hello.axproj;open:$d\Unit1.xfm;sel:First;dz:key:4D,4;sel:Second.Button1;dz:dbl;cmd:SaveAll;open:$d\Unit1.pas;" +
    "replace:Label1.Caption := 'Hello from Hello'\;|First.Button1.Click\; Second.Button1.Click\; Halt(0)\;;cmd:SaveAll;cmd:Build;waitbuild;quit") @(
    'handler: Button1.OnClick = SecondButton1Click', 'replaced: 1', 'build: ok, 0 warnings', 'ended')
$u = [IO.File]::ReadAllText("$d\Unit1.pas")
Test-That 'frames-unit' ($u.Contains("    First: TPart;`r`n    Second: TPart;`r`n") -and -not $u.Contains('Edit1: TEdit') -and
    ([regex]::Matches($u, 'Button1: TButton').Count -eq 1) -and $u.Contains('    procedure SecondButton1Click(Sender: TObject);')) $u
# (First's handler is the frame's; Second's is the form's, empty: the frame's own does not run)
$got = Invoke-Hello $d
Test-That 'frames-run' ($got -eq 'First text 60') $got

# ---- the units' components ----
# not in a C form's palette
New-Form "$t\pcno"
Invoke-Case 'pascal-only' "open:$t\pcno\Form1.xfm;tool:TSpinEdit;tool:TDBGrid;tool:TPrintDialog;tool:TButton;dz:click:16,16;cmd:SaveAll;quit" @(
    'palette: no TSpinEdit', 'palette: no TDBGrid', 'palette: no TPrintDialog', 'drop: Button1 at 16,16 in Form1', 'ended')

# each dropped on a Pascal form; their properties and what they refuse; a name that others have follows, and goes with it
$d = "$t\pctl"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
$ico = [byte[]](0,0,1,0,1,0,16,16,0,0,1,0,32,0,0x68,4,0,0,22,0,0,0) + [byte[]](40,0,0,0,16,0,0,0,32,0,0,0,1,0,32,0) + (New-Object byte[] 24)
foreach ($i in 0..255) { $ico += [byte[]](0,0,255,255) }
$ico += New-Object byte[] 64
[IO.File]::WriteAllBytes("$t\red.ico", $ico)
$all = 'TButtonedEdit', 'TSearchBox', 'TSpinEdit', 'TLinkLabel', 'TDBGrid', 'TDBNavigator', 'TDBText', 'TDBEdit', 'TDBMemo', 'TDBImage',
       'TDBListBox', 'TDBComboBox', 'TDBCheckBox', 'TDBRadioGroup', 'TDBLookupListBox', 'TDBLookupComboBox', 'TTrayIcon',
       'TOpenPictureDialog', 'TSavePictureDialog', 'TPrintDialog', 'TPrinterSetupDialog', 'TDataSource', 'TPopupMenu', 'TCodeEdit'
$drops = ''; $said = @(); $n = 0
foreach ($c in $all) {
    $px = 8 + 344 * [Math]::Floor($n / 12); $py = 160 + 24 * ($n % 12); $n++
    $drops += "sel:Form1;tool:$c;dz:click:$px,$py;"
    $said += "~drop: $($c.Substring(1))1 at "
}
Invoke-Case 'pascal-drop' ("newproject:$d|Hello|pascal;open:$d\Unit1.xfm;sel:Form1;prop:ClientWidth=700;prop:ClientHeight=460;$drops" + "cmd:SaveAll;quit") (
    $said + @('ended')) -timeout 120000
$x = Get-Content "$d\Unit1.xfm" -Raw; $u = Get-Content "$d\Unit1.pas" -Raw
$miss = @($all | Where-Object { -not $x.Contains("object $($_.Substring(1))1: $_`r`n") -or -not $u.Contains("    $($_.Substring(1))1: $_;`r`n") })
Test-That 'pascal-drop-files' ($miss.Count -eq 0) ($miss -join ' ')
Test-That 'pascal-drop-uses' ($u -match 'uses\s+([^;]+);' -and -not @('Spin', 'WinXCtrls', 'ExtDlgs', 'CodeEdit', 'DB', 'DBCtrls', 'Grids', 'DBGrids' |
    Where-Object { ($Matches[1] -split ',\s*') -notcontains $_ }).Count) $u
Invoke-Case 'pascal-props' ("open:$d\Hello.axproj;open:$d\Unit1.xfm;" +
    "sel:SpinEdit1;prop:MinValue=1;prop:MaxValue=12;prop:Value=5;insp:Value;prop:Value=x;insp:Increment;" +
    "sel:DBEdit1;prop:DataSource=DataSource1;prop:DataField=Name;insp:DataSource;insp:DataField;prop:DataSource=1x;" +
    "sel:DBGrid1;prop:DataSource=DataSource1;insp:Options;prop:OnTitleClick=GridTitle;open:$d\Unit1.xfm;sel:DBNavigator1;prop:DataSource=DataSource1;" +
    "prop:VisibleButtons=[nbFirst, nbLast];prop:OnClick=NavClick;open:$d\Unit1.xfm;prop:BeforeAction=NavBefore;open:$d\Unit1.xfm;insp:BeforeAction;" +
    "sel:DataSource1;prop:OnDataChange=DataChange;open:$d\Unit1.xfm;prop:Name=People;sel:DBEdit1;insp:DataSource;sel:DBText1;prop:DataSource=DataModule2.Source1;insp:DataSource;prop:DataSource=;" +
    "sel:LinkLabel1;prop:Caption=See <a href=`"x`">this</a>;prop:OnLinkClick=LinkClick;open:$d\Unit1.xfm;" +
    "sel:TrayIcon1;insp:Icon.Data;prop:Icon.Data=$t\pctl\Unit1.pas;prop:Icon.Data=$t\red.ico;insp:Icon.Data;prop:PopupMenu=PopupMenu1;prop:BalloonFlags=bfInfo;" +
    "sel:PopupMenu1;dz:key:53;sel:TrayIcon1;insp:PopupMenu;sel:PrintDialog1;prop:Copies=2;prop:Options=[poPageNums];" +
    "sel:OpenPictureDialog1;insp:Filter;cmd:SaveAll;quit") @(
    'insp: Value = 5', "inspector: 'x' is not a number", 'insp: Increment = 1', 'insp: DataSource = DataSource1', 'insp: DataField = Name',
    "inspector: '1x' is not a component's name", '~insp: Options = [dgEditing', 'insp: BeforeAction = NavBefore', 'renamed: People',
    'insp: DataSource = People', 'insp: DataSource = DataModule2.Source1', 'insp: Icon.Data = (None)', '~is not an icon file',
    'insp: Icon.Data = (TIcon)', 'deleted: PopupMenu1', '~insp: PopupMenu = ', 'saved: Unit1.xfm', 'ended') -timeout 90000
$x = Get-Content "$d\Unit1.xfm" -Raw; $u = Get-Content "$d\Unit1.pas" -Raw
$want = @("DataSource = People`r`n    DataField = 'Name'", 'VisibleButtons = [nbFirst, nbLast]', 'BeforeAction = NavBefore', "Icon.Data = {`r`n      0000010001001010", 'Options = [poPageNums]')
$bad = @($want | Where-Object { -not $x.Contains($_) })
if ($x.Contains('PopupMenu')) { $bad += 'PopupMenu still there' }
$want = @('NavClick(Sender: TObject; Button: TNavigateBtn);', 'NavBefore(Sender: TObject; Button: TNavigateBtn);', 'GridTitle(Column: TColumn);',
          'DataChange(Sender: TObject; Field: TField);', 'LinkClick(Sender: TObject; const Link: string; LinkType: TSysLinkType);')
$bad += @($want | Where-Object { [regex]::Matches($u, [regex]::Escape($_)).Count -ne 2 })       # (declared, and its body)
Test-That 'pascal-props-files' ($bad.Count -eq 0) ($bad -join ' | ')

# built and run with records behind them: each is what the form says, the navigator moves through the records
$code = 'var T: TBufDataset\; begin T := TBufDataset.Create(Self)\; T.FieldDefs.Add(''Name'', ftString, 20)\; T.CreateDataset\; ' +
    'T.AppendRecord([''Ann''])\; T.AppendRecord([''Bob''])\; T.First\; People.DataSet := T\; WriteLn(DBEdit1.Text, '' '', SpinEdit1.MaxValue, '' '', SpinEdit1.Value, '' '', PrintDialog1.Copies, '' '', TrayIcon1.Icon.Empty)\; ' +
    'DBNavigator1.BtnClick(nbLast)\; WriteLn(DBEdit1.Text, '' '', ComponentCount)\; Halt(0)\;'
Invoke-Case 'pascal-build' ("open:$d\Hello.axproj;open:$d\Unit1.xfm;sel:Form1;prop:ClientWidth=320;prop:ClientHeight=140;cmd:SaveAll;open:$d\Unit1.pas;" +
    "replace:begin`r`n  Label1.Caption := 'Hello from Hello'\;|$code;replace:DBGrids;|DBGrids, BufDataset;;cmd:SaveAll;cmd:Build;waitbuild;quit").Replace('DBGrids;|DBGrids, BufDataset;;', 'DBGrids|DBGrids, BufDataset;') @(
    'build: ok, 0 warnings', 'ended') -timeout 120000
$got = Invoke-Hello $d
Test-That 'pascal-run' ($got -match "^Ann 12 5 2 FALSE\s+Bob \d+$") $got

# ---- events with more than their Sender; a tool bar's buttons and a page control's pages are the form's own fields ----
$d = "$t\pevents"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
$drops = ''; $n = 0
foreach ($c in 'TTreeView', 'TListView', 'TUpDown', 'TScrollBar') { $drops += "sel:Form1;tool:$c;dz:click:$(8 + 150 * $n++),160;" }
Invoke-Case 'pascal-events' ("newproject:$d|Hello|pascal;open:$d\Unit1.xfm;sel:Form1;prop:ClientWidth=640;prop:ClientHeight=300;$drops" + (@(
    'TreeView1;prop:OnChange=TreeChange', 'TreeView1;prop:OnExpanded=TreeOpen', 'TreeView1;prop:OnCollapsed=TreeShut', 'ListView1;prop:OnChange=ListChange',
    'ListView1;prop:OnColumnClick=ListColumn', 'UpDown1;prop:OnClick=Stepped', 'ScrollBar1;prop:OnScroll=Scrolled' |
    ForEach-Object { "open:$d\Unit1.xfm;sel:$_;" }) -join '') + "cmd:SaveAll;cmd:Build;waitbuild;quit") @('build: ok, 0 warnings', 'ended') -timeout 120000
$u = [IO.File]::ReadAllText("$d\Unit1.pas")
$want = @('TreeChange(Sender: TObject; Node: TTreeNode);', 'TreeOpen(Sender: TObject; Node: TTreeNode);', 'TreeShut(Sender: TObject; Node: TTreeNode);',
          'ListChange(Sender: TObject; Item: TListItem; Change: TItemChange);', 'ListColumn(Sender: TObject; Column: TListColumn);',
          'Stepped(Sender: TObject; Button: TUDBtnType);', 'Scrolled(Sender: TObject; ScrollCode: TScrollCode; var ScrollPos: Integer);')
$bad = @($want | Where-Object { [regex]::Matches($u, [regex]::Escape($_)).Count -ne 2 })
Test-That 'pascal-events-unit' ($bad.Count -eq 0) ($bad -join ' | ')

# a unit of before: its handlers have (Sender: TObject) alone.  Saved with its form it has the events' lists again, in the
# bodies too; a list of the program's own stays
$old = $u
foreach ($w in $want) { $old = $old.Replace($w, ($w -replace '\(.*', '(Sender: TObject);')) }
$old = $old.Replace('procedure TForm1.Stepped(Sender: TObject);', 'procedure TForm1.Stepped(Who: TObject; Way: TUDBtnType);')
[IO.File]::WriteAllText("$d\Unit1.pas", $old)
Invoke-Case 'pascal-events-old' "open:$d\Unit1.xfm;sel:UpDown1;dz:key:4D,4;cmd:SaveAll;quit" @('saved: Unit1.xfm', 'ended')
$got = [IO.File]::ReadAllText("$d\Unit1.pas")
Test-That 'pascal-events-again' ($got -ceq $u.Replace('Stepped(Sender: TObject; Button: TUDBtnType);', 'Stepped(Who: TObject; Way: TUDBtnType);')) $got

# components and events that AESBuilder itself does not know (a chart, a media player, a task dialog, a client dataset): kept in
# the form's file, their units added, each handler's declaration as it is written; one that says (Sender: TObject) though its
# body has more (earlier AESBuilders wrote that) has the body's again
$d = "$t\pother"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pascal-other-new' "newproject:$d|Hello|pascal;cmd:SaveAll;quit" @('ended')
$own = @'
  object Chart1: TChart
    Left = 8
    Top = 130
    Width = 200
    Height = 120
    Title.Text.Strings = (
      'Fruit')
    View3D = False
    TabOrder = 1
    OnClickSeries = Chart1ClickSeries
    object Series1: TBarSeries
      SeriesColor = clRed
      Title = 'Apples'
      OnGetMarkText = Series1GetMarkText
    end
  end
  object MediaPlayer1: TMediaPlayer
    Left = 8
    Top = 260
    Width = 196
    Height = 30
    AutoRewind = False
    TabOrder = 2
    OnClick = MediaPlayer1Click
  end
  object TaskDialog1: TTaskDialog
    Buttons = <
      item
        Caption = 'Keep'
        ModalResult = 100
      end>
    Caption = 'Hello'
    RadioButtons = <>
    OnButtonClicked = TaskDialog1ButtonClicked
    Left = 220
    Top = 130
  end
  object ClientDataSet1: TClientDataSet
    Aggregates = <>
    FieldDefs = <
      item
        Name = 'Name'
        DataType = ftString
        Size = 20
      end>
    IndexDefs = <>
    Params = <>
    StoreDefs = True
    AfterPost = ClientDataSet1AfterPost
    OnFilterRecord = ClientDataSet1FilterRecord
    Left = 220
    Top = 180
  end
  object DataSetProvider1: TDataSetProvider
    DataSet = ClientDataSet1
    Left = 220
    Top = 230
  end
end
'@.Replace("`r`n", "`n").Replace("`n", "`r`n").TrimEnd() + "`r`n"
$x = [IO.File]::ReadAllText("$d\Unit1.xfm").TrimEnd()
$x = $x.Substring(0, $x.LastIndexOf('end')) + $own
[IO.File]::WriteAllText("$d\Unit1.xfm", $x)
$decl = @'
    procedure Chart1ClickSeries(Sender: TCustomChart; Series: TChartSeries; ValueIndex: Integer; Button: TMouseButton;
      Shift: TShiftState; X, Y: Integer);
    procedure Series1GetMarkText(Sender: TChartSeries; ValueIndex: Integer; var MarkText: string);
    procedure MediaPlayer1Click(Sender: TObject; Button: TMPBtnType; var DoDefault: Boolean);
    procedure TaskDialog1ButtonClicked(Sender: TObject; AModalResult: TModalResult; var CanClose: Boolean);
    procedure ClientDataSet1FilterRecord(DataSet: TDataSet; var Accept: Boolean);
    procedure ClientDataSet1AfterPost(DataSet: TDataSet);

'@.Replace("`r`n", "`n").Replace("`n", "`r`n")
$body = @'
procedure TForm1.Chart1ClickSeries(Sender: TCustomChart; Series: TChartSeries; ValueIndex: Integer;
  Button: TMouseButton; Shift: TShiftState; X, Y: Integer);
begin
end;

procedure TForm1.Series1GetMarkText(Sender: TChartSeries; ValueIndex: Integer; var MarkText: string);
begin
  MarkText := MarkText + ' kg';
end;

procedure TForm1.MediaPlayer1Click(Sender: TObject; Button: TMPBtnType; var DoDefault: Boolean);
begin
end;

procedure TForm1.TaskDialog1ButtonClicked(Sender: TObject; AModalResult: TModalResult; var CanClose: Boolean);
begin
end;

procedure TForm1.ClientDataSet1FilterRecord(DataSet: TDataSet; var Accept: Boolean);
begin
end;

procedure TForm1.ClientDataSet1AfterPost(DataSet: TDataSet);
begin
  WriteLn('posted ', DataSet.RecordCount);
end;

'@.Replace("`r`n", "`n").Replace("`n", "`r`n")
$u = [IO.File]::ReadAllText("$d\Unit1.pas")
$i = $u.IndexOf('    procedure Button1Click'); $i = $u.IndexOf("`n", $i) + 1; $j = $u.LastIndexOf('end.')
$u = ($u.Substring(0, $i) + $decl + $u.Substring($i, $j - $i) + $body + $u.Substring($j)).Replace("Label1.Caption := 'Hello from Hello';",
    "Series1.Add(12, 'Crete');`r`n  ClientDataSet1.CreateDataSet;`r`n  ClientDataSet1.AppendRecord(['Ann']);`r`n  WriteLn(Chart1.SeriesCount, ' ', Series1.GetMarkText(0), ' ', " +
    "TaskDialog1.Buttons[0].Caption, ' ', MediaPlayer1.AutoRewind, ' ', DataSetProvider1.DataSet = ClientDataSet1);`r`n  Halt(0);")
[IO.File]::WriteAllText("$d\Unit1.pas", $u)
Invoke-Case 'pascal-other' "open:$d\Unit1.xfm;sel:Chart1;dz:key:4D,4;cmd:SaveAll;quit" @('saved: Unit1.xfm', 'ended')
$got = [IO.File]::ReadAllText("$d\Unit1.xfm")
Test-That 'pascal-other-form' ($got.TrimEnd() -ceq $x.Replace("object Chart1: TChart`r`n    Left = 8", "object Chart1: TChart`r`n    Left = 9").TrimEnd()) $got
$got = [IO.File]::ReadAllText("$d\Unit1.pas")
Test-That 'pascal-other-unit' ($got.Contains($decl) -and $got.Contains($body)) $got
Test-That 'pascal-other-uses' ($got -match 'uses\s+([^;]+);' -and -not @('Dialogs', 'MPlayer', 'TeEngine', 'Series', 'TeeProcs', 'Chart', 'DB', 'DBClient', 'Provider' |
    Where-Object { ($Matches[1] -split ',\s*') -notcontains $_ }).Count) $got
$bad = [regex]::Replace($got, '(?s)(    procedure (Chart1ClickSeries|MediaPlayer1Click|TaskDialog1ButtonClicked))\([^)]*\);', '$1(Sender: TObject);')
[IO.File]::WriteAllText("$d\Unit1.pas", $bad)
Invoke-Case 'pascal-other-build' "open:$d\Hello.axproj;open:$d\Unit1.xfm;sel:Chart1;dz:key:4D,4;cmd:SaveAll;cmd:Build;waitbuild;quit" @(
    'saved: Unit1.xfm', 'build: ok, 0 warnings', 'ended') -timeout 90000
$got = Invoke-Hello $d
Test-That 'pascal-other-run' ($got -match '^posted 1\s+1 12 kg Keep FALSE TRUE$') $got

$d = "$t\ppages"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
Invoke-Case 'pascal-pages-new' "newproject:$d|Hello|pascal;cmd:SaveAll;quit" @('ended')
$own = @'
  object Bar: TToolBar
    Left = 0
    Top = 0
    Width = 320
    Height = 26
    object Go: TToolButton
      Left = 0
      Top = 0
      Caption = 'Go'
      OnClick = GoClick
    end
  end
  object Pages: TPageControl
    Left = 8
    Top = 130
    Width = 200
    Height = 60
    ActivePage = Second
    TabOrder = 1
    object First: TTabSheet
      Caption = 'One'
    end
    object Second: TTabSheet
      Caption = 'Two'
      OnShow = SecondShow
    end
  end
end
'@.Replace("`r`n", "`n").Replace("`n", "`r`n").TrimEnd() + "`r`n"
$x = [IO.File]::ReadAllText("$d\Unit1.xfm").TrimEnd()
[IO.File]::WriteAllText("$d\Unit1.xfm", $x.Substring(0, $x.LastIndexOf('end')) + $own)
$u = [IO.File]::ReadAllText("$d\Unit1.pas")
$i = $u.LastIndexOf('end.')
[IO.File]::WriteAllText("$d\Unit1.pas", $u.Substring(0, $i) + "procedure TForm1.GoClick(Sender: TObject);`r`nbegin`r`n  WriteLn('go ', Sender = Go);`r`nend;`r`n`r`n" +
    "procedure TForm1.SecondShow(Sender: TObject);`r`nbegin`r`n  WriteLn('show ', Sender = Second);`r`nend;`r`n`r`n" + $u.Substring($i))
Invoke-Case 'pascal-pages' ("open:$d\Hello.axproj;open:$d\Unit1.xfm;sel:Pages;dz:key:4D,4;cmd:SaveAll;open:$d\Unit1.pas;" +
    "replace:Label1.Caption := 'Hello from Hello'\;|Pages.ActivePage := First\; Go.Click\; Pages.ActivePage := Second\; WriteLn(First.Caption, ' ', Second.PageIndex, ' ', Go.Caption)\; Halt(0)\;;" +
    "cmd:SaveAll;cmd:Build;waitbuild;quit") @('replaced: 1', 'build: ok, 0 warnings', 'ended') -timeout 90000
$got = Invoke-Hello $d
Test-That 'pascal-pages-run' ($got -match 'go TRUE\s+show TRUE\s+One 1 Go$') $got

# ---- a form that comes from another ("inherited"): the base form's controls are no fields of its class, keep their names
# and stay; a method of the program's own in the class's first part stays declared; "nil" is no handler ----
$d = "$t\pfamily"
Remove-Item $d -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $d | Out-Null
Write-Crlf "$d\Child.xfm" @'
inherited ChildForm: TChildForm
  Caption = 'Child'
  inherited Panel1: TPanel
    inherited OkButton: TButton
      OnClick = nil
    end
    object Mine: TButton [1]
      Left = 90
      Top = 8
      Width = 75
      Height = 25
      Caption = 'Mine'
      TabOrder = 1
      OnClick = MineClick
    end
    object Again: TButton
      Left = 170
      Top = 8
      Width = 75
      Height = 25
      Caption = 'Again'
      TabOrder = 2
      OnClick = OkButtonClick
    end
  end
end
'@
Write-Crlf "$d\Child.pas" @'
unit Child;

interface

uses
  SysUtils, Classes, Controls, StdCtrls, ExtCtrls, Forms, Base;

type
  TChildForm = class(TBaseForm)
    Mine: TButton;
    Again: TButton;
    procedure MineClick(Sender: TObject);
    procedure FormCreate(Sender: TObject);
    function Sum(A: Integer;
      B: Integer): Integer;
    procedure Gone(Sender: TObject);
  private
    N: Integer;
  end;

implementation

{$R *.xfm}

procedure TChildForm.MineClick(Sender: TObject);
begin
  N := Sum(N, 1);
end;

procedure TChildForm.FormCreate(Sender: TObject);
begin
  inherited;
end;

function TChildForm.Sum(A: Integer;
  B: Integer): Integer;
begin
  Result := A + B;
end;

end.
'@
$u = [IO.File]::ReadAllText("$d\Child.pas"); $x = [IO.File]::ReadAllText("$d\Child.xfm")
Invoke-Case 'pascal-family' ("open:$d\Child.xfm;sel:OkButton;prop:Name=Other;dz:key:53;obj:OkButton;sel:Mine;dz:key:4D,4;cmd:SaveAll;quit") @(
    "~is a control of the base form's, which names it", '~obj: OkButton TButton in Panel1', 'saved: Child.xfm', 'ended')
$got = [IO.File]::ReadAllText("$d\Child.xfm")
Test-That 'pascal-family-form' ($got.TrimEnd() -ceq $x.Replace('Left = 90', 'Left = 91').TrimEnd()) $got
$got = [IO.File]::ReadAllText("$d\Child.pas")
Test-That 'pascal-family-unit' ($got -ceq $u.Replace("    procedure Gone(Sender: TObject);`r`n", '')) $got
