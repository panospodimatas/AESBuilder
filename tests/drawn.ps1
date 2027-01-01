# What the designer shows, looked at: each component's place in the picture of AESBuilder's window has its text or its
# frame (a Windows control under the designer's own layer could leave it empty).  Dot-sourced by test.ps1; uses its $t,
# $Exe, $failed, New-Form, Invoke-Case.
# SPDX-License-Identifier: GPL-2.0-or-later

Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Runtime.InteropServices;
public static class DrawnWin {
    [StructLayout(LayoutKind.Sequential)] struct R { public int l, t, r, b; }
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
    [DllImport("user32.dll")] static extern bool PrintWindow(IntPtr h, IntPtr d, uint f);
    delegate bool Each(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] static extern bool EnumWindows(Each f, IntPtr l);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowTextW(IntPtr h, System.Text.StringBuilder s, int n);
    // the program's window with that title's start (it has others)
    public static IntPtr Find(int pid, string title) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            uint p; var s = new System.Text.StringBuilder(200);
            GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h) && GetWindowTextW(h, s, 200) > 0 && s.ToString().StartsWith(title)) found = h;
            return found == IntPtr.Zero;
        }, IntPtr.Zero);
        return found;
    }
    public static Bitmap Picture(IntPtr h) {
        R r; GetWindowRect(h, out r);
        var b = new Bitmap(Math.Max(1, r.r - r.l), Math.Max(1, r.b - r.t));
        using (var g = Graphics.FromImage(b)) { IntPtr d = g.GetHdc(); PrintWindow(h, d, 2); g.ReleaseHdc(d); }
        return b;
    }
    static bool Is(Bitmap b, int x, int y, int rgb) { return x >= 0 && y >= 0 && x < b.Width && y < b.Height && (b.GetPixel(x, y).ToArgb() & 0xFFFFFF) == rgb; }
    // the corner of a W x H box all in that colour, null none: where the form is in the picture
    public static int[] Box(Bitmap b, int w, int h, int rgb) {
        for (int y = 0; y + h <= b.Height; y++)
            for (int x = 0; x + w <= b.Width; x++) {
                if (!Is(b, x, y, rgb) || Is(b, x - 1, y, rgb) || Is(b, x, y - 1, rgb)) continue;
                bool all = Is(b, x + w - 1, y, rgb) && Is(b, x, y + h - 1, rgb) && Is(b, x + w - 1, y + h - 1, rgb) && Is(b, x + w / 2, y + h / 2, rgb);
                if (all && !Is(b, x + w, y, rgb) && !Is(b, x, y + h, rgb)) return new[] { x, y };
            }
        return null;
    }
    public static int Dark(Bitmap b, int x, int y, int w, int h) {
        int n = 0;
        for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++)
            if (i >= 0 && j >= 0 && i < b.Width && j < b.Height && b.GetPixel(i, j).GetBrightness() < 0.45f) n++;
        return n;
    }
}
'@

# a red panel in the form's corner says where the form is
$d = "$t\drawn"
New-Form $d
$parts = @(@('Button1', 24, 40, 75, 25), @('CheckBox1', 24, 80, 97, 17), @('RadioButton1', 24, 112, 113, 17), @('GroupBox1', 160, 40, 185, 105), @('Button2', 176, 72, 75, 25))
$env:AESB_SCRIPT = "open:$d\Form1.xfm;tool:TPanel;dz:click:0,0;prop:Left=0;prop:Top=0;prop:Width=40;prop:Height=20;prop:Caption=;prop:BevelOuter=bvNone;" +
    "prop:Color=clRed;tool:TButton;dz:click:24,40;tool:TCheckBox;dz:click:24,80;prop:Checked=True;live:CheckBox1;" +
    "tool:TRadioButton;dz:click:24,112;tool:TGroupBox;dz:click:160,40;tool:TButton;dz:click:176,72;sel:Form1;" +
    "obj:Button1;obj:CheckBox1;obj:RadioButton1;obj:GroupBox1;obj:Button2;wait:6000;cmd:SaveAll;quit"
if (-not $env:AESB_SETTINGS) { $env:AESB_SETTINGS = "$t\AESBUILD.INF" }
$p = Start-Process $Exe -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\drawn.out" -RedirectStandardError "$t\drawn.err"
Remove-Item Env:AESB_SCRIPT
for ($i = 0; $i -lt 150 -and -not $p.HasExited -and -not (Select-String -Path "$t\drawn.out" -Pattern '^obj: Button2' -Quiet); $i++) { Start-Sleep -Milliseconds 200 }
Start-Sleep -Milliseconds 800
$empty = @(); $at = $null
if (-not $p.HasExited) {
    $b = [DrawnWin]::Picture([DrawnWin]::Find($p.Id, 'AESBuilder')); $b.Save("$t\drawn.png")
    $at = [DrawnWin]::Box($b, 40, 20, 0xFF0000)
    if ($at) { $empty = @($parts | Where-Object { [DrawnWin]::Dark($b, $at[0] + $_[1], $at[1] + $_[2], $_[3], $_[4]) -lt 15 } | ForEach-Object { $_[0] }) }
    $b.Dispose()
}
if (-not $p.WaitForExit(20000)) { $p.Kill() }
Test-That 'designer-drawn' ($at -and $empty.Count -eq 0) $(if ($at) { "empty: $($empty -join ' ')" } else { 'the form is not in the picture' })
$got = @(Get-Content "$t\drawn.out")
Test-That 'designer-checked' ([bool]($got -like 'live: CheckBox1 *caption `[CheckBox1`] checked')) ($got -like 'live:*')
