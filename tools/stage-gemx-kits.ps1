# stage-gemx-kits.ps1: the cross kits for AESBuilder on GemX (B10e), staged on Windows for GemX's Developer component:
# one folder holding, for each target, NAME.ini (AESBuilder's target file, GemX's edition: gemx\targets\NAME.ini) and
# NAME\ (its kit).  GemX's mkdisk takes that folder through AESXCL_KITS (tools\devkit.py kits()): NAME.ini and NAME\
# into /System/share/aesxcl/targets, which an installed AESBuilder.axf reads (B10d).
#   .\tools\stage-gemx-kits.ps1 [-Dest <folder>] [-LLVM <llvm-mingw>] [-Sdk <AES-X's Windows SDK>] [-Targets NAME, ...]
# (default: all 19; the Unix ones' NAME.ini made by tools\gemx-ini.py from targets\NAME.ini, web.ini written by hand)
#
# windows-x64\:  sysroot\include, sysroot\x86_64-w64-mingw32\lib and \bin   llvm-mingw's (as make-dist.ps1 trims it)
#                include\, lib\                                             AES-X's Windows SDK (AESXCL, gx's run times)
#                fonts\UNIFONT.OTF                                           the SDK's (beside a forms program)
# linux-*, freebsd-*, netbsd-* (x64, x32, arm64, arm32): the Windows edition's kit (out\targets\NAME, tools\stage-targets.ps1),
#                as make-dist.ps1 bundles it: sysroot\ (only what a compiler and a linker read), include\, lib\, fonts\, extra\.
#                (Their names that clash by case are one file on Windows already; GemX's devkit.kits() keeps the rest exact.)
#                RISC-V's (linux-, freebsd-, netbsd-riscv64, linux-, netbsd-riscv32: AES-X's A12) the same; GemX's clang builds them.
# web\:          AES-X's web kit for GemX (A12, web\kit.py: bin\aesxcl-web, include\, lib\, share\, sysroot\), as it is
param(
    [string]$Dest = 'D:\claudelocal\aesxcl-kits-gemx',
    [string]$LLVM = 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64',
    [string]$Sdk = 'D:\claudelocal\wt\AES-X\spike\out\sdk',
    [string]$WebKit = 'D:\claudelocal\aesxcl-sdk\targets\web',
    [string[]]$Targets = @('windows-x64') + @(foreach ($o in 'linux', 'freebsd', 'netbsd') {
        foreach ($a in 'x64', 'x32', 'arm64', 'arm32') { "$o-$a" } }) + @('linux-riscv64', 'linux-riscv32', 'freebsd-riscv64', 'netbsd-riscv64', 'netbsd-riscv32', 'web')
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)

function Copy-Mirror([string] $from, [string] $to, [string[]] $more = @()) {
    $null = & robocopy $from $to /MIR /NFL /NDL /NJH /NJS /NP /R:1 /W:1 @more
    if ($LASTEXITCODE -ge 8) { throw "robocopy $from -> $to failed ($LASTEXITCODE)" }
}

# (llvm-mingw for x64 Windows only, as make-dist.ps1's llvm\)
$xfiles = @('*aarch64*', '*armv7*', '*arm64ec*', '*arm64*', '*i686*', '*i386*', '*uwp*', 'libomp.dll', 'libclang_rt.asan*')

New-Item -ItemType Directory -Force $Dest | Out-Null
foreach ($t in $Targets) {
    $ini = Join-Path $Root "gemx\targets\$t.ini"
    if (-not (Test-Path $ini)) { throw "no GemX target file $ini" }
    $k = Join-Path $Dest $t
    switch ($t) {
        'windows-x64' {
            Copy-Mirror "$LLVM\include" "$k\sysroot\include" (@('/XF') + $xfiles)
            foreach ($d in 'lib', 'bin') {
                Copy-Mirror "$LLVM\x86_64-w64-mingw32\$d" "$k\sysroot\x86_64-w64-mingw32\$d" (@('/XF') + $xfiles)
            }
            Copy-Mirror "$Sdk\include" "$k\include"
            Copy-Mirror "$Sdk\lib" "$k\lib"
            New-Item -ItemType Directory -Force "$k\fonts" | Out-Null
            Copy-Item "$Sdk\fonts\UNIFONT.OTF" "$k\fonts\UNIFONT.OTF" -Force
        }
        { $_ -match '^(linux|freebsd|netbsd)-' } {
            $tg = "$Root\out\targets\$t"
            if (-not (Test-Path "$tg\sysroot\usr\include\stdio.h")) { throw "no $tg (tools\stage-targets.ps1 first)" }
            # (make-dist.ps1's: robocopy follows the build tree's junctions)
            $keep = switch -Regex ($t) {
                '^linux' { @('lib', 'lib32', 'lib64', 'usr\include', 'usr\lib') }
                '^freebsd' { @('lib', 'usr\include', 'usr\lib', 'usr\local\include', 'usr\local\lib') }
                '^netbsd' { @('lib', 'usr\include', 'usr\lib', 'usr\pkg\include', 'usr\pkg\lib', 'usr\X11R7\include', 'usr\X11R7\lib') }
            }
            if (Test-Path "$k\sysroot") { Remove-Item "$k\sysroot" -Recurse -Force }
            foreach ($d in $keep) { if (Test-Path "$tg\sysroot\$d") { Copy-Mirror "$tg\sysroot\$d" "$k\sysroot\$d" } }
            foreach ($sub in 'include', 'lib', 'fonts', 'extra') {
                if (Test-Path "$tg\$sub") { Copy-Mirror "$tg\$sub" "$k\$sub" }
                elseif (Test-Path "$k\$sub") { Remove-Item "$k\$sub" -Recurse -Force }
            }
        }
        'web' {
            if (-not (Test-Path "$WebKit\bin\aesxcl-web")) { throw "no $WebKit\bin\aesxcl-web (AES-X's web\kit.py)" }
            Copy-Mirror $WebKit $k
        }
        default { throw "no kit recipe for $t" }
    }
    Copy-Item $ini (Join-Path $Dest "$t.ini") -Force
    $mb = [int]((Get-ChildItem $k -Recurse -File | Measure-Object Length -Sum).Sum / 1MB)
    Write-Host "${t}: $mb MB, $Dest\$t.ini"
}
exit 0
