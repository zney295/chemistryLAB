$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName PresentationCore
$fonts = Join-Path $HOME 'Epic Games/UE_5.9/Engine/Content/Slate/Fonts'
$symbols = [Windows.Media.GlyphTypeface]::new([uri](Join-Path $env:SystemRoot 'Fonts/seguisym.ttf'))
$strings = Get-Content -LiteralPath (Join-Path $PSScriptRoot '../Content/Data/localization.json') -Raw -Encoding UTF8
$vi = (($strings | ConvertFrom-Json).vi.PSObject.Properties.Value -join '')
$data = Join-Path $PSScriptRoot '../Content/Data'
if (!(Test-Path -LiteralPath (Join-Path $data 'BeVietnamPro-OFL.txt'))) { throw 'Missing Be Vietnam Pro license' }
$strings += '₀₁₂₃₄₅₆₇₈₉⁰¹²³⁴⁵⁶⁷⁸⁹⁺⁻⇌→↕≥·'
foreach ($style in 'Regular','Bold') {
    $latin = [Windows.Media.GlyphTypeface]::new([uri](Join-Path $data "BeVietnamPro-$style.ttf"))
    $missing = ($vi.ToCharArray() | Where-Object {
        $point = [int]$_
        $point -gt 32 -and ($point -le 0x024F -or ($point -ge 0x1EA0 -and $point -le 0x1EFF)) -and
            !$latin.CharacterToGlyphMap.ContainsKey($point)
    } | Sort-Object -Unique) -join ''
    if ($missing) { throw "Missing Vietnamese glyphs in Be Vietnam Pro $style $missing" }
    Write-Output "PASS Be Vietnam Pro $style Vietnamese text"
    $covered = [Collections.Generic.HashSet[int]]::new()
    foreach ($font in "Roboto-$style.ttf","DroidSansFallback.ttf") {
        $face = [Windows.Media.GlyphTypeface]::new([uri](Join-Path $fonts $font))
        foreach ($point in $face.CharacterToGlyphMap.Keys) { [void]$covered.Add($point) }
    }
    foreach ($point in $symbols.CharacterToGlyphMap.Keys) {
        if (($point -ge 0x2070 -and $point -le 0x209F) -or ($point -ge 0x2190 -and $point -le 0x21FF)) {
            [void]$covered.Add($point)
        }
    }
    $missing = ($strings.ToCharArray() | Where-Object { [int]$_ -gt 32 -and !$covered.Contains([int]$_) } | Sort-Object -Unique) -join ''
    if ($missing) { throw "Missing glyphs in $style $missing" }
    Write-Output "PASS $style language strings and chemistry symbols"
}
