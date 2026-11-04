function Get-UInt16LE($buf,$off){ [BitConverter]::ToUInt16($buf,$off) }
function Get-UInt32LE($buf,$off){ [BitConverter]::ToUInt32($buf,$off) }
function Get-Int32LE($buf,$off){ [BitConverter]::ToInt32($buf,$off) }

$p = "E:\clientjoymax\Silkroad\sro_client.exe"
$bytes = [System.IO.File]::ReadAllBytes($p)
Write-Output ("size={0}" -f $bytes.Length)
Write-Output ("MZ={0}{1}" -f $bytes[0],$bytes[1])
$e_lfanew = Get-Int32LE $bytes 0x3C
Write-Output ("e_lfanew=0x{0:X8}" -f $e_lfanew)
Write-Output ("sig={0}{1}{2}{3}" -f $bytes[$e_lfanew],$bytes[$e_lfanew+1],$bytes[$e_lfanew+2],$bytes[$e_lfanew+3])
$coff = $e_lfanew + 4
$machine = Get-UInt16LE $bytes $coff
$numSections = Get-UInt16LE $bytes ($coff+2)
$timeDate = Get-UInt32LE $bytes ($coff+8)
$ptrSym = Get-UInt32LE $bytes ($coff+12)
$numSym = Get-UInt32LE $bytes ($coff+16)
$sizeOpt = Get-UInt16LE $bytes ($coff+16)
$chars = Get-UInt16LE $bytes ($coff+18)
Write-Output ("COFF: machine=0x{0:X4} numSections={1} timeDate={2} ptrSym={3} numSym={4} sizeOptHeader={5} chars=0x{6:X4}" -f $machine,$numSections,$timeDate,$ptrSym,$numSym,$sizeOpt,$chars)
$optHeader = $coff + 24
$optMagic = Get-UInt16LE $bytes $optHeader
Write-Output ("optHeader=0x{0:X8} optMagic=0x{1:X4}" -f $optHeader,$optMagic)
$entryPoint = Get-UInt32LE $bytes ($optHeader+16)
$imageBase = Get-UInt32LE $bytes ($optHeader+28)
$numRva = Get-UInt32LE $bytes ($optHeader+92)
Write-Output ("entryPoint=0x{0:X8} imageBase=0x{0:X8} numRva={1}" -f $entryPoint,$numRva)
$secTable = $optHeader + $sizeOptHeader
Write-Output ("sectionTable=0x{0:X8}" -f $secTable)
for($s=0;$s -lt [math]::Min($numSections,6);$s++){
    $soff = $secTable + $s*40
    $name = ([System.Text.Encoding]::ASCII.GetString($bytes,$soff,8))
    $vs = Get-UInt32LE $bytes ($soff+8)
    $va = Get-UInt32LE $bytes ($soff+12)
    $rs = Get-UInt32LE $bytes ($soff+16)
    $rp = Get-UInt32LE $bytes ($soff+20)
    $c = Get-UInt32LE $bytes ($soff+36)
    Write-Output ("SEC[{0}] name='{1}' vs=0x{2:X8} va=0x{3:X8} rs=0x{4:X8} rp=0x{5:X8} chars=0x{6:X8}" -f $s,$name,$vs,$va,$rs,$rp,$c)
}
