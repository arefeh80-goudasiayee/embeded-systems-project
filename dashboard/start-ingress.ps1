$ErrorActionPreference = 'Stop'
$keyFile = Join-Path $PSScriptRoot '.device-key'
if (-not (Test-Path -LiteralPath $keyFile)) {
    [guid]::NewGuid().ToString('N') | Set-Content -LiteralPath $keyFile -NoNewline
}
$env:VITAL_DEVICE_KEY = (Get-Content -LiteralPath $keyFile -Raw).Trim()
Set-Location -LiteralPath $PSScriptRoot
if (Test-Path '.venv\Scripts\python.exe') {
    & '.venv\Scripts\python.exe' 'ingest_gateway.py'
} else {
    py -3 'ingest_gateway.py'
}
