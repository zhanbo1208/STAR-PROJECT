# Body frames, regional forcing and explorer observations

These experiments extend the environment kernel at `501e34a571500a4502b29bcb23eb30a84d8b4d28`. Four synthetic orbits quantify the error introduced by holding the inertial stellar bearing fixed during one rotation. A navigation query measures the weather and optical depth between a pilot and the currently selected target. The ephemeris and the regional tile are opt-in consumers of an existing timestamp. Neither owns simulation time.

## Frame audit

| Data owner | Origin, coordinates and units | Conversion or consequence |
|---|---|---|
| Root `FSurveyBodyFrame` in `Source/StarProject/SurveyCoordinates.{h,cpp}` | Instantaneous system position in cm, linear velocity in cm/s, angular velocity in rad/s in system axes, unit local-to-system quaternion | For relative body-fixed position $r$ and velocity $u$, $x=C+Qr$ and $v=V+Qu+\omega\times Qr$. The inverse subtracts the transport velocity before unrotating. The API represents a frame at one instant and specifies no orbit. |
| Mission Guidance `SurveySystemCoordinates.cpp` | Fixed centres in m. In Meridian/Ferrum/Rime/Cinder order they are $(0,0,0)$, $(235,54,22)$, $(-370,132,75)$ and $(130,-192,-68)$ million m. Stored system flight is in m and m/s. | `LocalCm` subtracts $100C$. Axes remain aligned. Expedition IDs 0–3 map by planet name to root IDs 1–4. Expedition 254 is deep space. A raw enum cast crosses this boundary incorrectly. |
| Root journal and navigation | `FSurveyFix` stores unit radial direction plus height in cm **above the sampled terrain**. `Survey-01` resolves to Meridian. Navigation also resolves moving station transforms, a fixed orbital datum, port and player marks. | Decode through `Fix.Resolve()` or `TargetPosition()`, then convert into the live planet frame. Terrain height can differ from radius-based atmospheric datum height. A station destination and the fixed construction datum can represent different points at the same time. |
| Native Meridian weather and light | `MeridianLocalCm` applies the inverse placed planet transform without scale. The atmosphere uses a body-fixed sphere in cm with $+Z$ north. The root sky rotates its saved epoch direction through the authored period. | Surface normal $u=r/\lVert r\rVert$, east $e=(-u_y,u_x,0)/\mathrm{hypot}(u_x,u_y)$ away from a pole, north $u\times e$. At a pole choose an explicit tile axis. Local apparent solar hours can be undefined. Renderer receives the body-to-star direction. Directional light propagation is opposite that direction. |
| Experimental system | Fixed star at origin, inertial XY orbital plane and right-handed axes, km and km/s. Body-centred inertial axes are parallel to the system axes. | Translate by the ephemeris centre, then rotate by the inverse body orientation. Convert km to cm by $10^5$ before calling a root flight transform. A vector such as wind or stellar direction never receives a translation. |

### Circular ephemeris and scientific limits

`Source/StarProject/SurveyCircularEphemeris.h` accepts radius, circular orbital period, sidereal spin period, pole tilt, pole longitude and two epoch phases. Orbit longitude increases from +X toward +Y. With elapsed seconds $t$, orbital longitude $l=l_0+2\pi t/P_o$ gives $C=a(\cos l,\sin l,0)$ and $V=(2\pi a/P_o)(-\sin l,\cos l,0)$. Pole orientation and spin give $Q=R_z(\Omega)R_y(i)R_z(\theta)$. Relative to a site $r$ in body-fixed km the stellar bearing is the unit vector along $Q^T(-C)-r$. The caller chooses the epoch. Modulo reduction precedes trigonometric evaluation. Reconstruct both position and velocity at the same timestamp.

The authored spin hours come from `GetPlanet`. Orbital radii of 90–141 million km, orbital periods of 180–303 days and tilts of 12–69 degrees are synthetic sensitivity inputs. Radius and period are independent geometry inputs. No common stellar mass was fitted and these four scenarios do not constitute a self-consistent dynamical system. A circular path provides no eccentricity-driven irradiance change. For aligned prograde rotation the solar period is $1/|1/P_s-1/P_o|$. Counter-aligned poles add the two frequencies. With obliquity, successive apparent solar transits may vary.

