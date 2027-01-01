param([Parameter(Mandatory=$true)][string]$Archive)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Archive).Path
$binary = Join-Path $root 'ChemistryLabUE5\Binaries\Win64\ChemistryLabUE5-Win64-Shipping.exe'
$launcher = Join-Path $root 'ChemistryLabUE5.exe'
$testUserDir = Join-Path (Split-Path -Parent $PSScriptRoot) ("Saved/Automation/Shipping-{0}" -f [guid]::NewGuid())
$null = New-Item -ItemType Directory -Path $testUserDir -Force
$results = foreach ($tier in @('Potato','Ultra')) {
    if (Get-Process -Name 'ChemistryLabUE5-Win64-Shipping' -ErrorAction SilentlyContinue) { throw 'Game is already running' }
    $dx = if ($tier -eq 'Ultra') { '-dx12' } else { '-dx11' }
    $start = Get-Date
    $userDirArgument = '-UserDir="{0}"' -f $testUserDir
    $launch = Start-Process -FilePath $launcher -ArgumentList @($dx,"-Lab$tier",'-windowed','-ResX=1280','-ResY=800','-NoSound','-unattended',$userDirArgument) -WorkingDirectory $root -WindowStyle Hidden -PassThru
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
    [pscustomobject]@{tier=$tier;api=$dx;pid=$game.Id;seconds=$elapsed;responsive=$ready;exit=$gameExit;bootstrapExit=$bootstrapExit}
}
$result = $results | ConvertTo-Json
$result | Set-Content -LiteralPath (Join-Path $PSScriptRoot '..\..\Reports\shipping_smoke.json') -Encoding UTF8
$result
