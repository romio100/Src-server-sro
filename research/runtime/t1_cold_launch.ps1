# Mission 5 T1 - Cold launch observation of sro_client.exe (time-bounded, read-only)
# Baseline -> launch -> observe 12s -> terminate -> record. Nothing modified.

$clientRoot = "E:\clientjoymax\Silkroad"
$clientExe = Join-Path $clientRoot "sro_client.exe"
$outDir = "E:\clientjoymax\Silkroad\_server_reconstruction_v2\research\runtime"
$obs = Join-Path $outDir "t1_cold_launch_observation.md"

function a($s){ Add-Content -Path $obs -Value $s -Encoding UTF8 }

try {
    # Initialize output file
    if(Test-Path $obs){ Remove-Item $obs -Force }
    $start = Get-Date
    a("# Mission 5 T1 - Actual observation: sro_client.exe cold launch")
    a("Executed: $($start.ToString('yyyy-MM-dd HH:mm:ss'))")
    a("Client: $clientExe")
    a("")

    a("## Baseline (before launch)")
    $procBefore = Get-Process -Name "sro_client" -ErrorAction SilentlyContinue
    a(("sro_client.exe running before launch: {0}" -f ($null -ne $procBefore)))
    $netBefore = netstat -ano 2>$null
    a(("TCP listening/established lines before launch: {0}" -f (($netBefore | Where-Object { $_ -match "TCP" }).Count)))

    a("")
    a("## Launch")
    $proc = Start-Process -FilePath $clientExe -PassThru -ErrorAction Stop
    a(("Launched sro_client.exe PID={0} at {1}" -f $proc.Id, (Get-Date).ToString("HH:mm:ss")))
    Start-Sleep -Seconds 12

    a("")
    a("## Observation (12 s after launch)")
    $proc2 = Get-Process -Id $proc.Id -ErrorAction SilentlyContinue
    if($null -ne $proc2){
        a(("sro_client.exe still running, PID={0}" -f $proc2.Id))
        try{
            $mods = $proc2.Modules
            a("### Loaded modules")
            $mods | ForEach-Object { a(("  {0}" -f $_.FileName)) }
            a(("Module count: {0}" -f $mods.Count))
        } catch {
            a(("Could not enumerate modules: {0}" -f $_.Exception.Message))
        }
    } else {
        a("sro_client.exe is NOT running after 12 s (exited or crashed).")
    }

    a("")
    a("## TCP connections (after launch)")
    $netAfter = netstat -ano 2>$null
    $tcpLines = $netAfter | Where-Object { $_ -match "TCP" }
    a(("TCP lines after launch: {0}" -f $tcpLines.Count))
    $tcpLines | ForEach-Object { a("  $_") }

    a("")
    a("## Termination")
    $still = Get-Process -Id $proc.Id -ErrorAction SilentlyContinue
    if($null -ne $still){
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        a("Terminated sro_client.exe PID={0}" -f $proc.Id)
    } else {
        a("sro_client.exe already not running; nothing to terminate.")
    }
} catch {
    a(("ERROR during observation: {0}" -f $_.Exception.Message))
    $still = Get-Process -Id $proc.Id -ErrorAction SilentlyContinue
    if($null -ne $still){ Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue; a("Force-terminated sro_client.exe after error.") }
}

$end = Get-Date
a("")
a("## Result (honest, unembellished)")
a(("Completed at {0}. Duration: {1}" -f $end.ToString("yyyy-MM-dd HH:mm:ss"), ($end-$start).ToString("mm\:ss")))
a("No client files were modified. No claims made about login/gateway/world-entry (not reachable without a server).")
a("")
a("### Interpretation notes")
a("- Module list shows which DLLs the client loads at startup.")
a("- TCP connections show whether sro_client.exe attempts any outbound connection at startup.")
a("- If the process exited quickly, the client likely requires a server or a graphical environment that is unavailable here.")

Write-Output "T1 observation written to $obs"
