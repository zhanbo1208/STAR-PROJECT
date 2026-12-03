# Windows native evidence

The root project compiled and linked with Unreal Engine 5.8.4, changelist 58902052, Visual Studio toolchain 14.44.35230 and Windows SDK 10.0.26100.0. DXGI enumerated Intel Arc Graphics. The engine binary and toolchain were already installed.

| Candidate | Target | Observed outcome |
|---|---|---|
| Engineering base on `501e34a` | Win64 Development Editor | UHT wrote 26 files. All 71 build actions completed, including the DLL link, in 308.92 s. |
| Engineering candidate with explorer observation | Win64 Development Game | UHT wrote 26 files. All 75 actions completed, including the executable link, in 198.13 s. |
| PR 10 cloud consumer on the engineering source | Isolated Win64 Development Editor | Three authored package payloads passed their LFS size and SHA checks. UHT wrote 28 files. All 74 actions completed in 251.25 s, including visual component, material tests, capture suite and linked module. |
| Final engineering candidate | Incremental Win64 Development Editor and Game | The editor linked in 16.64 s and the game in 33.70 s. The final editor built the climate solver, regional exchange assertions, ephemeris/route tests and explorer query. The final game executable is 333 MB before cooking. |
| Combined PR 9 orbital gallery and PR 10 Meridian renderer | Isolated Win64 Development Editor | UHT wrote 30 files on the first build. MSVC reported C2512 because the gallery procedural mesh omitted the Unreal object initializer. Forwarding that initializer to the base produced a successful seven-action rebuild and DLL link in 58.09 s. The profile table still emits C4305 narrowing warnings. |

[NativeEvidence.json](NativeEvidence.json) records binary SHA-256 digests, per-stage normalized build logs and the full missing asset inventory. [SourceManifest.json](SourceManifest.json) identifies the final root project, configuration, module sources and all three shared climate includes by relative path and working-file digest. The aggregate hashes sorted relative-path, NUL, lowercase SHA-256 and newline records as UTF-8. Building a different checkout, using different line endings or using another compiler can change these digests. Absolute project and installation paths in the logs have been replaced with role names, and the host-specific UBA trace path is omitted. UBA reported cache-store warnings after linking.

## Acceptance boundary

The established acceptance driver found 122 root Unreal assets and 75 unhydrated LFS pointers. The locally recoverable 47 payloads were verified against their declared size and SHA-256. The remaining closed inventory totals 174,432,639 bytes and includes the survey map, OrbitalStation, Port, Transit and Vessel content. The independent recovery search also inspected 13,366 project/work files, 14 ZIP archives and 2,720 local Git objects, yielding no additional SHA matches. Git LFS could not resolve the remote batch endpoint on this host. The driver stopped before cooking. No packaged executable SHA, shader-cook result, hardware-rendered scene, full game test report, restart, express journey or human flight result exists for this run.

Separate map-independent editor attempts used the engine's `/Engine/Maps/Entry`, game mode, NullRHI and atmospheric, coordinate, journal and regional filters. The process returned without an automation report. On a diagnostic launch, the editor encountered an access violation during early engine initialization. Its startup trace includes `FGenericPlatformMisc::GetMachineId`, `FWindowsPlatformMisc::SetStoredValue` and output-device logging, before the game tests ran. Opening the Unreal Engine Identifiers registry key for read or write returned Windows error 5, access denied, in this session. A zero exit from the ordinary launch supplied no test evidence.

Use the [Windows acceptance driver](../../../Tools/WeatherValidation/WindowsAcceptance.md) in a hydrated checkout and a normal Windows graphics session. The driver now records all missing and unhydrated inputs in one report and preserves Git status failures in the run summary. Its eleven host regression tests pass, including a fixture with both a missing tracked map and an unhydrated texture. For the actual PR 10 material, use the [isolated integration instructions](../../../Tools/WeatherValidation/MeridianVisuals/README.md).

