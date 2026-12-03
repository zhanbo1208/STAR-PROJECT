# STAR-PROJECT — Phase II Extended Autonomous Research and Engineering Mission

## Planetary Climate Dynamics, Multiscale Environmental Simulation, and Native Runtime Integration

### 1. Primary Pursuing Goal

Continue the development of STAR-PROJECT (远星) by transforming its existing four-planet dynamic atmospheric simulation into a scientifically defensible, persistent, computationally efficient, multiscale planetary climate and environmental engine that is suitable for integration into the actual Unreal Engine game.

This assignment constitutes the second major stage of the planetary environment engineering initiative.

You are not being asked to produce another preliminary architectural proposal, repeat previously completed numerical experiments without purpose, or create an isolated demonstration that cannot be integrated into the game.

You are expected to research, implement, experimentally validate, optimize, integrate, and document substantial new functionality.

The overarching objective is to advance STAR-PROJECT toward a persistent stellar system in which each of its four planets possesses an independently evolving, physically differentiated natural environment that responds coherently to planetary rotation, stellar illumination, geography, atmospheric composition, thermal inertia, regional circulation, and local environmental processes.

Treat this as an extended engineering and research mission rather than a single coding task. Continue through successive milestones while productive work remains possible.

Completion must be determined by demonstrated engineering progress and acceptance criteria, not by the length of a report or the existence of an initial working implementation.

---

## 2. Repository and Verified Starting Point

Project repository:

https://github.com/zhanbo1208/STAR-PROJECT

Primary existing development branch:

`codex/dynamic-planetary-environment`

Existing integration candidate:

https://github.com/zhanbo1208/STAR-PROJECT/pull/13

At the time this assignment was prepared, the verified repository baseline was:

- Main commit: `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`
- Environment PR head: `1c9ca8944819edd37eefa8769d42eeb2419ae505`
- Environment branch: 48 commits ahead of main and zero commits behind.
- Pull request #13: open, draft, and reported as mergeable.
- Changed files in PR #13: 123.

These identifiers describe the observed starting point, not immutable assumptions about the current repository.

Fetch and inspect the latest repository state before making changes.

Read the following documents in full:

- `AGENTS.md`
- `.agents/skills/star-project-dev/SKILL.md`
- `README.md`
- `Docs/FourPlanetSystem.md`
- `Docs/AtmosphereMission.md`
- `Docs/AtmosphereDevelopmentHandoff.md`
- `Docs/AtmosphereDevelopmentLog.md`
- `Docs/AtmosphereNumericalMethods.md`
- `Docs/AtmosphereValidation.md`
- `Docs/AtmosphereCheckpoints.md`
- `Docs/DynamicPlanetaryEnvironment.md`
- `Docs/AtmosphereRenderingInterface.md`
- `Tools/WeatherValidation/WindowsAcceptance.md`

Inspect the existing environmental source code, shared weather kernel, native Unreal subsystem, save system, validation harnesses, gameplay integrations, and relevant visual development branches.

The original atmospheric mission remains active. This assignment extends it rather than replacing its outstanding requirements.

Do not duplicate completed work.

---

## 3. Role and Collaboration Boundaries

You are Codex, the primary mathematical modeling, systems engineering, numerical simulation, runtime integration, and technical validation agent for STAR-PROJECT.

Your responsibilities include:

- Mathematical and physical modeling.
- Numerical methods and simulation algorithms.
- Planetary and celestial reference frames.
- Climate and weather simulation.
- Cross-scale environmental coupling.
- Persistent simulation state.
- Runtime architecture and performance.
- Gameplay-system integration.
- Unreal Engine compilation and packaging.
- Automated testing and regression analysis.
- Scientific and engineering documentation.

Claude Code remains responsible for the project's visual direction, atmospheric materials, environmental visual effects, cloud appearance, procedural visual assets, and artistic environmental design.

Maintain this division of responsibility.

Develop authoritative environmental data and stable integration interfaces that Claude's visual systems can consume.

Do not independently replace Claude's artistic direction, redesign existing city architecture, or introduce competing environmental clocks and weather systems.

Minimal technical modifications to visual components are permitted when required for integration and compatibility testing.

Document such modifications and communicate their purpose through a clear technical handoff.

---

## 4. Existing Capabilities to Preserve

The current development branch already contains substantial environmental simulation infrastructure.

Reported capabilities include:

- Four independently evolving planetary weather states.
- A unified deterministic simulation clock.
- A 15-second fixed simulation interval.
- A default 290-cell spherical weather grid per planet.
- Dynamic surface and atmospheric temperatures.
- Horizontal atmospheric circulation.
- Conservative species and mineral transport.
- Aerosol emission and deposition infrastructure.
- Diagnostic vertical hydrostatic columns.
- Regional optical depth queries.
- Deterministic environmental checkpoints.
- Legacy save migration.
- Persisted stellar direction and cloud displacement.
- A renderer-facing environmental interface.
- Host-side numerical verification and performance measurements.

The reported four-planet century experiment completed three million simulation steps, with a maximum relative inventory error of approximately 6.98 × 10⁻¹³.

These results establish a useful numerical baseline but do not establish physical realism for every climate process or successful integration into the packaged Unreal game.

