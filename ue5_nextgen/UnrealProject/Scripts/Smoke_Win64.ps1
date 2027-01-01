param([Parameter(Mandatory=$true)][string[]]$Archive)
$ErrorActionPreference = 'Stop'
function Test-LabShippingLaunch([string]$root, [string]$tier) {
    if (Get-Process -Name 'UnrealEditor*','ChemistryLabUE5*','AutomationTool','UnrealBuildTool' -ErrorAction SilentlyContinue) {
        throw 'An Unreal session is already running'
    }
    $binary = Join-Path $root 'ChemistryLabUE5\Binaries\Win64\ChemistryLabUE5-Win64-Shipping.exe'
    $launcher = Join-Path $root 'ChemistryLabUE5.exe'
    $edition = (Split-Path -Leaf (Split-Path -Parent $root)) -replace '_Win64$',''
    $testUserDir = Join-Path (Split-Path -Parent $PSScriptRoot) ("Saved/Automation/Shipping-{0}" -f [guid]::NewGuid())
    $null = New-Item -ItemType Directory -Path $testUserDir
    $dx = if ($tier -eq 'Ultra') { '-dx12' } else { '-dx11' }
    $width, $height = if ($tier -eq 'Ultra') { 1920,1080 } else { 1280,720 }
    Write-Host "Launching $edition $tier $dx"
    $start = Get-Date
    $userDirArgument = '-UserDir="{0}"' -f $testUserDir
    $options = @($dx,"-Lab$tier",'-windowed','-ForceRes',"-ResX=$width","-ResY=$height",'-NoSound','-unattended',$userDirArgument)
    $launch = Start-Process -FilePath $launcher -ArgumentList $options -WorkingDirectory $root -WindowStyle Hidden -PassThru
    $game = $null
    do {
        Start-Sleep -Milliseconds 500
        $game = Get-Process -Name 'ChemistryLabUE5-Win64-Shipping' -ErrorAction SilentlyContinue |
            Where-Object { $_.Path -eq $binary -and $_.StartTime -ge $start.AddSeconds(-1) } |
            Select-Object -First 1
    } while (!$game -and ((Get-Date)-$start).TotalSeconds -lt 30)
    if (!$game) { throw "Bootstrap did not launch $binary" }
    $null = $game.Handle
    do {
        Start-Sleep -Milliseconds 500
        $game.Refresh()
        if ($game.HasExited) { throw "$tier exited early" }
    } while (!$game.MainWindowHandle -and ((Get-Date)-$start).TotalSeconds -lt 90)
    if (!$game.MainWindowHandle) { throw "$tier window missing" }
    $windowSeconds = [math]::Round(((Get-Date)-$start).TotalSeconds,2)
    Start-Sleep -Seconds 16
    $game.Refresh()
    $ready = !$game.HasExited -and $game.Responding
    $elapsed = [math]::Round(((Get-Date)-$start).TotalSeconds,2)
    if (!$game.CloseMainWindow() -or !$game.WaitForExit(60000)) { throw "Could not close test window $tier" }
    if (!$launch.WaitForExit(15000)) { throw "Bootstrap did not exit for $tier" }
    $gameExit = $game.ExitCode
    $bootstrapExit = $launch.ExitCode
    if (!$ready -or $gameExit -ne 0 -or $bootstrapExit -ne 0) {
        throw "Smoke failed for $tier (responsive=$ready, game exit=$gameExit, bootstrap exit=$bootstrapExit)"
    }
    if (Get-ChildItem -LiteralPath $testUserDir -Filter 'CrashContext.runtime-xml' -File -Recurse) {
        throw "$edition $tier generated a crash report"
    }
    [pscustomobject]@{
        edition=$edition
        tier=$tier
        api=$dx
        requestedSize=@($width,$height)
        windowSeconds=$windowSeconds
        seconds=$elapsed
        responsive=$ready
        exit=$gameExit
        bootstrapExit=$bootstrapExit
        binary_sha256=(Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash.ToLowerInvariant()
        bootstrap_sha256=(Get-FileHash -LiteralPath $launcher -Algorithm SHA256).Hash.ToLowerInvariant()
    }
}
$results = foreach ($entry in $Archive) {
    $path = (Resolve-Path -LiteralPath $entry).Path
    foreach ($tier in 'Potato','Ultra') {
        Test-LabShippingLaunch $path $tier
    }
}
$result = $results | ConvertTo-Json
$result | Set-Content -LiteralPath (Join-Path $PSScriptRoot '..\..\Reports\shipping_smoke.json') -Encoding UTF8
$result
