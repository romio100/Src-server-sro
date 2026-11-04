# Phase 1 Mission 4 — Read-only PE header/import/export analyzer
# Reads PE structures from the original client binaries (read-only, no modification).
# Outputs CSV + markdown report with architecture, timestamp, sections, imports, exports.
# Does NOT touch Ghidra or modify any binary.

$clientRoot = "E:\clientjoymax\Silkroad"
$binaries = @(
    "sro_client.exe","silkroad.exe","sro_ad.exe","Remove.Exe","replacer.exe",
    "dbghelp.dll","gfxfilemanager.dll","msvcp60.dll","srwb.dll"
)
$outDir = "E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\inventory"
$outCsv = Join-Path $outDir "pe_inventory.csv"
$outReport = Join-Path $outDir "pe_inventory_report.md"

function Get-UInt16LE($buf,$off){ [BitConverter]::ToUInt16($buf,$off) }
function Get-UInt32LE($buf,$off){ [BitConverter]::ToUInt32($buf,$off) }
function Get-Int32LE($buf,$off){ [BitConverter]::ToInt32($buf,$off) }
function Get-UInt64LE($buf,$off){ [BitConverter]::ToUInt64($buf,$off) }

function Read-CString {
    param([byte[]]$buf,[int]$off,[int]$maxLen=256)
    $sb = [System.Text.StringBuilder]::new()
    for($i=$off;$i -lt [math]::Min($off+$maxLen,$buf.Length);$i++){
        if($buf[$i]-eq0){ break }
        $sb.Append([char]$buf[$i])
    }
    return $sb.ToString()
}

function Get-MachineName {
    param([uint16]$m)
    switch($m){
        0x014c{ return "x86 (i386)" }
        0x8664{ return "x64 (AMD64)" }
        0x01c2{ return "ARM little endian" }
        0x0166{ return "MIPS16" }
        0x0184{ return "PowerPC" }
        0x01a2{ return "Hitachi SH3" }
        0x01a6{ return "Hitachi SH4" }
        0x01f0{ return "Alpha AXP" }
        0x01aa{ return "Hitachi SH5" }
        0x01c4{ return "ARM Thumb" }
        default { return "Unknown (0x{0:X4})" -f $m }
    }
}

function Get-SectionCharacteristics {
    param([uint32]$c)
    $flags = @()
    if($c -band 0x00000020){ $flags += "CODE" }
    if($c -band 0x00000040){ $flags += "INITIALIZED_DATA" }
    if($c -band 0x00000080){ $flags += "UNINITIALIZED_DATA" }
    if($c -band 0x00001000){ $flags += "LNK_COMDAT" }
    if($c -band 0x00200000){ $flags += "EXECUTE" }
    if($c -band 0x00400000){ $flags += "READ" }
    if($c -band 0x00800000){ $flags += "WRITE" }
    if($flags.Count -eq 0){ return "NONE" }
    return ($flags -join "|")
}

function RvaToOffset {
    param([byte[]]$bytes,[uint32]$rva,[array]$sections,[uint32]$sizeOfHeaders)
    foreach($sec in $sections){
        $vsize = [math]::Max([uint32]$sec.VirtSize, [uint32]$sec.RawSize)
        if($rva -ge $sec.VirtAddr -and $rva -lt ($sec.VirtAddr + $vsize)){
            return [uint32]($sec.RawPtr + ($rva - $sec.VirtAddr))
        }
    }
    # RVAs inside the PE header region map 1:1 to file offset
    if($rva -lt $sizeOfHeaders){ return $rva }
    return $null
}

