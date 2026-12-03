# Opt-in orbital gallery

This preparation step combines the seven gallery sources from [PR 9](https://github.com/zhanbo1208/STAR-PROJECT/pull/9), commit `4fd5ff93daaf8d87e2089d1d9c331cdf9266e9a5`, with the environment candidate. It applies to the engineering checkout or to an isolated checkout with the Meridian PR 10 material already installed. It verifies each artist-authored source against its Git blob ID. The two renderers share the engine's physical clock and snapshots.

Normal flight and city play create no gallery meshes. With `-OrbitProxyGallery`, the gallery creates four surfaces and four atmosphere shells at the existing authored display offsets. It hides the playable Meridian representation for the gallery view only. The playable deck keeps whichever authored material the isolated worktree selects. The gallery adds the Orbit cook directory beside Port, Vessel, Volcanic and, when present, Atmosphere. It enables the Python and editor scripting plugins only for the editor target. No galaxy coordinates, station positions or gameplay collisions are changed.

Each proxy samples the area-mean aerosol and stellar direction of its identified physical body. The material's normal and view input are in world axes, so the component rotates the body-fixed stellar direction into world axes before setting `ToStar`. The aerosol input is mean extinction per km times the physical radius in km. The authored visual layer opacity and colour stay independent. The geometry is gallery presentation, not a physical ephemeris. The material's `WeatherTime` scalar receives absolute saved simulation seconds at a 0.1 s presentation tick. It holds under pause and is read again after load. The shader's current scalar precision limits subsecond motion at late epochs. It has no independent integration or feedback path.

The combined PR 9 and PR 10 Win64 Development Editor module compiled and linked in Unreal Engine 5.8.4. A fresh application of this recipe reproduced all eleven integration inputs byte-for-byte after line-ending normalization. Both SM6 shader entry points compiled independently. Material generation, cooking and the rendered eight-proxy test still require an operational editor. [Native build log](../../../Docs/EnvironmentValidation/WindowsPhaseII/CombinedGalleryEditor.log.txt)

## Reproduce

Run the following from the engineering source. Use two fresh worktrees. A previously prepared Meridian integration may be used as the second worktree.

```powershell
git fetch origin refs/pull/9/head:refs/remotes/origin/orbital-gallery-review
git worktree add --detach ../star-orbit-author 4fd5ff93daaf8d87e2089d1d9c331cdf9266e9a5
git worktree add --detach ../star-orbit-integrated HEAD
python Tools/WeatherValidation/OrbitGallery/Prepare.py --project ../star-orbit-integrated --visual ../star-orbit-author --apply
python Tools/WeatherValidation/OrbitGallery/CheckShaders.py --project ../star-orbit-integrated --dxc dxc.exe
```

Inside the integrated worktree, run the editor to generate the two assets in the new Orbit directory, then hydrate the remaining root content, cook and run the packaged gallery test. Substitute the actual engine and archive locations.

```powershell
Push-Location ../star-orbit-integrated
$engine = 'C:/Program Files/Epic Games/UE_5.8'
$project = (Resolve-Path StarProject.uproject).Path
$script = (Resolve-Path Tools/CreatePlanetProxyMaterials.py).Path
.\BuildEditor.ps1 -EngineRoot $engine
& "$engine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -run=pythonscript "-script=$script" -unattended
git lfs pull --include="Content/**"
python Tools/WeatherValidation/WindowsAcceptance.py --engine $engine
$run = Get-ChildItem Build/AtmosphereAcceptance -Directory | Sort-Object LastWriteTime -Descending | Select-Object -First 1
$report = Get-Content (Join-Path $run.FullName 'acceptance.json') -Raw | ConvertFrom-Json
if ($report.result -ne 'passed') { throw 'Select a successful build-and-package acceptance run.' }
$game = $report.game
& $game -unattended -RenderOffscreen -OrbitProxyGallery '-ExecCmds=Automation RunTests StarProject.Orbit.REND-001' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=C:/Evidence/OrbitGallery'
Pop-Location
```

The generator must save both `M_PlanetProxy` and `M_PlanetProxyAtmosphere`. The fixed-view native test requires eight registered, non-colliding proxies with generated materials, compares their actual material parameters with independent body samples under pause, acceleration and restore, and requests a gallery screenshot. For visual acceptance retain the passing report, screenshot and cook logs. An ordinary suite run without the gallery flag skips its camera and material checks.

