"""Keep Win64 test launches clear of other projects' editor and build jobs."""
import subprocess


def wait_for_unreal_idle():
    # tasklist alone misses UBT and AutomationTool running under dotnet.exe.
    # Require a quiet interval so a gap between two build steps is not enough.
    command = r"""
$ErrorActionPreference = 'Stop'
$quiet = 0
while ($quiet -lt 3) {
    $busy = Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%' OR Name='UnrealBuildTool.exe' OR Name='AutomationTool.exe' OR Name='dotnet.exe' OR Name='cmd.exe'" |
        Where-Object { $_.Name -match '^(UnrealEditor|UnrealBuildTool|AutomationTool)' -or
            ($_.Name -eq 'dotnet.exe' -and $_.CommandLine -match '(UnrealBuildTool|AutomationTool)\.dll') -or
            ($_.Name -eq 'cmd.exe' -and $_.CommandLine -match '[\\/](Build|RunUAT)\.bat\b') }
    if ($busy) { $quiet = 0 } else { $quiet++ }
    if ($quiet -lt 3) { Start-Sleep -Seconds 2 }
}
"""
    subprocess.run(["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", command],
                   timeout=1800, check=True, creationflags=subprocess.CREATE_NO_WINDOW)
