[CmdletBinding()]
param([switch]$DX11, [ValidateSet('GlassLOD', 'ModeCards')][string]$Refresh)
$ErrorActionPreference = 'Stop'
$editor = 'C:\Users\admin\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'ChemistryLabUE5.uproject'
$scriptPath = Join-Path $PSScriptRoot 'ue5_build_playable_lab.py'
$saved = Join-Path $root 'Saved'
$report = Join-Path $saved 'ue5_import_report.json'
if ($Refresh) { $report = Join-Path $saved 'ue5_refresh_report.json' }
foreach ($file in @($editor, $project, $scriptPath)) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) { throw "Missing $file" }
}
$null = New-Item -ItemType Directory -Path $saved -Force
$log = Join-Path $saved ("LabImport-{0}.log" -f [guid]::NewGuid())
$start = [DateTime]::UtcNow
$arguments = @(
    ('"{0}"' -f $project)
    ('-ExecutePythonScript="{0}"' -f $scriptPath)
    '-nop4', '-unattended', '-nosplash'
    # No live editor integration or texture graph processing in a batch import.
    '-DisablePlugins=TextureGraphToolset,TextureGraph,ModelContextProtocol'
    ('-abslog="{0}"' -f $log)
)
if ($DX11) { $arguments += '-dx11' }
if ($Refresh) { $arguments += "-LabRefresh=$Refresh" }
$process = Start-Process -FilePath $editor -ArgumentList $arguments -WorkingDirectory $root -PassThru -WindowStyle Hidden
if (!$process.WaitForExit(1680000)) { taskkill.exe /PID $process.Id /T /F; throw "Map timeout" }
$process.WaitForExit()
if ($process.ExitCode -ne 0) { throw "Editor exited with $($process.ExitCode). See $log" }
if (!(Test-Path -LiteralPath $log) -or !(Select-String -LiteralPath $log -Pattern 'UE5_PLAYABLE_LAB_PASS\s*$' -Quiet)) {
    throw "No success marker. See $log"
}
if (!(Test-Path -LiteralPath $report) -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $start) {
    throw "No fresh report. See $log"
}
$data = Get-Content -LiteralPath $report -Raw -Encoding UTF8 | ConvertFrom-Json
if ($data.status -ne 'passed') { throw "Import failed. See $report" }
if ($Refresh) {
    if ($data.refresh -ne $Refresh) { throw "Wrong refresh scope. See $report" }
    $data | ConvertTo-Json -Depth 4
    return
}
[ordered]@{
    status = $data.status
    map = $data.map
    meshes = $data.mesh_counts
    textures = $data.textures.Count
    animations = $data.animations.Count
    materials = $data.materials.Count
    vessels = $data.vessels
    tools = $data.tools
    warnings = $data.warnings
    report = $report
    log = $log
} | ConvertTo-Json -Depth 4
