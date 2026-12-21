# Game Bridge watcher: starts and stops HellForge sessions when asked through a file.
# Asked in request.txt beside this script, one line "<number> <play|stop|stop-now|status>"; answered in reply.txt.
# It runs HellForge's own command line and nothing else: any other word is refused.
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$cli = Join-Path (Split-Path -Parent $here) 'HellForge\app\cli\HellForge.Cli.exe'
$request = Join-Path $here 'request.txt'
$reply = Join-Path $here 'reply.txt'
$alive = Join-Path $here 'watcher-alive.txt'
$allowed = @{ 'play' = @('play'); 'stop' = @('stop'); 'stop-now' = @('stop', '--now', 'yes'); 'status' = @('status') }
if (-not (Test-Path $cli)) { Write-Host "HellForge's command line was not found: $cli"; Read-Host 'Enter closes this'; exit 1 }
$done = [uint64]0
if (Test-Path $reply) { foreach ($l in Get-Content $reply) { $n = [uint64]0; if ([uint64]::TryParse(($l -split "`t")[0], [ref]$n) -and $n -gt $done) { $done = $n } } }
Write-Host "Game Bridge watcher: waiting for requests in $request (last one done: $done). Close this window to stop it."
while ($true) {
    Set-Content -Path $alive -Value (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') -Encoding ASCII
    $lines = @()
    try { if (Test-Path $request) { $lines = @(Get-Content $request) } } catch { $lines = @() }
    foreach ($l in $lines) {
        $parts = $l.Trim() -split '\s+'
        $n = [uint64]0
        if ($parts.Count -lt 2 -or -not [uint64]::TryParse($parts[0], [ref]$n) -or $n -le $done) { continue }
        $done = $n
        $word = $parts[1]
        if (-not $allowed.ContainsKey($word)) { $code = -1; $text = "refused: $word is not play, stop, stop-now or status" }
        else {
            Write-Host "$(Get-Date -Format 'HH:mm:ss') request $n`: $word"
            $out = Join-Path $here 'last-output.txt'
            $p = Start-Process -FilePath $cli -ArgumentList $allowed[$word] -NoNewWindow -PassThru -RedirectStandardOutput $out -RedirectStandardError "$out.err"
            $null = $p.Handle   # without it, ExitCode reads empty once the process has ended
            if ($p.WaitForExit(180000)) { $code = $p.ExitCode } else { $code = -2 }
            $text = ((Get-Content $out, "$out.err" -ErrorAction SilentlyContinue) -join ' | ')
            if ($text.Length -gt 1500) { $text = $text.Substring(0, 1500) }
            if ($code -eq -2) { $text = "still running after 3 minutes (left running) | $text" }
        }
        Add-Content -Path $reply -Value "$n`t$code`t$($text -replace "[`t`r`n]", ' ')" -Encoding UTF8
    }
    Start-Sleep -Milliseconds 1000
}
