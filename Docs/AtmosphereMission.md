# STAR-PROJECT — Autonomous Extended Research and Engineering Mission

## MASTER GOAL

Design, implement, validate, optimize, and integrate a physically informed, dynamic, scalable, multi-planet atmospheric and environmental simulation engine into STAR-PROJECT.

Transform the project's existing equilibrium atmospheric models into a persistent, time-dependent planetary environment capable of supporting planetary rotation, coherent day-night cycles, evolving thermal fields, atmospheric circulation, aerosol transport, regional weather, atmospheric visibility, and future weather-driven rendering.

The final architecture must be capable of supporting four independently evolving planetary environments and must provide a reliable foundation for future seamless planetary and interplanetary exploration.

This is an extended autonomous research and engineering assignment. It is not a request for a proposal, a preliminary design document, a literature review alone, or a superficial demonstration.

Your objective is to achieve the maximum amount of scientifically meaningful, technically sound, tested, and integrated development progress possible within the available execution environment and resource budget.

---

## 1. Project Context

Project: STAR-PROJECT (远星)

Repository:

https://github.com/zhanbo1208/STAR-PROJECT

STAR-PROJECT is a planetary-scale, Unreal Engine-based, open-world space exploration game inspired by the scale, freedom, and environmental immersion of Star Citizen and No Man's Sky.

The long-term objective is to construct one stellar system containing:

- One central star.
- Four fully explorable planets.
- Planetary surfaces with realistic large-scale curvature.
- One major city on each planet.
- Remote geological and mining facilities.
- Space stations and orbital infrastructure.
- Seamless surface-to-space exploration.
- Persistent navigation and gameplay state.
- Physically differentiated natural environments.

The project must eventually allow players to explore arbitrary planetary surface coordinates and arbitrary accessible locations in space, rather than restricting exploration to disconnected predetermined levels.

The project already contains significant work on Meridian's terrain, city, transportation network, spacecraft, orbital station, docking, navigation, atmospheric rendering, and geological interactions.

The latest repository commit observed when preparing this assignment was:

`c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`

This commit integrates a standalone interactive system atlas.

Other recent developments include orbital docking, revised spacecraft controls, mission guidance, urban architecture, transportation improvements, and volcanic terrain materials.

Verify the actual current repository state before beginning. Do not assume that the above commit remains the latest upstream main.

---

## 2. Your Role and Collaboration Boundaries

You are Codex, the primary systems engineer and integration lead for STAR-PROJECT.

Your established responsibilities include:

- Shared system architecture.
- Mathematical and physical modeling.
- Numerical algorithms.
- Celestial mechanics.
- Planetary coordinate systems.
- Runtime functionality.
- Cross-system integration.
- Save and checkpoint compatibility.
- Engine-level debugging.
- Performance engineering.
- Windows build verification.
- Full-project regression testing.

Claude Code is independently responsible for visual direction and player-facing environmental experiences, including atmospheric materials, cloud appearance, environmental lighting, visual effects, procedural art assets, and visual quality.

Maintain this division of responsibilities.

Your assignment is to develop the authoritative environmental simulation and its integration interfaces.

Do not independently redesign Claude's atmospheric materials, cloud artistic direction, city architecture, or other visual assets unless a minimal technical adjustment is necessary for system integration.

Provide Claude with a stable, documented, physically meaningful data interface through which the rendering systems can consume environmental simulation results.

Do not create duplicate systems or competing sources of environmental truth.

---

## 3. Autonomous Execution Protocol

The project owner may be unavailable during this development session.

Proceed independently with ordinary technical decisions that fall within the authorized project scope.

Do not repeatedly interrupt the owner with questions about implementation details that can reasonably be resolved through repository inspection, scientific reasoning, experimentation, or reversible engineering decisions.

When facing uncertainty:

1. Inspect the relevant implementation.
2. Identify the available evidence.
3. Research reliable technical or scientific sources if needed and accessible.
4. Compare feasible approaches.
5. Select a justified implementation.
6. Test the implementation.
7. Record important assumptions and limitations.

If an implementation fails, investigate the cause, modify the approach, and test again.

Do not treat the first unsuccessful attempt as the end of the assignment.

If a dependency, permission, engine installation, or external resource is unavailable, continue with independent work rather than abandoning the entire mission.

Use bounded experiments, timeouts, checkpoint commits, and reproducible test procedures.

Do not deliberately consume resources merely to prolong the session. Measure progress through completed functionality, validated results, resolved technical problems, and reusable engineering infrastructure.

Once the minimum deliverables are complete, proceed to the advanced and stretch objectives described later in this assignment.

---

## 4. Phase 0 — Comprehensive Repository and Runtime Audit

Before implementing new systems, establish the current technical baseline.

Read:

- `AGENTS.md`
- `.agents/skills/star-project-dev/SKILL.md`
- Relevant project skill references.
- `README.md`
- `Docs/FourPlanetSystem.md`
- Existing atmospheric source files.
- Celestial coordinate and body-frame implementations.
- Save and checkpoint code.
- Flight instruments.
- Planetary scene initialization.
- Recent orbital station and spacecraft integration changes.
- Existing automation tests and build scripts.

Inspect all relevant local and remote development branches.

Determine:

- The latest upstream main commit.
- Existing uncommitted local work.
- Which systems are already implemented.
- Which systems are partially implemented.
- Which systems remain conceptual.
- Which files are actively owned by other contributors.
- Which recent changes may affect the proposed atmospheric architecture.

Use a clean development branch or separate worktree where appropriate.

Preserve all existing owner modifications.

Do not perform destructive resets, indiscriminate cleaning, force pushes, or unauthorized branch rewrites.

Record the exact starting commit and working environment.

Verify Git LFS availability, Unreal Engine installation, compiler toolchain, and existing build configuration.

Establish a baseline for relevant automated tests and record any failures that already exist before your changes.

