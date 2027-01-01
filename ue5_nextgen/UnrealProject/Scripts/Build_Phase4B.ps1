[CmdletBinding()]
param()
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$root = (Resolve-Path (Join-Path $project '..')).Path
$archive = Join-Path $root 'Builds\Windows-x64'
$windows = Join-Path $archive 'Windows'
$report = Join-Path $root 'Reports\Phase4B'
$engine = Join-Path $HOME 'Epic Games\UE_5.9\Engine'
$uat = Join-Path $engine 'Build\BatchFiles\RunUAT.bat'
$env:PYTHONIOENCODING='utf-8'
if (!(Test-Path -LiteralPath $report)) { New-Item -Type Directory -Path $report | Out-Null }
if (Get-Process UnrealEditor*,AutomationTool,UnrealBuildTool,ChemistryLabUE5* -ErrorAction SilentlyContinue) {
    throw 'Close editor, game and other builds before packaging.'
}
[xml]$config = Get-Content (Join-Path $env:APPDATA 'Unreal Engine\UnrealBuildTool\BuildConfiguration.xml') -Raw
if ($config.Configuration.BuildConfiguration.bAllowUBALocalExecutor -ne 'false' -or
    $config.Configuration.BuildConfiguration.MaxParallelActions -ne '4') { throw 'Check UBT configuration' }
$free=(Get-PSDrive C).Free
if ($free -le 25GB) { throw 'Not enough free space for Shipping cook' }
Write-Output ("C free {0:N2} GiB" -f ($free/1GB))
# Use the same source bytes for the editor fallback and packaged UFS.
foreach ($name in 'reagents.json','contracts.json') {
    $source = Join-Path $root "ChemSimCore\data\$name"
    $sourceHash = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash
    foreach ($dir in 'ChemSimData','Content\Data') {
        $dest = Join-Path $project "$dir\$name"
        if (!(Test-Path -LiteralPath $dest) -or (Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ne $sourceHash) {
            Copy-Item -LiteralPath $source -Destination $dest
        }
        if ((Get-FileHash -LiteralPath $dest -Algorithm SHA256).Hash -ne $sourceHash) { throw "Catalog mismatch at $dest" }
    }
    Write-Output "$name $sourceHash"
}
$stamp=(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+$PID
$builds=Join-Path $root 'Builds'
if (!(Test-Path -LiteralPath $builds)) { New-Item -Type Directory -Path $builds | Out-Null }
if ((Get-Item -LiteralPath $builds).LinkType) { throw 'Unexpected Builds link' }
# Archive separately. Some UAT versions append Windows to the archive directory.
# Never merge the old flat archive or its loose JSON files into the new RC.
$candidate=Join-Path $builds "Candidate-$stamp"
if (Test-Path -LiteralPath $candidate) { throw 'Candidate already exists' }
& $uat BuildCookRun "-project=$project\ChemistryLabUE5.uproject" -noP4 -ubtargs=-NoUBA -platform=Win64 -clientconfig=Shipping -cook -allmaps -build -stage -pak -iostore -compressed -archive "-archivedirectory=$candidate" -unattended -utf8output
if ($LASTEXITCODE) { throw "UAT returned $LASTEXITCODE" }
$package=$candidate
if (Test-Path -LiteralPath (Join-Path $candidate 'Windows\ChemistryLabUE5.exe')) {
    $package=Join-Path $candidate 'Windows'
}
python "$PSScriptRoot\repair_win64_bootstrap.py" $package
if ($LASTEXITCODE) { throw 'Bootstrap repair failed' }
@('@echo off','start "" "%~dp0ChemistryLabUE5.exe" -dx12 -LabUltra') |
    Set-Content -Encoding ASCII -LiteralPath (Join-Path $package 'Play_Ultra_DX12.cmd')
@('@echo off','start "" "%~dp0ChemistryLabUE5.exe" -dx11 -LabPotato -ResX=1280 -ResY=720') |
    Set-Content -Encoding ASCII -LiteralPath (Join-Path $package 'Play_Potato_DX11.cmd')
python "$PSScriptRoot\verify_shipping.py" $package --manifest "$report\SHA256-pending.txt" | Tee-Object -FilePath (Join-Path $report 'Pak.log')
if ($LASTEXITCODE) { throw 'Shipping verification failed' }

# Promote only a complete, repaired candidate. The original builds stay intact.
function Assert-ReleaseDirectory([string]$Path) {
    $item=Get-Item -LiteralPath $Path -Force
    if (!$item.PSIsContainer -or $item.LinkType -or $item.FullName -ne $Path -or
        !$item.FullName.StartsWith($builds+'\',[StringComparison]::OrdinalIgnoreCase) -or
        (Resolve-Path -LiteralPath $Path).Path -ne $Path) { throw "Unexpected directory $Path" }
}
Assert-ReleaseDirectory $candidate
Assert-ReleaseDirectory $package
$backup=Join-Path $builds "Previous-$stamp"
if (Test-Path -LiteralPath $archive) {
    Assert-ReleaseDirectory $archive
    $unexpected=Get-ChildItem -LiteralPath $archive -Force | Where-Object {
        $_.LinkType -or $_.Name -notin @('Windows','ChemistryLabUE5','Engine','ChemistryLabUE5.exe',
            'Manifest_DebugFiles_Win64.txt','Manifest_NonUFSFiles_Win64.txt','Manifest_UFSFiles_Win64.txt',
            'NOTICES.txt','Play_Potato_DX11.cmd','Play_Ultra_DX12.cmd')
    }
    if ($unexpected -or [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($backup)) -ne $builds -or
        (Test-Path -LiteralPath $backup)) { throw 'Unexpected previous release contents or path' }
    Move-Item -LiteralPath $archive -Destination $backup
    Write-Output "Previous release preserved at $backup"
}
New-Item -Type Directory -Path $archive | Out-Null
Assert-ReleaseDirectory $archive
if ([IO.Path]::GetFullPath($windows) -ne (Join-Path $builds 'Windows-x64\Windows')) { throw 'Invalid release path' }
Move-Item -LiteralPath $package -Destination $windows
Copy-Item -LiteralPath "$report\SHA256-pending.txt" -Destination (Join-Path $root 'Reports\SHA256.txt')
Write-Output "Ready at $windows"