Preserve the validated reference configuration throughout this mission.

Introduce experimental algorithms through explicitly identified configurations, feature switches, or isolated research harnesses until sufficient evidence supports production adoption.

Do not silently alter established planetary parameters, saved-state semantics, navigation coordinates, spacecraft behavior, terrain geometry, or existing gameplay assumptions.

---

## 5. Autonomous Execution and Checkpoint Protocol

Proceed independently with ordinary, reversible technical decisions within the established project scope.

Do not repeatedly interrupt the project owner over minor implementation choices that can be resolved through inspection, testing, scientific reasoning, or comparison of alternative approaches.

For every substantial work package:

1. Establish the relevant baseline.
2. Identify the scientific or engineering problem.
3. Derive or select a justified solution.
4. Implement the smallest meaningful working version.
5. Construct independent verification cases.
6. Measure accuracy, stability, and computational cost.
7. Investigate failures and revise the implementation.
8. Record the resulting evidence.
9. Create a coherent checkpoint before beginning the next major work package.

Maintain a durable task ledger containing completed work, active investigations, unresolved defects, measured results, and the exact next action.

Use bounded experiments and appropriate process timeouts.

Do not deliberately consume resources merely to extend the session. Do not perform endless parameter sweeps without a meaningful experimental question.

When the initial implementation succeeds, continue with validation, optimization, integration, and the advanced objectives below.

When a task is blocked by an unavailable dependency, continue with independent tasks wherever possible.

Do not bypass tool permissions, external approval requirements, repository protections, paid resource limits, or security controls.

---

# CORE DEVELOPMENT PROGRAM

## 6. Work Package A — Repository Audit and Native Runtime Acceptance

### A1. Establish the exact development baseline

Inspect all relevant branches and active pull requests, including the environment candidate and Claude's atmospheric visual work.

Determine:

- Current commit identifiers.
- Outstanding local changes.
- Concurrent agent activity.
- Shared files under active development.
- Merge conflicts and semantic integration conflicts.
- Existing test failures.
- Available compilers and engine installations.
- Git LFS payload availability.
- Hardware and graphics capabilities.
- Whether a matching packaged game can be built or obtained.

If another agent is actively modifying the environment branch, use an isolated worktree or a separate continuation branch. Do not overwrite or race concurrent changes.

### A2. Execute native Windows acceptance where available

The previous Linux validation could not establish native Unreal Engine correctness.

If a suitable Windows environment is available, use the repository-specified Unreal Engine version, currently documented as UE 5.8.4, and the existing acceptance driver.

Hydrate required LFS assets and perform:

- Editor compilation.
- Unreal Header Tool validation.
- Game compilation.
- Shader cooking.
- Windows Development packaging.
- Full `StarProject.` automation suite.
- Environment runtime verification.
- Journal compatibility testing.
- Port, Field, and Orbit process-restart testing.
- Instrumented express-train journey.
- Existing basin cloud traversal.
- Orbital docking and navigation regressions.

Use the established acceptance tooling rather than constructing a separate incompatible test framework.

Investigate genuine compilation failures, crashes, assertion failures, missing cooked assets, or incorrect runtime behavior.

Do not weaken existing assertions simply to obtain a passing report.

If Windows or the required engine is unavailable, record the precise limitation, validate everything that can be validated on the current host, and prepare a reproducible native acceptance procedure.

A successful Linux numerical harness must never be presented as a successful Unreal build.

### A3. Establish release evidence

Record exact source revisions, toolchain versions, executable hashes, build logs, test results, and known limitations.

Retain sufficient evidence for another agent or the project owner to reproduce the result.

---

## 7. Work Package B — Advanced Planetary Climate Research

The existing model demonstrates numerical stability, but the long-term behavior of the four planetary climates requires deeper scientific investigation.

### B1. Investigate equilibrium and transient climate behavior

Construct a systematic experimental program to study:

- Surface energy balance.
- Atmospheric sensible heat exchange.
- Latitudinal temperature gradients.
- Diurnal temperature amplitudes.
- Thermal phase lag.
- Equator-to-pole energy redistribution.
- Day-to-night enthalpy transport.
- Long-term thermal equilibration.
- Atmospheric radiative cooling.
- Sensitivity to initial conditions.
- Dependence on atmospheric mass and composition.
- Effects of planetary rotation and thermal capacity.

Extend the existing thermal budget and terminator-flux experiments.

In particular, investigate the reported Ferrum result in which absolute atmospheric enthalpy transport and enthalpy transport relative to the authored reference temperature have opposing signs.

Determine whether this behavior results from the chosen reference, mass circulation, numerical transport, or a physically meaningful redistribution mechanism.

Do not presume that the existing result is necessarily erroneous.

### B2. Construct complete climate energy ledgers

For each planet, distinguish and quantify:

- Incoming stellar energy.
- Reflected energy.
- Surface thermal storage.
- Atmospheric thermal storage.
- Outgoing radiation.
- Sensible heat transfer.
- Latent heat transfer.
- Transport across regional boundaries.
- Explicit numerical sources and sinks.

Use consistent physical units.