A Python quaternion composition, inverse rotation and decimal phase reduction independently verify 24 frames including negative time, the configured clock limit minus 1.25 s and off-centre observers. Maximum differences were $2.98\times10^{-8}$ km in centre position, $7.33\times10^{-15}$ km/s in centre velocity, and $8.68\times10^{-16}$ in site direction vector norm. The C++ cases also exercise synchronous rotation, retrograde rotation, invalid periods and the undefined direction at the stellar centre. `StarProject.Atmosphere.ExplorerFrame` compares the native body-frame transform and surface-point velocity against finite differences. Consult the phase acceptance ledger for the status of the native tests. [Frame data](frames.csv) · [Frame semantics reference](https://naif.jpl.nasa.gov/pub/naif/toolkit_docs/C/req/frames.html)

### How much forcing changes over one rotation

Eight paired integrations start with identical weather, surface parameters and initial stellar bearing. Each pair uses the production kernel at 74 cells, 15 s steps, and identical constant flux. One member uses current `SunAt`, the other samples the moving stellar direction at each midpoint. For each planet the table gives the maximum over starting orbital phases 0 and 0.5. RMS refers to equal-area cells at the last step.

| World | Stellar separation (deg) | Ground RMS (K) | Air RMS (K) |
|---|---:|---:|---:|
| Meridian | 2.417 | 0.4233 | 0.00235 |
| Ferrum | 1.290 | 0.5167 | 0.0211 |
| Rime | 2.519 | 0.0695 | 0.000964 |
| Cinder | 1.634 | 0.7788 | 0.6915 |

Angle separation matched the independent orbital phase increment to $10^{-12}$ radians. Maximum relative inventory residual at the endpoint was $1.94\times10^{-15}$. The thin Cinder atmosphere responded more strongly than the other fictional profiles during these trials. At 60°N, Ferrum receives zero positive projected irradiance during its sampled winter rotation and an average cosine of 0.4434 during its summer rotation. Rime's moving-source winter mean changes from 0.1096 to 0.1003. These runs isolate short-term forcing sensitivity. Their duration and coarse mesh do not establish seasonal equilibrium. [Paired forcing](forcing.csv)

## Explorer sampling

In a running Meridian game select a navigation destination and execute `Star.Environment.ObserveTarget`. This one-shot diagnostic reports the selected target, completed simulated seconds, chord distance, endpoint temperature and static pressure, signed wind toward the target and toward the observer's right, and the direct 550 nm transmission or datum crossing. The C++ entry point is `ObserveSurveyLeg` in `Source/StarProject/SurveyExplorerQuery.h`. It samples the subsystem twice and requests one integrated optical segment. It runs on the game thread and rejects mismatched timestamps and invalid sampled paths before assigning the output. The wind projections use the observer’s surface tangent basis. A radial or zero-length leg has no horizontal bearing.

A terrain fix and the current station position resolve through the same navigation code used during flight. The chord is a sight line through a spherically clipped atmosphere. Terrain ridges, clouds, station geometry and multiple scattering are outside its model. `BelowDatum` suppresses transmission, including in below-datum basins. Endpoint pressure is an exterior measurement. A zero-pressure sample has no modeled gas temperature. The CSV retains the kernel’s zero sentinel in that case; the console reports the vacuum state explicitly. The visibility observation supplies no steering, collision or hazard decision.

The host cases sample four actual weather globes at initialization and after 120 steps. Each uses a 10 km prospect sight line, a radial ascent to 20 km, a datum-crossing diameter and a 10 km vacuum chord. Reverse-path reciprocity, signed wind axes and analytic radial optical depths are checked. After 1,800 s the prospect transmissions were 0.7134, 0.2806, 0.9060 and 0.9840 in profile order; vacuum transmission was 1. These reference scenarios use constructed equatorial endpoints. The native command instead resolves the pilot's real selected target. [32 observations](legs.csv)

## Regional rendering input

Call `SampleRegionalForcing` in `Source/StarProject/SurveyRegionalQuery.h` with explicit body ID, centre direction, transverse axis hint, altitude in m, and patch half-width in degrees (0.01–30). It returns a 5×5 tangent-plane patch tagged with body, datum altitude and completed weather time. Node directions are normalized $u+x e+y n$, where $e$ is the tangent projection of the hint, $n=u\times e$, and each coordinate ranges over $\pm\tan(\alpha)$. At a pole, the hint selects a meridian. Bilinear reads return body-space wind in m/s, air temperature in K, the suspended mineral **column** in kg/m², and regional haze excess in m⁻¹. Wind is projected back onto the sample tangent. Omit a local contribution if the global presentation already includes it. The haze coefficient can drive a local site material once; the mineral column is scientific input and does not directly specify optical extinction.

Build on the game thread when the completed weather step, location, body, height or native optical scaling changes. Invalidate cached tiles on load even if a timestamp repeats. `Read` rejects directions outside this patch. Fetch another tile or query the authoritative point there. A paused, held field imparts no displacement by itself. Existing saved global cloud displacement remains authoritative. The material owner can choose local visualization after runtime checks of compositing, pause and restore.

On the host, three sites (antimeridian, north pole and southern midlatitude), four planets, two widths, 100 held-out samples per patch and 31 timing repetitions compare resampling with direct kernel queries. All patches contain 25 nodes (1,288 bytes in the host ABI). Max interior velocity error was 0.0382 m/s at 3° half-width and 0.702 m/s at 15°. Max air errors were 0.0374 K and 0.450 K. Peak magnitude of the residual radial velocity was $8.89\times10^{-16}$ m/s. Across the case medians, tile construction took 9.1–15.8 µs, interpolation 35–55 ns and direct scientific sampling 327–609 ns. See the CSV for per-case p95, dust and haze errors. The wider tile loses accuracy in sharp features. Test a narrower patch before assigning visual thresholds. This CPU benchmark excludes Unreal, GPU uploads and material cost. [Tile evidence](tiles.csv)

## Reproduction and integration gates

From the repository root, with a C++20 GCC-compatible compiler on PATH, run:

```text
python Tools/WeatherValidation/Explorer/run.py <output-directory>
```

The experiment was built with MSYS2 UCRT64 GCC 16.2.0 and Python 3.13.5. Set `CXX` to the compiler if it is not named `c++`. The script builds the checked-out production weather and atmospheric sources and regenerates all four CSV files. Benchmarks vary with system load. Native tests are `StarProject.Atmosphere.ExplorerFrame` and `StarProject.Atmosphere.ExplorerLeg`; the latter checks the native tile and navigation sampling adapter on all four bodies.

Before enabling moving physics frames, select one star-centred epoch, consistent stellar mass/orbital elements and approved orientations. Add frame IDs, units and epoch versions to persisted inertial flight state. Translate old Meridian surface fixes through the terrain model without applying a second rotation. Reconcile the fixed expedition centres, navigation interception and station orbit against the same frame provider. Stage fixtures for a moving target, deep-space restart and surface return; compare position **and velocity** at identical timestamps before changing root actors. Current source keeps the reference environment behind the original `SunAt` and exposes experimental illumination to explicit callers only.
