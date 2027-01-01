@echo off
setlocal
set "EDITOR=%USERPROFILE%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" set "EDITOR=%ProgramFiles%\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%EDITOR%" exit /b 1
start "" "%EDITOR%" "%~dp0ChemistryLabUE5.uproject" -game -dx11 -LabPotato
