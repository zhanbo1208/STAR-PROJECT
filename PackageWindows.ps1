param([string]$EngineRoot = (Join-Path (Split-Path -Parent $PSScriptRoot) 'UNREAL ENGINE/UE_5.8'),
      [string]$ArchiveDirectory = (Join-Path $PSScriptRoot 'Build/Native'))
$ErrorActionPreference = 'Stop'
# Give the cooker sibling engine and project trees even when UE is installed in the repository.
$stagingProject = Join-Path $PSScriptRoot 'Build/CookProject/StarProject'
New-Item -ItemType Directory -Path $stagingProject -Force | Out-Null
foreach ($name in 'Source','Config','Content','Plugins') {
    $original = Join-Path $PSScriptRoot $name
    $link = Join-Path $stagingProject $name
    if ((Test-Path $original) -and !(Test-Path $link)) {
        New-Item -ItemType Junction -Path $link -Target $original | Out-Null
    }
}
# Root weather forwarding headers use the same relative include paths in both
# the checkout and UAT's staging tree. Expose only the shared module sources.
$sharedModules = 'Playtests/MissionGuidance/Source'
$stagedModules = Join-Path $stagingProject $sharedModules
$stagedWeather = Join-Path $stagedModules 'StarProject'
if (!(Test-Path -LiteralPath $stagedWeather)) {
    New-Item -ItemType Directory -Path $stagedModules -Force | Out-Null
    $sharedWeather = Join-Path (Join-Path $PSScriptRoot $sharedModules) 'StarProject'
    New-Item -ItemType Junction -Path $stagedWeather -Target $sharedWeather | Out-Null
}
$project = Join-Path $stagingProject 'StarProject.uproject'
Copy-Item (Join-Path $PSScriptRoot 'StarProject.uproject') $project -Force
$archive = $ArchiveDirectory
& (Join-Path $EngineRoot 'Engine/Build/BatchFiles/RunUAT.bat') BuildCookRun "-project=$project" -ubtargs=-NoHotReloadFromIDE -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive "-archivedirectory=$archive" -unattended -utf8output
exit $LASTEXITCODE
