# Examine the tail of Media.pk2 for the directory/index table
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2 = Join-Path $clientRoot "Media.pk2"
$size = (Get-Item $pk2).Length
Write-Output "Media.pk2 size = $size"
$fs = [System.IO.File]::OpenRead($pk2)
$tailSize = 4096
$fs.Position = $size - $tailSize
$buf = New-Object byte[] $tailSize
$read = $fs.Read($buf, 0, $tailSize)
$fs.Close()
Write-Output "=== Last $read bytes of Media.pk2 (offset 0x$($size-$tailSize:X8)) ==="
$base = $size - $tailSize
for ($i = 0; $i -lt $read; $i += 16) {
    $hex = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { $_.ToString("X2") }) -join " "
    $asc = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { "." } }) -join ""
    Write-Output ("{0:X8}: {1,-48} {2}" -f ($base+$i), $hex, $asc)
}
