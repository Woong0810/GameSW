param([string]$StateFile = "", [int]$Port = 8790, [string]$Python = "")
$ErrorActionPreference = "Stop"
# No installation, background windows, game launch or build. Ctrl+C stops this foreground server.
if (-not $Python) {
    $bundledPython = Join-Path $env:USERPROFILE ".cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
    if (Test-Path -LiteralPath $bundledPython) { $Python = $bundledPython }
    else { $Python = "python" }
}
$monitorArgs = @((Join-Path $PSScriptRoot "server.py"), "--port", "$Port")
if ($StateFile) { $monitorArgs += @("--state", $StateFile) }
& $Python @monitorArgs
exit $LASTEXITCODE
