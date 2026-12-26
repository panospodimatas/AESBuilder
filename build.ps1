# AESBuilder: built with the AESXCL SDK (AES-X's spike\build.ps1 makes it) and its aesxcl-cc.
#   .\build.ps1 [-Sdk <the SDK's folder>] [-GxAda <gxAda's folder>] [-Console]
# Output: out\aesbuilder.exe (and fonts\ beside it). -Console keeps a console window (for printf debugging).
param(
    [string]$Sdk = 'D:\claudelocal\wt\AES-X\spike\out\sdk',     # a3's (AES-X's worktree)
    [string]$GxAda = 'D:\claudelocal\gxada\sdk',              # AES-X's gxAda (lang\src\gxada\tools\make-sdk.py)
    [switch]$Console
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$out = Join-Path $here 'out'
New-Item -ItemType Directory -Force $out | Out-Null
$cc = Join-Path $Sdk 'bin\aesxcl-cc.cmd'
if (-not (Test-Path $cc)) { throw "no AESXCL SDK at $Sdk (build AES-X's spike\build.ps1 first)" }
$src = Get-ChildItem "$here\src\*.c" | ForEach-Object { $_.FullName }
# the SDK's folder AESBuilder was built with (its fallback): a header, as cmd.exe would eat the quotes of a -D
Set-Content "$out\sdkpath.h" @(('#define AESB_SDK "' + $Sdk.Replace('\', '\\') + '"'), ('#define AESB_GXADA "' + $GxAda.Replace('\', '\\') + '"')) -Encoding ascii
$sdkDef = '-include'
$sdkInc = "$out\sdkpath.h"
# its icon (src\aesbuilder.ico: the space bee, tools\mkicon.py's) as resource 1, by llvm-mingw's windres
$llvm = if ($env:AESXCL_LLVM) { $env:AESXCL_LLVM } else { 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64' }
& "$llvm\bin\llvm-windres.exe" --target=pe-x86-64 -I "$here\src" "$here\src\aesbuilder.rc" -O coff -o "$out\aesbuilder-res.o"
if ($LASTEXITCODE) { throw 'the icon resource failed' }
$args = @('-O1', '-g', '-Wall', '-Wno-unused-function', $sdkDef, $sdkInc) + $src + @("$out\aesbuilder-res.o", '-o', "$out\aesbuilder.exe")
if (-not $Console) { $args = @('-mwindows') + $args }
$ErrorActionPreference = 'Continue'
$log = & $cc @args 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'build failed' }
if ($log.Trim()) { Write-Host $log }
# xfm.c's own test (tests\xfmtest.c), a console program
$log = & $cc -O1 -g -Wall "$here\tests\xfmtest.c" "$here\src\xfm.c" -o "$out\xfmtest.exe" 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'xfmtest build failed' }
# the target platforms' files (B9) beside the program; their folders are tools\stage-targets.ps1's
New-Item -ItemType Directory -Force "$out\targets" | Out-Null
Copy-Item "$here\targets\*.ini" "$out\targets\" -Force
Write-Host "built $out\aesbuilder.exe, $out\xfmtest.exe"
