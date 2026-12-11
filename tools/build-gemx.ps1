# build-gemx.ps1: AESBuilder for GemX (B10a), cross-built on Windows: out-gemx\AESBuilder.gbx\AESBuilder.prg, against
# the AESXCL GemX's system has (GemX's out\gemx\aesxcl: libaesxcl, and libaxcode -- TCodeEdit, Scintilla drawn by
# AESXCL: B10b), with llvm-mingw's clang and GemX's sysroot.  Nothing of GemX's is written: its headers are read where
# they are.
#   .\tools\build-gemx.ps1 [-Gemx ...] [-GemxRepo ...] [-Sci ...] [-LLVM ...] [-Src]
# -Src also writes out-gemx\src (AESBuilder's sources and the headers it needs), to be built on GemX itself with its
# own aesxcl-cc (gemx\build.sh).
param(
    [string]$Gemx = 'D:\claudelocal\gemx',                          # GemX's build: out\gemx\aesxcl, out\gemx\gem, sysroot
    [string]$GemxRepo = 'D:\claudelocal\wt\GemX',                   # GemX's sources: gem\lib\aes ... (headers), tools\aesxcl.py
    [string]$Sci = 'D:\claudelocal\scintilla-llvm\x64\include',     # Scintilla's headers (its SCI_ messages: editor.c ...)
    [string]$LLVM = 'D:\claudelocal\llvm-mingw\llvm-mingw-20261020-ucrt-x86_64',
    [switch]$Src
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$out = Join-Path $root 'out-gemx'
$hsci = Join-Path $out 'sci'                                      # (Scintilla's headers: -Src takes them too)
New-Item -ItemType Directory -Force $out, $hsci | Out-Null
foreach ($f in 'Scintilla.h', 'SciLexer.h', 'Sci_Position.h', 'ScintillaTypes.h', 'ScintillaMessages.h') {
    if (Test-Path "$Sci\$f") { Copy-Item "$Sci\$f" $hsci -Force }
}

$sys = "$Gemx\sysroot\x86_64"
$axl = "$Gemx\out\gemx\aesxcl"
$gem = @('lib\aes', 'lib\vdi', 'lib\theme', 'lib\sys', 'lib\gemlib') | ForEach-Object { "-I$GemxRepo\gem\$_" }
$flags = @('--target=x86_64-linux-musl', "--sysroot=$sys", "-resource-dir=$sys\usr\lib\clang\23", '--rtlib=compiler-rt',
    '--unwindlib=libunwind', '-fuse-ld=lld', '-Qunused-arguments', '-fPIE', '-std=gnu11', '-D_GNU_SOURCE', '-D__GEMX__',
    '-O1', '-g', '-Wall', '-Wno-unused-function', "-I$axl\include\aesxcl", "-I$hsci") + $gem +
    @("-I$GemxRepo\lib\tos\include", "-I$sys\usr\include\cairo", "-I$sys\usr\include\freetype2")
$cfiles = @(Get-ChildItem "$root\src\*.c" | Where-Object Name -ne 'proc_win.c' | ForEach-Object { $_.FullName })
$bundle = Join-Path $out 'AESBuilder.gbx'
New-Item -ItemType Directory -Force $bundle | Out-Null
Set-Content "$out\sdkpath.h" '#define AESB_SDK "/System"' -Encoding ascii
$link = @('-pie', '-Wl,-z,relro,-z,now', '-Wl,--dynamic-linker=/System/lib/ld-musl-x86_64.so.1',
    "-Wl,-rpath-link,$sys\usr\lib", "-Wl,-rpath-link,$axl\lib", "-Wl,-rpath-link,$Gemx\out\gemx\gem",
    "-Wl,-rpath-link,$Gemx\out\gemx\tos", "-L$axl\lib", "-L$Gemx\out\gemx\gem", "-L$Gemx\out\gemx\tos",
    '-laxcode', '-laesxcl', '-laes', '-lvdi', '-ltos', '-lm')
$ErrorActionPreference = 'Continue'
$log = & "$LLVM\bin\clang.exe" @flags -include "$root\src\port.h" -include "$out\sdkpath.h" @cfiles @link -o "$bundle\AESBuilder.prg" 2>&1 | Out-String
if ($LASTEXITCODE) { Write-Host $log; throw 'build failed' }
if ($log.Trim()) { Write-Host $log }
$ErrorActionPreference = 'Stop'
Copy-Item "$root\gemx\AESBuilder.inf" $bundle -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$bundle\targets" | Out-Null
Copy-Item "$root\gemx\targets\*" "$bundle\targets" -Force -ErrorAction SilentlyContinue
Write-Host "built $bundle\AESBuilder.prg (GemX's libaesxcl and libaxcode)"

if ($Src) {     # the sources, to build on GemX with its aesxcl-cc (gemx\build.sh)
    $s = Join-Path $out 'src'
    if (Test-Path $s) { Remove-Item $s -Recurse -Force }
    New-Item -ItemType Directory -Force $s, "$s\sci" | Out-Null
    Copy-Item "$root\src\*.c", "$root\src\*.h", "$root\gemx\build.sh" $s
    Remove-Item "$s\proc_win.c"
    Copy-Item "$hsci\*" "$s\sci"     # (Scintilla's headers; GemX's own are the system's /System/GEM/include)
    Write-Host "sources in $s"
}