Define normalized conservation residuals that remain meaningful for planets with substantially different atmospheric inventories.

Produce reproducible global and regional energy-budget diagnostics.

### B3. Establish climate regimes

Run controlled experiments over sufficient planetary rotations to distinguish initial-condition transients from persistent climate patterns.

Compare temperature, circulation, suspended aerosol mass, and relevant energy terms across multiple resolutions.

Where convergence is slow or equilibrium cannot be established within the available computational budget, report the trend and remaining uncertainty rather than falsely claiming equilibrium.

Develop scientifically justified calibration ranges for each fictional world.

Do not alter planetary design parameters solely to force aesthetically desirable results.

---

## 8. Work Package C — Vertically Resolved Atmospheric Dynamics

Investigate whether the current vertically averaged atmospheric model can be extended into a computationally affordable multilayer atmospheric system.

The objective is not to implement an unrestricted three-dimensional general circulation model.

Instead, design a reduced-order vertical architecture that improves the representation of:

- Boundary-layer thermal behavior.
- Vertical temperature differences.
- Vertical momentum exchange.
- Atmospheric stratification.
- Near-surface aerosol concentration.
- Elevated aerosol transport.
- Surface-atmosphere exchange.
- Potential cloud-bearing layers.

### C1. Compare candidate formulations

Investigate two-layer energy-balance models, multilayer hydrostatic columns, pressure-coordinate layers, terrain-following layers, and other suitable reduced-order formulations.

Evaluate each candidate against:

- Mathematical consistency.
- Conservation properties.
- Numerical stability.
- Computational expense.
- Compatibility with the existing spherical weather grid.
- Suitability for heterogeneous planetary atmospheres.
- Integration complexity.
- Save-state compatibility.

Select a justified candidate.

### C2. Implement a controlled experimental solver

Begin with the minimum meaningful vertical extension, preferably a two-layer atmospheric or coupled boundary-layer model.

Define explicitly:

- Prognostic variables.
- Diagnostic variables.
- Layer masses.
- Layer temperatures.
- Layer pressure relationships.
- Vertical exchange fluxes.
- Boundary conditions.
- Energy and mass conservation equations.
- Numerical integration method.
- Stability restrictions.

Where appropriate, introduce a conservative vertical mixing or exchange operator.

Preserve the existing equilibrium atmosphere as a reference and fallback.

### C3. Validate against independent solutions

Construct tests involving:

- Two-reservoir thermal relaxation.
- Vertical tracer equilibration.
- Hydrostatic pressure continuity.
- Zero-exchange limits.
- Strong-exchange limits.
- Conservation under internal transfer.
- Extreme atmospheric densities.
- Near-vacuum behavior.
- Stable and unstable prescribed temperature structures.

Compare numerical solutions with analytic solutions or independently implemented high-accuracy reference integrations.

### C4. Evaluate production feasibility

Compare the experimental multilayer solver with the existing single-layer model at identical resolutions and physical scenarios.

Measure accuracy improvements, runtime costs, memory consumption, and checkpoint growth.

Do not enable the multilayer solver by default unless its scientific and engineering advantages justify the migration.

---

## 9. Work Package D — Higher-Accuracy Conservative Spherical Transport

The current transport system preserves global inventory extremely well but exhibits substantial numerical diffusion for compact mineral plumes and some regional thermal structures.

Develop a systematic investigation of higher-accuracy transport.

### D1. Reproduce the existing transport evidence

Reproduce representative results from:

- `Docs/EnvironmentValidation/DustAdvection.md`
- `Docs/EnvironmentValidation/TiltedHeat.md`
- `Docs/EnvironmentValidation/FaceQuadrature/README.md`
- Existing zonal and polar tracer experiments.

Confirm the trade-off between improved plume peak retention and increased centroid error.

### D2. Research alternative numerical methods

Investigate suitable alternatives, including:

- Conservative limited linear reconstruction.
- MUSCL-type finite-volume schemes.
- Monotonic flux correction.
- Slope-limited reconstruction on spherical cells.
- Bound-preserving transport.
- Higher-order face integration.
- Appropriate conservative remapping techniques.

Consider geometric consistency across the spherical grid and near the poles.

Select promising methods based on their actual applicability to the existing topology.

### D3. Implement and benchmark competing algorithms

Where feasible, implement at least two candidate improvements in an experimental configuration.

Compare them against the existing donor-cell and optional limited transport methods.

Evaluate:

- Global conservation residual.
- Positivity preservation.
- Constant-field preservation.
- L1 and L2 error.
- Peak retention.
- Centroid displacement.
- Numerical diffusion.
- Spurious oscillations.
- Timestep sensitivity.
- Polar crossing behavior.
- CPU cost and memory requirements.

Use independently defined analytic transport fields and manufactured solutions.

Test representative grids of 74, 290, and 1,154 cells. Extend to finer grids when justified and affordable.

Do not use visual smoothness as a substitute for quantitative accuracy.

### D4. Investigate error convergence

Estimate spatial and temporal convergence behavior.

Explain cases in which the expected formal convergence order is not achieved.

Investigate geometry, limiter activation, timestep selection, interpolation, and boundary representation as potential causes.

