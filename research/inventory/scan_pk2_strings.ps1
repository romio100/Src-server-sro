# Scan Media.pk2 for ASCII and UTF-16LE strings that look like file paths/names
$clientRoot = "E:\clientjoymax\Silkroad"
$pk2 = Join-Path $clientRoot "Media.pk2"
$fs = [System.IO.File]::OpenRead($pk2)
$chunk = 32MB
$buf = New-Object byte[] $chunk
$asciiStrings = @{}
$utf16Strings = @{}
$totalRead = 0
while ($true) {
    $read = $fs.Read($buf, 0, $chunk)
    if ($read -eq 0) { break }
    $totalRead += $read
    # ASCII strings (printable, length >= 6), keep runs
    $run = [System.Text.StringBuilder]::new()
    $flushAscii = {
        if ($run.Length -ge 6) {
            $s = $run.ToString()
            if ($s -match '[\./\\]' -or $s -match '\.(bmd|xx|txt|xml|smc|ani|eix|epk|col|npc|mob|skill|item|map|gnd|att|xml|dlg)$') {
                $asciiStrings[$s] = $true
            }
        }
        $run.Clear()
    }
    for ($i = 0; $i -lt $read; $i++) {
        $b = $buf[$i]
        if ($b -ge 32 -and $b -le 126) { $run.Append([char]$b) } else { & $flushAscii }
    }
    & $flushAscii
    # UTF-16LE strings: pairs (char, 0x00)
    $u16 = [System.Text.StringBuilder]::new()
    $flushU16 = {
        if ($u16.Length -ge 4) {
            $s = $u16.ToString()
            if ($s -match '[\./\\]' -or $s -match '\.(bmd|xx|txt|xml|smc|ani|eix|epk|col|npc|mob|skill|item|map|gnd|att|dlg)$') {
                $utf16Strings[$s] = $true
            }
        }
        $u16.Clear()
    }
    for ($i = 0; $i -lt $read - 1; $i += 2) {
        $b0 = $buf[$i]; $b1 = $buf[$i+1]
        if ($b1 -eq 0 -and $b0 -ge 32 -and $b0 -le 126) { $u16.Append([char]$b0) } else { & $flushU16 }
    }
    & $flushU16
    if ($totalRead -ge 200MB) { Write-Output "Stopping early at 200MB scan"; break }
}
$fs.Close()
Write-Output "Scanned $totalRead bytes"
Write-Output "=== ASCII candidate path strings ($( $asciiStrings.Count ) unique) ==="
$asciiStrings.Keys | Select-Object -First 200
Write-Output "=== UTF-16LE candidate path strings ($( $utf16Strings.Count ) unique) ==="
$utf16Strings.Keys | Select-Object -First 200