Pay particular attention to recent changes in spacecraft controls, cruise-speed limits, landing behavior, orbital docking, and mission guidance. Older atmospheric traversal tests may contain assumptions that are no longer valid.

Do not revert newer gameplay functionality merely to make outdated tests pass.

---

## 5. Phase 1 — Scientific Research and Model Selection

Conduct a technically rigorous investigation into computationally efficient planetary atmosphere and weather simulation.

Research the relevant mathematical and physical foundations, including:

### Planetary Atmospheric Structure

- Hydrostatic equilibrium.
- Ideal-gas mixtures.
- Atmospheric scale height.
- Altitude-dependent gravity.
- Adiabatic and subadiabatic temperature lapse rates.
- Geopotential coordinates.
- Atmospheric density and pressure variation.
- Optical extinction.
- Rayleigh scattering.
- Aerosol scattering and absorption.

### Planetary Thermal Evolution

- Solar incidence geometry.
- Surface energy balance.
- Thermal inertia.
- Effective heat capacity.
- Radiative cooling.
- Horizontal heat redistribution.
- Day-night temperature differences.
- Latitudinal thermal gradients.

### Atmospheric Dynamics

- Horizontal momentum equations.
- Pressure-gradient acceleration.
- Coriolis acceleration.
- Rotating spherical reference frames.
- Rayleigh drag.
- Atmospheric diffusion.
- Geostrophic approximations and their limitations.
- Simplified dry atmospheric circulation.
- Terrain-induced forcing.

### Numerical Methods

- Finite-volume methods.
- Finite-difference methods.
- Spherical grid discretization.
- Conservative tracer transport.
- Stable time integration.
- CFL stability conditions.
- Positivity preservation.
- Numerical diffusion.
- Grid convergence.
- Error estimation.
- Deterministic simulation.

Investigate whether a reduced atmospheric model, such as a vertically averaged circulation model, a shallow-layer approximation, or a thermally forced horizontal transport model, is appropriate for this project's current scale.

Do not begin with a fully resolved three-dimensional compressible fluid solver unless compelling evidence establishes that it is necessary and computationally feasible.

The preferred result is a mathematically defensible reduced-order model that produces meaningful atmospheric behavior while remaining practical for a real-time game.

Compare candidate architectures and select the one that offers the best combination of physical credibility, numerical stability, computational efficiency, scalability, and future extensibility.

Document the reasoning and cite reliable scientific references actually consulted.

Research must lead to implementation. Do not spend the entire session producing research notes without executable results.

---

## 6. Phase 2 — Preserve and Extend the Existing Atmospheric Physics

The current implementation includes four planetary profiles.

Inspect and preserve the existing `SurveyAtmosphereModel` functionality.

The established profiles currently include approximately:

| Parameter | Meridian | Ferrum | Rime | Cinder |
|---|---:|---:|---:|---:|
| Radius (km) | 1500 | 4900 | 2200 | 3400 |
| Bulk density (kg/m³) | 5050 | 5550 | 2600 | 3550 |
| Reference temperature (K) | 252 | 310 | 126 | 278 |
| Reference gravity (m/s²) | 2.12 | 7.60 | 1.60 | 3.37 |
| Datum pressure (kPa) | 29.89 | 7.95 | 15.94 | 0.0895 |
| Rotation period (hours) | 29 | 19 | 44 | 33 |
| Baseline aerosol optical depth | 0.075 | 0.120 | 0.015 | 0.003 |

Meridian, Ferrum, and Cinder have predominantly carbon-dioxide atmospheres. Rime has a predominantly nitrogen atmosphere.

Verify these values against current source code.

Treat them as existing fictional planetary design inputs and associated model outputs.

Do not arbitrarily modify planetary radii, gravity, gas composition, pressure, or atmospheric inventory.

Maintain a clear separation between:

- Equilibrium atmospheric structure.
- Dynamic weather perturbations.
- Numerical approximations.
- Artistic rendering parameters.

The existing equilibrium model should remain available as a validated baseline and fallback.

Investigate the existing hydrostatic solution for:

- Numerical accuracy.
- Behavior at negative datum altitudes.
- High-altitude behavior.
- Continuity between atmospheric layers.
- Dependence on latitude.
- Vacuum transitions.
- Consistency between pressure, density, and temperature.
- Agreement between the physical atmosphere and the optical approximation.

Correct demonstrated technical errors only when supported by tests and documented reasoning.

Preserve existing atmospheric interactions, including the geological sample-locker pressure behavior.

---

## 7. Phase 3 — Unified Planetary Environment Clock

Implement an authoritative environment-time system.

This system should provide:

- A stable simulation timestamp.
- Deterministic advancement of time.
- Independent planetary rotation periods.
- Planetary orientation.
- Local solar time.
- Solar elevation and azimuth.
- Day-night transitions.
- Controlled time acceleration.
- Pause and resume behavior.
- Reproducible test scenarios.
- Future compatibility with planetary orbital motion.

Use the existing celestial body identifiers and double-precision coordinate infrastructure where appropriate.

Avoid introducing another independent coordinate framework.

The environment clock must not depend on rendering frame rate.

Use numerically robust time representations suitable for long-running simulation.

Distinguish sidereal rotation from solar time when orbital motion becomes relevant.

Where the current system uses fixed stellar positions or simplified celestial mechanics, implement a coherent approximation and document the limitation.

Do not rotate enormous planetary meshes, city geometry, spacecraft, or orbital infrastructure indiscriminately if a mathematically equivalent reference-frame representation is safer.

Maintain consistency between:

- The visible stellar position.
- Directional illumination.
- Atmospheric scattering.
- Planetary orientation.
- Surface-fixed locations.
- Orbital station coordinates.
- Navigation targets.

The current Meridian station is an authored construction reference rather than a fully validated dynamically orbiting body. Preserve its existing gameplay behavior.

