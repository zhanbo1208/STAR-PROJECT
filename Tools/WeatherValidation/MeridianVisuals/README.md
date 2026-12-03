# Meridian cloud consumer integration

The shipping environment remains on its existing sky and cloud assets. This isolated integration binds Claude's authored Meridian component and material from [PR 10](https://github.com/zhanbo1208/STAR-PROJECT/pull/10) at `ec7904283bb7a7c71fc7a1b28ab175e3182624c3` to the engineering subsystem. The fork's material, volume texture and noise atlas retain their original Git LFS SHA-256 identities. The preparation command verifies all three payloads before changing the integration checkout.

From the engineering repository in PowerShell:

```powershell
git fetch origin refs/pull/10/head:refs/remotes/origin/meridian-visual-review
git worktree add --detach ../star-visual-author ec7904283bb7a7c71fc7a1b28ab175e3182624c3
git -C ../star-visual-author lfs pull --include="Content/Survey/Atmosphere/**"
git worktree add --detach ../star-visual-integrated HEAD
python Tools/WeatherValidation/MeridianVisuals/Prepare.py --visual ../star-visual-author --project ../star-visual-integrated --apply
git -C ../star-visual-integrated lfs pull --include="Content/**"
Push-Location ../star-visual-integrated
python Tools/WeatherValidation/WindowsAcceptance.py --engine "C:/Program Files/Epic Games/UE_5.8"
Pop-Location
```

Omit `--apply` to verify all selected sources, payloads and patch hunks in a temporary directory. The input engineering checkout can then be the current directory. With `--apply`, use a separate engineering worktree. Local edits to the four affected engineering files or a previously installed overlay cause a preflight failure.

## Physical ownership

The global deck reads absolute solver time, accumulated drift and mean mineral burden through `MeridianCloudForcing()`. At a fixed simulation instant, changing the view, reapplying a preset or ticking the appearance repeatedly gives the same forcing. The effective coverage and in-cloud extinction use the immutable preset strengths as inputs. Light direction is transformed into the material's body frame. The authored shader still samples the negative displacement. Only the solver writes global Mie extinction.

Each fog site's input is the positive local aerosol extinction excess, sampled in body-fixed centimetres at the authored height above local terrain. The site weight scales that value before it is clamped to [0, 0.002] per metre. A missing provider or failed local query leaves the site transparent. The global deck holds its last physical motion sample if the subsystem is unavailable. The placement code never advances the environment. Cloud shadows, albedo, erosion, scattering and the cloud pattern remain artistic settings. Finite-ray direct transmission remains a dimensionless diagnostic.

The isolated candidate adds the authored cloud folder to cooking. Its basin traversal asserts the actual base material is `M_MeridianCloud`. The visual tests inspect the material and volume texture, confirm preset switches preserve the global sky, sample actual regional haze at the two site floors, and exercise the save, accelerated clock, pause and restore against the subsystem. The launcher retains the engineering branch's independent process-restart and city-route checks. A successful build alone cannot establish any of those runtime outcomes.

## Orbital visual fork

[PR 9](https://github.com/zhanbo1208/STAR-PROJECT/pull/9) at `4fd5ff93daaf8d87e2089d1d9c331cdf9266e9a5` remains a separate draft. Its near-surface cloud layer uses the same volume component as PR 10 with a different geometry. This overlay selects PR 10's 3–7 km deck on Meridian and leaves the fork's gallery unmodified. The [optional orbital gallery integration](../OrbitGallery/README.md) connects the gallery's own material to the physical per-body light, global mean aerosol and absolute saved time. Its generator still needs to produce two real assets in a functioning editor session. The physical snapshot and coefficient/beam units are documented in [AtmosphereRenderingInterface.md](../../../Docs/AtmosphereRenderingInterface.md).
