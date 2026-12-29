# stage-targets.ps1: the target platforms' folders (B9) beside a build's aesbuilder.exe (out\targets\NAME), from
# where GemX's and AES-X's builds are on this machine -- for working on AESBuilder.  Small parts (headers, the
# libraries a program links with) are copied; big ones (a sysroot, Emscripten, AES-X's web tools) are directory
# junctions.  The bundle (tools\make-dist.ps1, B9g) copies the real files instead.
#   .\tools\stage-targets.ps1 [-Out <AESBuilder's folder>] [-AesxclGemx ...] [-GemxOut ...] [-GemxSysroot ...] [-Aesx ...] [-WebTop ...] [-Emsdk ...] [-Sysroots ...]
param(
    [string]$Out = '',
    [string]$AesxclGemx = 'D:\claudelocal\aesxcl-gemx\out',     # AES-X's AESXCL for GemX x64 (GemX's tools\aesxcl.py)
    [string]$GemxOut = 'D:\claudelocal\gemx\out\gemx',          # GemX's own builds: gem\ (libvdi), tos\ (libtos)
    [string]$GemxSysroot = 'D:\claudelocal\gemx\sysroot',       # GemX's sysroots, one a CPU
    [string]$Aesx = 'D:\claudelocal\wt\AES-X',                  # AES-X: web\ (its web tools, A10), aesxcl\ (headers)
    [string]$WebTop = 'D:\claudelocal\aesxcl-web',              # their output: out\lib, out\src
    [string]$Emsdk = 'D:\claudelocal\emsdk',
    [string]$Sysroots = 'D:\claudelocal\sysroots',              # B9c's: linux-x64 ... freebsd-arm32 (tools\unpack-sysroot.py); B9i's netbsd-* (AES-X's linux\netbsd-sysroot.py)
    [string]$AesxclSdk = 'D:\claudelocal\aesxcl-sdk',           # AES-X's AESXCL for them (linux\cross.py): targets\NAME, sysroot-extra\NAME
    [string]$LlvmAll = 'D:\claudelocal\llvm-all-win',          # LLVM with RISC-V (AES-X's A12; llvm-mingw has none): the RISC-V targets' clang
    [string]$Mint = 'D:\claudelocal\m68k-mint',                 # Atari TOS: FreeMiNT's GCC for Windows (AES-X's tos\toolchain\mint.sh)
    [string]$Tos = 'D:\claudelocal\tos'                         # its Run's Atari TT: Hatari 2.6.0, EmuTOS (tt\etos512us.img), FreeMiNT with XaAES (c\)
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
if (-not $Out) { $Out = Join-Path $root 'out' }
$targets = Join-Path $Out 'targets'
New-Item -ItemType Directory -Force $targets | Out-Null
Copy-Item "$root\targets\*.ini", "$root\targets\*.py", "$root\targets\*.example" $targets -Force

function Set-Junction($link, $to) {
    if (Test-Path $link) { cmd /c rmdir "$link" | Out-Null }
    if (-not (Test-Path $to)) { Write-Host "  (no $to)"; return }
    cmd /c mklink /J "$link" "$to" | Out-Null
}
function Copy-Lib($from, $dir) {
    Get-ChildItem $from -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName $dir -Force }
}

# GemX x64
$g = Join-Path $targets 'gemx-x64'
New-Item -ItemType Directory -Force "$g\lib", "$g\include" | Out-Null
if (Test-Path "$g\include\aesxcl") { Remove-Item "$g\include\aesxcl" -Recurse -Force }
Copy-Item "$AesxclGemx\include\aesxcl" "$g\include\aesxcl" -Recurse
Copy-Lib "$AesxclGemx\lib\libaesxcl.so*" "$g\lib"
Copy-Lib "$AesxclGemx\gem\libaes.so*" "$g\lib"           # (the AES libaesxcl was linked against)
Copy-Lib "$GemxOut\gem\libvdi.so*" "$g\lib"
Copy-Lib "$GemxOut\tos\libtos.so*" "$g\lib"
# gx's run times (B11; GemX's tools\aesxcl.py gx, AES-X A11 G3): lib\libgx*.a ..., include\gxrt, nprt, osapp, ncomp
Copy-Lib "$AesxclGemx\lib\lib*.a" "$g\lib"
foreach ($sub in 'gxrt', 'nprt', 'osapp', 'ncomp') {
    if (Test-Path "$g\include\$sub") { Remove-Item "$g\include\$sub" -Recurse -Force }
    if (Test-Path "$AesxclGemx\include\$sub") { Copy-Item "$AesxclGemx\include\$sub" "$g\include\$sub" -Recurse }
}
if (Test-Path "$AesxclGemx\include\graphics.h") { Copy-Item "$AesxclGemx\include\graphics.h" "$g\include" -Force }
Set-Junction "$g\sysroot" "$GemxSysroot\x86_64"
Write-Host "gemx-x64: $((Get-ChildItem "$g\lib").Count) libraries, sysroot -> $GemxSysroot\x86_64"

# the web
$w = Join-Path $targets 'web'
New-Item -ItemType Directory -Force $w | Out-Null
Set-Junction "$w\aesx" $Aesx
Set-Junction "$w\top" $WebTop
Set-Junction "$w\emsdk" $Emsdk
Write-Host "web: aesx -> $Aesx, top -> $WebTop, emsdk -> $Emsdk"

