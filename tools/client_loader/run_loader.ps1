$base = Split-Path -Parent $MyInvocation.MyCommand.Path
$serverRoot = Resolve-Path (Join-Path $base "..\..")
$loader = Join-Path $serverRoot "build\Release\isro_client_loader.exe"
if (-not (Test-Path $loader)) {
    Write-Host "Loader not built: $loader"
    exit 1
}
& $loader @args