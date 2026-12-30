# What AESBuilder's tests share (dot-sourced): a run of it by its script, its trace checked line by line.  Uses the
# caller's $Exe, $t (the folder of the tests' projects) and $failed.
function Invoke-Case($name, $script, [string[]]$expect, [string]$inject = '', [string[]]$argv = @(), [int]$timeout = 60000, [hashtable]$env = @{})
{
    if (-not $env:AESB_SETTINGS) { $env:AESB_SETTINGS = "$t\AESBUILD.INF" }     # (never the person's own settings)
    $env:AESB_SCRIPT = $script
    foreach ($k in $env.Keys) { Set-Item "Env:$k" $env[$k] }
    if ($inject) { $env:AESW_INJECT = $inject }
    $more = @{}; if ($argv.Count) { $more.ArgumentList = $argv }
    $p = Start-Process $Exe @more -PassThru -WorkingDirectory $t -RedirectStandardOutput "$t\$name.out" -RedirectStandardError "$t\$name.err"
    $done = $p.WaitForExit($timeout)
    if (-not $done) { $p.Kill() }
    Remove-Item Env:AESB_SCRIPT, Env:AESW_INJECT -ErrorAction SilentlyContinue
    foreach ($k in $env.Keys) { Remove-Item "Env:$k" }
    # (this run's own programs only: others on this PC may have the name too)
    $own = [IO.Path]::GetFullPath("$t\")
    Get-Process Hello -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($own, 'OrdinalIgnoreCase') } | Stop-Process -Force
    $got = @(Get-Content "$t\$name.out")
    $missing = @($expect | Where-Object { $e = $_; -not ($got | Where-Object { $_ -eq $e -or ($e.StartsWith('~') -and $_.Contains($e.Substring(1))) }) })
    if ($done -and $missing.Count -eq 0) {
        Write-Host "PASS $name"
    } else {
        Write-Host "FAIL $name (ended: $done)"
        $missing | ForEach-Object { Write-Host "   missing: $_" }
        $script:failed++
    }
}
