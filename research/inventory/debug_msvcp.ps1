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
$p = "E:\clientjoymax\Silkroad\msvcp60.dll"
$bytes = [System.IO.File]::ReadAllBytes($p)
Write-Output ("size={0}" -f $bytes.Length)
$e_lfanew = Get-Int32LE $bytes 0x3C
$coff = $e_lfanew + 4
$numSections = Get-UInt16LE $bytes ($coff+2)
$sizeOpt = Get-UInt16LE $bytes ($coff+16)
$optHeader = $coff + 20
$optMagic = Get-UInt16LE $bytes $optHeader
$isPE32 = ($optMagic -eq 0x10B)
Write-Output ("machine=0x{0:X4} numSections={1} optMagic=0x{2:X4} isPE32={3}" -f (Get-UInt16LE $bytes $coff),$numSections,$optMagic,$isPE32)
if($isPE32){
    $numRva = Get-UInt32LE $bytes ($optHeader+92)
    $expDirRva = Get-UInt32LE $bytes ($optHeader+96)
    $impDirRva = Get-UInt32LE $bytes ($optHeader+100)
    Write-Output ("numRva={0} expDirRva=0x{1:X8} impDirRva=0x{2:X8}" -f $numRva,$expDirRva,$impDirRva)
}
$secTable = $optHeader + $sizeOpt
$sections = @()
for($s=0;$s -lt $numSections;$s++){
    $soff = $secTable + $s*40
    $name = ([System.Text.Encoding]::ASCII.GetString($bytes,$soff,8)).Trim([char]0)
    $vs = Get-UInt32LE $bytes ($soff+8); $va = Get-UInt32LE $bytes ($soff+12)
    $rs = Get-UInt32LE $bytes ($soff+16); $rp = Get-UInt32LE $bytes ($soff+20)
    $c = Get-UInt32LE $bytes ($soff+36)
    $sections += [ordered]@{Name=$name;VirtSize=$vs;VirtAddr=$va;RawSize=$rs;RawPtr=$rp;Chars=$c}
    Write-Output ("SEC {0}: {1} va=0x{2:X8} rs=0x{3:X8} rp=0x{4:X8}" -f $s,$name,$va,$rs,$rp)
}
$edxOff = RvaToOffset $bytes $expDirRva $sections
Write-Output ("edxOff={0}" -f $edxOff)
if($null -ne $edxOff -and $edxOff -gt 0){
    $numFunctions = Get-UInt32LE $bytes ($edxOff+20)
    $numNames = Get-UInt32LE $bytes ($edxOff+24)
    $addrOfNames = Get-UInt32LE $bytes ($edxOff+32)
    $addrOfNameOrdinals = Get-UInt32LE $bytes ($edxOff+36)
    Write-Output ("numFunctions={0} numNames={1} addrOfNames=0x{2:X8} addrOfNameOrdinals=0x{3:X8}" -f $numFunctions,$numNames,$addrOfNames,$addrOfNameOrdinals)
    $aofNamesOff = RvaToOffset $bytes $addrOfNames $sections
    $aofOrdOff = RvaToOffset $bytes $addrOfNameOrdinals $sections
    Write-Output ("aofNamesOff={0} aofOrdOff={1}" -f $aofNamesOff,$aofOrdOff)
    $limit = [math]::Min($numNames, 20)
    for($n=0;$n -lt $limit;$n++){
        $nameRva = Get-UInt32LE $bytes ($aofNamesOff + $n*4)
        $nameOff = RvaToOffset $bytes $nameRva $sections
        $fname = if($null -ne $nameOff){ [System.Text.Encoding]::ASCII.GetString($bytes,$nameOff,64).Split([char]0)[0] } else { "NULL" }
        Write-Output ("  exp[{0}] nameRva=0x{1:X8} name='{2}'" -f $n,$nameRva,$fname)
    }
}
