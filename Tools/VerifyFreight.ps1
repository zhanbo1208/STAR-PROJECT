param(
    [string]$Delivery=(Join-Path $PSScriptRoot '../Build/MeridianFreightDelivery'),
    [string[]]$Cases=@('GlobalSurvey','QuantumRoutes','QuantumSight','LegacyLayout','Haul','Restart','MediumHaul','Polar','Performance','FieldExchange','RockLanding','Navigation','HangarArrival')
)
$ErrorActionPreference='Stop'
$game=(Resolve-Path (Join-Path $Delivery 'Windows/StarProject.exe')).Path
$evidence=(New-Item -ItemType Directory -Force (Join-Path $Delivery 'Evidence')).FullName
$run=[Guid]::NewGuid().ToString('N').Substring(0,10)
$profile="Freight$run"
$matrix=@{
    GlobalSurvey=@('StarProject.Freight.Catalog+StarProject.Freight.GroundSurvey','',2,120)
    QuantumRoutes=@('StarProject.Flight.EveryQuantumRoute',"-SurveyTestProfile=${profile}Matrix",1,2700)
    QuantumSight=@('StarProject.Flight.QuantumBeaconNetwork','',1,390)
    LegacyLayout=@('StarProject.Freight.LegacyLayout',"-SurveyTestProfile=${profile}Legacy",1,90)
    Haul=@('StarProject.Freight.Haul',"-SurveyTestProfile=$profile -FreightFilm",1,330)
    Restart=@('StarProject.Freight.Haul',"-SurveyTestProfile=$profile -VerifyFreightRestart",1,60)
    MediumHaul=@('StarProject.Freight.Haul',"-SurveyTestProfile=${profile}M -MediumHaul",1,330)
    Polar=@('StarProject.Freight.PolarBeacon',"-SurveyTestProfile=${profile}P -FlyPolarFreight",1,360)
    Performance=@('StarProject.Freight.FirstApproach',"-SurveyTestProfile=${profile}T -MeasureFreight",1,190)
    FieldExchange=@('StarProject.Settlement.FieldExchange','',1,90)
    RockLanding=@('StarProject.Interaction.RockLanding','',1,120)
    Navigation=@('StarProject.Flight.NavigationJourney','',1,190)
    HangarArrival=@('StarProject.Flight.HangarArrival','',1,200)
}
$failed=@()
foreach($case in $Cases){
    $test,$flags,$count,$timeout=$matrix[$case]
    if(!$test){throw "Unknown case $case"}
    $log=Join-Path $evidence "$case.log"
    $monitor=$null
    if($case -eq 'Performance' -and (Get-Command nvidia-smi -ErrorAction SilentlyContinue)){
        $gpuLog=Join-Path $evidence 'adapter-memory.csv'
        $monitor=Start-Process nvidia-smi -WindowStyle Hidden -PassThru -ArgumentList '--query-gpu=timestamp,name,memory.used,memory.total --format=csv -lms 200' -RedirectStandardOutput $gpuLog
    }
    $argsLine="-windowed -ResX=1280 -ResY=720 -RenderOffscreen -unattended -nosound -FreightEvidence=`"$evidence`" $flags -ExecCmds=`"Automation RunTests $test`" -TestExit=`"Automation Test Queue Empty`" -abslog=`"$log`""
    try {
        $proc=Start-Process $game -PassThru -WindowStyle Hidden -ArgumentList $argsLine
        if(!$proc.WaitForExit($timeout*1000)){throw "$case timed out. See $log"}
    }
    finally {
        if($monitor -and !$monitor.HasExited){$monitor.Kill();$monitor.WaitForExit()}
    }
    $ok=@(Select-String -LiteralPath $log -SimpleMatch 'Test Completed. Result={Success}').Count
    if($proc.ExitCode -ne 0 -or $ok -ne $count){$failed+=$case}
    Write-Output "$case $ok/$count  exit $($proc.ExitCode)  $log"
}
if($failed.Count){throw ("Failed: "+($failed -join ', '))}
