# Carefully read the true tail of Media.pk2 to look for a directory/index table
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2 = Join-Path $clientRoot "Media.pk2"
$file = Get-Item $pk2
$size = $file.Length  # long
Write-Output "Media.pk2 size = $size (0x$($size.ToString('X8')))"
$tail = 16384
$start = [math]::Max(0, $size - $tail)
$fs = [System.IO.File]::OpenRead($pk2)
$fs.Position = $start
$buf = New-Object byte[] $tail
$read = $fs.Read($buf, 0, $tail)
$fs.Close()
Write-Output "Read $read bytes starting at 0x$($start.ToString('X8'))"
for ($i = 0; $i -lt $read; $i += 16) {
    $abs = $start + $i
    $hex = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { $_.ToString("X2") }) -join " "
    $asc = ($buf[$i..([math]::Min($i+15,$read-1))] | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { "." } }) -join ""
    Write-Output ("{0:X8}: {1,-48} {2}" -f $abs, $hex, $asc)
}
