# Sampling the planetary environment

The root game's `UPlanetEnvironmentSubsystem` owns the clock, four weather fields and global sky adapter. Query it on the game thread. `Sample` returns a detached value and has no rendering side effects. It returns false and clears the output for an unknown body ID, a non-finite position or the exact body centre. Valid IDs are `ESurveyBodyId::{Meridian,Ferrum,Rime,Cinder}`. Obtain an existing ID from navigation or use the explicit profile mapping `BodyAtProfile`. The permanent IDs differ from atmosphere-array indices.

```cpp
#include "Engine/World.h"
#include "PlanetEnvironmentSubsystem.h"

auto* Env = GetWorld()->GetSubsystem<UPlanetEnvironmentSubsystem>();
FSurveyEnvironmentSample S;
if (Env && Env->Sample(ESurveyBodyId::Meridian, Env->MeridianLocalCm(WorldPositionCm), S))
{
    // Atmosphere instrument or a regional presentation object, game thread.
    const double TenKmTransmission = S.Optics.GreenTransmission(10.);
}
```

For another body, supply its centre-relative, body-fixed position in cm. A world-space position from Meridian cannot be reused on Ferrum. Where a flight state is available, use its existing `FSurveyBodyFrame::ToLocal` conversion first. Meridian's native map uses its placed planet's rigid transform and a unit scale. Root gameplay still places the station above its existing fixed construction datum.

## Sample contract

| Field | Units, range and frame | Sampling and interpretation |
|---|---|---|
| `Body`, `RadiusKm`, `LocalCm`, `HeightM` | Stable ID, positive km, centimetre body vector, signed metres | Geometric datum altitude, independent of terrain clearance. Below-datum gas sampling is bounded at −1% radius. |
| `Seconds`, `WeatherSeconds` | Game-environment seconds from the saved epoch | Sun follows continuous clock phase. Columns reflect the latest completed 15 s step. During catch-up sunlight leads fields by at most one step. Set `Star.Environment.Rate 0` to freeze, `1` for normal speed. |
| `SunDirection`, `Solar` | Unit body vector pointing toward the star; elevation −90°…90°, azimuth clockwise from north 0°…360°, local solar hour 0…24 | Positive eastern hour angle is after local noon. At a pole, ignore local solar hour and azimuth. At zenith or nadir, ignore azimuth. Use the validity flags. Local solar hours divide each planet's own day into 24 equal parts. |
| `Equilibrium` | Reference pressure Pa, temperature K, density kg/m³, gravity m/s², scale height m, east/north wind m/s | Analytic equilibrium at latitude and altitude. Preserves the existing dry-column physics and gameplay calibration, including locker and flight logic. |
| `Weather` | Pressure Pa, air and ground K, density kg/m³, gravity m/s²; wind in m/s as a tangent vector in body axes | Independent per-body evolved fields. Spatial interpolation blends neighbouring column observations. Pressure is reconstructed using local mixture and thermal perturbations in hydrostatic balance. Temperature and wind use the reference stratification and height-dependent wind weighting. Ground temperature is a column quantity available from orbit. Gas pressure, density, air temperature and wind fall to zero at the solver's vacuum cutoff; gravity remains available. |
| `Weather.DustDepth`, `PlanetMeanDustDepth`, `AerosolKgM2` | Local and global mean dimensionless vertical optical depths; suspended mass kg/m², all nonnegative | Column diagnostics, available at every altitude. An area mean is computed once per batch of climate steps. Conversion uses the solver's mineral mass-extinction coefficient. |
| `Optics` | Local Rayleigh RGB and aerosol extinction /km; gas and dust exponential scale heights km | The established optical atmosphere plus the regional column dust profile. Meridian's authored dust multiplier is retained: NativeDustScale equals the map's DustOpticalDepth divided by the physical design depth, and is one on other planets. It scales HUD and sky optical coefficients without changing model mass. This optical approximation uses a fixed molecular profile and its own finite upper cutoff. `GreenTransmission(d)` returns 0–1 for a local horizontal path of d km. |
| `GreenExtinctionPerKm`, `VisibilityKm` | Nonnegative /km; positive km or an unset optional | Total molecular and aerosol extinction at 550 nm. The local 2% contrast distance is −ln(0.02)/extinction. Zero extinction yields an unbounded distance. Terrain obstruction and cloud occlusion are outside this instrument. |
| `RegionalHazeExcessPerM` | Nonnegative local aerosol extinction /m | Positive excess of local dust over the area-mean dust, converted through the same vertical profile. Zero in cleaner regions and above the optical layer. This additional haze channel can darken locally; rendering a clearing requires a regional volume capable of replacing the mean. |
| `CloudBaseKm`, `CloudTopKm`, `CoverageProxy`, `CloudDensityMultiplier` | Datum km; coverage 0–1, density multiplier 0–4 | Meridian's authored layer spans 3–7 km. With r = local column dust depth / design dust depth, coverage = r/(1+r), multiplier = min(r,4). The proxy describes mineral aerosol appearance. No airborne water inventory or droplet microphysics has been prescribed. The other planets have zero authored cloud-layer values. Layer metadata stays available when sampling from orbit. |

