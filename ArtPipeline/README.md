# Chemistry Lab UE5 art

Scene units are metres. FBX uses -Z forward and Y up with unit metadata.

## Rebuild in PowerShell

Run from this directory in a fresh PowerShell process. Each script starts with an empty Blender scene.

```powershell
$blender = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe'
New-Item -ItemType Directory -Force .tmp | Out-Null
$env:TEMP=$env:TMP=$env:BLENDER_USER_CONFIG="$PWD\.tmp"
$env:BLENDER_USER_RESOURCES=$env:USERPROFILE=$env:HOME=$env:APPDATA=$env:LOCALAPPDATA=$env:TEMP
foreach ($script in 'build_ue5_chemist_arms.py','build_ue5_lab_glassware_tools.py','build_ue5_bench_instruments.py','build_alpine_lab.py','verify_ue5_assets.py') {
    & $blender --background --factory-startup --python-exit-code 1 --python $script
    if ($LASTEXITCODE) { throw $script }
}
```

## UE 5.9 handoff

Use import scale 1.0 with scene unit conversion enabled. A 0.450 m forearm and hand should measure about 45 cm. Import the skeletal FBX with animations. The four takes span frames 1 through 49 at 24 fps. Take names may acquire an armature prefix. Check take splitting in the target importer.

Keep static meshes separate. Preserve local pivots and hierarchy on scene import. The spaced layout is for inspection. Ground stopper lifts along local Z. Screw lids rotate around local Z and lift. The valve rotates around local Y and the collar around Z. Attachments and sockets provide transforms for gameplay code. Check socket and collision association after multi-object import. The liquid envelope has no collision. Drive fill and meniscus shading with UV channel 1.

Assign the six linear PNG maps to cotton, nitrile and brushed steel in the UE materials. Use DirectX normal compression and disable sRGB on roughness. Set up two-sided refraction for open glass shells. FBX supplies named material slots. Substrate graphs and grip-to-prop constraints need engine setup.

The audit measures Blender round trips. It does not run Unreal or certify laboratory calibration.

`build_ue5_bench_instruments.py` exports the analytical scale, removable weighing boat, magnetic hotplate, stir bar, test-tube rack and glassware inserts to `Exports/SM_LabBenchInstruments_UE5.fbx`. The UE map builder imports the supplied UCX hulls and places each instrument, tube and vessel at its measured support height.

## Alpine lab

`build_alpine_lab.py` exports the casework and moving drawer, fir trees, terrace, sliding door, measuring tools, filter stand, condenser, mortar, scoop and brush to `Exports/AlpineLab.fbx`. The map builder instances the pieces and places each drawer independently. Keep the pivots of moving pieces unchanged. Use `alpine_prints.py` to regenerate the two wall prints and `generate_lab_audio.py` for the audio bank. The sky shader lives in `../UnrealProject/Scripts/alpine_sky.ush`.

Run `verify_media.py` with Python and Pillow, then rebuild the map with `../UnrealProject/Scripts/Run_UE5_ImportAndBuildMap.ps1`. The gameplay tests in `ue5_check_gameplay.py` verify that the player can reach every drawer handle, open the terrace and use the new stations.
