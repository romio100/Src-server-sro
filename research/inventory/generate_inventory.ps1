# Phase 1 Mission 2 — Client file inventory generator
# Reproducible: enumerates E:\clientjoymax\Silkroad recursively, records
# relative path, size, SHA256, detected file type, archive flag, hypothesized role.
# Read-only: never modifies original client files.

$clientRoot = "E:\clientjoymax\Silkroad"
$outDir     = "E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\inventory"
$outCsv     = Join-Path $outDir "client_file_inventory.csv"
$outJson    = Join-Path $outDir "client_file_inventory.json"
$outReport  = Join-Path $outDir "client_file_inventory_report.md"

function Detect-FileType {
    param([string]$path)
    try {
        $fs = [System.IO.File]::OpenRead($path)
        $buf = New-Object byte[] 32
        $read = $fs.Read($buf, 0, 32)
        $fs.Close()
        if ($read -lt 4) { return "unknown (tiny file)" }
        $b0 = $buf[0]; $b1 = $buf[1]; $b2 = $buf[2]; $b3 = $buf[3]

        if ($b0 -eq 0x4D -and $b1 -eq 0x5A) { return "PE executable (MZ)" }
        # JoyMax PK2 signature: "JoyMax File Manager!\n" (0x4A 6F 79 4D ... 72 21 0A)
        if ($read -ge 20 -and $b0 -eq 0x4A -and $b1 -eq 0x6F -and $b2 -eq 0x79 -and $b3 -eq 0x4D -and
            $buf[4] -eq 0x61 -and $buf[5] -eq 0x78 -and $buf[6] -eq 0x20 -and $buf[7] -eq 0x46 -and
            $buf[8] -eq 0x69 -and $buf[9] -eq 0x6C -and $buf[10] -eq 0x65 -and $buf[11] -eq 0x20 -and
            $buf[12] -eq 0x4D -and $buf[13] -eq 0x61 -and $buf[14] -eq 0x6E -and $buf[15] -eq 0x61 -and
            $buf[16] -eq 0x67 -and $buf[17] -eq 0x65 -and $buf[18] -eq 0x72 -and $buf[19] -eq 0x21) { return "PK2 archive (JoyMax)" }
        if ($b0 -eq 0x50 -and $b1 -eq 0x4B -and $b2 -eq 0x03 -and $b3 -eq 0x04) { return "ZIP archive" }
        if ($b0 -eq 0x89 -and $b1 -eq 0x50 -and $b2 -eq 0x4E -and $b3 -eq 0x47) { return "PNG image" }
        if ($b0 -eq 0xFF -and $b1 -eq 0xD8 -and $b2 -eq 0xFF) { return "JPEG image" }
        if ($b0 -eq 0x47 -and $b1 -eq 0x49 -and $b2 -eq 0x46) { return "GIF image" }
        if ($b0 -eq 0x42 -and $b1 -eq 0x4D) { return "BMP image" }
        if ($b0 -eq 0x4F -and $b1 -eq 0x67 -and $b2 -eq 0x47 -and $b3 -eq 0x53) { return "OGG media" }
        if ($b0 -eq 0x49 -and $b1 -eq 0x44 -and $b2 -eq 0x33) { return "MP3 audio (ID3)" }
        if ($b0 -eq 0x52 -and $b1 -eq 0x49 -and $b2 -eq 0x46 -and $b3 -eq 0x46) { return "RIFF/WAV audio" }
        if ($b0 -eq 0xEF -and $b1 -eq 0xBB -and $b2 -eq 0xBF) { return "text (UTF-8 BOM)" }
        return "binary (unidentified)"
    }
    catch {
        return "error reading file"
    }
}