The V instrument uses the snapshot for local wind, thermodynamics and optical range. Its four-body transmission comparison samples the same latitude, longitude and datum height on each body. Thermodynamic readings represent the latest completed solver step. For close-ups a renderer may interpolate its local visual parameters on the game thread. Never feed interpolated appearance back into the solver. After a load, discard visual history and read the restored state.

## Direct transmission along a finite ray

`SampleGreenPath(Body, StartLocalCm, EndLocalCm, Panels)` returns green optical depth and direct-beam transmission at 550 nm. Supply both endpoints in centimetres in the same body-fixed frame. This synchronous game-thread query clips the straight segment to the body's optical shell and integrates the sampled regional aerosol and molecular extinction along it. Read `Transmission` only when `Status == SurveyAtmosphere::EGreenPathStatus::Integrated`. A path through vacuum then returns one. `BelowDatum` marks a segment entering the reference sphere, including any below-datum basin. Terrain intersection, multiple scattering and cloud opacity require separate rendering inputs.

The default is 32 panels (64 extinction samples on a nonempty segment). The accepted range is 1–512. Cost scales with panel count, so use the call for selected rays. Compare doubled panel counts when a plume or steep near-surface gradient needs higher accuracy. The [optical-path benchmark](EnvironmentValidation/OpticalPaths.md) reports errors and the same geometry cases available on the host.

## Native renderer

`BindMeridianSky` captures the placed star's initial bearing and distance on first binding. The restored environment uses its saved epoch bearing when available. The subsystem moves the existing photosphere actor around the body, points its directional light back along that axis, and applies the rotational phase to the distant star field. The native Sky Atmosphere uses the same directional light. The fixed distant-source approximation gives the same stellar direction to every cell; the finite-radius mesh retains its original distance and some perspective parallax for off-centre observers. Other bodies use the same epoch stellar bearing with independent rotation periods until orbital ephemerides exist.

`ASurveyPlanet::ApplyMeanAerosol` scales the native Mie coefficients by Meridian's global mean suspended column relative to its design column. The map's authored base optical depth remains an independent visual control. The mean is recomputed after a climate update or restore. Sampling near a particular camera cannot change the planet-wide sky. This is the working renderer integration in the root engineering branch; the cloud shader and artistic strengths remain as authored.

## Claude's PR #10

