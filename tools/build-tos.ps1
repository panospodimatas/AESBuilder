# build-tos.ps1: AESBuilder for Atari TOS (B13a), cross-built on Windows with FreeMiNT's GCC (m68k-atari-mintelf,
# 68020-60: the TT and the Falcon) against the kit's AESXCL for TOS: out-tos\AESBUILD.PRG, a GEM program.
# The Atari's libaesxcl has no TCodeEdit yet (it leaves ax_code.c out), so AES-X's ax_code.c is built in here with
# tos\axc_none.c as its system side: the editor's pages are there, empty; the rest of AESBuilder works.  Nothing of
# AES-X's is written: its sources and the kit's stage are read where they are.
#   .\tools\build-tos.ps1 [-Kit ...] [-Stage ...] [-Aesx ...] [-Mint ...] [-Sci ...]
param(
    [string]$Kit = 'D:\claudelocal\aesxcl-sdk\targets\tos-m68k',    # include\aesxcl, lib\libaesxcl.a
    [string]$Stage = 'D:\claudelocal\aesxcl-sdk\stage-tos-m68k',    # the sources libaesxcl.a was built from (ax_int.h ...)
    [string]$Aesx = 'D:\claudelocal\wt\AES-X',                      # aesxcl\ax_code.c, ax_code_int.h, axcode.h
    [string]$Mint = 'D:\claudelocal\m68k-mint',
    [string]$Sci = 'D:\claudelocal\scintilla-llvm\x64\include'      # Scintilla's and Lexilla's headers (SCI_ messages)
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out-tos'
New-Item -ItemType Directory -Force $out | Out-Null
$gcc = "$Mint\bin\m68k-atari-mintelf-gcc.exe"
foreach ($f in $gcc, "$Kit\lib\libaesxcl.a", "$Stage\aesxcl\ax_int.h", "$Aesx\aesxcl\ax_code.c", "$Sci\Scintilla.h") {
    if (-not (Test-Path $f)) { throw "no $f" }
}
$st = $Stage.Replace('\', '/')
$inc = @("$st/tos/include", "$st/gem", "$st/aesxcl", "$st/aesxcl/form", "$st/aesxcl/ncomp", "$st/aesxcl/posix",
    "$Aesx/aesxcl", $Sci) | ForEach-Object { "-I$_" }
$flags = @('-m68020-60', '-O2', '-fomit-frame-pointer', '-std=gnu11', '-D_GNU_SOURCE', '-DAESXCL_TOS',
    '-fdiagnostics-color=never', '-Wall', '-Wno-unused-function', '-Wno-unused-variable',
    '-Wno-unused-but-set-variable', '-Wno-missing-braces', '-Wno-format-truncation', '-Wno-stringop-truncation')
$cfiles = @(Get-ChildItem "$root\src\*.c" | Where-Object Name -ne 'proc_win.c' | ForEach-Object { $_.FullName }) +
    @("$Aesx\aesxcl\ax_code.c", "$root\tos\axc_none.c")
Set-Content "$out\sdkpath.h" '#define AESB_SDK "/usr"' -Encoding ascii
$ErrorActionPreference = 'Continue'
$log = & $gcc @flags @inc -include "$root\src\port.h" -include "$out\sdkpath.h" @cfiles "-L$Kit\lib" -laesxcl -lgem -lm `
    -o "$out\AESBUILD.PRG" 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'build failed' }
if ($log.Trim()) { Write-Host $log }
Write-Host ('built {0} ({1:N0} KB)' -f "$out\AESBUILD.PRG", ((Get-Item "$out\AESBUILD.PRG").Length / 1KB))
