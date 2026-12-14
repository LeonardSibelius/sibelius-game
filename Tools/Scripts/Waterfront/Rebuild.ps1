# Recreate the standalone First Light map from the installed Unreal project.
param([switch]$Survey, [switch]$Materials)
$ErrorActionPreference = 'Stop'
$project = 'C:\Users\wpark\projects\sibelius-game\SibeliusGame.uproject'
$engine = 'C:\Program Files\Epic Games\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
function Invoke-HarborStage([string]$stage) {
  $scriptPath = Join-Path $PSScriptRoot "$stage.py"
  & $engine $project -run=pythonscript "-script=$scriptPath" -nullrhi -unattended -nop4 -nosplash -nosound -NoAnalytics -NoCrashDialog -stdout
  if ($LASTEXITCODE -ne 0) { throw "Unreal failed at $stage" }
}
if ($Survey -or !(Test-Path (Join-Path $PSScriptRoot 'street.json'))) { Invoke-HarborStage survey }
if ($Survey -or !(Test-Path (Join-Path $PSScriptRoot 'bounds.json'))) { Invoke-HarborStage bounds }
if ($Materials -or !(Test-Path 'C:\Users\wpark\projects\sibelius-game\Content\Developers\wpark\Waterfront\M_Sunset.uasset')) { Invoke-HarborStage harbor_materials }
Invoke-HarborStage build_harbor
