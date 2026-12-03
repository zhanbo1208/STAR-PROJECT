# Dynamic planetary environments

The root Unreal project now obtains the time of day, incident light and local environmental readings from a synchronous world subsystem. Its four independently evolving fields use the same compiled C++ kernel as the expedition under `Playtests/MissionGuidance`. Each executable owns its world state. Meridian is the root project's playable surface. The other three fields advance even when no renderer is viewing them.

![Four planets sampled at their weather-cell centres after their respective first rotation](EnvironmentValidation/one_rotation.png)

The columns show surface temperature, horizontal wind speed and suspended mineral mass at the datum. The times differ by planet because the comparison is at one local day. Each panel has its own colour scale. Recreate the plot and its full sample table with `python3 Tools/WeatherValidation/map.py output/weather-maps`.

## From simulation time to a player observation

1. `UPlanetEnvironmentSubsystem` accepts game time. The fixed-step clock applies the selected rate and carries pending time across frames. All worlds receive the same completed timestamps; independent rotation periods determine their solar phases.
2. Each globe updates two thermal reservoirs, the dry atmospheric species, suspended and surface dust, ground-phase inventories, and a tangent wind at each cell. Neighboring cells exchange flux across common faces. The terrain mesh is independent of the weather grid.
3. A position query takes a permanent body ID and a body-relative position in cm. Altitude refers to the datum, so flight instruments and landing-gear clearance continue to answer different questions. The analytic column remains available at every position where the dynamic column can be queried.
4. The root sky consumes stellar direction and area-mean dust. The V instrument consumes the regional sample. A developer can use `Star.Environment.Rate 120` to accelerate, `0` to pause, or `1` for normal time. The active planet, pilot, station and navigation coordinates stay in their established local frame.
5. The root journal snapshots all worlds, integer step index, remaining time, rate and cloud displacement. Legacy root saves initialize the environment at its authored epoch. The independent expedition can still use its own saves.

The profile inputs in [FourPlanetSystem.md](FourPlanetSystem.md) specify fictional radii, density, mean climate, inventories and rotation. Energy input is calibrated to the reference surface temperature. The star and its apparent motion supply illumination geometry. A consistent stellar luminosity and time-dependent Keplerian ephemeris would require new world-building inputs. The current clock uses a fixed inertial stellar direction and a rigid body-frame rotation. It leaves the orbital station's construction datum and existing quantum routes intact.

[Physical and numerical methods](AtmosphereNumericalMethods.md) · [Renderer interface, units and validity](AtmosphereRenderingInterface.md) · [Checkpoint schema](AtmosphereCheckpoints.md) · [Numerical verification](AtmosphereValidation.md) · [Acceptance and continuation](AtmosphereDevelopmentHandoff.md)
