# The bundle's test (tools\make-dist.ps1 first): as on a PC with no compiler -- PATH only Windows's own folders, no
# AESXCL_SDK or AESXCL_LLVM -- the bundle's AESBuilder.exe uses the SDK and llvm-mingw beside it (its first trace line
# says which), nothing in it names the machine it was made on, AESBuilder on the Atari builds there (B13e), and the
# whole of test.ps1 passes with it.
#   .\tests\dist.ps1 [-Dest <the bundle>]
param([string]$Dest = 'D:\claudelocal\dist\AESBuilder')
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$t = Join-Path $root 'out\t'
$failed = 0
if (-not (Test-Path "$Dest\AESBuilder.exe")) { Write-Host "no $Dest\AESBuilder.exe (tools\make-dist.ps1)" -ForegroundColor Red; exit 1 }
New-Item -ItemType Directory -Force $t | Out-Null

$keep = @{ PATH = $env:PATH; AESXCL_SDK = $env:AESXCL_SDK; AESXCL_LLVM = $env:AESXCL_LLVM }
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot;$env:SystemRoot\System32\WindowsPowerShell\v1.0"
Remove-Item Env:AESXCL_SDK, Env:AESXCL_LLVM -ErrorAction SilentlyContinue
try {
    # its text files name no folder of the machine it was made on
    $where = @(Get-ChildItem $Dest -Recurse -File -Include *.cmd, *.cfg, *.txt, *.ps1 |
        Select-String -SimpleMatch -Pattern 'claudelocal', 'ClaudeSpace' | ForEach-Object { "$($_.Path):$($_.LineNumber)" })
    if ($where.Count -eq 0) { Write-Host 'PASS dist-paths' } else { Write-Host 'FAIL dist-paths'; $where | Select-Object -First 10 | ForEach-Object { "   $_" }; $failed++ }

    # AESBuilder takes the SDK and llvm-mingw beside it
    $env:AESB_SCRIPT = 'quit'
    $p = Start-Process "$Dest\AESBuilder.exe" -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\dist-ready.out" -RedirectStandardError "$t\dist-ready.err"
    if (-not $p.WaitForExit(30000)) { $p.Kill() }
    Remove-Item Env:AESB_SCRIPT
    $ready = @(Get-Content "$t\dist-ready.out" | Where-Object { $_ -like 'ready:*' }) -join ''
    if ($ready -eq "ready: build SDK $Dest\sdk, llvm $Dest\llvm") { Write-Host 'PASS dist-ready' } else { Write-Host "FAIL dist-ready: [$ready]"; $failed++ }

    # B13e: AESBuilder on the Atari -- the TT's disk made from the bundle (in out\t\atari) and booted without a window:
    # XaAES starts AESBuilder, which builds the example HELLO with the Atari's own GCC (tos-atari.py --check)
    if (Test-Path "$Dest\AESBuilder on the Atari.cmd") {
        & "$env:SystemRoot\System32\cmd.exe" /c "`"$Dest\AESBuilder on the Atari.cmd`" --check --dir `"$t\atari`""
        if ($LASTEXITCODE -eq 0) { Write-Host 'PASS dist-atari' } else { Write-Host 'FAIL dist-atari'; $failed++ }
    }
    # the Atari zip (tos\native.py zip): AESBUILD\ with AESBuilder, its README and its own usr (tos\test.py --zip runs it)
    if (Test-Path "$Dest\AESBuilder on the Atari.cmd") {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $z = [System.IO.Compression.ZipFile]::OpenRead("$Dest\Atari\AESBuilder-Atari.zip")
        $names = @($z.Entries | ForEach-Object { $_.FullName }); $z.Dispose()
        $want = 'AESBUILD/AESBUILD.PRG', 'AESBUILD/README.TXT', 'AESBUILD/usr/bin/aesxcl-cc', 'AESBUILD/usr/bin/gxpascal', 'AESBUILD/examples/HELLO/main.c'
        $lack = @($want | Where-Object { $names -notcontains $_ })
        if (-not $lack.Count) { Write-Host 'PASS dist-atari-zip' } else { Write-Host "FAIL dist-atari-zip: no $($lack -join ', ')"; $failed++ }
    }

    # everything test.ps1 checks, with the bundle's AESBuilder (a PowerShell of its own: its exit code is its result)
    & "$env:SystemRoot\System32\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy Bypass -File "$root\tests\test.ps1" -Exe "$Dest\AESBuilder.exe"
    if ($LASTEXITCODE -ne 0) { $failed++ }
} finally {
    $env:PATH = $keep.PATH
    if ($keep.AESXCL_SDK) { $env:AESXCL_SDK = $keep.AESXCL_SDK }
    if ($keep.AESXCL_LLVM) { $env:AESXCL_LLVM = $keep.AESXCL_LLVM }
}
if ($failed) { Write-Host "dist: $failed failed"; exit 1 }
Write-Host 'dist: all passed'