# Linux, FreeBSD and NetBSD (B9c's and B9i's sysroots; AESXCL for them when AES-X has made it)
foreach ($name in 'linux-x64', 'linux-x32', 'linux-arm64', 'linux-arm32', 'freebsd-x64', 'freebsd-x32', 'freebsd-arm64', 'freebsd-arm32',
               'netbsd-x64', 'netbsd-x32', 'netbsd-arm64', 'netbsd-arm32',
               'linux-riscv64', 'linux-riscv32', 'freebsd-riscv64', 'netbsd-riscv64', 'netbsd-riscv32') {       # (RISC-V: AES-X's A12)
    $d = Join-Path $targets $name
    New-Item -ItemType Directory -Force $d | Out-Null
    Set-Junction "$d\sysroot" "$Sysroots\$name"
    # AESXCL for it (A8 L7, AES-X's linux\cross.py): include\aesxcl, lib\libaesxcl.so, fonts\ copied; extra\ (its
    # sysroot-extra\NAME: what the sysroot lacks for AESXCL) a junction
    $x = Join-Path $AesxclSdk "targets\$name"
    foreach ($sub in 'include', 'lib', 'fonts') {
        if (Test-Path "$d\$sub") { Remove-Item "$d\$sub" -Recurse -Force }
        if (Test-Path "$x\$sub") { Copy-Item "$x\$sub" "$d\$sub" -Recurse }
    }
    # (NetBSD's sysroot lacks nothing AESXCL needs: no extra\)
    if ($name -notlike 'netbsd-*' -and $name -ne 'linux-riscv32') { Set-Junction "$d\extra" "$AesxclSdk\sysroot-extra\$name" }
}
Write-Host "linux, freebsd, netbsd: sysroot -> $Sysroots\NAME, AESXCL from $AesxclSdk\targets\NAME, extra -> $AesxclSdk\sysroot-extra\NAME"

# Windows x86 and arm64 (2026-12-12): AES-X's Windows SDK for each (spike\build.ps1 -Arch x86|arm64: spike\out-x86\sdk,
# out-arm64\sdk): include\, lib\, fonts\ copied; the compiler is llvm-mingw's (its i686- and aarch64-w64-mingw32\)
foreach ($arch in 'x86', 'arm64') {
    $d = Join-Path $targets "windows-$arch"
    $x = Join-Path $Aesx "spike\out-$arch\sdk"
    New-Item -ItemType Directory -Force $d | Out-Null
    foreach ($sub in 'include', 'lib', 'fonts') {
        if (Test-Path "$d\$sub") { Remove-Item "$d\$sub" -Recurse -Force }
        if (Test-Path "$x\$sub") { Copy-Item "$x\$sub" "$d\$sub" -Recurse } else { Write-Host "  (no $x\$sub)" }
    }
}
Write-Host "windows-x86, windows-arm64: AESXCL from $Aesx\spike\out-x86\sdk, out-arm64\sdk"

# Atari TOS (AES-X's A12): AESXCL for it (tos\build.py: include\aesxcl, lib\libaesxcl.a) and AUTORUN.PRG (out\) copied,
# hatari\ (AES-X's tos\hatari\run.py, tos-disk.py) copied; m68k-mint\ (the GCC) a junction; tos\ a folder of its own
# (Hatari's and FreeMiNT's folders junctions, EmuTOS copied: Run's tt\ beside them, made by its first run)
$d = Join-Path $targets 'tos-m68k'
$x = Join-Path $AesxclSdk 'targets\tos-m68k'
New-Item -ItemType Directory -Force $d, "$d\hatari", "$d\out", "$d\tos\tt" | Out-Null
foreach ($sub in 'include', 'lib') {
    if (Test-Path "$d\$sub") { Remove-Item "$d\$sub" -Recurse -Force }
    if (Test-Path "$x\$sub") { Copy-Item "$x\$sub" "$d\$sub" -Recurse } else { Write-Host "  (no $x\$sub)" }
}
Copy-Item "$AesxclSdk\tos-m68k\out\AUTORUN.PRG" "$d\out" -Force
# (and for the tests, AES-X's a38cf1b on: a program run with EmuTOS alone)
foreach ($f in @("$AesxclSdk\tos-m68k\out\ALONE.PRG", "$d\out"), @("$Aesx\tos\hatari\alone.py", "$d\hatari")) {
    if (Test-Path $f[0]) { Copy-Item $f[0] $f[1] -Force }
}
Copy-Item "$Aesx\tos\hatari\run.py", "$Aesx\tos\hatari\tos-disk.py" "$d\hatari" -Force
Set-Junction "$d\m68k-mint" $Mint
Set-Junction "$d\tos\hatari-2.6.0_windows64" "$Tos\hatari-2.6.0_windows64"
Set-Junction "$d\tos\c" "$Tos\c"
Copy-Item "$Tos\tt\etos512us.img" "$d\tos\tt" -Force
Write-Host "tos-m68k: AESXCL from $x, m68k-mint -> $Mint, tos\ from $Tos"

# The RISC-V targets' compiler (AES-X's A12: LLVM 23 with RISCV, llvm-mingw has none): llvm-all beside aesbuilder.exe
# (${llvmall} in their .ini), a junction here; the bundle copies only clang.exe, ld.lld.exe and lib\clang
Set-Junction (Join-Path $Out 'llvm-all') $LlvmAll
Write-Host "llvm-all -> $LlvmAll"
