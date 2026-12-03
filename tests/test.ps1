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

if ($failed) { Write-Host "$failed failed"; exit 1 }
Write-Host 'all passed'
