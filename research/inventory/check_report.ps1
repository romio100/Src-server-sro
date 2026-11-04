$p = "E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\inventory\pe_inventory_report.md"
$b = [System.IO.File]::ReadAllBytes($p)
Write-Output ("len={0}" -f $b.Length)
Write-Output ("BOM={0}{1}{2}" -f $b[0].ToString("X2"), $b[1].ToString("X2"), $b[2].ToString("X2"))
$nullPos = [Array]::IndexOf($b, 0)
Write-Output ("first null byte at index {0}" -f $nullPos)
Write-Output "=== first 120 bytes as text ==="
$text = [System.Text.Encoding]::UTF8.GetString($b, 0, [math]::Min(120, $b.Length))
Write-Output $text
