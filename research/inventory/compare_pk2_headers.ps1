# Compare first 64 bytes of each PK2 archive
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2s = @("Media.pk2","Data.pk2","Map.pk2","Music.pk2","Particles.pk2")
foreach ($p in $pk2s) {
    $full = Join-Path $clientRoot $p
    $fs = [System.IO.File]::OpenRead($full)
    $buf = New-Object byte[] 64
    $read = $fs.Read($buf, 0, 64)
    $fs.Close()
    $hex = ($buf[0..($read-1)] | ForEach-Object { $_.ToString("X2") }) -join " "
    Write-Output "=== $p (size=$(Get-Item $full).Length) ==="
    Write-Output ($hex)
    Write-Output ""
}
