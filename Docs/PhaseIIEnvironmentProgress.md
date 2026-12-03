# Phase II handoff and restart

The pursuing goal is to deliver persistent, scientifically tested environments for Meridian, Ferrum, Rime and Cinder, with reproducible research and a reviewable Unreal integration. [Draft PR #14](https://github.com/zhanbo1208/STAR-PROJECT/pull/14) targets `main`. It inherits [PR #13](https://github.com/zhanbo1208/STAR-PROJECT/pull/13) at `501e34a571500a4502b29bcb23eb30a84d8b4d28`. The audited main is `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`.

The [A–M acceptance matrix](PhaseIIAcceptanceReport.md) distinguishes compiled runtime systems, host-validated research, failed startup and release tests awaiting a packaged build. The [host replay guide](EnvironmentValidation/PhaseIIReplay.md) ties the verification commands to the [machine-readable gate results](EnvironmentValidation/phase_ii_replay.json). The entire 19-gate host profile passed. Its short gate selection and the separate 100- and 256-rotation studies use different workloads.

## Resume from GitHub

On a Windows graphics workstation with the repository's Unreal 5.8.4 toolchain and a functioning Git LFS connection:

```powershell
git clone --branch codex/phase-ii-climate-integration https://github.com/zhanbo1208/STAR-PROJECT.git
Set-Location STAR-PROJECT
git rev-parse HEAD
git lfs pull --include="Content/**"
python Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8" --output Build/PhaseIIReleaseEvidence
```

The driver checks root assets before building and saves the precise stage outcome. The previous run recovered 47 root assets and recorded the 75 outstanding paths and SHA-256 identities. After a successful cook, preserve the package executable hash, complete `StarProject.` suite report, six Port/Field/Orbit restart logs and ordered express-route trace. Use normal controls to fly from the surface through the cloud deck to orbital docking. Record lighting, instrument agreement and checkpoint restoration. [Native evidence and asset inventory](EnvironmentValidation/WindowsPhaseII/)

For numerical verification on a host with Python, Node.js and a C++20 compiler, run:

```sh
python Tools/WeatherValidation/PhaseII/run.py Build/PhaseIIReplay --suite full
```

For a renderer integration workstation, the [Meridian visual companion](https://github.com/zhanbo1208/STAR-PROJECT/tree/650a4455efb3867e755b3ff194d9a8be869c044c) contains the actual PR #10 source and original LFS pointers bound to the environment. The [opt-in orbital gallery companion](https://github.com/zhanbo1208/STAR-PROJECT/tree/9bcba52ef278f5886dc1af784c74ef300987979e) composes #9 with that renderer. The primary PR carries the source preparation scripts, patches and evidence needed to reproduce both. The combined gallery compiled and linked after correcting the procedural mesh initializer. All 118 published native inputs matched the built checkout. Its generated materials and rendered acceptance run remain outstanding. Start from the [Meridian instructions](../Tools/WeatherValidation/MeridianVisuals/README.md) or the [orbital instructions](../Tools/WeatherValidation/OrbitGallery/README.md).

## Engineering checkpoint index

| Work package | Published engineering checkpoint(s) | Next decision or test |
|---|---|---|
| A, I · Native targets and renderer | `d74e6e3d96`, plus the two exact renderer revisions above | Hydrate assets, run packaged acceptance and compare rendered output with the typed samples. |
| B, K · Climate budgets and stability | `9032871dc2`, `4aee11963b`, `85d5a0d6c7` | If calibrating the worlds, establish albedo, thermal inertia and radiative assumptions independently. |
| C, E, G · Vertical heat, particles and replay | `2e2165aa83`, `e9ba7c9833` | Evaluate phase-aware transport, particle properties and local boundary calibration before enabling a persistent game feature. |
| D, J2 · Transport and remap | `769489473c` and `8d7e482498` | Select a scheme against both plume position and peak. Resolution switching still requires a local-error budget. |
| F, G · Regional domains and journal | `90995a2f69`, `35e3e1b7e8` | Exercise a native opt-in site and transactional game journal in a real packaged process. |
| H, I3, M · Ephemeris, sampling and explorer queries | `d85b9cd0a9`, `548c03d97d`, `35e3e1b7e8` | Test selected-target observations during an actual flight. Canonical orbital elements remain a design decision. |
| J · Scheduling and memory | `dcdbd8ffa5` | Measure against frame-time traces on release hardware before changing the serial scheduler. |
| L · Observations and observatory | `a276d388d9` | Load regenerated recordings from the atlas and compare with the cooked game's observations. |

The release candidate preserves the reference solver options, existing gameplay coordinates and game save schema. The low-capacity heat update is a targeted shipping-code correction. The other research modes, local journals and synthetic orbits have explicit adoption gates. Supervisor review and merge remain pending.
