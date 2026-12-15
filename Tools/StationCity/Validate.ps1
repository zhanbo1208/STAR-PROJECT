param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$OutputDir,
    [ValidateSet('Functional','Perf','Film','ProcessFilm')][string]$Group='Functional'
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$runner=Join-Path $root 'Tools/StationLife/Run.ps1'
$exe=(Resolve-Path -LiteralPath $Game).Path
$dest=(New-Item -ItemType Directory -Force $OutputDir).FullName
$script:failed=@()
function Run([string]$test,[string]$sub,[int]$width,[int]$height,[int]$fps,[string[]]$flags=@(),[bool]$sound=$false){
    $dir=Join-Path $dest $sub
    if (!($flags -like '-UserDir=*')) { $flags += "-UserDir=$dest/Profile-$sub" }
    if (!($flags -like '-SurveyTestProfile=*')) { $flags += "-SurveyTestProfile=City$($sub -replace '[^A-Za-z0-9]', '')" }
    & $runner -Game $exe -Case $test -OutputDir $dir -Width $width -Height $height -SimFps $fps -Extra $flags -WithAudio:$sound
    $log=Join-Path $dir 'run.log'
    if($LASTEXITCODE -or !(Test-Path -LiteralPath $log) -or
       !(Select-String -LiteralPath $log -SimpleMatch "Result={Success} Name={$test}" -Quiet) -or
       (Select-String -LiteralPath $log -Pattern 'LogAutomationController: Error|Fatal error' -Quiet)){
        $script:failed+=$sub
    }
}
switch($Group){
    'Functional' {
        Run 'MeridianStation' 'Orbit' 1280 720 30
        Run 'AxialPassages' 'AxialPassages' 1600 900 30
        Run 'StationAirlock' 'Airlock' 1280 720 30
        Run 'StationBerthing' 'AxialPorts' 1600 900 30 @('-SurveyTestProfile=AxialBerthing',"-UserDir=$dest/Profile-Axial")
        Run 'HabitatNearView' 'NearView' 1600 900 30
        Run 'HabitatNearView' 'Near15' 1280 720 15 @('-HabitatTrack')
        Run 'HabitatStability' 'Walk18' 1280 720 18
        Run 'HabitatLighting' 'Lighting' 1600 900 30
        Run 'HabitatGlazing' 'Glazing' 1280 720 30
        Run 'StationMachineAudit' 'MachineAudit' 1280 720 30
        Run 'StationProcessAccess' 'ProcessAccess' 1280 720 30
        Run 'StationWorksWalk' 'WorksWalk' 1280 720 30 @('-SurveyTestProfile=WorksWalk',"-UserDir=$dest/Profile-WorksWalk")
        Run 'StationMachineUse' 'MachineUse' 1280 720 30 @() $true
        Run 'StationCitySystems' 'CitySystems' 1280 720 30
        Run 'GinkgoConcourse' 'TransferClearance' 1280 720 30
        Run 'GinkgoOperations' 'WestDoors' 1280 720 30
        Run 'GinkgoExchange' 'Interchange' 1440 810 24 @('-WestHUD','-SurveyTestProfile=Interchange',"-UserDir=$dest/Profile-Interchange")
        Run 'StationCityWalk' 'CityWalk' 1280 720 30 @('-SurveyTestProfile=CityWalk',"-UserDir=$dest/Profile-CityWalk")
        Run 'StationLifeWalk' 'LifeWalk' 1280 720 30 @('-SurveyTestProfile=LifeWalk',"-UserDir=$dest/Profile-LifeWalk")
        $legacy=Get-ChildItem (Join-Path $root 'Build/GravityHabitats/Windows/StarProject/Saved/SaveGames') -Filter 'SurveyTest_Hab_*.sav' -ErrorAction SilentlyContinue | Sort-Object Name | Select-Object -First 1
        if($legacy){Run 'StationLifeSystems' 'Legacy' 1280 720 30 @("-ResidenceLegacy=$($legacy.FullName)")}
        foreach($site in @('Garden','Train','Yard','Works')){
            $profile=Join-Path $dest ("Profile-"+$site)
            $state=Join-Path $dest ($site+'.pose')
            $flags=@("-UserDir=$profile","-SurveyTestProfile=City$site","-CityStateFile=$state","-CitySave=$site")
            Run 'StationCitySave' ("Save-"+$site) 1280 720 30 $flags
            Run 'StationCityRestart' ("Restart-"+$site) 1280 720 30 $flags
        }
        Run 'ResidentialLift' 'ResidentialLift' 1280 720 30
        $dockProfile=Join-Path $dest 'Profile-Dock'
        Run 'DockArrival' 'DockArrival' 1280 720 30 @('-HabitatVisit','-HabitatCheckpoints','-SurveyTestProfile=CityDock',"-UserDir=$dockProfile")
        Run 'HabitatStability' 'Stability' 1600 900 30 @('-HabitatCycle','-HabitatTrack')
    }
    'Perf' {
        Run 'StationCitySurvey' 'Perf-1080' 1920 1080 0
        Run 'StationCitySurvey' 'Perf-1440' 2560 1440 0
    }
    'ProcessFilm' {Run 'StationMachineUse' 'ProcessFilm' 1600 900 30 @('-ProcessFilm') $true}
    'Film' {Run 'StationCityVoyage' 'Voyage' 1600 900 24 @('-CityFilm') $true}
}
if($script:failed.Count){Write-Output ("Failed: "+($script:failed -join ', '));exit 1}
