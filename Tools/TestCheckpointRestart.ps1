param([string]$Game=(Join-Path $PSScriptRoot '../Build/MeridianIntegrated/Windows/StarProject.exe'),
      [string]$LogDirectory=(Join-Path $PSScriptRoot '../Build'),
      [ValidatePattern('^[a-f0-9]{10,12}$')][string]$RunId=([Guid]::NewGuid().ToString('N').Substring(0,10)))
$ErrorActionPreference='Stop'
$gamePath=(Resolve-Path $Game).Path
$logDir=(New-Item -ItemType Directory -Path $LogDirectory -Force).FullName
$run=$RunId
foreach($site in 'Port','Field','Orbit'){
    foreach($phase in 'Write','Read'){
        $log=Join-Path $logDir "Restart-$run-$site-$phase.log"
        # The writing process exits via the in-game Save and quit action.
        $exitMode=if($phase -eq 'Read'){'-TestExit="Automation Test Queue Empty"'}else{''}
        $options="-windowed -RenderOffscreen -nosound -unattended -SurveyTestProfile=$run$site -SurveyCheckpointCase=$site -SurveyCheckpointPhase=$phase -ExecCmds=`"Automation RunTests StarProject.Journal.ProcessRestart`" $exitMode -abslog=`"$log`""
        $proc=Start-Process $gamePath -PassThru -WindowStyle Hidden -ArgumentList $options
        if(!$proc.WaitForExit(90000)){
            & taskkill.exe /PID $proc.Id /T /F | Out-Null
            throw "Game did not exit in time. See $log"
        }
        if ($proc.ExitCode -ne 0) { throw "Game exited $($proc.ExitCode). See $log" }
        $marker = "LogTemp: Display: SurveyRestartExercised Site=$site Phase=$phase Profile=$run$site"
        $markers = @(Select-String -LiteralPath $log -SimpleMatch 'LogTemp: Display: SurveyRestartExercised ')
        $results = @(Select-String -LiteralPath $log -Pattern 'Result=\{[^}]+\} Name=\{ProcessRestart\}')
        if ($markers.Count -ne 1 -or !$markers[0].Line.EndsWith($marker) -or
            $results.Count -ne 1 -or !$results[0].Line.Contains('Result={Success} Name={ProcessRestart}')) {
            throw "Missing or ambiguous $site $phase evidence. See $log"
        }
        Write-Output "$site $phase passed ($log)"
    }
}