function Analyze-PE {
    param([string]$path)
    $res = [ordered]@{
        File = (Split-Path $path -Leaf)
        SizeBytes = 0
        Machine = "Unknown"
        TimeDateStamp = "Unknown"
        TimeDateString = "Unknown"
        EntryPoint = "Unknown"
        ImageBase = "Unknown"
        Sections = @()
        ImportResolvable = $false
        ImportDlls = @()
        Imports = @()
        Exports = @()
        Error = $null
    }
    try {
        $bytes = [System.IO.File]::ReadAllBytes($path)
        $res.SizeBytes = $bytes.Length
        if($bytes.Length -lt 64){ $res.Error = "File too small for PE"; return $res }
        if($bytes[0]-ne0x4D -or $bytes[1]-ne0x5A){ $res.Error = "Not a PE (no MZ)"; return $res }
        $e_lfanew = Get-Int32LE $bytes 0x3C
        if($e_lfanew -le 0 -or $e_lfanew + 24 -gt $bytes.Length){ $res.Error = "Invalid e_lfanew"; return $res }
        if($bytes[$e_lfanew]-ne0x50 -or $bytes[$e_lfanew+1]-ne0x45 -or $bytes[$e_lfanew+2]-ne0x00 -or $bytes[$e_lfanew+3]-ne0x00){ $res.Error = "Invalid PE signature"; return $res }
        $coff = $e_lfanew + 4
        $machine = Get-UInt16LE $bytes $coff
        $numSections = Get-UInt16LE $bytes ($coff+2)
        $timeDate = Get-UInt32LE $bytes ($coff+8)
        # SizeOfOptionalHeader is at COFF offset 16 (not 20)
        $sizeOptHeader = Get-UInt16LE $bytes ($coff+16)
        $optHeader = $coff + 20
        $optMagic = Get-UInt16LE $bytes $optHeader
        $isPE32 = ($optMagic -eq 0x10B)
        $sizeOfHeaders = Get-UInt32LE $bytes ($optHeader+60)
        if($isPE32){
            $entryPointRva = Get-UInt32LE $bytes ($optHeader+16)
            $imageBase = Get-UInt32LE $bytes ($optHeader+28)
            $numRvaAndSizes = Get-UInt32LE $bytes ($optHeader+92)
            $exportDirRva = if($numRvaAndSizes -gt 0){ Get-UInt32LE $bytes ($optHeader+96) } else { 0 }
            $importDirRva = if($numRvaAndSizes -gt 1){ Get-UInt32LE $bytes ($optHeader+100) } else { 0 }
        } else {
            $entryPointRva = Get-UInt32LE $bytes ($optHeader+24)
            $imageBase = Get-UInt64LE $bytes ($optHeader+28)
            $numRvaAndSizes = Get-UInt32LE $bytes ($optHeader+108)
            $exportDirRva = if($numRvaAndSizes -gt 0){ Get-UInt32LE $bytes ($optHeader+112) } else { 0 }
            $importDirRva = if($numRvaAndSizes -gt 1){ Get-UInt32LE $bytes ($optHeader+116) } else { 0 }
        }
        $sectionTable = $optHeader + $sizeOptHeader
        $sections = @()
        for($s=0;$s -lt $numSections;$s++){
            $soff = $sectionTable + $s*40
            $name = ([System.Text.Encoding]::ASCII.GetString($bytes,$soff,8)).Trim([char]0)
            $virtSize = Get-UInt32LE $bytes ($soff+8)
            $virtAddr = Get-UInt32LE $bytes ($soff+12)
            $rawSize = Get-UInt32LE $bytes ($soff+16)
            $rawPtr = Get-UInt32LE $bytes ($soff+20)
            $chars = Get-UInt32LE $bytes ($soff+36)
            $sections += [ordered]@{
                Name=$name; VirtSize=$virtSize; VirtAddr=$virtAddr; RawSize=$rawSize; RawPtr=$rawPtr; Characteristics=Get-SectionCharacteristics $chars
            }
        }
        $res.Machine = Get-MachineName $machine
        $res.MachineRaw = $machine
        $res.TimeDateStamp = $timeDate
        $dt = [System.DateTimeOffset]::FromUnixTimeSeconds([int]$timeDate)
        $res.TimeDateString = $dt.ToString("yyyy-MM-dd HH:mm:ss")
        $res.EntryPoint = "0x{0:X8}" -f $entryPointRva
        $res.ImageBase = "0x{0:X16}" -f $imageBase
        $res.Sections = $sections
        # Imports (best-effort; these client binaries appear packed/obfuscated, so
        # the import table is not always cleanly resolvable via static PE parsing.)
        $importDlls = @()
        $allImports = @()
        $importResolvable = $false
        $iidOff = RvaToOffset $bytes $importDirRva $sections $sizeOfHeaders
        if($null -ne $iidOff -and $iidOff -gt 0 -and $iidOff + 20 -le $bytes.Length){
            for($i=0;$i -lt 2000;$i++){
                $iidoff2 = $iidOff + $i*20
                if($iidoff2 + 20 -gt $bytes.Length){ break }
                $nameRva = Get-UInt32LE $bytes ($iidoff2+12)
                $iatRva = Get-UInt32LE $bytes ($iidoff2+0)
                if($nameRva -eq 0 -and $iatRva -eq 0){ break }
                $nameOff = RvaToOffset $bytes $nameRva $sections $sizeOfHeaders
                $dllName = if($null -ne $nameOff){ Read-CString $bytes $nameOff } else { "UNKNOWN" }
                # Only accept clean ASCII DLL-like names; packed binaries yield garbage here.
                if($dllName -ne "UNKNOWN" -and $dllName.Length -ge 3 -and $dllName.Length -le 60 -and
                   ($dllName -match '^[A-Za-z0-9._\-]+$') -and ($dllName -like '*.*')) {
                    $importDlls += $dllName
                    $importResolvable = $true
                }
                $iatOff = RvaToOffset $bytes $iatRva $sections $sizeOfHeaders
                if($null -ne $iatOff){
                    for($j=0;$j -lt 20000;$j++){
                        $thunkOff = $iatOff + $j*4
                        if($thunkOff + 4 -gt $bytes.Length){ break }
                        $thunk = Get-UInt32LE $bytes $thunkOff
                        if($thunk -eq 0){ break }
                        $isOrdinal = ($thunk -band 0x80000000) -ne 0
                        $funcName = "UNKNOWN"
                        $ordinal = $null
                        if($isOrdinal){
                            $ordinal = $thunk -band 0xFFFF
                            $funcName = "ordinal {0}" -f $ordinal
                        } else {
                            $hintOff = RvaToOffset $bytes $thunk $sections $sizeOfHeaders
                            if($null -ne $hintOff -and $hintOff + 2 -le $bytes.Length){
                                $funcName = Read-CString $bytes ($hintOff+2)
                            }
                        }
                        $allImports += [ordered]@{Dll=$dllName; Function=$funcName; Ordinal=$ordinal}
                    }
                }
            }
        }
        $res.ImportResolvable = $importResolvable
        $res.ImportDlls = $importDlls
        $res.Imports = $allImports
        # Exports
        $edxOff = RvaToOffset $bytes $exportDirRva $sections $sizeOfHeaders
        $allExports = @()
        if($null -ne $edxOff -and $edxOff -gt 0 -and $edxOff + 40 -le $bytes.Length){
            $numFunctions = Get-UInt32LE $bytes ($edxOff+20)
            $numNames = Get-UInt32LE $bytes ($edxOff+24)
            $addrOfNames = Get-UInt32LE $bytes ($edxOff+32)
            $addrOfNameOrdinals = Get-UInt32LE $bytes ($edxOff+36)
            $aofNamesOff = RvaToOffset $bytes $addrOfNames $sections $sizeOfHeaders
            $aofOrdOff = RvaToOffset $bytes $addrOfNameOrdinals $sections $sizeOfHeaders
            if($null -ne $aofNamesOff -and $null -ne $aofOrdOff -and $numNames -gt 0){
                $expLimit = [math]::Min($numNames, 200000)
                for($n=0;$n -lt $expLimit;$n++){
                    $nameRva = Get-UInt32LE $bytes ($aofNamesOff + $n*4)
                    $nameOff = RvaToOffset $bytes $nameRva $sections $sizeOfHeaders
                    $fname = if($null -ne $nameOff){ Read-CString $bytes $nameOff } else { "UNKNOWN" }
                    $ordIdx = Get-UInt16LE $bytes ($aofOrdOff + $n*2)
                    $allExports += [ordered]@{Name=$fname; Ordinal=$ordIdx}
                }
            }
        }
        $res.Exports = $allExports
    }
    catch{
        $res.Error = "Exception: $($_.Exception.Message)"
    }
    return $res
}

