function Get-UInt32LE($buf,$off){ [BitConverter]::ToUInt32($buf,$off) }
function Get-Int32LE($buf,$off){ [BitConverter]::ToInt32($buf,$off) }
$p = "E:\clientjoymax\Silkroad\msvcp60.dll"
$bytes = [System.IO.File]::ReadAllBytes($p)
$e_lfanew = Get-Int32LE $bytes 0x3C
$coff = $e_lfanew + 4
$optHeader = $coff + 20
$numRva = Get-UInt32LE $bytes ($optHeader+92)
$impDirRva = if($numRva -gt 1){ Get-UInt32LE $bytes ($optHeader+100) } else { 0 }
$sizeOfHeaders = Get-UInt32LE $bytes ($optHeader+60)
Write-Output ("msvcp60: numRva={0} sizeOfHeaders=0x{1:X8} importDirRVA=0x{2:X8}" -f $numRva,$sizeOfHeaders,$impDirRva)
# Also check kernel32 import presence by scanning import dir if resolvable
if($impDirRva -ne 0 -and $impDirRva -lt $sizeOfHeaders){
    Write-Output "Import dir is in header region at file offset 0x{0:X8}" -f $impDirRva
    $iidOff=$impDirRva
    for($i=0;$i -lt 5;$i++){
        $d=$iidOff+$i*20
        $nm=Get-UInt32LE $bytes ($d+12)
        Write-Output ("  IID[{0}] NameRVA=0x{1:X8}" -f $i,$nm)
    }
} else {
    Write-Output "Import dir RVA not resolvable (0 or outside headers/sections)."
}