[PR #10](https://github.com/zhanbo1208/STAR-PROJECT/pull/10) at `ec79042` uses a single cloud material and individual haze sites. At `AtmosphereVisuals.cpp:325` the site floor is `Dir * (SurveyTerrain::GroundRadius(Dir) + Site.FloorKm * 1.e5)` in body-local centimetres. Its implementation measures `FloorKm` above local terrain, despite the datum wording in the header. Compute that floor before the visibility check and call `Sample(Meridian, Floor, S)` there. Use the successful sample’s `RegionalHazeExcessPerM` for the site's coefficient, applying the site's artistic weight and the configured [0,.002]/m range. The global sky already contains the mean aerosol. A full regional aerosol coefficient added again at each site would count that mean twice.

For the global deck, include `SurveyAtmosphereVisualBridge.h` from PR #10's `AtmosphereVisuals.cpp`. Inside the visual component's normal tick, replace `Advance(Dt)` with:

```cpp
if (const auto* Environment = GetWorld()->GetSubsystem<UPlanetEnvironmentSubsystem>())
{
    ApplyEnvironmentToMeridianClouds(*Environment, AuthoredPreset, State, WindKm, EvolutionPhase);
}
Apply();
```

Here `AuthoredPreset` is a stable copy of the designer's state captured at BeginPlay and on explicit preset changes. For the stock PR's authored presets, `AtmosphereVisuals::MakePreset(GetPreset())` also works. The typed bridge names the PR's exact state type. Include it only in a checkout containing `AtmosphereVisuals.h`. The numerical mapping in `SurveyCloudForcing.h` compiles independently. The local test checked the mapping against the extracted state declaration at `ec79042` with engine primitives stubbed. UHT and linked component execution still require the integrated UE build.

The subsystem samples wind 5 km above a fixed body-frame anchor (unit direction proportional to 0.89, 0.42, −0.17). It integrates the tangent velocity in body axes once per 15 s step and stores the resulting displacement in km in the checkpoint. Within a step it uses the current anchor wind to advance smoothly; clock rate zero freezes both the displacement and phase. This is a single authored pattern advecting with one anchor wind. Regional wind shear would require a body-space flow map.

The bridge sets base, top, east/north wind, cloud texture displacement, absolute evolution phase and area-mean dust-driven cloud coverage/extinction. It scales the supplied authored coefficients each time. Per-position `CoverageProxy`, `CloudDensityMultiplier` and `RegionalHazeExcessPerM` remain available for regional materials. Keep the root adapter in sole control of global Mie scales by disabling #10's Mie setter and restoration while the provider is active.

The root branch does not install the material from #9 or #10. A #10 integration build must cook `/Game/Survey/Atmosphere` and verify the cooked material and noise on Windows.

## Visual-branch integration checks

Read-only merge trials against environment commits `6fd87cb` and `d05d209` returned the same conflicts. [PR #10](https://github.com/zhanbo1208/STAR-PROJECT/pull/10) was at `ec79042`. [PR #9](https://github.com/zhanbo1208/STAR-PROJECT/pull/9) was at `4fd5ff9`.

| Location on the visual revision | Integration action |
|---|---|
| #10 `SurveyWorld.cpp` include block | Keep both the environment subsystem and visual component includes. In `AtmosphereVisuals.cpp:229`, feed the authoritative forcing into the existing component's tick. Retain the sign change for `Wind` at line 290. Guard the global Mie setters at lines 307–308 and restoration at lines 185–188 while the subsystem owns them. |
| #9 `SurveyWorld.cpp:83` and `PlanetProxyComponent.cpp:76` | #9 authors a −0.45 to 8 km Meridian volume. #10 uses the same component for its 3–7 km deck. Resolve the include block and choose the intended visual owner for that geometry. The orbital material's `Optical.A` is a local extinction amplitude multiplied by radius. Its separate `Weather` input carries authored layer opacity and motion. |
| #9 `SurveyWorld.cpp:313` and `PlanetProxyComponent.cpp:133` | Proxy illumination is initialized once from the star actor. For a time-dependent proxy, map its profile ID to the existing body ID and update the material’s stellar direction from the matching planet at the current time, transformed into the shader’s expected axes. The authored gallery offsets supply placement. |
| #9 `Config/DefaultGame.ini` | Preserve both cook directories for `/Game/Survey/Volcanic` and `/Game/Survey/Orbit`. When #10 is included, also cook its dynamically loaded `/Game/Survey/Atmosphere/M_MeridianCloud` and its referenced textures. |

Neither visual branch has a material input for a whole-segment transmission. Use `SampleGreenPath` to compare the direct 550 nm beam on a selected body-fixed ray with a matching rendering diagnostic. Its dimensionless result already includes molecular and mineral extinction. Feeding it into `HazeExtinctionPerM`, `CloudExtinctionPerM` or `Optical.A` would change the units or count attenuation twice. Engine fog, cloud scattering and tone mapping also affect final pixel brightness.

## Engine validation

The UE test `StarProject.Atmosphere.EnvironmentRuntime` covers world ownership, invalid queries, four polar samples, optical range, vacuum, pause, and disk/light agreement with sampled solar direction on the actual map. It restores the prior environment when finished. Local standalone results and the Windows validation status are recorded in [AtmosphereValidation.md](AtmosphereValidation.md).