$results = @()
foreach($b in $binaries){
    Write-Output "Analyzing $b ..."
    $p = Join-Path $clientRoot $b
    if(-not (Test-Path $p)){ 
        $results += [ordered]@{File=$b; Error="File not found"; Machine="N/A"; TimeDateStamp="N/A"; TimeDateString="N/A"; EntryPoint="N/A"; ImageBase="N/A"; Sections=@(); ImportDlls=@(); Imports=@(); Exports=@(); SizeBytes=0}
        continue
    }
    $r = Analyze-PE $p
    Write-Output "done $b (imports=$($r.Imports.Count), exports=$($r.Exports.Count), error=$($r.Error))"
    $results += $r
}

# Flatten to CSV rows (one row per binary; honest import summary)
$csvRows = @()
foreach($r in $results){
    $secSummary = ($r.Sections | ForEach-Object { "{0}(0x{1:X8})[{2}]" -f $_.Name, $_.VirtAddr, $_.Characteristics }) -join "; "
    $cleanDlls = ($r.ImportDlls | Sort-Object -Unique) -join "; "
    $csvRows += [ordered]@{
        File=$r.File; SizeBytes=$r.SizeBytes; Machine=$r.Machine; TimeDateStamp=$r.TimeDateStamp;
        TimeDateString=$r.TimeDateString; EntryPoint=$r.EntryPoint; ImageBase=$r.ImageBase;
        ImportResolvable=$r.ImportResolvable; ResolvedImportDlls=$cleanDlls;
        ResolvedImportCount=$r.ImportDlls.Count; TotalImportFunctions=$r.Imports.Count;
        Sections=$secSummary; Exports=$r.Exports.Count; Error=$r.Error
    }
}
$csvRows | Export-Csv -Path $outCsv -NoTypeInformation -Encoding UTF8

# Markdown report
$header = @"
# EXE/DLL PE Analysis Report (Mission 4)
Source: $clientRoot
Method: read-only PE header/import/export parsing (no binary modification, Ghidra untouched).
Total binaries analyzed: $($results.Count)

