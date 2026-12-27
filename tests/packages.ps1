# The packages' test (tools\make-packages.py first): AESBuilder with its own system's compilers and the web's only, as on a PC with no
# compiler, and other systems' downloaded and installed by it (src\packages.c) from a server on this PC.
#   .\tests\packages.ps1 [-Packages <their folder>] [-Work <a folder, made again>] [-Only <a case's name>] [-All]
#       [-Systems <names>] [-Port <n>]
# -All: every system in the list, a program in each language built for each (some 10 GB on the disk);
# -Systems: only these (several at the same time, each with its own -Work and -Port)
param([string]$Packages = 'D:\claudelocal\dist\packages', [string]$Work = 'D:\claudelocal\gxada\w\pk', [string]$Only = '', [switch]$All,
    [string[]]$Systems = @(), [int]$Port = 8931)
$ErrorActionPreference = 'Continue'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$t = "$Work\t"; $home1 = "$Work\AES Builder"; $Exe = "$home1\AESBuilder.exe"; $failed = 0
if (Test-Path $Work) {
    if (-not (Test-Path "$Work\packages-test.txt")) { throw "$Work is not this test's folder" }
    Remove-Item $Work -Recurse -Force
}
New-Item -ItemType Directory -Force $t, $home1 | Out-Null
Set-Content "$Work\packages-test.txt" 'made by tests\packages.ps1, which removes this folder'
$zip = @(Get-ChildItem "$Packages\AESBuilder-windows-x64-*.zip" | Sort-Object LastWriteTime)[-1].FullName
& "$env:SystemRoot\System32\tar.exe" -xf $zip -C $home1
. "$root\tests\common.ps1"
$py = @(& py -c 'import sys; print(sys.executable)')[0]
$server = Start-Process $py "`"$root\tests\packages-server.py`" `"$Packages`" $Port" -PassThru -WindowStyle Hidden -RedirectStandardOutput "$Work\server.log"
$env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
foreach ($v in 'AESXCL_SDK', 'AESXCL_LLVM', 'GXADA_HOME', 'AESB_TARGETS', 'AESB_LLVMALL') { Remove-Item "Env:$v" -ErrorAction SilentlyContinue }
$env:AESB_SETTINGS = "$Work\AESBUILD.INF"
function Case($name, $script, $expect, $url = "http://127.0.0.1:$Port/", $inject = '', $ms = 110000) {
    if ($Only -and $name -notmatch $Only) { return }
    Invoke-Case $name $script $expect $inject @() $ms @{ AESB_PACKAGES = $url }
}
$langs = [ordered]@{ c = ''; cpp = '|c++'; basic = '|basic'; pascal = '|pascal'; ada = '|ada' }
function Build-All($sys, $which) {              # a new project in each language, built for a system (at the same time)
    $run = @()
    foreach ($l in $which) {
        $env:AESB_SCRIPT = "newproject:$t\$sys-$l|Hello$($langs[$l]);platform:$sys;cmd:Build;waitbuild;quit"
        $run += , @($l, (Start-Process $Exe -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\$sys-$l.out" -RedirectStandardError "$t\$sys-$l.err"))
    }
    Remove-Item Env:AESB_SCRIPT
    foreach ($r in $run) {
        if (-not $r[1].WaitForExit(110000)) { $r[1].Kill() }
        $out = @(Get-Content "$t\$sys-$($r[0]).out")
        if (@($out | Where-Object { $_ -like 'build: ok*' }).Count) { Write-Host "PASS $sys-$($r[0])" }
        else { Write-Host "FAIL $sys-$($r[0])"; $out | Select-Object -Last 6 | ForEach-Object { "   $_" }; $script:failed++ }
    }
}
$all5 = 'c', 'cpp', 'basic', 'pascal', 'ada'; $web4 = 'c', 'cpp', 'basic', 'pascal'
function Test-Licences($sys) {                  # each part of an installed package has its licence's text
    $f = "$home1\licences\$sys\PARTS.txt"; $n = 0; $miss = @()
    if (Test-Path $f) { foreach ($m in [regex]::Matches([IO.File]::ReadAllText($f), '(?m)^    texts:   (.+?)\r?$')) { $n++
        if (-not (Test-Path "$home1\licences\$sys\$($m.Groups[1].Value)\*")) { $miss += $m.Groups[1].Value } } }
    if ($n -and -not $miss.Count) { Write-Host "PASS licences-$sys ($n parts)" } else { Write-Host "FAIL licences-${sys}: $n parts, no text for: $miss"; $script:failed++ }
}
$bad = "http://127.0.0.1:$Port/damaged/"
try {
    if ($Systems.Count) { $All = $true; $Only = 'install-' }
    # AESBuilder's own system and the web: every language, nothing downloaded; nothing else is there
    if (-not $Only -or 'native' -match $Only) {
        Build-All 'windows-x64' $all5
        foreach ($x in $web4) { Build-All 'web' @($x) }                         # (Emscripten: one build at a time)
        foreach ($x in 'windows-x64', 'web', 'python') { Test-Licences $x }
        if ((Test-Path "$home1\targets\.download") -or (Select-String -Path "$Work\server.log" -Pattern '\.zip' -Quiet)) {
            Write-Host 'FAIL native-no-download'; $failed++ } else { Write-Host 'PASS native-no-download' }
    }
    $lin = 'platform: linux-x64, not installed: ' + "$home1\targets\linux-x64\sysroot\usr\include\stdio.h"
    Case 'packages-none' "newproject:$t\none|Hello;platform:linux-x64;cmd:Build;waitbuild;quit" @($lin, 'build: linux-x64 not installed', 'ended')
    # no server; a list for a newer AESBuilder; a damaged package: said, nothing installed
    Case 'packages-noserver' 'packages:list;waitpackages;quit' @('~packages: The list of compilers could not be read: curl: (7)', 'ended') 'http://127.0.0.1:8932/'
    Case 'packages-http' 'packages:list;waitpackages;quit' @('~packages: The list of compilers could not be read: curl: (1)', 'ended') 'http://example.invalid/'
    Case 'packages-newer' 'packages:list;waitpackages;quit' @('packages: The list of compilers could not be read: it needs a newer AESBuilder', 'ended') "http://127.0.0.1:$Port/old/"
    Case 'packages-damaged' 'packages:list;waitpackages;packages:gemx-x64;waitpackages;platform:gemx-x64;quit' @('packages: GemX x64: the download is damaged; nothing was installed', '~platform: gemx-x64, not installed', 'ended') $bad
    # stopped, then gone on with; installed; a program in each language built for it
    Case 'packages-stop' 'packages:list;waitpackages;packages:linux-x64;wait:3000;packages:stop;platform:linux-x64;quit' @('packages: Stopped. What was downloaded is kept.', '~platform: linux-x64, not installed', 'ended') "http://127.0.0.1:$Port/slow/"
    Case 'packages-install' 'packages:list;waitpackages;packages:linux-x64;waitpackages;platform:linux-x64;quit' @('~packages: linux-x64 ', 'packages: 1 system installed.', 'platform: linux-x64', 'ended')
    if (-not $Only -or 'packages-install' -match $Only) {
        if (@(Get-Content "$Work\server.log" | Where-Object { $_ -match '/linux-x64.* bytes=[1-9]\d*- 206' }).Count) { Write-Host 'PASS packages-resume' } else { Write-Host 'FAIL packages-resume'; $failed++ }
        if (@(Get-ChildItem "$home1\targets\.download" -Filter *.zip).Count) { Write-Host 'FAIL packages-clean'; $failed++ } else { Write-Host 'PASS packages-clean' }
        Build-All 'linux-x64' $all5; Test-Licences 'linux-x64'
    }
    # half unpacked (AESBuilder ended meanwhile): not installed, until it is installed again
    Set-Content "$home1\targets\linux-x64.part" ''
    Case 'packages-part' 'platform:linux-x64;quit' @('platform: linux-x64, not installed: the end of its installation', 'ended')
    Remove-Item "$home1\targets\linux-x64.part"
    if ($All) {
        $names = @(Select-String -Path "$Packages\packages.txt" -Pattern '^\[(.+)\]$' | ForEach-Object { $_.Matches[0].Groups[1].Value } |
            Where-Object { $_ -notin 'windows-x64', 'linux-x64', 'llvm-all', 'python' -and (-not $Systems.Count -or $_ -in $Systems) })
        foreach ($n in $names) {
            # (the web is in AESBuilder's zip: taken out, as in an AESBuilder of before that)
            if ($n -eq 'web') { Remove-Item "$home1\targets\web", "$home1\targets\web.pkg", "$home1\python", "$home1\targets\python.pkg" -Recurse -Force }
            Case "install-$n" "packages:list;waitpackages;packages:$n;waitpackages;platform:$n;quit" @('packages: 1 system installed.', "platform: $n", 'ended') -ms 300000
            $l = if ($n -eq 'web') { $web4 } elseif ($n -eq 'tos-m68k') { 'c', 'basic', 'pascal' }
                 elseif ($n -like 'windows-*') { 'c', 'cpp', 'ada' } else { $all5 }
            if ($n -eq 'web') { foreach ($x in $l) { Build-All $n @($x) } }     # (Emscripten: one build at a time)
            else { Build-All $n $l }
            Test-Licences $n
            if ($n -eq 'tos-m68k') {            # (and run: Hatari, EmuTOS and FreeMiNT are the package's)
                New-Item -ItemType Directory -Force "$t\tos-run" | Out-Null; $env:AXL_TOS_VIDEO = 'dummy'
                Set-Content "$t\tos-run\Hello.axproj" "name = Hello`r`noutput = Hello.exe`r`ncflags = -O1 -Wall`r`ngui = 0`r`nfile = main.c`r`n" -NoNewline -Encoding ascii
                Set-Content "$t\tos-run\main.c" "#include <stdio.h>`r`nint main(void) { printf(`"hello from the package\n`"); return 0; }`r`n" -NoNewline -Encoding ascii
                Case 'install-run-tos' "open:$t\tos-run\Hello.axproj;platform:tos-m68k;cmd:RunNoDebug;waitbuild;wait:500;waitrun;quit" @('~build: ok', 'remote: hello from the package', '~run: ended, 0', 'ended')
                Remove-Item Env:AXL_TOS_VIDEO
            }
        }
    }
} finally { Stop-Process -Id $server.Id -Force -ErrorAction SilentlyContinue }
if ($failed) { Write-Host "$failed failed"; exit 1 }
Write-Host 'packages: all passed'
