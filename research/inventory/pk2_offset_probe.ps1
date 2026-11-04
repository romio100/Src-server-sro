# Probe offset 0x30DAD8 (from header field) in Media.pk2 and check for structure
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2 = Join-Path $clientRoot "Media.pk2"
$fs = [System.IO.File]::OpenRead($pk2)
# read at offset 0x30DAD8
$off = 0x30DAD8
$fs.Position = $off
$buf = New-Object byte[] 256
$read = $fs.Read($buf, 0, 256)
$fs.Close()
Write-Output "=== Media.pk2 at offset 0x{0:X8} ({0}) ===" -f $off
for ($i = 0; $i -lt $read; $i += 16) {
    $hex = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { $_.ToString("X2") }) -join " "
    $asc = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { "." } }) -join ""
    Write-Output ("{0:X8}: {1,-48} {2}" -f ($off+$i), $hex, $asc)
}
