# build-tos.ps1: AESBuilder for Atari TOS (B13), cross-built on Windows with FreeMiNT's GCC (m68k-atari-mintelf,
# 68020-60: the TT and the Falcon) against the kit's AESXCL for TOS: out-tos\AESBUILD.PRG, a GEM program.
# The kit's libaesxcl has TCodeEdit (B13b: AES-X's ax_code.c, Scintilla drawn by AESXCL in the system font,
# libscintilla.a and its headers in the kit): the link line is the kit's lib\aesxcl.txt.
#   .\tools\build-tos.ps1 [-Kit ...] [-Mint ...]
param(
    [string]$Kit = 'D:\claudelocal\aesxcl-sdk\targets\tos-m68k',    # include\aesxcl, lib\libaesxcl.a, libscintilla.a
    [string]$Mint = 'D:\claudelocal\m68k-mint'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out-tos'
New-Item -ItemType Directory -Force $out | Out-Null
$gcc = "$Mint\bin\m68k-atari-mintelf-gcc.exe"
foreach ($f in $gcc, "$Kit\lib\libaesxcl.a", "$Kit\lib\libscintilla.a", "$Kit\include\aesxcl\Scintilla.h") {
    if (-not (Test-Path $f)) { throw "no $f" }
}
$flags = @('-m68020-60', '-O2', '-fomit-frame-pointer', '-std=gnu11', '-D_GNU_SOURCE', '-fdiagnostics-color=never',
    '-Wall', '-Wno-unused-function', '-Wno-format-truncation', '-Wno-stringop-truncation', "-I$Kit\include\aesxcl")
$cfiles = @(Get-ChildItem "$root\src\*.c" | Where-Object Name -ne 'proc_win.c' | ForEach-Object { $_.FullName })
Set-Content "$out\sdkpath.h" '#define AESB_SDK "/usr"' -Encoding ascii
$ErrorActionPreference = 'Continue'
$log = & $gcc @flags -include "$root\src\port.h" -include "$out\sdkpath.h" @cfiles "-L$Kit\lib" -laesxcl -lscintilla `
    -lstdc++ -lgem -lm -o "$out\AESBUILD.PRG" 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'build failed' }
if ($log.Trim()) { Write-Host $log }
Write-Host ('built {0} ({1:N0} KB)' -f "$out\AESBUILD.PRG", ((Get-Item "$out\AESBUILD.PRG").Length / 1KB))
