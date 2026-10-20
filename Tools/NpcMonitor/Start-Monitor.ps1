param([string]$StateFile = "", [int]$Port = 8790, [string]$Python = "", [switch]$NoBrowser)
$ErrorActionPreference = "Stop"
# Manual fallback only. Game auto-starts its own hidden helper. No game launch/build/installation.
if (-not $Python) {
    $bundledPython = Join-Path $env:USERPROFILE ".cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
    if (Test-Path -LiteralPath $bundledPython) { $Python = $bundledPython }
    else { $Python = "python" }
}
$monitorArgs = @("-X", "utf8", "-u", (Join-Path $PSScriptRoot "server.py"), "--port", "$Port")
$monitorArgs += "--fallback-port"
if (-not $NoBrowser) { $monitorArgs += "--open-browser" }
if ($StateFile) { $monitorArgs += @("--state", $StateFile) }
& $Python @monitorArgs
exit $LASTEXITCODE