Select a production candidate only if its measured accuracy-cost trade-off is superior for the intended gameplay use.

---

## 10. Work Package E — Persistent Aerosol Cycles and Regional Weather

Previous long-duration experiments reported that suspended mineral inventories on Meridian, Ferrum, and Rime decline substantially because the reference winds do not sustain continuous entrainment.

Investigate this behavior rather than masking it through arbitrary visual haze multipliers.

### E1. Establish physically budgeted aerosol processes

Research and implement suitable models for:

- Surface mineral availability.
- Wind-driven entrainment.
- Threshold sensitivity.
- Gravitational settling.
- Particle-size-dependent residence times.
- Turbulent suspension.
- Dry deposition.
- Terrain-dependent capture.
- Explicit geological replenishment.

Any persistent source must be represented in a physically meaningful inventory ledger.

Distinguish a closed planetary mineral reservoir from an externally supplied or explicitly replenished reservoir.

Do not create unlimited aerosol mass to preserve a desired appearance.

### E2. Develop a reduced particle population model

Investigate whether two or more representative mineral particle-size classes would improve optical and deposition behavior at acceptable computational cost.

Develop an experimental implementation if justified.

Distinguish physical mass concentration from optical extinction.

Evaluate whether equal mineral mass in different particle classes produces meaningfully different visibility and settling behavior.

### E3. Construct regional atmospheric event experiments

Develop deterministic experimental scenarios involving:

- Regional dust lifting.
- Transport of mineral plumes.
- Dissipation following reduced wind.
- Persistent haze in physically justified locations.
- Terrain-dependent mineral deposition.
- Atmospheric visibility transitions.

Study how these events interact with the planetary heat and circulation systems.

Do not introduce Earth-like water clouds, precipitation, or storms on every planet without establishing appropriate fictional atmospheric inventories and thermodynamic conditions.

Separate physically modeled atmospheric processes from authored visual effects.

---

## 11. Work Package F — Global-to-Local Environmental Coupling

Develop a multiscale environmental architecture capable of representing local conditions that cannot be resolved by the coarse planetary weather grid.

A player's surroundings must eventually reflect both large-scale planetary climate and local terrain, geology, and industrial activity.

Use the existing Ferrum Redbank mining-area experiments as the first integration case.

### F1. Audit the existing Redbank model

Inspect:

- The existing local airborne bands.
- Surface and load reservoirs.
- Parent-cell mineral exchange.
- Terrain-dependent inlet geometry.
- The experimental vertical capture profile.
- Open-inventory replay.
- Existing closed-inventory compatibility.

Reproduce the existing open-boundary tests.

Determine which assumptions are physically calibrated, experimentally supported, or arbitrary.

### F2. Investigate vertical capture sensitivity

Compare multiple admissible vertical concentration profiles rather than relying on a single assumed capture efficiency.

Investigate exponential, well-mixed, boundary-layer-limited, and other justified profiles.

Measure the resulting changes in:

- Local aerosol imports.
- Local aerosol exports.
- Airborne mineral concentration.
- Ground deposition.
- Parent-grid mineral inventory.
- Visibility.

Identify whether the qualitative conclusions of the existing Redbank exchange experiment remain robust across the tested assumptions.

### F3. Implement conservative two-way coupling

Develop a generalizable interface between parent planetary cells and local environmental domains.

The architecture should support:

- Boundary-condition sampling.
- Conservative mineral exchange.
- Consistent flux direction.
- Explicit unit conversion.
- Multiple local boundary faces.
- Multiple local domains sharing a parent cell.
- Time-step synchronization.
- Local activation and deactivation.
- Inventory continuity.
- Deterministic replay.

Prevent double counting when parent and local domains represent overlapping physical quantities.

Test exchange under both net import and net export conditions.

### F4. Develop local terrain forcing

Investigate affordable models for local:

- Surface heating.
- Terrain-dependent wind exposure.
- Slope and altitude effects.
- Windward and leeward behavior.
- Mineral trapping and deposition.
- Near-surface visibility variation.

Use actual terrain geometry where available.

Avoid claiming high-fidelity computational fluid dynamics when using a reduced empirical or parameterized approximation.

### F5. Generalize beyond Redbank

Design the resulting interface so that it can eventually support cities, remote mining facilities, valleys, impact basins, volcanic regions, and other environmental locations on all four planets.

Demonstrate generality with a second independent synthetic or existing terrain domain where practical.

Do not hard-code all coupling logic specifically to Redbank.

---

## 12. Work Package G — Persistent Multiscale State and Save Compatibility

The existing root environment checkpoint schema preserves four global weather states, the simulation clock, cloud displacement, and epoch stellar direction.

The next generation of environment persistence must be able to support local environmental domains and future multilayer state without corrupting existing saves.

### G1. Design a versioned state extension

Determine whether the new features require an additional environment schema.

Where required, implement explicit versioned serialization and migration for:

- Local environmental inventories.
- Parent-domain exchange ledgers.
- Optional vertical layers.
- Particle populations.
- Environmental configuration identifiers.
- Local simulation timestamps.
- Deterministic continuation metadata.

Preserve existing schema readers.

Do not reinterpret existing fields without migration.

### G2. Maintain transactional consistency