If introducing planetary rotation exposes inconsistencies in station or spacecraft coordinate semantics, resolve the environmental integration conservatively and document the remaining orbital mechanics work.

Do not silently reinterpret saved positions or break current docking routes.

---

## 8. Phase 4 — Spherical Weather Grid Architecture

Design and implement an efficient global spherical weather-grid representation.

Investigate candidate discretizations including:

- Cubed-sphere grids.
- Icosahedral or geodesic grids.
- Approximately equal-area spherical grids.
- Latitude-longitude grids with explicit polar and cell-area treatment.

Select a representation that supports stable transport, interpolation, numerical operators, and efficient runtime sampling.

A cubed-sphere implementation may be especially attractive if it can reuse conceptual elements of the existing spherical terrain architecture, but do not force this choice if another method is demonstrably more appropriate.

The weather grid must remain independent of terrain mesh resolution.

### Required Capabilities

- Represent the entire planetary surface.
- Associate each cell with a planetary body identifier.
- Store cell geometry and area.
- Determine neighboring cells.
- Sample a weather field at arbitrary planetary coordinates.
- Handle grid-region boundaries.
- Handle poles without singular behavior.
- Convert local tangent vectors consistently.
- Support configurable resolution.
- Support deterministic initialization.
- Support future multiresolution or regional refinement.

Precompute reusable geometric quantities where appropriate.

Avoid excessive per-frame allocations.

Store scalar and vector fields efficiently.

For vector quantities crossing grid boundaries, ensure the physical vector is transformed correctly between local tangent frames.

Do not treat two unrelated local velocity components as globally interchangeable.

Implement verification cases for:

- Grid coverage.
- Neighbor connectivity.
- Cell-area totals.
- Coordinate round-trip accuracy.
- Cross-boundary interpolation.
- Polar stability.
- Vector continuity.
- Symmetric or constant-field preservation.

Document the selected grid representation and its computational complexity.

---

## 9. Phase 5 — Dynamic Planetary Thermal Model

Implement a time-dependent thermal model that evolves in response to local illumination and atmospheric processes.

A suitable starting framework is an effective energy balance:

\[
C\frac{\partial T}{\partial t}
=
Q_{\mathrm{absorbed}}
-
Q_{\mathrm{emitted}}
+
Q_{\mathrm{transport}}.
\]

Where:

- \(T\) represents an appropriate modeled temperature.
- \(C\) is an effective thermal capacity.
- \(Q_{\mathrm{absorbed}}\) describes incoming absorbed stellar energy.
- \(Q_{\mathrm{emitted}}\) describes effective radiative cooling.
- \(Q_{\mathrm{transport}}\) describes horizontal thermal redistribution.

Develop a physically motivated relationship between solar elevation and local heating.

Account for:

- Planetary rotation.
- Latitude.
- Local solar time.
- Thermal inertia.
- Nighttime cooling.
- Atmospheric or surface heat redistribution.
- Planet-specific thermal parameters.

Where justified, introduce separate effective surface and atmospheric temperature states.

For example, investigate a coupled surface-atmosphere energy-balance system with heat exchange between the two layers.

Do not assume that the fictional star's luminosity, planetary orbital distances, and existing temperatures have already been established as a self-consistent radiative equilibrium.

If necessary, use clearly documented effective forcing parameters calibrated to the existing reference temperatures.

Distinguish calibrated world-building assumptions from quantities derived directly from physical laws.

### Thermal Validation

Verify that:

- Daytime heating and nighttime cooling occur coherently.
- Temperature responds smoothly to changing solar illumination.
- Thermal inertia creates a meaningful response delay.
- The system remains stable during accelerated time.
- Temperature fields remain finite and physically meaningful.
- Uniform initial conditions behave consistently under uniform forcing.
- Different planets respond differently according to their parameters.

Run long-duration numerical experiments and inspect the resulting temperature distributions.

Generate diagnostic plots or data exports showing thermal evolution.

---

## 10. Phase 6 — Dynamic Atmospheric Circulation

Extend the existing steady-state atmospheric wind model into a time-dependent horizontal circulation model.

Investigate a reduced horizontal momentum equation of the general form:

\[
\frac{D\mathbf{u}}{Dt}
=
-\frac{1}{\rho}\nabla_h p
-
2\boldsymbol{\Omega}\times\mathbf{u}
-
\lambda\mathbf{u}
+
\mathbf{D}
+
\mathbf{F}.
\]

Where appropriate:

- \(\mathbf{u}\) is horizontal wind velocity.
- \(\rho\) is atmospheric density.
- \(p\) is pressure.
- \(\boldsymbol{\Omega}\) is planetary angular velocity.
- \(\lambda\) represents effective drag.
- \(\mathbf{D}\) represents diffusion or dissipation.
- \(\mathbf{F}\) represents additional physically motivated forcing.

Use a suitable tangent-space projection for horizontal motion on the sphere.

The exact reduced-order closure is your technical decision.

Prioritize a stable, validated implementation over unnecessary mathematical complexity.

The existing analytical steady-state wind field may serve as:

- An initialization state.
- A reference field.
- A fallback.
- A background circulation component.

Develop a defensible relationship between the evolving thermal state and the horizontal pressure-gradient forcing.

If pressure remains diagnostically prescribed rather than dynamically evolved, clearly document this limitation.

Do not claim to have implemented full atmospheric mass conservation unless atmospheric mass is explicitly represented and evolved consistently.

Handle:

- Equatorial behavior.
- Polar behavior.
- Planet-specific rotation rates.
- Grid-boundary vector transformations.
- Strong gradients.
- Numerical diffusion.
- Momentum stability.
- Large simulation time steps.

### Advanced Circulation Objectives

If the baseline circulation system is successfully validated, investigate progressively more sophisticated features:

