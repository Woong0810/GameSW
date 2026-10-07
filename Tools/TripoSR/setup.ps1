param([Parameter(Mandatory=$true)][string]$Python)
$ErrorActionPreference = 'Stop'
$runtimePath = Join-Path $PSScriptRoot '.runtime'
$venvPython = Join-Path $runtimePath 'venv/Scripts/python.exe'
if (!(Test-Path $venvPython)) {
    & $Python -m venv (Join-Path $runtimePath 'venv')
    if ($LASTEXITCODE) { throw 'venv creation failed' }
}
if (!(Test-Path (Join-Path $runtimePath 'source/tsr'))) {
    git clone --depth 1 https://github.com/VAST-AI-Research/TripoSR.git (Join-Path $runtimePath 'source')
    if ($LASTEXITCODE) { throw 'clone failed' }
}
& $venvPython -m pip install --no-cache-dir torch==2.7.1 torchvision==0.22.1 --index-url https://download.pytorch.org/whl/cu128
if ($LASTEXITCODE) { throw 'PyTorch install failed' }
& $venvPython -m pip install --no-cache-dir -r (Join-Path $PSScriptRoot 'requirements.txt')
if ($LASTEXITCODE) { throw 'dependency install failed' }
& $venvPython -c "import torch; print(torch.__version__, torch.cuda.is_available()); x=torch.ones(16,device='cuda'); print(x.sum().item(),torch.cuda.get_device_name())"
if ($LASTEXITCODE) { throw 'GPU test failed' }