A saved environment must represent one logically consistent simulation state.

Ensure that global and local states are not captured on incompatible sides of an exchange operation.

Validate every candidate snapshot before replacing live simulation state.

Reject corrupted, incomplete, incompatible, or physically invalid data atomically.

### G3. Expand replay and corruption testing

Include:

- Fresh-process continuation.
- Interrupted writes.
- Truncated records.
- Invalid schema identifiers.
- Invalid body identifiers.
- Duplicate local-domain identifiers.
- Nonfinite state variables.
- Negative inventories.
- Inconsistent exchange ledgers.
- Legacy save migration.
- Recovery from a corrupted newest slot.

Verify exact replay within the same supported numerical configuration where bitwise reproducibility is appropriate.

For cross-platform comparisons, establish justified numerical tolerances instead of promising unsupported bitwise identity.

---

## 13. Work Package H — Celestial Geometry and Future Orbital Integration

Investigate the limitations of the existing fixed distant-source stellar approximation.

The long-term stellar system must eventually support independent planetary orientations, orbital motion, and coherent illumination across planetary surfaces and space.

### H1. Audit coordinate semantics

Inspect the project's existing system coordinates, body identifiers, body-fixed frames, station placement, spacecraft navigation, save positions, and stellar-direction conventions.

Produce an explicit mapping between:

- System-space coordinates.
- Planet-centered inertial coordinates.
- Planet-fixed coordinates.
- Local tangent coordinates.
- Renderer coordinate conventions.
- Existing gameplay navigation coordinates.

Identify inconsistencies and ambiguous transformations.

### H2. Develop an experimental ephemeris module

Where justified by the current architecture, develop an opt-in mathematical prototype for deterministic planetary rotation and simplified orbital ephemerides.

Investigate:

- Independent rotation periods.
- Axial orientation.
- Orbital phase.
- Stellar direction in body-fixed coordinates.
- Seasonal illumination.
- Distinction between solar and sidereal periods.
- Long-duration numerical precision.

Use documented authored orbital parameters where available.

Where required parameters are missing, use explicitly labeled synthetic research configurations rather than silently changing the canonical stellar system.

### H3. Preserve gameplay coordinates

Do not activate orbital movement in the main gameplay world if doing so would invalidate existing terrain positions, docking targets, station placement, flight paths, or saves.

Validate transformations independently before attempting runtime integration.

Produce a migration and integration plan for future seamless interplanetary exploration.

---

## 14. Work Package I — Integration with Claude's Atmospheric Rendering

The environmental solver must be the authoritative source of physical weather state.

Inspect the current versions of the visual work previously associated with pull requests #9 and #10. Verify their latest status rather than assuming that the recorded historical revisions remain current.

Resolve technical integration conflicts on an isolated integration branch.

### I1. Establish a stable environmental snapshot interface

Provide documented access to appropriate quantities, including:

- Simulation time.
- Planetary identity.
- Stellar direction.
- Local surface temperature.
- Atmospheric temperature.
- Atmospheric density and pressure.
- Local wind vector.
- Aerosol concentration.
- Regional haze excess.
- Optical extinction.
- Direct-beam transmission.
- Cloud forcing proxies where scientifically justified.

Specify units, coordinate frames, update frequency, valid ranges, interpolation behavior, fallback behavior, and ownership.

### I2. Eliminate competing sources of truth

Ensure that visual components do not independently advance authoritative environmental time or overwrite simulated physical state.

Preserve Claude's authored presets as artistic inputs rather than treating them as physical prognostic variables.

Prevent global and regional aerosol extinction from being counted twice.

Ensure that dimensionless transmission is never incorrectly supplied to an extinction coefficient expecting inverse-length units.

### I3. Investigate regional visual forcing

Explore an efficient body-fixed regional forcing representation for:

- Cloud displacement.
- Spatially varying wind.
- Regional haze.
- Local dust concentration.
- Temperature-related atmospheric appearance.

A regional flow-map prototype or compact spatial field may be appropriate if it integrates cleanly with the existing visual architecture.

Do not replace the authored cloud material without coordination.

### I4. Produce integration evidence

When an appropriate Unreal runtime is available, verify:

- Day-night illumination agreement.
- Photosphere and directional-light consistency.
- Cloud motion during time acceleration.
- Cloud motion during pause.
- Restoration after loading.
- Regional haze transitions.
- Surface-to-orbit atmospheric appearance.
- Cooked material and texture availability.

If the required visual branch or engine is unavailable, test the typed interface and document the exact remaining integration requirements.

---

## 15. Work Package J — Runtime Performance and Numerical Infrastructure

Develop a comprehensive performance baseline for the increasingly complex environment engine.

Measure separately:

- Global solver cost.
- Vertical exchange cost.
- Regional transport cost.
- Parent-local coupling cost.
- Point-sampling cost.
- Optical path integration cost.
- Serialization cost.
- Initialization cost.
- Catch-up processing cost.
- Runtime memory consumption.

Where meaningful, report median and tail latency rather than averages alone.

### J1. Investigate optimization opportunities

Consider:

- Improved memory locality.
- Structure-of-arrays representations.
- Geometry precomputation.
- Allocation-free update paths.
- Cached sampling structures.
- Reuse of temporary buffers.
- Parallel execution across independent planetary environments.
- Deterministic work scheduling.

Adopt optimizations only when benchmark evidence supports them.

Do not introduce asynchronous execution merely because it appears architecturally sophisticated.

### J2. Investigate multiresolution and level-of-detail policies

Research whether the planetary environment can support multiple simulation fidelity levels.

Potential configurations include:

- Distant-body background simulation.
- Standard global planetary simulation.
- Higher-resolution active planetary simulation.
- Regional refinement near active gameplay locations.

Any resolution transition must preserve physical inventories and avoid visible discontinuities.

Investigate conservative remapping and the effect of resolution changes on deterministic continuation.

Treat adaptive refinement as experimental until sufficient evidence supports production integration.

### J3. Establish practical performance budgets

Derive recommended budgets from measured target hardware where available.

Separate host numerical measurements from actual Unreal game-thread and graphics performance.

Do not claim a particular game frame rate from solver microbenchmarks alone.

---

# ADVANCED AND STRETCH OBJECTIVES

## 16. Work Package K — Long-Duration Numerical Stress Testing

After completing major solver changes, extend the numerical validation program.

Construct a bounded test matrix covering:

- All four planets.
- Multiple grid resolutions.
- Multiple timesteps.
- Representative particle configurations.
- Strong and weak thermal forcing.
- Different stellar orientations.
- Different initial atmospheric states.
- Near-vacuum conditions.
- Polar transport.
- Long pauses.
- Time acceleration.
- Large simulation-time backlogs.
- Save-and-restore operations.

Repeat the established 100-rotation reference experiment when necessary to identify regressions.

If computational cost permits and a meaningful research question remains, extend selected stable experiments to several hundred planetary rotations.

Do not run longer simulations solely to increase the number of completed steps.

Use extended runs to investigate equilibrium, slow inventory drift, climate regime changes, numerical degradation, or long-term coupling behavior.

Where failures occur, preserve the failing configuration and produce a minimal reproducible case before revising the solver.

---

## 17. Work Package L — Automated Environmental Research Observatory

Develop a lightweight research and debugging interface for inspecting the planetary simulation.

Prefer extending existing project diagnostic tools and the standalone system atlas rather than introducing an unrelated application architecture.

The observatory should, where practical, support:

- Selection of any of the four planets.
- Global surface-temperature maps.
- Atmospheric-temperature maps.
- Wind-vector visualization.
- Pressure and density sampling.
- Suspended mineral maps.
- Optical-depth maps.
- Day-night terminator visualization.
- Climate time-series inspection.
- Energy and inventory budgets.
- Comparison of solver configurations.
- Comparison of grid resolutions.
- Inspection of local environmental domains.
- Loading of previously exported simulation results.

The visualization must consume data produced by the actual simulation or clearly identified prerecorded diagnostic fixtures.

Do not present decorative fabricated weather fields as live scientific simulation results.

Provide versioned and documented diagnostic data formats.

Add tests for data integrity, coordinate conventions, missing fields, and unsupported schema versions.

---

## 18. Work Package M — Gameplay Environmental Interface

Investigate how the physical simulation can influence actual exploration without destabilizing existing gameplay.

Design nonintrusive, opt-in interfaces for:

- Cockpit atmospheric measurements.
- Local weather information.
- Visibility estimates.
- Environmental observations during exploration.
- Geological survey conditions.
- Environmental sampling at mining locations.
- Changes in regional weather over time.
- Environmental reports associated with navigation targets.

Preserve the existing flight model and docking behavior.

Do not introduce major wind-induced flight behavior or rebalance spacecraft controls without explicit authorization and suitable integration evidence.

Where direct gameplay modification is premature, provide tested query interfaces and a clear future integration path.

Develop representative gameplay-oriented environmental scenarios that demonstrate why the new simulation matters to an explorer rather than remaining an invisible numerical system.

---

# SCIENTIFIC AND ENGINEERING ACCEPTANCE REQUIREMENTS

## 19. Verification Standards

Every new numerical component must have a verification strategy appropriate to its mathematical formulation.

Prioritize analytic solutions, manufactured solutions, conservation identities, independently implemented reference calculations, and controlled convergence studies.

At minimum, evaluate the following invariants whenever applicable:

- All required physical state variables remain finite.
- Physical inventories remain nonnegative.
- Internal conservative exchange does not create or destroy mass.
- Energy sources and sinks are explicitly accounted for.
- Horizontal velocities remain tangent to the planetary surface.
- Constant-field and symmetry tests behave as expected.
- Save restoration preserves logically consistent state.
- Invalid state is rejected before modifying live data.
- Existing reference configurations retain their established behavior.

Use the reported reference inventory error as a regression baseline.

For new closed-inventory tests, investigate relative conservation residuals above 10⁻⁹. This is an initial engineering acceptance target, not permission to conceal a failed conservation law behind an arbitrary tolerance.

Any alternative threshold must be justified by the formulation, physical scale, numerical precision, and independently measured behavior.

Experimental schemes may exhibit meaningful trade-offs. Record unsuccessful approaches rather than hiding them.

