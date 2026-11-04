function Detect-FileType {
    param([string]$path)
    try {
        $fs = [System.IO.File]::OpenRead($path)
        $buf = New-Object byte[] 32
        $read = $fs.Read($buf, 0, 32)
        $fs.Close()
        if ($read -lt 4) { return "unknown (tiny file)" }
        $b0 = $buf[0]; $b1 = $buf[1]; $b2 = $buf[2]; $b3 = $buf[3]
        Write-Output ("DEBUG read={0} b0={1:X2} b1={2:X2} b2={3:X2} b3={4:X2}" -f $read,$b0,$b1,$b2,$b3)
        # PK2
        if ($read -ge 20 -and $b0 -eq 0x4A -and $b1 -eq 0x6F -and $b2 -eq 0x79 -and $b3 -eq 0x4D -and
            $buf[4] -eq 0x61 -and $buf[5] -eq 0x78 -and $buf[6] -eq 0x20 -and $buf[7] -eq 0x46 -and
            $buf[8] -eq 0x69 -and $buf[9] -eq 0x6C -and $buf[10] -eq 0x65 -and $buf[11] -eq 0x20 -and
            $buf[12] -eq 0x4D -and $buf[13] -eq 0x61 -and $buf[14] -eq 0x6E -and $buf[15] -eq 0x61 -and
            $buf[16] -eq 0x67 -and $buf[17] -eq 0x65 -and $buf[18] -eq 0x72 -and $buf[19] -eq 0x21) {
            return "PK2 archive (JoyMax)"
        }
        return "fallback: " + ($buf[0..4] | ForEach-Object { $_.ToString("X2") }) -join ""
    }
    catch {
        return "error: $_"
    }
}
Write-Output (Detect-FileType "E:\clientjoymax\Silkroad\Media.pk2")
Write-Output (Detect-FileType "E:\clientjoymax\Silkroad\sro_client.exe")