function Guess-Role {
    param([string]$relPath, [string]$fileType, [bool]$isArchive)
    $lower = $relPath.ToLowerInvariant()

    if ($isArchive) { return "PK2 archive (resource bundle - HYPOTHESIS: client data, not necessarily server-required)" }

    if ($lower -eq "sro_client.exe") { return "Main client executable - HYPOTHESIS: networking, rendering, input, PK2 loading" }
    if ($lower -eq "silkroad.exe") { return "Launcher executable - HYPOTHESIS: patch/download, auth, client spawn" }
    if ($lower -eq "sro_ad.exe") { return "Ad/helper executable - HYPOTHESIS: auxiliary" }
    if ($lower -eq "remove.exe") { return "Uninstaller - HYPOTHESIS" }
    if ($lower -eq "replacer.exe") { return "File replacer tool - HYPOTHESIS: patch utility" }
    if ($lower -like "*.dll") {
        switch ($lower) {
            "gfxfilemanager.dll" { return "Graphics/file manager DLL - HYPOTHESIS: PK2 archive loading and file access" }
            "dbghelp.dll" { return "Debug help DLL - HYPOTHESIS: crash reporting / symbol resolution" }
            "msvcp60.dll" { return "MSVC++ runtime DLL - HYPOTHESIS: standard library" }
            "srwb.dll" { return "srwb DLL - HYPOTHESIS: unknown, inspect imports/exports" }
            default { return "Dynamic library - HYPOTHESIS: shared runtime component" }
        }
    }
    if ($lower -eq "silkcfg.dat") { return "Client config - HYPOTHESIS: connection/graphics settings" }
    if ($lower -eq "dirlist.txt") { return "Directory list - HYPOTHESIS: file manifest for patching" }
    if ($lower -eq "remove.dat") { return "Removal list - HYPOTHESIS: uninstall file list" }
    if ($lower -eq "media.pk2") { return "Media archive - HYPOTHESIS: textures, models, sounds" }
    if ($lower -eq "data.pk2") { return "Data archive - HYPOTHESIS: game data tables" }
    if ($lower -eq "map.pk2") { return "Map archive - HYPOTHESIS: terrain/navigation/collision" }
    if ($lower -eq "music.pk2") { return "Music archive - HYPOTHESIS: BGM" }
    if ($lower -eq "particles.pk2") { return "Particles archive - HYPOTHESIS: VFX" }
    if ($lower -like "*.ico") { return "Icon resource" }
    if ($lower -like "*.txt") { return "Text file - HYPOTHESIS: data or log" }
    if ($lower -like "*.dat") { return "Data file - HYPOTHESIS: proprietary format" }
    if ($lower -like "setting\*") { return "Client settings file - HYPOTHESIS: local configuration" }
    return "Unclassified - HYPOTHESIS"
}

$files = Get-ChildItem -Path $clientRoot -Recurse -File | Where-Object {
    $rel = $_.FullName.Substring($clientRoot.Length).TrimStart("\")
    # Exclude legacy and new reconstruction directories (not part of original client)
    ($rel -notlike "_server_reconstruction*")
} | Sort-Object FullName

$results = foreach ($f in $files) {
    $relPath = $f.FullName.Substring($clientRoot.Length).TrimStart("\")
    $sha = (Get-FileHash -Path $f.FullName -Algorithm SHA256).Hash
    $ft  = Detect-FileType $f.FullName
    $isArchive = ($ft -like "PK2 archive*")
    $role = Guess-Role $relPath $ft $isArchive

    [PSCustomObject]@{
        RelativePath     = $relPath
        SizeBytes        = $f.Length
        SHA256           = $sha
        FileType         = $ft
        IsArchive        = $isArchive
        RoleHypothesis   = $role
    }
}

$results | Export-Csv -Path $outCsv -NoTypeInformation -Encoding UTF8
$results | ConvertTo-Json -Depth 3 | Out-File -FilePath $outJson -Encoding UTF8

$totalFiles = $results.Count
$totalSize  = ($results | Measure-Object -Property SizeBytes -Sum).Sum
$exes   = ($results | Where-Object { $_.FileType -eq "PE executable (MZ)" }).Count
$dlls   = ($results | Where-Object { $_.RelativePath -like "*.dll" }).Count
$pk2s   = ($results | Where-Object { $_.IsArchive -eq $true }).Count

$header = @"
# Client File Inventory Report
Generated by: research/inventory/generate_inventory.ps1
Source root: $clientRoot
Total files: $totalFiles
Total size: $totalSize bytes ($([math]::Round($totalSize/1MB,2)) MB)
EXEs: $exes | DLLs: $dlls | PK2 archives: $pk2s

| Relative path | Size (bytes) | SHA256 | File type | Archive | Role (hypothesis) |
|---------------|--------------|--------|-----------|---------|-------------------|
"@

$header | Out-File -FilePath $outReport -Encoding UTF8

foreach ($r in $results) {
    ("| {0} | {1} | {2} | {3} | {4} | {5} |" -f $r.RelativePath, $r.SizeBytes, $r.SHA256, $r.FileType, $r.IsArchive, $r.RoleHypothesis) | Out-File -FilePath $outReport -Encoding UTF8 -Append
}

Write-Host "Inventory complete: $totalFiles files, $pk2s PK2 archives."
Write-Host "CSV: $outCsv"
Write-Host "JSON: $outJson"
Write-Host "Report: $outReport"