- Thermal pressure anomalies.
- Flow advection.
- Latitude-dependent circulation.
- Large-scale rotating atmospheric structures.
- Terrain-dependent wind perturbations.
- Vertical weighting of wind velocity.
- Separate near-surface and upper-atmosphere wind fields.
- Conservative column-mass evolution.

Do not introduce unstable advanced features into the primary playable configuration.

Retain experimental capabilities behind isolated, documented options until sufficiently validated.

---

## 11. Phase 7 — Conservative Aerosol and Dust Transport

Implement a dynamic suspended-aerosol field.

This is one of the most important numerical deliverables because it directly connects atmospheric circulation to future environmental rendering.

Consider a transport equation such as:

\[
\frac{\partial q}{\partial t}
+
\nabla_h\cdot(q\mathbf{u})
=
\nabla_h\cdot(K\nabla_h q)
+
S
-
L.
\]

Where:

- \(q\) is the chosen transported aerosol quantity.
- \(\mathbf{u}\) is horizontal wind.
- \(K\) is an effective diffusion coefficient.
- \(S\) represents sources.
- \(L\) represents sinks.

Choose the actual conserved variable carefully.

If the model uses column aerosol mass per unit surface area, integrate it using spherical cell areas. If it uses a mixing ratio, account for the corresponding atmospheric mass.

Do not confuse concentration, mixing ratio, optical depth, and extinction coefficient.

### Required Features

- Stable advection.
- Non-negative aerosol state.
- Explicit source and sink accounting.
- Configurable diffusion.
- Aerosol removal or settling.
- Planet-specific aerosol parameters.
- Spatially varying optical properties.
- Deterministic initialization.
- Reproducible localized dust events.

Investigate a conservative finite-volume transport method or another justified conservative discretization.

Use numerical stability criteria appropriate to the chosen method.

Where possible, implement flux limiting or another positivity-preserving strategy.

### Required Numerical Experiments

Test:

1. A uniform aerosol field under a suitable uniform or divergence-free flow.
2. A localized tracer transported across multiple grid regions.
3. Transport across spherical grid seams.
4. Transport through high-latitude regions.
5. Closed-system conservation without sources or sinks.
6. Conservation accounting with known sources and sinks.
7. Sensitivity to grid resolution.
8. Sensitivity to simulation time step.
9. Long-duration transport behavior.

As a proposed initial target, seek relative conservation error below 0.1% in a well-defined closed tracer test.

If the chosen method achieves better conservation, document the result.

If this target is not achieved, identify and quantify the cause rather than hiding the discrepancy through arbitrary renormalization.

Report numerical diffusion and boundedness behavior as well as conservation.

---

## 12. Phase 8 — Optical Environment and Weather-Derived Visibility

Connect the atmospheric simulation to physically meaningful optical quantities.

Preserve the existing global molecular scattering model.

Develop an additional dynamic representation of regional aerosol extinction.

Where applicable, use the Beer-Lambert relationship:

\[
\mathcal{T}
=
\exp\left(-\int_{\text{path}}\beta_{\mathrm{ext}}\,ds\right).
\]

For a locally uniform approximation:

\[
\mathcal{T}=e^{-\beta_{\mathrm{ext}}d}.
\]

Implement meaningful calculations for:

- Local extinction.
- Optical transmission.
- Approximate regional visibility.
- Altitude-dependent aerosol influence.
- Clear and dusty conditions.
- Comparison between different planetary atmospheres.

Document whether visibility estimates use local uniform conditions, a sampled path integral, or another approximation.

Do not claim that a simple extinction-based visibility estimate incorporates terrain obstruction, cloud occlusion, or all perceptual effects unless those quantities are actually modeled.

Separate global atmospheric optics from local dynamic weather effects.

Do not repeatedly modify the entire planetary atmosphere according to the weather conditions at one player location.

Generate numerical diagnostics that Claude can use when developing regional haze, dust, and cloud appearance.

---

## 13. Phase 9 — Cloud Formation and Weather-State Interface

Develop the authoritative data needed to drive future weather-dependent cloud rendering.

Claude Code remains responsible for cloud material architecture and visual quality.

Your responsibility is to provide physically meaningful environmental inputs.

Investigate the feasibility of:

- Regional cloud coverage proxies.
- Cloud-density proxies.
- Condensate or aerosol tracers.
- Atmospheric stability indicators.
- Vertical cloud-layer metadata.
- Wind-driven cloud displacement.
- Cloud-related optical parameters.

Do not introduce terrestrial water clouds without establishing a physically meaningful condensable species.

The existing Meridian atmospheric composition does not establish a sufficient water inventory or a complete condensate model.

Distinguish:

- Physically modeled condensation.
- A simplified cloud-coverage proxy.
- An authored aerosol-cloud approximation.

For the baseline implementation, a clearly labeled cloud-coverage proxy driven by meaningful environmental fields is acceptable.

If time and validated infrastructure permit, investigate phase-equilibrium relationships and potential condensable species for the fictional planetary environments.

Only introduce condensation physics where temperature, pressure, composition, and phase behavior are mutually consistent.

Do not invent precipitation or complex meteorological phenomena solely to increase the apparent feature count.

---

## 14. Phase 10 — Four Independent Planetary Environments

Generalize the completed simulation architecture to all four existing planetary profiles.

Each planet should be capable of maintaining its own:

- Stable body identity.
- Environment clock or local time calculation.
- Rotation parameters.
- Thermal state.
- Background atmospheric profile.
- Horizontal wind field.
- Aerosol field.
- Optical environment.
- Deterministic simulation seed.
- Weather configuration.
- Simulation-state version.

Avoid hard-coded assumptions that Meridian is the only planet.

Investigate current uses of:

- `GetPlanet(0)`
- Global world-origin assumptions.
- Meridian-specific reference radii.
- Hard-coded atmosphere configuration.
- Implicit assumptions about the current celestial body.

Replace these dependencies where necessary for environmental simulation, without undertaking unrelated risky refactors.