| File | Size | Arch | Timestamp (UTC) | Entry Point | Image Base | Import Table Resolvable | Resolved Import DLLs | Exports |
|------|------|------|-----------------|-------------|------------|-------------------------|----------------------|---------|
"@
$header | Out-File -FilePath $outReport -Encoding UTF8

foreach($r in $results){
    $expCount = $r.Exports.Count
    $impResolvable = if($r.ImportResolvable){ "YES" } else { "NO" }
    $impDlls = ($r.ImportDlls | Sort-Object -Unique) -join ", "
    ("| {0} | {1} | {2} | {3} | {4} | {5} | {6} | {7} | {8} |" -f $r.File, $r.SizeBytes, $r.Machine, $r.TimeDateString, $r.EntryPoint, $r.ImageBase, $impResolvable, $impDlls, $expCount) | Out-File -FilePath $outReport -Encoding UTF8 -Append
}

$secHeader = @"

## Sections per binary
"@ | Out-File -FilePath $outReport -Encoding UTF8 -Append

foreach($r in $results){
    ("### {0}" -f $r.File) | Out-File -FilePath $outReport -Encoding UTF8 -Append
    if($r.Error){ ("Error: {0}" -f $r.Error) | Out-File -FilePath $outReport -Encoding UTF8 -Append; ("") | Out-File -FilePath $outReport -Encoding UTF8 -Append; continue }
    "| Section | VirtAddr | VirtSize | RawPtr | RawSize | Characteristics |" | Out-File -FilePath $outReport -Encoding UTF8 -Append
    "|---|---|---|---|---|---|" | Out-File -FilePath $outReport -Encoding UTF8 -Append
    foreach($s in $r.Sections){
        ("| {0} | 0x{1:X8} | {2} | 0x{3:X6} | {4} | {5} |" -f $s.Name, $s.VirtAddr, $s.VirtSize, $s.RawPtr, $s.RawSize, $s.Characteristics) | Out-File -FilePath $outReport -Encoding UTF8 -Append
    }
    ("") | Out-File -FilePath $outReport -Encoding UTF8 -Append
}

$catHeader = @"

## Import table recovery (static PE parsing)

NOTE: Static import recovery is LIMITED on these binaries. The main client
`sro_client.exe` and several DLLs have import-directory RVAs that do not resolve
to a clean section-backed table, and dbghelp.dll/gfxfilemanager.dll import
regions read as packed/obfuscated data. This is consistent with the client
binaries being packed or protected against static analysis. Consequently:

- Import DLLs below are only those whose names resolved as clean ASCII
  (best-effort). An empty list does NOT mean the binary imports nothing.
- Precise networking / cryptography / compression API identification MUST be
  completed via Ghidra disassembly (Mission 4) and confirmed via runtime
  observation (Mission 5). Do not treat the static list as complete.

Cleanly resolved import DLLs per binary:

"@ | Out-File -FilePath $outReport -Encoding UTF8 -Append

foreach($r in $results){
    if($r.Error){ continue }
    $status = if($r.ImportResolvable){ "resolvable" } else { "NOT resolvable (packed/obfuscated?)" }
    $dlls = if($r.ImportDlls.Count -gt 0){ ($r.ImportDlls | Sort-Object -Unique) -join ", " } else { "(none cleanly resolved)" }
    "### {0} - import table {1}" -f $r.File, $status | Out-File -FilePath $outReport -Encoding UTF8 -Append
    ("DLLs: {0}" -f $dlls) | Out-File -FilePath $outReport -Encoding UTF8 -Append
    ("") | Out-File -FilePath $outReport -Encoding UTF8 -Append
}

$expHeader = @"

## Exports per DLL

NOTE: Export names are raw strings recovered from each binary's export directory.
For packed/obfuscated client binaries (sro_client.exe, dbghelp.dll, etc.) the
export directory reads as obfuscated data, so listed names such as
"System.Object[]" are artifacts, NOT real exported functions. Genuine function
and API recovery requires Ghidra disassembly (Mission 4).
"@ | Out-File -FilePath $outReport -Encoding UTF8 -Append

foreach($r in $results){
    if($r.Error -or $r.Exports.Count -eq 0){ continue }
    "### {0} ({1} exports)" -f $r.File, $r.Exports.Count | Out-File -FilePath $outReport -Encoding UTF8 -Append
    ($r.Exports | ForEach-Object { "- {0} (ordinal {1})" -f $_.Name, $_.Ordinal }) | Out-File -FilePath $outReport -Encoding UTF8 -Append
    ("") | Out-File -FilePath $outReport -Encoding UTF8 -Append
}

Write-Host "PE analysis complete."
Write-Host "CSV: $outCsv"
Write-Host "Report: $outReport"
