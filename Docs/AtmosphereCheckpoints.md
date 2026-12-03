# Environment checkpoints in the Meridian project

The root game saves a synchronous snapshot from its world subsystem when the pilot writes a checkpoint. Weather ticks and save/load execute on the game thread. A single alternating-slot write records the pilot, vessel, navigation, all four weather grids and the clock at one game instant. The standalone Mission Guidance executable retains its own journal format.

## Stored state

Root journal version 3 carries a tagged `FSurveyEnvironmentSave`. Its current payload schema is 3. It records completed 15-second steps as a signed 64-bit integer, pending simulated seconds (including outstanding catch-up), the clock rate (zero means paused), the Meridian cloud-deck wind displacement in body-fixed kilometres and the unit body-fixed stellar direction at simulation time zero. Four body records carry permanent body IDs. Each record packs 290 cells with 12 binary64 values per cell in the solver's canonical order. Across all planets the column data occupies 111,360 bytes before engine metadata. CRC32 covers the schema, clock, cloud displacement, stellar direction, body IDs and raw column arrays. This is an accidental corruption check.

The profile table and integrator determine initialization. There is no random generator state. Area, normals, neighbours and edge operators are rebuilt by the world subsystem. Full snapshots retain evolving thermal, phase and transport histories and bounded cost on load. A change to the field order, model interpretation, runtime grid size or parameter mapping needs an explicit schema reader or migration. Stored CRC values follow the little-endian binary64 representation used by the Windows target.

## Compatibility and recovery

| Read operation | Behavior |
|---|---|
| Root journal v1 or v2 | Restore the original gameplay checkpoint with the established v1 pad migration where applicable. Initialize all four environments at epoch zero and rate one. The next successful write uses v3. |
| Root journal v3, environment schema 1 | Verify the original checksum and set cloud displacement to zero. Use the current map’s authored epoch bearing. The next write stores both fields in schema 3. |
| Root journal v3, environment schema 2 | Verify the original checksum, retain the saved cloud displacement and use the current map’s authored epoch bearing. |
| Root journal v3, environment schema 3 | Validate identities, grid contents, clock, displacement, stellar direction and checksum before replacing the live environment. Restore the same solar geometry and subsequent heat forcing even if the map now places the star elsewhere. The disk and light update immediately. |
| Incomplete, corrupted or unsupported snapshot | Skip the generation when selecting a slot. A direct subsystem restore fails before any validated state is replaced. |

The game writes `<profile>_EnvironmentV3_0` and `<profile>_EnvironmentV3_1`. Legacy `<profile>0` and `<profile>1` remain available for import and, after the first migrated save, rollback. Scoped files take priority. Opening a root profile does not write into the separate edition's legacy slot pair. Rollback keeps the latest known generation counter so the next save advances the sequence.

## Verification

Run the Linux CPU snapshot probe with a C++20 compiler, zlib development headers and Python:

```sh
python3 Tools/WeatherValidation/Checkpoint/run.py
```

The probe starts two fresh processes, executes the production capture/restore methods, and compares all four continued fields bit-for-bit with an uninterrupted run. The writer uses an equatorial stellar direction and the reader starts with a polar direction. The saved direction must reproduce the writer’s future fields. The probe also checks clock and cloud-displacement replay, migration from schemas 1 and 2 to the reader’s map bearing, and eight atomic failure cases. The native test supplies a small replacement for the Unreal world host and transfers the fields through a fixed-length fixture.

In a UE 5.8.4 Windows Development build, run `StarProject.Journal.EnvironmentCompatibility` for actual tagged serialization and isolated legacy/new slot selection. Then run the existing restart script against a packaged executable:

```powershell
.\Tools\TestCheckpointRestart.ps1 -Game 'C:\build\Windows\StarProject.exe'
```

The game script tests three different pilot/ship locations across six processes. The write phase freezes a distinctive clock, cloud phase and inactive Rime aerosol column. The read phase checks those values, and Field also corrupts a newer weather generation to exercise fallback. These engine tests require a packaged Unreal runtime.