---

## 20. Regression Requirements

Protect existing functionality throughout the development process.

Relevant regression coverage includes:

- Root world initialization.
- Atmospheric equilibrium queries.
- Planetary coordinate transformations.
- Pilot and spacecraft save compatibility.
- Navigation targets.
- Geological exchange.
- Surface flight.
- Landing.
- Orbital docking.
- City transit.
- Express-train journeys.
- Existing cloud traversal.
- Existing system atlas.
- Legacy environmental checkpoints.
- Four-planet deterministic simulation.

Do not remove or substantially weaken existing features to accommodate the new atmospheric architecture.

When a pre-existing defect is discovered, distinguish it from regressions introduced by this mission.

---

## 21. Documentation and Durable Research Evidence

Maintain the existing documentation structure and create additional documents where necessary.

Suggested new deliverables include:

- `Docs/PhaseIIEnvironmentMission.md`
- `Docs/PhaseIIEnvironmentProgress.md`
- `Docs/PlanetaryClimateDynamics.md`
- `Docs/VerticalAtmosphereModel.md`
- `Docs/AdvancedSphericalTransport.md`
- `Docs/MultiscaleEnvironmentCoupling.md`
- `Docs/AerosolLifecycle.md`
- `Docs/EnvironmentPerformance.md`
- `Docs/CelestialEnvironmentIntegration.md`
- `Docs/PhaseIIAcceptanceReport.md`
- `Docs/PhaseIIHandoff.md`

These filenames are suggestions. Reuse existing documents if doing so creates a clearer and less redundant project structure.

Store meaningful experimental results, diagnostic datasets, benchmark summaries, independent verification code, and reproducible plotting scripts.

For each important experiment, document:

- Research question.
- Starting configuration.
- Model assumptions.
- Mathematical formulation.
- Implementation revision.
- Test procedure.
- Numerical results.
- Interpretation.
- Limitations.
- Reproduction command.

Cite scientific and technical references that were actually consulted.

Do not invent citations or imply that a fictional planetary model has been empirically validated against observations of a real planet.

---

## 22. Git and Collaboration Requirements

Create coherent checkpoint commits after substantial validated milestones.

Use descriptive commit messages.

Preserve the project's existing branch history.

Do not:

- Force-push.
- Perform destructive resets.
- Delete unrelated branches.
- Overwrite the owner's uncommitted work.
- Commit secrets or private credentials.
- Add unnecessary generated binaries or oversized datasets.
- Merge experimental work into main without authorization.

If publication is authorized and supported by the available tools, publish checkpoints to an appropriate dedicated development branch.

When concurrent development is detected, reconcile through a separate integration worktree or branch rather than modifying another agent's active working state.

Record the relationship between local and published commits when their hashes differ.

Keep the existing PR #13 review context intact.

---

## 23. Continuation Strategy

Do not stop after completing the repository audit.

Do not stop after the first successful experiment.

Do not stop after creating the first implementation of a new solver.

After completing each core milestone, identify the highest-value remaining task and continue.

Prioritize work according to the following dependency order:

**Tier 1 — Release-critical work**

- Repository and baseline verification.
- Native build acceptance or precise blocker isolation.
- Regression protection.
- Existing renderer integration requirements.

**Tier 2 — Scientific and numerical development**

- Climate energy budgets.
- Higher-accuracy transport.
- Physically budgeted aerosols.
- Vertical atmospheric experiments.

**Tier 3 — Multiscale systems**

- Conservative global-local coupling.
- Local terrain forcing.
- Persistent regional state.
- Performance optimization.

**Tier 4 — Broader system integration**

- Claude's rendering integration.
- Celestial geometry experiments.
- Environmental observatory.
- Gameplay-facing environmental interfaces.

**Tier 5 — Extended research**

- Adaptive or multiresolution simulation.
- Long-duration climate sensitivity studies.
- Further improvements justified by the measured limitations of earlier work.

Tasks may be reordered when dependencies, available hardware, or experimental findings make another sequence more productive.

A genuine blocker in one work package does not justify abandoning unrelated packages.

---

## 24. Final Deliverables and Completion Criteria

The mission is considered complete only when the required development work has been carried out and its status is supported by inspectable evidence.

The final report must distinguish clearly between:

- Implemented and validated functionality.
- Implemented but experimentally limited functionality.
- Implemented but not yet verified in Unreal Engine.
- Research prototypes.
- Rejected approaches.
- Unresolved scientific questions.
- Environment-dependent blockers.
- Remaining owner decisions.

For every major work package, provide:

1. Status.
2. Relevant implementation paths.
3. Relevant commit identifiers.
4. Test and experiment evidence.
5. Measured results.
6. Known limitations.
7. Recommended next action.

Provide a consolidated acceptance matrix with explicit PASS, FAIL, BLOCKED, or NOT RUN statuses.

Do not mark a blocked or unexecuted test as passed.

Provide an exact restart point that allows another agent to continue without repeating your investigation.

If the available execution budget ends before the entire mission is complete, deliver the latest coherent checkpoint, all reproducible evidence, and the prioritized remaining task ledger. Do not falsely declare the pursuing goal complete.

---