Use the existing celestial body and coordinate infrastructure rather than introducing duplicate identifiers.

The architecture must support multiple independent simulation instances even if only Meridian currently has a complete playable surface.

### Planet-Specific Numerical Behavior

Ensure that the four planets differ meaningfully because of their physical parameters.

Meridian should demonstrate the baseline dynamic environment.

Ferrum should demonstrate the effects of its higher gravity, shorter scale height, and different rotation period.

Rime should demonstrate the effects of its low temperature, nitrogen-dominated atmosphere, and distinct thermal properties.

Cinder should demonstrate the limitations and behavior of an extremely thin atmosphere.

Do not blindly apply the same atmospheric circulation coefficients to all four planets.

Investigate whether the selected continuum approximation and reduced-order dynamics remain appropriate across each planet's modeled altitude range.

Where an approximation becomes invalid, provide a bounded fallback or explicitly documented limitation.

Do not claim that all four planets are fully playable simply because their environmental simulation states exist.

---

## 15. Phase 11 — Unreal Engine Runtime Integration

Integrate the environmental simulation into the existing Unreal Engine project.

The result must not remain an isolated scientific Python prototype.

Use native C++ for runtime-critical functionality where appropriate.

A standalone numerical prototype may be used to compare algorithms and validate scientific behavior before or alongside the production implementation.

However, the primary deliverable must be reusable by the actual game.

Develop a suitable runtime architecture that can provide:

- Current simulation time.
- Current planetary identity.
- Environmental sampling at arbitrary positions.
- Local solar geometry.
- Equilibrium atmospheric quantities.
- Dynamic temperature.
- Horizontal wind.
- Aerosol concentration.
- Optical extinction.
- Visibility estimates.
- Weather-derived cloud inputs.

Separate simulation updates from rendering updates.

Avoid performing expensive global numerical simulation independently for every rendered frame.

Use fixed or otherwise controlled simulation time steps.

Implement appropriate interpolation between simulation states.

Handle large frame delays, paused gameplay, time acceleration, and extended sessions without uncontrolled numerical behavior or unbounded catch-up loops.

Provide performance safeguards and configurable simulation resolution.

If multithreaded execution is introduced, ensure that:

- Rendering consumes consistent snapshots.
- Simulation updates do not create data races.
- Save operations observe coherent state.
- Shutdown and world transitions are safe.
- Background jobs have well-defined ownership and cancellation behavior.

Prefer a reliable synchronous baseline before introducing unnecessary concurrency.

---

## 16. Phase 12 — Environment Interface for Claude Code

Create a stable, documented integration contract for Claude's atmospheric rendering work.

The interface must describe every supported environmental parameter.

At minimum, investigate and provide appropriate representations for:

- Planet ID.
- Planet radius.
- Planet-relative position.
- Local altitude.
- Simulation time.
- Stellar direction.
- Solar elevation.
- Atmospheric pressure.
- Atmospheric density.
- Temperature.
- Horizontal wind vector.
- Aerosol column state.
- Optical extinction.
- Estimated visibility.
- Cloud coverage proxy.
- Cloud-density multiplier.
- Cloud-layer metadata.

For every parameter, document:

- Name.
- Meaning.
- Units.
- Coordinate frame.
- Valid range.
- Default behavior.
- Update frequency.
- Sampling method.
- Behavior outside the atmosphere.
- Numerical or physical limitations.

Provide a minimal working adapter demonstrating how the existing atmospheric rendering system can consume the new environment data.

Do not broadly redesign Claude's cloud materials.

If Claude has already developed a weather-ready visual interface, inspect it and make the authoritative simulation compatible through the smallest appropriate integration layer.

If the interfaces differ, document the required mapping and communicate the integration requirements.

Create a dedicated handoff document, preferably:

`Docs/AtmosphereRenderingInterface.md`

The handoff must be sufficiently complete that another developer can integrate the visual system without reconstructing your numerical model from source code.

---

## 17. Phase 13 — Gameplay and Environmental Instrument Integration

Integrate meaningful environmental information into the existing game.

Preserve the current environment instrument functionality associated with the V key.

Where appropriate, expose:

- Local solar time.
- Local atmospheric pressure.
- Atmospheric density.
- Temperature.
- Wind speed.
- Wind direction.
- Aerosol extinction.
- Estimated visibility.
- Current planetary identity.
- Dynamic weather state.

Use consistent units and clearly distinguish modeled physical quantities from artistic proxies.

Preserve existing navigation, docking, flight controls, and landing behavior.

Do not unnecessarily redesign spacecraft movement.

If aerodynamic forces are explored, keep them within a separately configurable experimental subsystem until they are sufficiently validated.

The existing assisted-flight architecture must remain usable.

Environmental changes must not unexpectedly break the current player experience.

Preserve geological sample-locker interactions and other established environmental features.

If dynamic pressure perturbations have not been validated, continue using the authoritative equilibrium pressure for gameplay-critical interactions.

---

## 18. Phase 14 — Persistence and Save Compatibility

Design and implement persistent environmental state.

Integrate with the existing checkpoint and journal infrastructure where appropriate.

Preserve compatibility with existing Meridian saves.

The environment system should be capable of persisting:

- Environment simulation timestamp.
- Planetary identities.
- Simulation seeds.
- Grid configuration or version.
- Required dynamic field data.
- Weather-model configuration.
- Relevant deterministic reconstruction information.

Investigate whether full weather-grid snapshots, compressed state, deterministic reconstruction, or a hybrid approach provides the best balance of correctness and performance.

Do not create excessive save-file sizes unnecessarily.

Version new serialized structures.

Handle:

- Legacy checkpoints.
- Missing environmental state.
- Corrupted or incomplete environmental data.
- Changes in weather-model versions.
- Multiple planetary environments.
- Restore during flight.
- Restore while landed.
- Restore near orbital infrastructure.
- Repeated process restarts.

