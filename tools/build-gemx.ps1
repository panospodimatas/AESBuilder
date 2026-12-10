# build-gemx.ps1: AESBuilder for GemX (B10a), cross-built on Windows: out-gemx\AESBuilder.gbx\AESBuilder.prg, against
# the AESXCL GemX's system has (GemX's out\gemx\aesxcl, built from the AES-X commit GemX's tools\aesxcl.py pins), with
# llvm-mingw's clang and GemX's sysroot.  Nothing of GemX's or AES-X's is written: AES-X's files at that commit are
# read with git show, GemX's headers read where they are.
#   .\tools\build-gemx.ps1 [-Gemx ...] [-GemxRepo ...] [-AesX ...] [-Sci ...] [-LLVM ...] [-Src]
# -Src also writes out-gemx\src (AESBuilder's sources and the headers it needs), to be built on GemX itself with its
# own aesxcl-cc (gemx\build.sh).
param(
    [string]$Gemx = 'D:\claudelocal\gemx',                          # GemX's build: out\gemx\aesxcl, out\gemx\gem, sysroot
    [string]$GemxRepo = 'D:\claudelocal\wt\GemX',                   # GemX's sources: gem\lib\aes ... (headers), tools\aesxcl.py
    [string]$AesX = 'D:\claudelocal\wt\AES-X',                      # AES-X's clone: aesxcl\ax_code.c at the pinned commit
    [string]$Sci = 'D:\claudelocal\scintilla-llvm\x64\include',     # Scintilla's and Lexilla's headers (ax_code.c's)
    [string]$LLVM = 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64',
    [switch]$Src
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out-gemx'
$ax = Join-Path $out 'axsrc'
New-Item -ItemType Directory -Force $out, $ax | Out-Null

# the AES-X commit GemX's libaesxcl is
$pin = Select-String -Path "$GemxRepo\tools\aesxcl.py" -Pattern "^COMMIT\s*=\s*'([0-9a-f]+)'" | Select-Object -First 1
if (-not $pin) { throw "no COMMIT in $GemxRepo\tools\aesxcl.py" }
$commit = $pin.Matches[0].Groups[1].Value
foreach ($f in 'ax_code.c', 'ax_code_int.h', 'axcode.h', 'ax_int.h', 'axlook.h') {
    $text = & git -C $AesX show "${commit}:aesxcl/$f"
    if ($LASTEXITCODE) { throw "git show ${commit}:aesxcl/$f" }
    [IO.File]::WriteAllText("$ax\$f", ($text -join "`n") + "`n")
}
foreach ($f in 'Scintilla.h', 'SciLexer.h', 'Lexilla.h', 'Sci_Position.h', 'ScintillaTypes.h', 'ScintillaMessages.h') {
    if (Test-Path "$Sci\$f") { Copy-Item "$Sci\$f" $ax -Force }
}
Copy-Item "$GemxRepo\gem\lib\aes\aesx_edit.h" $ax -Force

$sys = "$Gemx\sysroot\x86_64"
$axl = "$Gemx\out\gemx\aesxcl"
$gem = @('lib\aes', 'lib\vdi', 'lib\theme', 'lib\sys', 'lib\gemlib') | ForEach-Object { "-I$GemxRepo\gem\$_" }
$flags = @('--target=x86_64-linux-musl', "--sysroot=$sys", "-resource-dir=$sys\usr\lib\clang\23", '--rtlib=compiler-rt',
    '--unwindlib=libunwind', '-fuse-ld=lld', '-Qunused-arguments', '-fPIE', '-std=gnu11', '-D_GNU_SOURCE', '-D__GEMX__',
    '-O1', '-g', '-Wall', '-Wno-unused-function', "-I$axl\include\aesxcl", "-I$ax") + $gem +
    @("-I$GemxRepo\lib\tos\include", "-I$sys\usr\include\cairo", "-I$sys\usr\include\freetype2")
$cfiles = @(Get-ChildItem "$root\src\*.c" | Where-Object Name -ne 'proc_win.c' | ForEach-Object { $_.FullName }) +
    @("$ax\ax_code.c", "$root\gemx\axc_none.c")
$bundle = Join-Path $out 'AESBuilder.gbx'
New-Item -ItemType Directory -Force $bundle | Out-Null
Set-Content "$out\sdkpath.h" '#define AESB_SDK "/System"' -Encoding ascii
$link = @('-pie', '-Wl,-z,relro,-z,now', '-Wl,--dynamic-linker=/System/lib/ld-musl-x86_64.so.1',
    "-Wl,-rpath-link,$sys\usr\lib", "-L$axl\lib", "-L$Gemx\out\gemx\gem", "-L$Gemx\out\gemx\tos",
    '-laesxcl', '-laes', '-lvdi', '-ltos', '-lm')
$ErrorActionPreference = 'Continue'
$log = & "$LLVM\bin\clang.exe" @flags -include "$root\src\port.h" -include "$out\sdkpath.h" @cfiles @link -o "$bundle\AESBuilder.prg" 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'build failed' }
if ($log.Trim()) { Write-Host $log }
$ErrorActionPreference = 'Stop'
Copy-Item "$root\gemx\AESBuilder.inf" $bundle -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$bundle\targets" | Out-Null
Copy-Item "$root\gemx\targets\*" "$bundle\targets" -Force -ErrorAction SilentlyContinue
Write-Host "built $bundle\AESBuilder.prg (AESXCL of AES-X $($commit.Substring(0, 7)))"

if ($Src) {     # the sources, to build on GemX with its aesxcl-cc (gemx\build.sh)
    $s = Join-Path $out 'src'
    if (Test-Path $s) { Remove-Item $s -Recurse -Force }
    New-Item -ItemType Directory -Force $s, "$s\gem" | Out-Null
    Copy-Item "$root\src\*.c", "$root\src\*.h", "$root\gemx\axc_none.c", "$root\gemx\build.sh" $s
    Remove-Item "$s\proc_win.c"
    Copy-Item "$ax\*" "$s\gem"      # (GemX's own headers: the system's /System/GEM/include)
    Write-Host "sources in $s"
}