## 25. Immediate Execution Instruction

Begin now.

First inspect the current repository and determine whether the verified starting revision has advanced.

Read the previous mission, development handoff, numerical validation reports, source implementation, and relevant collaboration documents.

Establish the reproducible baseline and identify the most valuable unresolved engineering problem.

Then begin actual implementation and experimentation.

If native Windows acceptance is unavailable, isolate that blocker promptly and continue immediately with climate research, numerical transport improvements, aerosol lifecycle modeling, vertical atmospheric dynamics, and conservative regional coupling.

Work through the core development program systematically.

Use the advanced objectives to extend the project beyond the first successful results.

Your objective is to maximize meaningful, scientifically defensible, tested, and reusable development progress while maintaining the integrity of STAR-PROJECT.

Do not substitute planning for execution.

Do not substitute documentation for working functionality.

Do not substitute numerical stability for physical accuracy.

Do not substitute host-side tests for native runtime acceptance.

Continue advancing the project as far as the available tools, permissions, and computational resources responsibly permit.
## 26. Mandatory GitHub Publication, Pull Request, and Project Handoff

All成果 produced throughout this mission must be preserved and published to the official STAR-PROJECT GitHub repository:

https://github.com/zhanbo1208/STAR-PROJECT

GitHub publication is a mandatory engineering deliverable, not an optional administrative task.

### 26.1. Continuous Publication of Development Progress

Do not wait until the entire mission is complete before publishing your work.

After each substantial and validated development milestone:

- Create a coherent Git commit with a descriptive commit message.
- Push the commit to the designated development branch.
- Publish the corresponding source code, documentation, test scripts, research findings, validation evidence, and reproducible experimental results.
- Update the development progress ledger and technical handoff documents.
- Verify that the remote repository contains the intended changes.

Ensure that other development agents can inspect, reproduce, and continue your work directly from GitHub without requiring access to your local execution environment.

### 26.2. Comprehensive Final Repository Synchronization

Before concluding the mission, conduct a comprehensive audit of all locally generated project deliverables.

Ensure that all relevant and repository-appropriate成果 have been committed and pushed, including:

- Complete source code and implementation changes.
- Mathematical and physical derivations.
- Scientific research findings.
- Numerical algorithms and experimental implementations.
- Automated tests and validation infrastructure.
- Benchmark results and diagnostic datasets.
- Reproduction scripts.
- Architecture and integration documentation.
- Configuration files.
- Technical handoff documents.
- Known issues and outstanding development tasks.

Do not leave meaningful project deliverables exclusively in the local workspace.

Exclude credentials, private information, temporary build caches, redundant generated binaries, and other files prohibited by repository policies. Use the project's established Git LFS conventions where necessary.

### 26.3. Pull Request Submission

Upon reaching a coherent integration milestone, create or update a comprehensive Pull Request targeting the repository's `main` branch.

Reuse the existing PR #13 when the continuation remains within its original scope. Otherwise, create a dedicated continuation PR and explicitly reference its dependencies.

The Pull Request must include:

- A comprehensive executive summary.
- A detailed description of implemented systems.
- An explanation of significant architectural decisions.
- Scientific and mathematical contributions.
- Numerical validation results.
- Performance benchmarks.
- Regression testing results.
- Native Unreal Engine acceptance status.
- Compatibility and migration considerations.
- Integration requirements for other development agents.
- Known limitations and unresolved blockers.
- Reproduction instructions.
- A complete acceptance checklist.
- Recommended next-stage development priorities.

Mark the Pull Request as ready for review only when the applicable acceptance requirements have been satisfied. Otherwise, retain it as a draft and explicitly document the remaining release gates.

### 26.4. Project Supervisor Review and Main Branch Integration

The project supervisor retains final authority over integration into the canonical `main` branch.

Your responsibility is to deliver a technically coherent, thoroughly tested, properly documented, and reviewable integration candidate.

Do not independently merge into `main`, bypass repository protections, or force-push existing branches.

The project supervisor will review the submitted Pull Request, evaluate its scientific and engineering quality, resolve any remaining integration concerns, and authorize its eventual merge into the main development branch.

Ensure that the Pull Request contains sufficient evidence for the supervisor to make an informed integration decision without reconstructing your entire development process.

### 26.5. Final Remote Verification

Before declaring the mission complete, verify:

- All intended commits exist on GitHub.
- All relevant development branches are synchronized.
- All required deliverables are remotely accessible.
- The Pull Request targets the correct base branch.
- Its head revision corresponds to the intended integration candidate.
- No important project成果 remain unpublished.
- Another agent can reproduce and continue the work from the published repository.

Provide the final repository URL, development branch name, latest published commit SHA, Pull Request URL, and exact restart instructions.

If publication fails because of authentication, permissions, connectivity, or repository restrictions, preserve all local work, document the exact failure, and prepare the complete candidate for subsequent publication. Do not falsely claim that unpublished work has been pushed.

**The mission must not be declared fully complete until both the engineering deliverables and the GitHub publication requirements have been satisfied.**

GitHub must serve as the durable, authoritative record of the project's completed development work and the primary handoff mechanism between Codex, Claude Code, the project supervisor, and future development agents.