A restored environment should reproduce the saved state within documented numerical tolerances.

Do not require existing players to delete their saves.

Add targeted compatibility tests.

---

## 19. Phase 15 — Development Diagnostics and Scientific Visualization

Provide tools that make the simulation observable and debuggable.

Create an appropriate developer-only diagnostic system.

Potential outputs include:

- Global temperature maps.
- Solar illumination maps.
- Horizontal wind-vector maps.
- Aerosol concentration maps.
- Optical extinction maps.
- Pressure-anomaly maps, if implemented.
- Grid-region boundaries.
- Numerical conservation diagnostics.
- Simulation-step timing.
- State extrema.
- Invalid-value detection.

Where practical, provide CSV or other structured data exports suitable for external numerical analysis.

Generate reproducible scientific plots through Python or another available analysis tool.

If a suitable in-game visualization can be implemented without interfering with the existing atlas or another contributor's work, provide a lightweight diagnostic overlay.

Do not independently rebuild the newly added interactive system atlas.

A standalone weather-analysis tool or debug visualization is acceptable.

Use these diagnostics to investigate real simulation behavior rather than producing decorative visualizations with invented data.

---

## 20. Phase 16 — Rigorous Mathematical and Numerical Validation

Validation is a central requirement of this mission.

Develop a substantial automated test suite.

### Atmospheric Physics Tests

Verify:

- Hydrostatic consistency.
- Gravity calculations.
- Ideal-gas relationships.
- Layer-boundary continuity.
- Optical transmission.
- Vacuum behavior.
- Existing planetary reference values.

### Geometry Tests

Verify:

- Spherical grid coverage.
- Cell areas.
- Neighbor relationships.
- Coordinate conversion.
- Tangent-vector transformation.
- Seam behavior.
- Polar behavior.

### Thermal Tests

Verify:

- Stable heating and cooling.
- Constant-forcing equilibrium behavior.
- Thermal inertia.
- Finite temperatures.
- Expected behavior under changing solar illumination.
- Independence from rendering frame rate.

### Atmospheric Dynamics Tests

Verify:

- Finite velocities.
- Stable behavior under zero forcing.
- Correct Coriolis direction and magnitude conventions.
- Drag-induced decay.
- Tangent-space consistency.
- Cross-grid vector behavior.
- Stability over extended simulation intervals.

### Transport Tests

Verify:

- Positivity.
- Closed-domain conservation.
- Explicit source and sink accounting.
- Cross-seam transport.
- Numerical diffusion.
- Time-step convergence.
- Resolution sensitivity.

### Determinism Tests

Verify:

- Identical initialization from identical seeds.
- Reproducibility under equivalent simulation inputs.
- Deterministic behavior within documented platform-specific tolerances.
- Equivalent results after save and restore.
- Appropriate behavior under different render frame rates.

Use analytical solutions, manufactured solutions, reference experiments, and independent numerical checks where practical.

Do not merely test that functions return a value.

Test whether the returned values are mathematically and physically meaningful.

---

## 21. Phase 17 — Long-Duration Planetary Simulation Experiments

After the baseline model is implemented, perform extended accelerated-time experiments.

Use deterministic, reproducible scenarios.

Investigate simulation behavior over:

- Multiple hours of planetary time.
- One full planetary rotation.
- Multiple complete day-night cycles.
- At least ten planetary rotations where computationally practical.
- Longer stress tests where resources permit.

These are simulated planetary durations, not required real-world waiting periods.

Perform experiments for all four planetary profiles.

Measure:

- Temperature ranges.
- Wind-speed ranges.
- Aerosol concentration ranges.
- Conservation errors.
- Numerical stability.
- Computational cost.
- Memory usage.
- Sensitivity to initialization.
- Sensitivity to simulation resolution.
- Sensitivity to time-step selection.

Investigate abnormal behavior rather than masking it.

If an experiment produces instability, identify whether the cause arises from:

- An inappropriate physical closure.
- An unstable numerical method.
- Incorrect boundary handling.
- Excessive simulation time step.
- Incorrect units.
- Coordinate errors.
- Unrealistic parameter selection.
- Software implementation defects.

Improve the model based on these findings and rerun the relevant experiments.

Document actual results.

---

## 22. Phase 18 — Performance Engineering

Profile the complete simulation architecture.

Measure the performance of:

- Grid initialization.
- Weather-state advancement.
- Thermal updates.
- Momentum updates.
- Aerosol transport.
- Arbitrary-position environmental sampling.
- Snapshot generation.
- Serialization.
- Runtime integration.
- Rendering-data updates.

Investigate algorithmic complexity and memory behavior.

Reduce unnecessary allocations and repeated calculations.

Precompute geometry-dependent quantities when beneficial.

Investigate cache-friendly storage and efficient data layouts.

Support multiple practical quality or resolution configurations.

Compare low, medium, and higher-resolution simulations where feasible.

Avoid increasing simulation resolution without demonstrating a meaningful improvement in accuracy or player-facing functionality.

Provide measurable recommendations for default gameplay settings.

Record the hardware, build configuration, simulation resolution, numerical step, and measurement methodology used.

Do not fabricate frame rates or performance figures.

Where possible, aim to maintain a default simulation configuration whose overhead remains small relative to the existing game's rendering cost.

Treat numerical performance targets as engineering goals, not unsupported claims of hardware-independent guarantees.

---

## 23. Phase 19 — Full Game Regression and Integration Verification

As the systems lead, verify compatibility with recent project developments.

Run the appropriate existing automation tests, including relevant groups covering:

- Planetary scene initialization.
- Terrain contact.
- Atmospheric physics.
- Surface flight.
- Spacecraft interactions.
- Orbital docking.
- Navigation.
- Mission guidance.
- Geological exploration.
- Urban transportation.
- Checkpoint restoration.

Inspect the actual available test names.

Do not assume that historical test names or control schemes remain unchanged.

Pay particular attention to:

- Recent spacecraft control revisions.
- Four-point landing gear behavior.
- Orbital station approach and docking.
- Updated cruise speeds.
- Quantum navigation.
- City transportation and mission guidance.
- Existing atmospheric traversal.

If old tests fail because gameplay behavior has intentionally changed, update the test assumptions to match the current documented behavior while preserving the original behavioral purpose.

Do not weaken tests merely to obtain a passing result.

Verify that the new environment system does not introduce regressions into unrelated gameplay.

---

## 24. Phase 20 — Packaged Windows Development Build

If the required Unreal Engine environment and Windows toolchain are available, produce and validate an integrated Windows Development build.

Use existing project build and packaging scripts.

Verify:

- C++ compilation.
- Unreal Header Tool processing.
- Required asset cooking.
- Shader compilation where applicable.
- Successful startup.
- Existing gameplay availability.
- Environmental simulation initialization.
- Dynamic environmental updates.
- Atmosphere instrument sampling.
- Save and load.
- Surface flight.
- Orbital transition.
- Existing station navigation and docking.

Retain the current gameplay architecture.

Validate a continuous Meridian environmental experience from surface conditions through atmospheric flight and high-altitude observation.

Distinguish actual player-controlled tests from scripted camera-only captures.

If the full packaged build cannot be produced, provide the exact blocker and continue with native unit tests, standalone numerical experiments, code validation, documentation, and all other feasible work.

Do not claim packaged-build success without actual evidence.

---

## 25. Advanced Research and Implementation Objectives

Once the primary milestones have been implemented and validated, continue with the following advanced objectives in priority order.

These are stretch objectives intended to prevent the mission from ending prematurely after a minimal implementation.

### Advanced Objective A — Conservative Atmospheric Column-Mass Evolution

Investigate extending the simulation from prescribed equilibrium pressure to a dynamically evolving column-mass or pressure-anomaly field.

Develop a conservative mass-continuity formulation where appropriate.

Ensure that pressure, density, temperature, and momentum remain mutually consistent.

Validate conservation and numerical stability before enabling the feature in normal gameplay.

### Advanced Objective B — Two-Layer Atmospheric Dynamics

Investigate a computationally efficient two-layer representation that distinguishes near-surface atmospheric behavior from upper-layer circulation.

Consider:

- Vertical coupling.
- Different thermal response rates.
- Wind shear.
- Aerosol transport between layers.
- Cloud-layer interactions.

Implement only when the baseline single-layer model is sufficiently stable.

### Advanced Objective C — Terrain-Coupled Atmospheric Forcing

Investigate how existing planetary terrain information can influence local atmospheric conditions.

Consider:

- Elevation-dependent temperature.
- Surface heating variation.
- Orographic wind perturbations.
- Terrain-related aerosol sources.
- Shelter effects.
- Basin-scale thermal differences.

Use the existing terrain interfaces without redesigning the terrain-generation architecture.

### Advanced Objective D — Regional Weather Refinement

Investigate a nested or adaptive regional weather representation.

Explore whether a coarse planetary grid can provide boundary conditions for a higher-resolution local simulation.

Prioritize:

- Stable interpolation.
- Conservation across resolution boundaries.
- Seamless transitions.
- Controlled computational cost.
- Compatibility with high-speed spacecraft movement.

### Advanced Objective E — Species-Specific Condensation

Research whether physically meaningful condensable species can be introduced for one or more planetary atmospheres.

Evaluate phase behavior under the existing temperature and pressure conditions.

Document assumptions concerning abundance and atmospheric inventory.

Develop a limited, validated condensation or saturation model only if scientifically justified.

### Advanced Objective F — Dynamic Regional Weather Events

Using the validated thermal, circulation, and transport systems, investigate reproducible regional weather phenomena.

Potential phenomena include:

- Localized aerosol plumes.
- Planetary dust transport.
- Large-scale thermal circulation.
- Regional haze transitions.
- Coherent rotating atmospheric structures.
- Changes in cloud coverage proxies.

These effects must emerge from documented simulation mechanisms rather than arbitrary random event triggers.

### Advanced Objective G — Long-Term Multi-Planet Environment Management

Investigate efficient simulation management when the player is far from a particular planet.

Consider:

- Reduced update frequency for inactive planets.
- Deterministic time advancement.
- State reconstruction.
- Bounded catch-up simulation.
- Transition between inactive and active planetary environments.
- Independent persistent weather evolution.

Ensure that revisiting a planet does not cause its weather state to reset arbitrarily.

### Advanced Objective H — Numerical Accuracy and Scalability

Compare alternative numerical schemes.

Investigate improvements to:

- Conservation.
- Stability.
- Numerical diffusion.
- Time integration.
- Interpolation.
- Parallel execution.
- Memory layout.
- Simulation accuracy per unit computational cost.

Prefer validated improvements over speculative architectural complexity.

Keep experimental changes isolated until their benefits have been demonstrated.

---

## 26. Priority Structure and Minimum Deliverables

Use the following priority structure.

### Tier 1 — Foundational Deliverables

These are the highest-priority requirements:

1. Verified repository baseline.
2. Authoritative environment clock.
3. Spherical weather-grid infrastructure.
4. Stable dynamic thermal model.
5. Stable horizontal circulation model.
6. Conservative aerosol transport.
7. Automated numerical tests.

### Tier 2 — Integrated Deliverables

After Tier 1 is functioning:

1. Four independent planetary simulation configurations.
2. Runtime environmental sampling.
3. Weather-derived optical quantities.
4. Rendering interface for Claude.
5. Integration with existing environmental instruments.
6. Persistence and save compatibility.
7. Meridian runtime integration.

### Tier 3 — Verification and Engineering Deliverables

After the integrated systems are available:

1. Long-duration simulation experiments.
2. Quantitative numerical error analysis.
3. Performance optimization.
4. Scientific diagnostic outputs.
5. Gameplay regression testing.
6. Windows Development build verification where available.
7. Complete technical documentation.

