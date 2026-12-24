# AESBuilder's bundle: one folder that runs on a PC with no compiler -- AESBuilder, the AESXCL SDK (C, C++, gxBasic,
# gxPascal) and llvm-mingw trimmed to what AESBuilder runs (Windows programs: Clang, LLD, clangd, LLDB's lldb-dap).
#   .\tools\make-dist.ps1 [-Dest <folder>] [-Sdk <the SDK>] [-LLVM <llvm-mingw>] [-Zip]
# The folder:
#     AESBuilder.exe, fonts\        the IDE (build.ps1's out\)
#     sdk\                          the AESXCL SDK: bin\aesxcl-cc.cmd, aesxcl-c++.cmd, gxbasic.cmd, gxpascal.cmd ...,
#                                   include\, lib\, pascal\, fonts\; its wrappers' llvm-mingw is the bundle's (..\..\llvm)
#     llvm\                         llvm-mingw for Windows x64, x86 and arm64: no armv7 or arm64ec targets, no Linux
#                                   runtimes, no tools AESBuilder never runs (clang-tidy, lldb-server, lldb-mi, widl ...)
#     README.txt
# AESBuilder finds sdk\ and llvm\ beside itself and gives the tools it starts AESXCL_LLVM (src\build.c, main.c).
# -Zip also writes <Dest>.zip.  tests\dist.ps1 checks the bundle.
# -Targets all (B9g): the other platforms too, each as AESBuilder's targets\NAME.ini says, from the build tree's
# out\targets (tools\stage-targets.ps1 made it):
#     targets\NAME.ini              every target's file (a machine's NAME.remote is this PC's own: never bundled)
#     targets\gemx-x64\             AESXCL's headers and libraries for GemX x64; sysroot\ (GemX's, headers and libraries)
#     targets\linux-*, freebsd-*\   sysroot\: B9c's, only what a compiler reads (include, lib; usr\local's for FreeBSD)
#     targets\netbsd-*\            sysroot\: B9i's, the same (include, lib; usr\pkg's and usr\X11R7's)
#                                   include\aesxcl, lib\, fonts\, extra\: AESXCL for it (AES-X's, A8 L7)
#     targets\web\                  aesx\ (AES-X's web\ and aesxcl\), top\ (its web libraries, sources, fonts and deps),
#                                   emsdk\ (Emscripten with its own Node and Python: its .emscripten uses $CFGDIR)
#     python\                       Emscripten's Python, also AESBuilder's ${python} (the web page's server, B9f)
#     targets\tos-m68k\             Atari TOS (AES-X's A12): m68k-mint\ (FreeMiNT's GCC for Windows), include\aesxcl and
#                                   lib\ (AESXCL for TOS); for Run (targets\tos-run.py) hatari\ (AES-X's run.py, tos-disk.py),
#                                   out\AUTORUN.PRG and tos\ (Hatari 2.6.0, EmuTOS 1.4, FreeMiNT 1.19 with XaAES) -- not
#                                   tt\, the machine's disk, which a first Run makes
#                                   B13e: native\ (AESBUILD.PRG, the Atari's own GCC as usr\, examples\) and
#                                   "AESBuilder on the Atari.cmd" (targets\tos-atari.py: AESBuilder on the TT in Hatari)
#     llvm-all\                     the RISC-V targets' compiler (AES-X's A12: LLVM with RISCV, which llvm-mingw has
#                                   not): bin\clang.exe, ld.lld.exe and lib\clang\ only (${llvmall} in their .ini)
param(
    [string]$Dest = 'D:\claudelocal\dist\AESBuilder',
    [string]$Sdk = 'D:\claudelocal\wt\AES-X\spike\out\sdk',
    [string]$LLVM = 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64',
    [string]$LlvmAll = '',                  # (-Targets all) LLVM with RISC-V: default the build tree's out\llvm-all
    [ValidateSet('', 'all')] [string]$Targets = '',
    [switch]$Zip
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$exe = "$Root\out\aesbuilder.exe"
foreach ($f in $exe, "$Root\out\fonts", "$Sdk\bin\aesxcl-cc.cmd", "$Sdk\bin\gxbasic.cmd", "$Sdk\bin\gxpascal.cmd", "$LLVM\bin\clang.exe") {
    if (-not (Test-Path $f)) { throw "no $f (build.ps1 first; the SDK from AES-X's spike, lang and gx build.ps1)" }
}

# robocopy's mirror: the destination made the source's (files left there that the source has not are removed)
function Copy-Mirror([string] $from, [string] $to, [string[]] $more = @()) {
    $null = & robocopy $from $to /MIR /NFL /NDL /NJH /NJS /NP /R:1 /W:1 @more
    if ($LASTEXITCODE -ge 8) { throw "robocopy $from -> $to failed ($LASTEXITCODE)" }
}

New-Item -ItemType Directory -Force $Dest | Out-Null

Write-Host 'AESBuilder' -ForegroundColor Cyan
Copy-Item $exe "$Dest\AESBuilder.exe" -Force
Copy-Mirror "$Root\out\fonts" "$Dest\fonts"

Write-Host 'the SDK' -ForegroundColor Cyan
Copy-Mirror $Sdk "$Dest\sdk"
# its wrappers' default llvm-mingw: the bundle's, wherever the bundle is (%~dp0 is sdk\bin\)
foreach ($cmd in Get-ChildItem "$Dest\sdk\bin\*.cmd") {
    $text = [IO.File]::ReadAllText($cmd.FullName)
    $new = [regex]::Replace($text, '(if not defined AESXCL_LLVM set "AESXCL_LLVM=)[^"]*(")', '${1}%~dp0..\..\llvm${2}')
    if ($new -ne $text) { [IO.File]::WriteAllText($cmd.FullName, $new) }
}

Write-Host 'llvm-mingw (Windows x64, x86, arm64)' -ForegroundColor Cyan
# (2026-12-12: x86 and arm64 kept -- the windows-x86 and windows-arm64 targets: i686- and aarch64-w64-mingw32\, their
# wrappers and .cfg files, compiler-rt's i386 and aarch64 builtins)
$xdirs = @('armv7-w64-mingw32', 'arm64ec-w64-mingw32', 'busybox', 'python',
    'libear', 'libscanbuild', 'linux')
$xfiles = @('*armv7*', '*arm64ec*', '*uwp*', '*widl*', 'clang-tidy.exe',
    'run-clang-tidy', 'lldb-mi.exe', 'lldb-server.exe', 'lldb-instr.exe', 'libomp.dll', 'libclang_rt.asan*',
    'llvm-cov.exe', 'llvm-profdata.exe', 'llvm-pdbutil.exe', 'clang-format.exe', 'clang-scan-deps*')
Copy-Mirror $LLVM "$Dest\llvm" (@('/XD') + $xdirs + @('/XF') + $xfiles)

if ($Targets -eq 'all') {
    $tg = "$Root\out\targets"
    if (-not (Test-Path "$tg\linux-x64\sysroot\usr\include\stdio.h")) { throw "no $tg (tools\stage-targets.ps1 first)" }
    Write-Host 'the targets' -ForegroundColor Cyan
    New-Item -ItemType Directory -Force "$Dest\targets" | Out-Null
    Get-ChildItem "$Dest\targets\*.remote" -ErrorAction SilentlyContinue | Remove-Item -Force
    Copy-Item "$Root\targets\*.ini", "$Root\targets\*.py", "$Root\targets\*.example" "$Dest\targets" -Force
    # a sysroot: only the folders a compiler and a linker read (robocopy follows the build tree's junctions)
    function Copy-Sysroot([string] $from, [string] $to, [string[]] $keep) {
        if (Test-Path $to) { Remove-Item $to -Recurse -Force }
        foreach ($k in $keep) { if (Test-Path "$from\$k") { Copy-Mirror "$from\$k" "$to\$k" } }
    }
    foreach ($n in 'linux-x64', 'linux-x32', 'linux-arm64', 'linux-arm32', 'linux-riscv64', 'linux-riscv32') {
        # (lib32: Buildroot's riscv32 libc.so names /lib32/libc.so.6)
        Copy-Sysroot "$tg\$n\sysroot" "$Dest\targets\$n\sysroot" @('lib', 'lib32', 'lib64', 'usr\include', 'usr\lib')
    }
    foreach ($n in 'freebsd-x64', 'freebsd-x32', 'freebsd-arm64', 'freebsd-arm32', 'freebsd-riscv64') {
        Copy-Sysroot "$tg\$n\sysroot" "$Dest\targets\$n\sysroot" @('lib', 'usr\include', 'usr\lib', 'usr\local\include', 'usr\local\lib')
    }
    foreach ($n in 'netbsd-x64', 'netbsd-x32', 'netbsd-arm64', 'netbsd-arm32', 'netbsd-riscv64', 'netbsd-riscv32') {
        Copy-Sysroot "$tg\$n\sysroot" "$Dest\targets\$n\sysroot" @('lib', 'usr\include', 'usr\lib', 'usr\pkg\include', 'usr\pkg\lib',
            'usr\X11R7\include', 'usr\X11R7\lib')
    }
    # AESXCL for each (A8 L7, L8): include\aesxcl, lib\libaesxcl.so, fonts\, extra\ (the sysroot-extra it was built with)
    foreach ($n in 'linux-x64', 'linux-x32', 'linux-arm64', 'linux-arm32', 'freebsd-x64', 'freebsd-x32', 'freebsd-arm64', 'freebsd-arm32',
                'netbsd-x64', 'netbsd-x32', 'netbsd-arm64', 'netbsd-arm32', 'linux-riscv64', 'linux-riscv32', 'freebsd-riscv64', 'netbsd-riscv64', 'netbsd-riscv32') {
        foreach ($sub in 'include', 'lib', 'fonts', 'extra') {
            if (Test-Path "$tg\$n\$sub") { Copy-Mirror "$tg\$n\$sub" "$Dest\targets\$n\$sub" }
            elseif (Test-Path "$Dest\targets\$n\$sub") { Remove-Item "$Dest\targets\$n\$sub" -Recurse -Force }
        }
    }
    # Windows x86 and arm64 (2026-12-12): AES-X's Windows SDK for each (include\, lib\, fonts\); the compiler is llvm\
    foreach ($n in 'windows-x86', 'windows-arm64') {
        foreach ($sub in 'include', 'lib', 'fonts') {
            if (Test-Path "$tg\$n\$sub") { Copy-Mirror "$tg\$n\$sub" "$Dest\targets\$n\$sub" }
            elseif (Test-Path "$Dest\targets\$n\$sub") { Remove-Item "$Dest\targets\$n\$sub" -Recurse -Force }
        }
    }
    # Atari TOS (AES-X's A12): the GCC, AESXCL, and Run's Atari TT (not its tt\: made by a first Run, on the user's PC)
    $d = "$Dest\targets\tos-m68k"
    foreach ($sub in 'm68k-mint', 'include', 'lib', 'hatari', 'out', 'tos\hatari-2.6.0_windows64', 'tos\c', 'tos\tt', 'native') {
        Copy-Mirror "$tg\tos-m68k\$sub" "$d\$sub" @('/XD', '__pycache__')
    }
    # B13e: AESBuilder on the Atari (targets\tos-atari.py; native\ is tos\native.py make's: AESBUILD.PRG, usr\, examples\),
    # started by a file of its own beside AESBuilder.exe
    if (-not (Test-Path "$d\native\AESBUILD.PRG")) { throw "no $tg\tos-m68k\native\AESBUILD.PRG (tools\build-tos.ps1, py -I tos\native.py make)" }
    Set-Content "$Dest\AESBuilder on the Atari.cmd" -Encoding ascii -Value @(
        '@rem AESBuilder on an Atari TT in Hatari, with its own compiler (targets\tos-atari.py; its options there)',
        '@"%~dp0python\python.exe" -I "%~dp0targets\tos-atari.py" %*')
    # the Atari zip (tos\native.py zip): AESBUILD\ for a real Atari's C: (or an emulator's), beside AESBuilder.exe
    $az = "$Root\out-tos\AESBuilder-Atari.zip"
    if (-not (Test-Path $az)) { throw "no $az (py -I tos\native.py zip)" }
    New-Item -ItemType Directory -Force "$Dest\Atari" | Out-Null
    Copy-Item $az "$Dest\Atari\AESBuilder-Atari.zip" -Force
    # the RISC-V targets' compiler (AES-X's A12): clang (C and C++, --driver-mode=g++), lld and clang's own headers
    $la = if ($LlvmAll) { $LlvmAll } else { "$Root\out\llvm-all" }
    if (-not (Test-Path "$la\bin\clang.exe")) { throw "no $la\bin\clang.exe (tools\stage-targets.ps1 first)" }
    New-Item -ItemType Directory -Force "$Dest\llvm-all\bin" | Out-Null
    foreach ($f in 'clang.exe', 'ld.lld.exe') { Copy-Item "$la\bin\$f" "$Dest\llvm-all\bin" -Force }
    Copy-Mirror "$la\lib\clang" "$Dest\llvm-all\lib\clang"
    # (its licence, LLVM's: llvm-mingw's LICENSE.TXT carries it, when this build has none of its own)
    $lic = if (Test-Path "$la\LICENSE.TXT") { "$la\LICENSE.TXT" } else { "$LLVM\LICENSE.TXT" }
    Copy-Item $lic "$Dest\llvm-all\LICENSE.TXT" -Force
    $g = "$Dest\targets\gemx-x64"
    Copy-Mirror "$tg\gemx-x64\include" "$g\include"
    Copy-Mirror "$tg\gemx-x64\lib" "$g\lib"
    Copy-Sysroot "$tg\gemx-x64\sysroot" "$g\sysroot" @('usr\include', 'usr\lib')
    # GemX's sysroot is its whole system (WebKit, FFmpeg, Mesa ...): only the shared libraries a program on AESXCL
    # links with stay -- the C and C++ run times, and what libaesxcl, libaes, libvdi and libtos need, followed
    # through their own needs (DT_NEEDED, read by llvm-readelf)
    $lib = "$g\sysroot\usr\lib"
    $readelf = "$LLVM\bin\llvm-readelf.exe"
    $keep = @{}
    $todo = New-Object System.Collections.Queue
    foreach ($n in 'libc.so', 'libc++.so', 'libc++abi.so', 'libunwind.so', 'libm.so', 'libpthread.so', 'libdl.so', 'librt.so') { $todo.Enqueue($n) }
    foreach ($f in Get-ChildItem "$g\lib\*.so*") {
        foreach ($l in & $readelf -d $f.FullName) { if ($l -match 'NEEDED.*\[(.+)\]') { $todo.Enqueue($Matches[1]) } }
    }
    while ($todo.Count) {
        $n = $todo.Dequeue()
        $base = ($n -split '\.so')[0]
        if ($keep.ContainsKey($base)) { continue }
        $keep[$base] = 1
        $f = Get-Item "$lib\$n" -ErrorAction SilentlyContinue
        if (-not $f) { continue }
        $head = [IO.File]::ReadAllBytes($f.FullName) | Select-Object -First 4
        if ($head[0] -eq 0x7f -and $head[1] -eq 0x45) {
            foreach ($l in & $readelf -d $f.FullName) { if ($l -match 'NEEDED.*\[(.+)\]') { $todo.Enqueue($Matches[1]) } }
        } else {                                # (a linker script: INPUT(libc++.so.1 -lc++abi ...))
            foreach ($m in [regex]::Matches([IO.File]::ReadAllText($f.FullName), '(lib[\w+\-]+\.so[\.\d]*)|-l([\w+\-]+)')) {
                $todo.Enqueue($(if ($m.Groups[1].Success) { $m.Groups[1].Value } else { "lib$($m.Groups[2].Value).so" }))
            }
        }
    }
    $gone = 0
    foreach ($f in Get-ChildItem $lib -File) {
        if ($f.Name -notmatch '\.so(\.|$)') { continue }       # (crt files, static libraries, linker scripts stay)
        if (-not $keep.ContainsKey(($f.Name -split '\.so')[0])) { Remove-Item $f.FullName -Force; $gone++ }
    }
    Write-Host "  gemx-x64: $($keep.Count) shared libraries kept (by name), $gone files left out"
    $w = "$Dest\targets\web"
    Copy-Mirror "$tg\web\aesx\web" "$w\aesx\web" @('/XD', '__pycache__')
    Copy-Mirror "$tg\web\aesx\aesxcl" "$w\aesx\aesxcl" @('/XD', '__pycache__')
    # (web\build.py imports it: the list of zlib's and SQLite's sources, which are in libnprt.a already)
    New-Item -ItemType Directory -Force "$w\aesx\lang\src\third" | Out-Null
    Copy-Item "$tg\web\aesx\lang\src\third\third.py" "$w\aesx\lang\src\third\third.py" -Force
    # (out\gxinc: gx's headers, B11's Basic and Pascal pages; its libraries in out\lib)
    foreach ($d in 'out\lib', 'out\gxinc', 'out\src', 'out\sysfonts', 'deps\usr') { Copy-Mirror "$tg\web\top\$d" "$w\top\$d" }
    # (no cache\sanity.txt: it names the folder Emscripten last ran from; the web target's EM_FROZEN_CACHE=1 skips it)
    Copy-Mirror "$tg\web\emsdk" "$w\emsdk" @('/XD', 'downloads', '.git', '__pycache__', '/XF', 'sanity.txt')
    Remove-Item "$w\emsdk\upstream\emscripten\cache\sanity.txt" -Force -ErrorAction SilentlyContinue  # (/MIR keeps what /XF names)
    $py = @(Get-ChildItem "$w\emsdk\python" -Directory)[0].FullName
    Copy-Mirror $py "$Dest\python" @('/XD', '__pycache__')
    foreach ($n in Get-ChildItem "$Dest\targets" -Directory) {
        $s = (Get-ChildItem $n.FullName -Recurse -File | Measure-Object Length -Sum).Sum
        Write-Host ('  {0}: {1:N0} MB' -f $n.Name, ($s / 1MB))
    }
}

# what the bundle may not have: a path of the machine it was made on
Set-Content "$Dest\README.txt" -Encoding ascii @(
    'AESBuilder: an IDE in the manner of C++Builder for AESXCL programs (the VCL''s components on the AES, in each',
    'system''s own look) -- C, C++ (C++Builder''s units), Basic (VB6''s code) and Pascal (Delphi''s units) on the',
    'same .xfm forms.',
    '',
    'Run AESBuilder.exe.  Nothing to install: the SDK (sdk\) and the compiler (llvm\, llvm-mingw: Clang, LLD,',
    'clangd, LLDB) are in this folder.  From a command line: sdk\bin\aesxcl-cc.cmd, aesxcl-c++.cmd, gxbasic.cmd,',
    'gxpascal.cmd (see sdk\bin\*.cmd''s heads).',
    '',
    'Licences: AESBuilder and AESXCL GPL-2.0-or-later; llvm-mingw llvm\LICENSE.TXT (Apache-2.0 with LLVM',
    'exceptions, MinGW-w64''s); Scintilla and Lexilla (in the SDK''s libraries) the Historical Permission Notice.')
if ($Targets -eq 'all') {
    Add-Content "$Dest\README.txt" -Encoding ascii @(
        '',
        'Other platforms (the tool bar''s platform list; Project > Build All Platforms): targets\NAME.ini and',
        'targets\NAME\ -- GemX x64, Linux, FreeBSD and NetBSD on x64, x32, arm64 and arm32, and on RISC-V',
        '(their system''s headers and libraries: Debian 12''s and 13''s, Buildroot''s and FreeBSD 14.5''s packages, NetBSD',
        '11.1''s sets and pkgsrc''s packages, each',
        'under its own licences), the web (Emscripten in targets\web\emsdk, MIT and others; python\ is its',
        'Python, PSF); llvm-all\ is LLVM (Apache-2.0 with LLVM exceptions) for RISC-V.  Run on a target''s machine: a file targets\NAME.remote (host = ..., user = ..., key = ...,',
        'dir = ...; ssh and scp: Windows''s OpenSSH).',
        '',
        'Atari TOS (C programs; a GEM program''s .PRG, a console one''s .TOS): targets\tos-m68k\m68k-mint is FreeMiNT''s',
        'GCC 13.5 with MiNTLib, fdlibm and gemlib (GPL, LGPL and BSD-style licences).  Run starts the program on an Atari TT',
        'in Hatari 2.6.0 (GPL-2.0) with EmuTOS 1.4 (GPL-2.0), FreeMiNT 1.19 and XaAES (GPL-2.0), all in',
        'targets\tos-m68k\tos; its first Run makes the TT''s disk in targets\tos-m68k\tt (about 330 MB).',
        '',
        'AESBuilder on the Atari: "AESBuilder on the Atari.cmd" starts an Atari TT in Hatari with AESBuilder itself running',
        'there and FreeMiNT''s own GCC 13.5 and binutils 2.42 (GPL) to build with -- C programs, consoles and forms.  Its',
        'first start makes the TT''s disk, Atari\AESBuilder-TT.img (C: the system, AESBuilder and the compiler; D: your',
        'drive, the examples HELLO and FORMS), which keeps what you save.  --hatari EXE: your own Hatari (2.5 or later);',
        '--update: C: made again from a newer bundle, D: kept (targets\tos-atari.py says more).',
        '',
        'For a real Atari (or your own emulator): Atari\AESBuilder-Atari.zip -- unzip it into C:\ (the folder AESBUILD) and',
        'start AESBUILD.PRG; its README.TXT says what FreeMiNT''s MINT.CNF needs (FS_VFAT=C, TPA_INITIALMEM=65536).')
}

$size = (Get-ChildItem $Dest -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ('{0}: {1:N0} MB, {2} files' -f $Dest, ($size / 1MB), (Get-ChildItem $Dest -Recurse -File).Count) -ForegroundColor Green
if ($Zip) {
    $z = "$Dest.zip"
    if (Test-Path $z) { Remove-Item $z -Force }
    # Windows's own tar (bsdtar) writes the zip: Compress-Archive is slow and stops at 2 GB on Windows PowerShell
    & "$env:SystemRoot\System32\tar.exe" -a -c -f $z -C $Dest .
    if ($LASTEXITCODE) { throw "tar could not write $z" }
    Write-Host ('{0}: {1:N0} MB' -f $z, ((Get-Item $z).Length / 1MB)) -ForegroundColor Green
}
exit 0                                      # (robocopy's codes below 8 are success)
