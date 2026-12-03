# AESBuilder's bundle: one folder that runs on a PC with no compiler -- AESBuilder, the AESXCL SDK (C, C++, gxBasic,
# gxPascal) and llvm-mingw trimmed to what AESBuilder runs (x64 Windows programs: Clang, LLD, clangd, LLDB's lldb-dap).
#   .\tools\make-dist.ps1 [-Dest <folder>] [-Sdk <the SDK>] [-LLVM <llvm-mingw>] [-Zip]
# The folder:
#     AESBuilder.exe, fonts\        the IDE (build.ps1's out\)
#     sdk\                          the AESXCL SDK: bin\aesxcl-cc.cmd, aesxcl-c++.cmd, gxbasic.cmd, gxpascal.cmd ...,
#                                   include\, lib\, pascal\, fonts\; its wrappers' llvm-mingw is the bundle's (..\..\llvm)
#     llvm\                         llvm-mingw for x64 Windows only: no arm64, armv7, arm64ec or i686 targets, no Linux
#                                   runtimes, no tools AESBuilder never runs (clang-tidy, lldb-server, lldb-mi, widl ...)
#     README.txt
# AESBuilder finds sdk\ and llvm\ beside itself and gives the tools it starts AESXCL_LLVM (src\build.c, main.c).
# -Zip also writes <Dest>.zip.  tests\dist.ps1 checks the bundle.
param(
    [string]$Dest = 'D:\claudelocal\dist\AESBuilder',
    [string]$Sdk = 'D:\claudelocal\wt\AES-Everywhere\spike\out\sdk',
    [string]$LLVM = 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64',
    [switch]$Zip
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot -Parent
$exe = "$Root\out\aesbuilder.exe"
foreach ($f in $exe, "$Root\out\fonts", "$Sdk\bin\aesxcl-cc.cmd", "$Sdk\bin\gxbasic.cmd", "$Sdk\bin\gxpascal.cmd", "$LLVM\bin\clang.exe") {
    if (-not (Test-Path $f)) { throw "no $f (build.ps1 first; the SDK from AES Everywhere's spike, lang and gx build.ps1)" }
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

Write-Host 'llvm-mingw (x64 Windows)' -ForegroundColor Cyan
$xdirs = @('aarch64-w64-mingw32', 'armv7-w64-mingw32', 'arm64ec-w64-mingw32', 'i686-w64-mingw32', 'busybox', 'python',
    'libear', 'libscanbuild', 'linux')
$xfiles = @('*aarch64*', '*armv7*', '*arm64ec*', '*arm64*', '*i686*', '*i386*', '*uwp*', '*widl*', 'clang-tidy.exe',
    'run-clang-tidy', 'lldb-mi.exe', 'lldb-server.exe', 'lldb-instr.exe', 'libomp.dll', 'libclang_rt.asan*',
    'llvm-cov.exe', 'llvm-profdata.exe', 'llvm-pdbutil.exe', 'clang-format.exe', 'clang-scan-deps*')
Copy-Mirror $LLVM "$Dest\llvm" (@('/XD') + $xdirs + @('/XF') + $xfiles)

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

$size = (Get-ChildItem $Dest -Recurse -File | Measure-Object Length -Sum).Sum
Write-Host ('{0}: {1:N0} MB, {2} files' -f $Dest, ($size / 1MB), (Get-ChildItem $Dest -Recurse -File).Count) -ForegroundColor Green
if ($Zip) {
    $z = "$Dest.zip"
    if (Test-Path $z) { Remove-Item $z -Force }
    Compress-Archive -Path "$Dest\*" -DestinationPath $z -CompressionLevel Optimal
    Write-Host ('{0}: {1:N0} MB' -f $z, ((Get-Item $z).Length / 1MB)) -ForegroundColor Green
}
exit 0                                      # (robocopy's codes below 8 are success)
