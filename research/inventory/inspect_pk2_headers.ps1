# Inspect first 32 bytes of each PK2 to determine the real magic signature
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2s = @("Media.pk2","Data.pk2","Map.pk2","Music.pk2","Particles.pk2")
foreach ($p in $pk2s) {
    $full = Join-Path $clientRoot $p
    $fs = [System.IO.File]::OpenRead($full)
    $buf = New-Object byte[] 32
    $read = $fs.Read($buf, 0, 32)
    $fs.Close()
    $hex = ($buf[0..($read-1)] | ForEach-Object { $_.ToString("X2") }) -join " "
    $asc = ($buf[0..($read-1)] | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { "." } }) -join ""
    Write-Output ("{0,-14} size={1}  read={2}  hex={3}  asc={4}" -f $p, (Get-Item $full).Length, $read, $hex, $asc)
}
