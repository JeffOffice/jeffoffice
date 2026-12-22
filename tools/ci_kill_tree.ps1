# Ends processes on Windows, each with everything it started, and says what it did. Usage (tools/ci_kill_tree.sh, the workflow's sweep before Qt's folder is taken away):
#     powershell -NoProfile -NonInteractive -File tools/ci_kill_tree.ps1 -Ids 1234,5678
#     powershell -NoProfile -NonInteractive -File tools/ci_kill_tree.ps1 -Under C:\actions\_work
# -Under ends every program whose file is in that folder, however deep. Three ways, one after the other, for each process that is still there: Stop-Process, taskkill, and the
# system's management service (WMI Terminate). On Dec 22 2026 the first two said "no running instance of the task" about a program that was running, and only the third ended it.
param([int[]]$Ids = @(), [string]$Under = "")
$ErrorActionPreference = 'SilentlyContinue'
function Descendants([int]$id) {
    $id
    Get-CimInstance Win32_Process -Filter "ParentProcessId=$id" | ForEach-Object { if ($_.ProcessId -ne $id) { Descendants $_.ProcessId } }
}
function IsThere([int]$id) { return [bool](Get-CimInstance Win32_Process -Filter "ProcessId=$id") }
# (an ending is not finished when the call returns: the process takes a moment to go, and asking at once sent every program on to the next way)
function GoneSoon([int]$id) { for ($i = 0; $i -lt 10; $i++) { if (-not (IsThere $id)) { return $true }; Start-Sleep -Milliseconds 200 }; return -not (IsThere $id) }
if ($Under -ne "") {
    $prefix = $Under.TrimEnd('\') + '\'
    $Ids += @(Get-CimInstance Win32_Process | Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase) -and $_.ProcessId -ne $PID } | ForEach-Object { $_.ProcessId })
}
# (never the one that runs this, nor what started it: the runner's own shell)
$mine = @($PID)
for ($p = $PID; $p -gt 0; ) { $p = [int](Get-CimInstance Win32_Process -Filter "ProcessId=$p").ParentProcessId; if ($p -gt 0) { $mine += $p } }
$left = 0
$all = @($Ids | ForEach-Object { Descendants $_ } | Where-Object { $mine -notcontains $_ } | Select-Object -Unique)
foreach ($id in $all) {
    if (-not (IsThere $id)) { continue }
    $how = 'Stop-Process'
    Stop-Process -Id $id -Force
    if (-not (GoneSoon $id)) { $how = 'taskkill'; & taskkill.exe /PID $id /T /F *> $null }
    if (-not (GoneSoon $id)) { $how = 'WMI Terminate'; Get-CimInstance Win32_Process -Filter "ProcessId=$id" | Invoke-CimMethod -MethodName Terminate *> $null }
    if (GoneSoon $id) { "ended process $id with $how" } else { "ended process ${id}: IT IS STILL THERE"; $left++ }
}
# (nothing to end is no failure; a process that cannot be ended is)
exit $(if ($left) { 1 } else { 0 })
