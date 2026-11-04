function Get-UInt16LE($buf,$off){ [BitConverter]::ToUInt16($buf,$off) }
function Get-UInt32LE($buf,$off){ [BitConverter]::ToUInt32($buf,$off) }
function Get-Int32LE($buf,$off){ [BitConverter]::ToInt32($buf,$off) }
function RvaToOffset {
    param([byte[]]$bytes,[uint32]$rva,[array]$sections)
    foreach($sec in $sections){
        $vsize = [math]::Max([uint32]$sec.VirtSize, [uint32]$sec.RawSize)
        if($rva -ge $sec.VirtAddr -and $rva -lt ($sec.VirtAddr + $vsize)){
            return [uint32]($sec.RawPtr + ($rva - $sec.VirtAddr))
        }
    }
    return $null
}
function Read-CString {
    param([byte[]]$buf,[int]$off,[int]$maxLen=256)
    $sb=[System.Text.StringBuilder]::new()
    for($i=$off;$i -lt [math]::Min($off+$maxLen,$buf.Length);$i++){
        if($buf[$i]-eq0){ break }
        $sb.Append([char]$buf[$i])
    }
    return $sb.ToString()
}
$p = "E:\clientjoymax\Silkroad\sro_client.exe"
$bytes = [System.IO.File]::ReadAllBytes($p)
$e_lfanew = Get-Int32LE $bytes 0x3C
$coff = $e_lfanew + 4
$numSections = Get-UInt16LE $bytes ($coff+2)
$sizeOpt = Get-UInt16LE $bytes ($coff+16)
$optHeader = $coff + 20
$numRva = Get-UInt32LE $bytes ($optHeader+92)
Write-Output ("numRva={0}" -f $numRva)
for($d=0;$d -lt [math]::Min($numRva,16);$d++){
    $rva = Get-UInt32LE $bytes ($optHeader + 96 + $d*8)
    $sz = Get-UInt32LE $bytes ($optHeader + 96 + $d*8 + 4)
    Write-Output ("DataDir[{0}] RVA=0x{1:X8} Size=0x{2:X8}" -f $d,$rva,$sz)
}
$secTable = $optHeader + $sizeOpt
$sections = @()
for($s=0;$s -lt $numSections;$s++){
    $soff = $secTable + $s*40
    $name = ([System.Text.Encoding]::ASCII.GetString($bytes,$soff,8)).Trim([char]0)
    $vs = Get-UInt32LE $bytes ($soff+8); $va = Get-UInt32LE $bytes ($soff+12)
    $rs = Get-UInt32LE $bytes ($soff+16); $rp = Get-UInt32LE $bytes ($soff+20)
    $sections += [ordered]@{Name=$name;VirtSize=$vs;VirtAddr=$va;RawSize=$rs;RawPtr=$rp}
    Write-Output ("SEC {0}: {1} va=0x{2:X8} rs=0x{3:X8} rp=0x{4:X8}" -f $s,$name,$va,$rs,$rp)
}
$impDirRva = Get-UInt32LE $bytes ($optHeader+100)
Write-Output ("IMPORT DIR RVA=0x{0:X8}" -f $impDirRva)
$iidOff = RvaToOffset $bytes $impDirRva $sections
Write-Output ("IID file offset={0}" -f $iidOff)
if($null -ne $iidOff -and $iidOff -gt 0){
    for($i=0;$i -lt 10;$i++){
        $d = $iidOff + $i*20
        if($d+20 -gt $bytes.Length){ break }
        $origFirst = Get-UInt32LE $bytes ($d+0)
        $nameRva = Get-UInt32LE $bytes ($d+12)
        $firstThunk = Get-UInt32LE $bytes ($d+16)
        $nameOff = RvaToOffset $bytes $nameRva $sections
        $dll = if($null -ne $nameOff){ Read-CString $bytes $nameOff } else { "NULL" }
        Write-Output ("IID[{0}] OrigFirstThunk=0x{1:X8} NameRVA=0x{2:X8} ('{3}') FirstThunk=0x{4:X8}" -f $i,$origFirst,$nameRva,$dll,$firstThunk)
    }
}