### Tier 4 — Advanced Research Deliverables

Proceed through the advanced objectives as far as resources and verified progress permit.

Do not declare the entire mission complete merely because the first tier has been implemented.

Continue improving and validating the system while productive work remains possible.

However, do not destabilize working foundational systems merely to add experimental features.

At every stage, preserve a usable, reviewable checkpoint.

---

## 27. Documentation Requirements

Create comprehensive technical documentation, preferably including:

`Docs/DynamicPlanetaryEnvironment.md`

`Docs/AtmosphereNumericalMethods.md`

`Docs/AtmosphereRenderingInterface.md`

`Docs/AtmosphereValidation.md`

`Docs/AtmosphereDevelopmentHandoff.md`

The documentation should cover:

- Project baseline.
- Research findings.
- Scientific references.
- Governing equations.
- Mathematical derivations where relevant.
- Model selection.
- Numerical methods.
- Grid architecture.
- Physical assumptions.
- Fictional planetary parameters.
- Calibration methodology.
- Integration architecture.
- Data interfaces.
- Persistence.
- Test methodology.
- Actual numerical results.
- Performance measurements.
- Known limitations.
- Unresolved engineering problems.
- Future development priorities.

Avoid excessive duplication between documents.

Update the main README only where necessary to explain implemented and verified functionality.

Clearly distinguish:

- Completed implementation.
- Experimental implementation.
- Validated behavior.
- Unvalidated behavior.
- Planned functionality.
- Features blocked by missing dependencies.

---

## 28. Checkpointing and GitHub Delivery

Use meaningful incremental commits throughout the development session.

Do not leave all completed work in an uncommitted working directory.

Commit independently reviewable milestones when they reach a coherent state.

A suitable proposed development branch is:

`codex/dynamic-planetary-environment`

Adapt the branch strategy to existing repository conventions.

Preserve other contributors' work.

Avoid including unrelated local changes in environmental commits.

Maintain a durable progress record, preferably:

`Docs/AtmosphereDevelopmentLog.md`

For each significant milestone, record:

- Implemented changes.
- Relevant commit.
- Tests executed.
- Results.
- Known limitations.
- Next actionable task.

This record should allow another agent to resume development if the current session is interrupted.

Before remote delivery:

- Inspect the complete diff.
- Review recent upstream changes.
- Check integration conflicts.
- Verify required source and asset availability.
- Confirm that credentials, temporary files, caches, and unnecessary build artifacts are excluded.

If authorized repository access is available, push the dedicated development branch and prepare a pull request or another reviewable integration mechanism.

Do not force-push, overwrite shared history, or merge unvalidated experimental work directly into main.

If remote access is unavailable, preserve local commits and provide exact delivery instructions.

Report actual remote status.

Do not claim that a push or merge has occurred without verification.

---

## 29. Completion and Stopping Conditions

This is a high-ambition development mission, not a requirement to keep a process running indefinitely.

Continue until one of the following legitimate stopping conditions applies:

1. The primary and feasible advanced milestones have been completed and validated.
2. Available execution resources or session limits have been reached.
3. All remaining productive work is blocked by specific unavailable external dependencies.
4. Further changes would create unacceptable integration or correctness risks without additional coordination.

Before stopping:

- Preserve completed work.
- Record the latest verified state.
- Commit coherent changes.
- Document remaining blockers.
- Identify the exact next development task.
- Provide a complete handoff.

If the environment supports continued autonomous execution, proceed from one validated milestone to the next without requiring repeated owner confirmation.

Do not stop solely because an initial implementation exists.

Do not confuse an implemented class with an operational system, an operational system with a validated system, or a validated standalone experiment with a fully integrated game feature.

---

## 30. Final Mission Report

At the end of the session, provide a technically substantive report organized as follows.

### A. Executive Summary

Describe the actual development progress and the most significant completed milestones.

### B. Repository Status

Starting commit, final commit, branch, local changes, remote delivery status, and relevant integration details.

### C. Scientific Research

Physical models investigated, selected approaches, references, assumptions, and conclusions.

### D. Mathematical Implementation

Governing equations, numerical discretization, stability considerations, conservation properties, and limitations.

### E. Software Architecture

Simulation modules, runtime architecture, planetary data handling, interfaces, persistence, and rendering integration.

### F. Validation Results

Actual automated tests, numerical experiments, conservation errors, convergence behavior, and unresolved failures.

### G. Performance Results

Measured simulation cost, memory consumption, scaling behavior, optimization results, and recommended configurations.

### H. Gameplay Integration

Features verified in the real Unreal Engine project, existing functionality preserved, and remaining runtime limitations.

### I. Windows Build

Compilation, packaging, launch, and gameplay verification results, reported separately.

### J. Claude Integration Handoff

The authoritative environmental data interface and the exact next integration tasks for Claude Code.

### K. Remaining Research

Unresolved scientific problems, numerical limitations, technical debt, and the next highest-value development objectives.

### L. Reproduction Instructions

Exact commands, file paths, configuration settings, test procedures, and other information needed to reproduce the reported results.

---

## FINAL DIRECTIVE

Begin actual work immediately after establishing the verified project baseline.

Take ownership of the research and engineering process.

Be ambitious, mathematically rigorous, technically resourceful, and independent.

Do not settle for superficial feature creation.

Build functional systems, derive defensible models, test your assumptions, investigate failures, improve numerical methods, integrate the results into the real project, and preserve reproducible evidence of your progress.

Prioritize maximum meaningful development progress while maintaining correctness, stability, compatibility, and clear ownership boundaries.

The ultimate objective is to move STAR-PROJECT from a game containing a largely static planetary atmosphere toward a game containing independently evolving, physically informed planetary environments.

Leave the project in a substantially more advanced, better validated, and easier-to-continue state than you found it.
