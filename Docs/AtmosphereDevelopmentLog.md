# Four-planet environment development log

## Mission and baseline

Continue the owner's dynamic planetary environment mission on `codex/dynamic-planetary-environment`. The acceptance target is a single authoritative simulator in the main UE project, shared with the standalone expedition's weather implementation, with deterministic time, four body states, regional sampling, optical output, preservation of existing checkpoints, measurements, and a verified Windows build when available. Claude owns cloud materials and visual direction. The owner retains merge authority.

Starting upstream `c1f23bcf846ee7434c0ff124ebc315e0a0a1fd71`, latest release tag `v0.8.0`; clean checkout before this mission. Both other upstream heads are ancestors of main (`1b505b1` atmosphere/geology and `65147f9` Mission Guidance). The atlas remains an independent HTML application. PR #9 targets orbital proxies and regional dust; #10 adds wind-driven visual state on its own branch. The full-scale volcanic sample was already validated on `6672899` and archived at `1878dee` in the collaborating fork.

### Runtime audit

The root scene places Meridian at the origin, uses an authored station and quantum route, a four-skid landing check, and body-relative flight controls. Its V instrument reads the equilibrium column; sample lockers use regulated pressure. Root stable celestial IDs begin at 1; expedition planet indexes begin at 0. The expedition has an independent Unreal project under Playtests/MissionGuidance with four dynamic globes, a fixed 15 s climate update, species exchange, local Redbank mine dust, and flight instruments tied to local air. The initial root does not run these globes. Import the solver while preserving each game's existing authored baseline and save semantics. Keep local weather sampling separate from global sky optics.

### Verification environment

Linux, GNU C++ 14.2, Git LFS 3.6.1. The repository lists 1,323 LFS paths. The initial checkout holds pointers, including the basin cloud material. No UE 5.8.4 Editor, UHT, Windows SDK or Windows packaging target was available on this runner. No baseline native game suite, visual travel, or six-process save test could be executed here. The legacy Three.js preview smoke passed before changes. Current root tests include DockArrival, QuantumTrip, MouseFlight, VesselMotion, BasinTraverse, station/transport and checkpoint coverage. They are separate from playable expedition tests. Preserve default input, travel times and authored station coordinates. Reuse Windows test commands in the handoff.

### First portable checks

The high-latitude zonal wave experiment exercises the production face-flux solver under a prescribed solid rotation. Cases cover the seam, a zonally constant field, explicit settling into the surface reservoir, and three grid resolutions. See Tools/WeatherValidation and the measured CSV under Docs/EnvironmentValidation. No renormalization is applied.

## Published checkpoints and next gate

| Published commit | Reviewable result | Checks or remaining gate |
|---|---|---|
| `d4eebaa`, `b4d7ef3` | Share the expedition kernel and add environment clock/solar geometry | Portable four-planet rotation, pole, restore and rate tests |
| `866080b` | Bound finite-volume step, upgrade momentum and perturbed hydrostatic reconstruction | Warm-column residual below 8e-10, polar pulse mass residual below 7e-15 |
| `dbb60bc`, `d09e96a` | Connect weather/sky/HUD and persisted cloud phase to the root game; typed PR #10 visual adapter | Host replay and bridge tests pass; integrated material cook and rendered gameplay pending |
| `988efa3` | Schema-2 snapshot and schema-1 migration | Exact four-body host process replay, six invalid-state cases rejected |
| `0e7337d`, `6a6c1a8` | 100 rotations, resolution/timestep runs, perturbation and cost data | 3 million steps, max species/dust inventory drift below 7e-13 |
| `87cc0bd` | Four-world physical maps and CSV exporter | 1,160 samples in the one-rotation run |
| `7f7bb03`, `630b7e3` | Win64 packaging staging, acceptance driver and fixed-light cloud benchmark | Windows build, 37 declared root automation cases and 6 restart processes pending |
| `28b2831` | Optional face-integrated velocity stencil | Tilted solid rotation, nonlinear flow, four 10-rotation stress trials and paired timings; default policy unchanged |

Review [PR #13](https://github.com/zhanbo1208/STAR-PROJECT/pull/13). Branch source trees were compared at every published checkpoint. The task stays open for native acceptance and combined artistic integration. If a matching Windows runner is available, start with the package and independent restart checks in the [handoff](AtmosphereDevelopmentHandoff.md). A Linux continuation can investigate higher-order monotone reconstruction using the compact-bell and nonlinear divergence tests; keep alternatives opt-in and record accuracy, positivity, memory and cost. Verify current heads and existing experiments before duplicating any work.

### Four-body thermal closure from checkpoint 7060cd6

The portable suite now includes an independent ledger for the default 290-cell solver. Run
`python3 Tools/WeatherValidation/run.py /tmp/star-budget --rotations 1` and compare
`thermal_budget.csv` with the [committed result](EnvironmentValidation/thermal_budget.csv).
Each world takes 15 s midpoint-sun steps for its own first rotation. Before each step the
ledger integrates absorbed sunlight, prescribed downward IR and emitted ground radiation.
It compares their net input with the measured change in equal-area mean thermal storage
(air enthalpy plus skin and condensate sensible heat, minus the latent heat of condensate).
Horizontal transport cancels in the global sum. Sensible exchange and phase transfers are
internal. Wind kinetic energy and its dissipation are outside this thermal model.

All four worlds cooled during spin-up. Net storage change ranged from −17.25 kJ/m² (Rime)
to −698.53 kJ/m² (Ferrum). Maximum absolute cumulative residual was 2.75e-7 J/m² or less,
and maximum single-step residual was below 8.82e-8 J/m². A temporary negative control that
credited only 99% of the sensible heat to the air failed the closure assertion. This establishes
global bookkeeping for the specified forcing, leaving regional flux accuracy, long-term
thermal equilibrium, and Windows gameplay acceptance open.

### Regional enthalpy transport from checkpoint db68ac5

The [regional heat experiment](../Tools/WeatherValidation/RegionalHeat.cpp) starts a pair
of production globes with identical ground, gas inventory and solid-body zonal winds.
One receives an air-enthalpy perturbation with exact cell means of
`A cos(latitude) cos(longitude − π/4)`, with longitude measured from the test region's
west edge. The region spans longitudes 0 to π and every nonpolar ring. Each polar cap
has zero longitudinal mean perturbation. The amplitude is 1% of the smallest baseline
air enthalpy on that grid. Over one step the paired ground radiation inputs agree.
The shared storage calculation includes both surface and air, so local sensible and phase
exchange cancel and the change in the regional difference measures horizontal transport.

The independent reference integrates the cosine translated by `equatorial speed × dt / radius`
over exactly the same strip. Rates are per square metre of the entire planet. Across four
worlds and both wind directions, absolute relative errors were 21.48–29.86% on 6 rings,
13.10–13.20% on 12, 6.18–6.96% on 24 and 3.03–3.52% on 48. All 32 cases produced the
correct sign. In a temporary build omitting only the air-heat face transfer, the four-body
global thermal ledger passed and the regional check failed. This test measures the response
to one smooth wave over five seconds; sustained day-to-night heat redistribution under
evolving winds still requires a separate experiment.

Reproduce with `python3 Tools/WeatherValidation/run.py /tmp/star-regional --rotations 1`.
Compare `regional_heat.csv` to the [committed output](EnvironmentValidation/regional_heat.csv).

### First-rotation day/night transport from checkpoint 3c83e7f

The [terminator diagnostic](../Tools/WeatherValidation/DayNightHeat.cpp) advances each
world with its default dynamics and a rotating sun for one full rotation at 6, 12 and
24 rings. Each step uses the same midpoint sun as the weather kernel. The probe sums
the signed donor-column air enthalpy carried by winds across faces whose cell centres
lie on opposite sides of the terminator. It independently estimates net import from
the change in night-side thermal storage less net infrared input; nightside direct
sunlight is zero. It holds the night mask fixed across each step, then recomputes it
for the next step. This excludes heat reclassified when dawn or dusk passes a cell.
The discrete boundary follows mesh faces, including those around the polar caps.

[Rates](EnvironmentValidation/day_night_heat.csv) are first-rotation time averages per
square metre of **total planetary surface**. Default 12-ring net imports into night
are +1.492, −1.033, +0.0864 and +2.359 W/m² for Meridian, Ferrum, Rime and Cinder.
Meridian's gross day-to-night and reverse rates are 212.245 and 210.753 W/m².
Signs agree at all three resolutions; Ferrum shifts to −0.933 W/m² at 24 rings.
The largest single-step discrepancy between face flux and storage was below
5.53e-9 W/m². A temporary build that reduced only enthalpy transport by 1% failed
the per-step closure assertion. These measurements cover spin-up from the authored
atmospheres. Convergence to a late-time climate and physical accuracy of the winds
require further evidence.

Run `python3 Tools/WeatherValidation/run.py /tmp/star-terminator --rotations 1`
and compare its `day_night_heat.csv` with the tracked output.

### Ferrum heat transport over 32 continuous rotations from f67be7d

The terminator probe can now retain evolving weather and absolute solar time across
rotation boundaries while resetting only the flux accumulators. Run the extended case
with `python3 Tools/WeatherValidation/run.py /tmp/star-ferrum --rotations 1 --ferrum-heat-series`.
The extra switch runs Ferrum for 32 of its 19-hour rotations on each of the 6-, 12-
and 24-ring grids. The standard one-rotation output retains its original format.

All [96 rotation means](EnvironmentValidation/ferrum_heat_series.csv) show net air
enthalpy export from the night side. On the default grid, export increased from 1.033
W/m² in rotation 1 to 1.616 W/m² in rotation 32. The final coarse and fine values
were 1.516 and 1.546 W/m². The independent storage/radiation budget agreed with the
face sum to within 4.93e-10 W/m² on every step, normalized by total planetary area.

For interpretation, the probe splits donor air enthalpy into column heat capacity
times the authored equatorial reference (310 K) and the remainder associated with
the donor temperature departure from that reference. On the default grid in rotation
32 these fluxes were −1.751 and +0.135 W/m² respectively (positive into night).
The first term measures transport of gas heat capacity across the discrete moving
night boundary with the mask held fixed during each step. Both terms depend on the
chosen reference. The persistent sign describes total model enthalpy transport;
it does not establish export of a warm anomaly or a steady-state climate.

### Redbank walking-scale mineral plume from c5b0eab

The [Redbank host probe](../Tools/WeatherValidation/RedbankPlume.cpp) compiles the
expedition's own globe, atmosphere profile and road dust implementation. It drives the
24 two-metre road bands with sampled north wind at Ferrum's authored landing direction
(−X), refreshing climate at 15 s under a reproducible test sun. Each run covers ten
108 s crusher cycles. The road and gallery sample positions are 12 m apart at 1.75 m
eye height. The closed 320 kg mine inventory is distributed across the loading plant,
airborne bands and deposited stock. The global wind supplies forcing only.

The [four timestep runs](EnvironmentValidation/redbank_plume.csv) bound inventory drift
below 1e-11 kg. At fine resolution (0.025 s), road peak extinction was 0.43954/m; at
that instant the sheltered gallery measured 0.00534/m. The timestep differences in
mean road extinction approximately halved at each refinement. At 40 s into each cycle
the probe independently integrates the spatial extinction field over its horizontal
support and the lowest 45 m, dividing by 430 m²/kg to recover suspended mass.
The relative deficit of 0.02896% is consistent with midpoint quadrature on 0.25 m
vertical intervals and the omitted exponential tail above 15 scale heights. A temporary
1% reduction in the extinction coefficient failed the check while leaving the mass
equations intact. These data measure local dust extinction alone; total in-game
visibility also uses the background gas and global aerosol field.

Reproduce with `python3 Tools/WeatherValidation/run.py /tmp/star-redbank --rotations 1`
and compare `redbank_plume.csv` with the committed output. A two-way globe/patch mass
budget and a packaged Windows road traversal remain separate acceptance items.

### Two-way Redbank exchange from f88fa33

The expedition dust field now exposes an optional open-boundary step. North-edge
inflow equals the prescribed shallow dust column (kg/m²) times the effective 29 m
strip width, crosswind speed and substep duration, limited by the parent stock
available at the start of the interval. Airborne mass leaving the last band is
reported as export. Gallery capture, settling and crusher recovery operate as
before. The existing gameplay step retains its closed stock of 320 kg.

The [host driver](../Tools/WeatherValidation/RedbankExchange.cpp) debits imports
and credits exports to one Ferrum cell in kg/m² every 15 s before advancing its
weather. It uses the nearest cell centre to the landing direction; wind uses the
interpolated site sample. The test measures the actual rounded change in the
parent column times its area before the climate step. Adding those changes to
the mine inventory change isolates the exchange residual from planetary transport
and deposition. A separate depleted-donor case caps inflow at 1 gram.

Across ten crusher cycles, three grid sizes and three prescribed inlet fractions,
the largest cumulative exchange residual was below 8e-8 kg; the largest local
15 s residual was below 6.1e-13 kg. On 12 rings with 1% of the parent column
available to the shallow layer, the mine imported 0.14438 kg and exported 1.21376 kg.
Using the entire column as a stress case reversed the net flow: the mine gained
13.15152 kg. The fractions are experimental inputs. The parent represents background
dust and the mine starts with a separate mineral stock. A physical near-surface
mixing model, footprint weights, and restart support for a changing local inventory
are still required before enabling open exchange in the game. The current mine
journal intentionally validates a closed 320 kg inventory.

Reproduce with `python3 Tools/WeatherValidation/run.py /tmp/star-exchange --rotations 1`
and compare [redbank_exchange.csv](EnvironmentValidation/redbank_exchange.csv).

### Redbank boundary ownership from 67b5900

The previous probe booked both fluxes to the nearest cell centre to the landing site.
The district frame in SurveyFieldDistrict.cpp places road east along −Y and road north
along +Z on Ferrum's equator (landing normal −X). The 24 two-metre bands extend from
+40 m north to −8 m. Their triangular along-road profile spans east coordinates 76 to
134 m. Inflow crosses the north face; suspended outflow crosses the south face. Each
edge lies wholly inside one parent cell on the four tested grids, so its full flux
belongs to that cell. Interior footprint area does not enter this boundary flux integral.

The probe projects both endpoints of each edge using the nominal Ferrum radius and the
district tangent plane. At this site the endpoints bound each edge's latitude and
longitude; an edge whose endpoints resolve to different cells is rejected. This is
specific to the authored footprint. The shared globe lookup uses the finite-volume
ring boundaries, longitude sector edges and both polar caps. All cell centres on each
tested grid map back to their own cell.

On the default 12-ring grid, cell 157 supplies the inlet and cell 133 receives outflow.
The 11-ring control places both edges inside cell 122. At 1% accessible column on the
default grid, 0.144382 kg entered the mine and 1.213764 kg left it over ten crusher
cycles. Across all twelve cases the maximum absolute cumulative exchange residual was
6.78e-7 kg. Each distinct cell's signed change is also checked every 15 s. Redirecting
outflow to the inlet in a temporary build failed that check, even though both transfers
were still booked to the globe. Open exchange remains confined to the numerical driver.

Run `python3 Tools/WeatherValidation/run.py /tmp/star-footprint --rotations 1` and compare
[redbank_exchange.csv](EnvironmentValidation/redbank_exchange.csv). Variable-inventory
save/restore and near-surface mixing calibration remain open.

### Open-inventory restart from 11d1777

The Redbank field now accepts an explicitly open inventory when restoring its two
reservoirs and 24 airborne bands. The expected mass is the original 320 kg plus
cumulative imports minus cumulative exports; the caller stores both totals alongside
the parent weather state. Restoration validates finite nonnegative reservoirs and
flux totals and the existing 1 g mass tolerance before applying any field. The normal
expedition reader continues to validate the original closed-stock payload.

The 12-ring [host replay](../Tools/WeatherValidation/RedbankExchange.cpp) writes a
versioned numerical fixture at 555 s after the parent exchange and climate tick.
It includes the accessible-column fraction, simulated time, both flux totals, every
Ferrum weather column and the local inventory. The writer continues uninterrupted to
1080 s. A separate process loads the fixture and advances the remaining 525 s.
The two final round-trip-precision state files must match byte for byte. Cases cover
1% accessible column (net loss) and 100% (net gain). Invalid cumulative fluxes, an
inconsistent ledger and a negative band are rejected without changing the live mine.
The legacy closed-stock reader rejects each open checkpoint in these two scenarios.

Run `python3 Tools/WeatherValidation/run.py /tmp/star-redbank-replay --rotations 1`.
The [results](EnvironmentValidation/redbank_replay.csv) include final mine mass and
the SHA-256 of each continuous final state. Compare hashes on the same numerical
toolchain. This exercises fresh-process reconstruction with the production solver;
the fixture is specific to the Ferrum test geometry and tick schedule. Coupled
Unreal slot serialization, corruption detection for the full record and native
restart acceptance are still pending.

### Four-planet continuation from published a2e0cec

The local environment checkout was clean at 7060cd6. The upstream review branch was eight commits ahead. Development resumed at a2e0cec after a fast-forward. Remote main remained c1f23bc. The four original remote heads and the existing session-only checkpoint were retained. A separate clean archive of the starting source passed the 10-rotation suite, all 12 temporal refinements, the independent polar transport oracle, checkpoint replay and preview smoke. A second baseline run completed 100 rotations of each planet. Git LFS 3.6.1 and GCC 14.2 were available on Linux x86-64.

| Published milestone | Evidence and result |
|---|---|
| 724a6d8 · Packaged restart evidence | Six copies of a successful unphased no-op passed the old host check. Each of Port, Field and Orbit now needs exactly one matching write marker and read marker under the run-specific profile, with a successful engine result. |
| 0957418, 6fd87cb · Stellar forcing in weather saves | Reproduced divergent four-body continuation when reopening a schema-2 save with a different map sun. Persisted the fixed stellar forcing direction in schema 3, kept old formats readable, and replayed a changed-map save in a separate process. Golden CRCs generated by the previous implementation check both legacy encodings. |
| d7d6f27 · Polar thermal benchmark | Coupled prescribed thermal advection and sensible exchange against an analytic rotating dipole. Eleven cases tested spatial refinement, timestep halving, bounds and stationary relaxation. |
| 5d50eb0, 1e31036 · Ferrum inlet | Replaced an arbitrary fraction in the opt-in experiment with an explicitly assumed vertical overlap. Sampled the source that places the ore road to determine the inlet height. At 928 points the highest floor/terrain mismatch was 2.01 µm. |
| e33061c · Express route | Require a dedicated game process with route auditing, the UE report and six ordered milestones in its per-frame data. The combined Windows evidence-parser suite passed ten host tests. |
| b7f5982 · Bounded dust transport | All 18 full-turn runs remained nonnegative. The optional limiter improved peak retention and L1 error, but increased medium-grid quarter-turn centroid error. All four bodies completed ten additional rotations under the option and reproduced the next step after packing and restoring. |
| ee9518b, caef510 · Regional sightline | Root subsystem API and shared numerical helper use the same current grid and optical profile. Compared four bodies in 48 radial/limb runs and measured CPU query cost. |
| 684f3a2, 829cc9a · Reproduction and pursuit | Generated the polar transport figure from committed data and preserved the complete 30-section assignment in `Docs/AtmosphereMission.md`. |
| 17c3feb · Claude interface | Rechecked PRs #9 and #10, corrected the terrain-relative haze sampling position and mapped the different material units. The visual adapter compiled against the current #10 declaration with a host stub. Native compositing and asset cooking remain open. |

The complete candidate replay used `python3 Tools/WeatherValidation/run.py /tmp/star-atmosphere-final-terrain --rotations 100 --ferrum-heat-series`. At default resolution the four worlds reproduced all the physical columns of the original century dataset at their published precision, across 3,000,000 simulated steps. The maximum relative inventory drift was 6.9733484098e−13. Nineteen deterministic diagnostic files matched the corresponding committed files byte for byte. This includes the new thermal, optical, compact plume and terrain probes. Runtime timings are measurements and are excluded from byte comparisons. [Candidate century rows](EnvironmentValidation/century_replay.csv) · [A–L report and reproduction](AtmosphereDevelopmentHandoff.md)

The Linux preview and fresh-process native-kernel replay passed. The Win64 driver was invoked and reported its missing Windows/graphics dependency before build. The host carried 122 LFS pointer files under root Content. No UHT, Windows cook, packaged game run or player-controlled flight was available here. The next runtime gate is one exact-candidate UE 5.8.4 build with the complete automation suite, six journal processes, the dedicated transit route and an actual Meridian surface-to-station traversal. An independent research continuation can test whether the Redbank import conclusion survives alternative admissible vertical capture profiles before adding a coupled, versioned expedition journal. The complete assignment remains open.

### Matched Redbank capture profiles after 1c9ca89

The next Linux checkpoint bounded the unresolved Redbank capture closure without changing gameplay.
Three nonnegative vertical efficiency profiles were assigned the same integrated reach and tested at
0.25, 0.5, 1, 3, 10 and 30 m. Every case used the 928-point authored inlet terrain, the production
Ferrum globe, evolving winds and the two-way inventory ledger.

At a fixed depth, profile-shape spread ranged from 0.013% to 1.534%. Changing the depth across the
scenario range changed import by a factor of 118.17. The road remained a net exporter in all 18
cases. Terrain reduced every captured fraction by 0.1823% relative to datum because the parent
vertical density is exponential and the same sampled heights apply to every matched kernel. The
largest combined parent/road residual was 1.68e-7 kg. Analytic fractions agreed with independent
midpoint integration within 1.66e-8 relative. GCC undefined-behavior sanitization reproduced the
optimized CSV exactly, and the full one-rotation host runner completed with the new report.

[Derivation and interpretation](EnvironmentValidation/RedbankSensitivity.md) ·
[18-row output](EnvironmentValidation/redbank_sensitivity.csv)

### Century aerosol support budget after 501e34a

The next independent checkpoint addressed the unresolved long-term haze budget without
changing production defaults. A new host experiment evolves an untouched reference and
a controlled production globe for every planet. After each 15 s step, the controlled
globe transfers only the mismatch from the existing surface reservoir to air, or from
air back to the surface. Transfers are proportional to the donor reservoir. The total
mineral ledger is closed, and every non-dust field must remain exactly equal to the
reference after every step.

The paired 100-rotation run completed 6,000,000 production steps. Untouched Meridian,
Ferrum and Rime retained 5.77e-27, 6.44e-18 and 1.55e-40 of their authored airborne
means. Maintaining those means required +1.0093e-9, +1.6149e-9 and +2.0186e-10
kg/m²/s of supplemental entrainment. Cinder naturally reached 6.0381 times its
authored mean; holding the lower target required net deposition of −2.9286e-10
kg/m²/s. Maximum relative total-dust drift was 1.20e-13, all reservoirs remained
nonnegative and every controlled non-dust state matched its paired reference exactly.

This is a budget bound, not a new physical source model. It leaves the kernel, authored
optical depths and renderer ownership unchanged. A localized finite active layer,
volcanic or frost process still needs world-building constraints and native Windows
visibility acceptance before any default can be revised.

[Method and decision boundary](EnvironmentValidation/AerosolSupport.md) ·
[Century output](EnvironmentValidation/aerosol_support.csv)

### Active-area haze support after aa41784

The global support rate alone did not determine whether a localized source could sustain
playable visibility. A second production-kernel experiment selected nested, evenly spaced
active cells by spherical farthest-point sampling and allowed only those cells to recycle
surface mineral into the air. Nine coverage fractions from 5.17% to 100% were followed
for 100 rotations on Meridian, Ferrum and Rime. Cinder was excluded because its authored
mean needs a net sink under current winds.

All 27 cases supplied the ideal global budget without exhausting their source stock.
The 5.17% cases retained at least 84.45% of the original active surface reservoir because
concentrated aerosol settled back into the same cells. Spatial opacity was the failure:
local columns reached 19.28–19.91 times the target while inactive regions fell effectively
clear. At 50% coverage, maxima were 2.00–2.01 times target and minima were 0.20–0.45%.
Even 95.17% coverage left the unsupplied cells at 0.40–3.36% of target after 100 rotations;
the final spatial RMS error remained 21.3–22.4%. Global activation held local columns
within 0.8% of target.

The maximum relative total-dust error was 6.13e-13 and all winds remained below the
6 m/s lifting threshold. The experiment shows that a globally correct source can still
give a severely incorrect regional visibility field under current diffusion and settling.
It does not select a stronger unresolved mixing law or a physical emission footprint, so
gameplay defaults and Claude-owned visual assets remain unchanged.

[Method and interpretation](EnvironmentValidation/AerosolCoverage.md) ·
[27-row century output](EnvironmentValidation/aerosol_coverage.csv)

### Supported horizontal mixing range after 9c2dd27

The next experiment retained the 50%-coverage farthest-point source map and swept the
production globe's complete supported dust-diffusivity range. The API clamps the input
at 1.0e6 m²/s, so the six tested coefficients were 800, 8,000, 80,000, 400,000,
800,000 and 1,000,000 m²/s. Requests above the cap were not misreported as new cases.

After 100 rotations, the default 800 m²/s cases reproduced the prior coverage output.
The maximum supported coefficient reduced spatial RMS error from 98.53% to 13.73% on
Meridian, 95.10% to 50.56% on Ferrum and 99.41% to 21.68% on Rime. It did not homogenize
any world. Final local ranges at the cap were 0.739–1.405, 0.310–1.969 and 0.624–1.573
times the authored target respectively. Ferrum's free-diffusion RMS length covered only
12.0% of its circumference over its shorter 100-rotation duration.

All 18 cases supplied the ideal source budget with no stock shortfall. Maximum relative
total-dust error was 1.27e-14 and winds remained below the 6 m/s lifting threshold. The
result rules out fixing the tested localized steady source merely by selecting a larger
coefficient already accepted by the API. It does not justify lifting the cap or changing
the default without residence-time, particle and local-opacity constraints.

[Method and decision boundary](EnvironmentValidation/AerosolMixing.md) ·
[18-row century output](EnvironmentValidation/aerosol_mixing.csv)

### Particle residence sensitivity after cf6fe37

The next checkpoint retained the production 800 m²/s dust diffusivity and the same
50%-coverage active source, then replaced only the two-day mineral phase exchange with
an exact first-order settling law. Residence times were 2, 7, 30, 100, 365, 1,000 and
3,650 days. Each local transfer reconstructed its receiving reservoir from the
pre-transfer total so that sub-ulp deposits into a much larger surface stock did not
create diagnostic drift. The conservation threshold remained unchanged.

The two-day rows reproduced the preceding coverage experiment at printed precision.
One-year residence left spatial RMS errors of 19.77% on Meridian, 10.30% on Ferrum and
31.64% on Rime. Ten years was the first tested residence below 5% on all three worlds:
3.26%, 3.87% and 4.43%, respectively. That setting still left local ranges of
0.950–1.140, 0.953–1.235 and 0.933–1.126 times the authored target. It required only
0.0548% of the two-day support rate.

All 21 century cases supplied the ideal source budget without exhausting active stock.
Maximum relative total-dust error was 1.26e-14 and winds stayed below the lifting
threshold. This sensitivity does not justify a ten-year gameplay default: particle
size, composition, world-specific sources and acceptable local optical depth remain
unspecified. The production settling law, initial haze, diffusivity and visual assets
remain unchanged.

[Method and decision boundary](EnvironmentValidation/AerosolResidence.md) ·
[21-row century output](EnvironmentValidation/aerosol_residence.csv)

### Particle-size feasibility after 43e359c

The next checkpoint connected the numerical residence sweep to the unchanged authored
planetary columns without changing gameplay. A quiet-air spherical settling calculation
used the production pressure, temperature, density, gravity and optical dust height at
the equal-area reference latitude. Particle density spanned 1,000–5,000 kg/m³ and the
uncalibrated fictional-mixture viscosity was bracketed at 1.0e-5–2.0e-5 Pa s. The driver
inverted 2-day, 1-year and 10-year residence under both the Davies and Allen–Raabe slip
corrections.

The ten-year Davies envelope was 0.287–1.026 µm on Meridian, 0.0109–0.0539 µm on Ferrum
and 0.275–1.042 µm on Rime. The same assumptions mapped the authored two-day law to
16.66–52.83, 4.527–14.824 and 18.39–58.36 µm respectively. Ferrum's ten-year Knudsen
number reached 14.1–138, so its ultrafine result depends on the slip/free-molecule
extrapolation and remains an order-of-magnitude constraint rather than calibration.

All 72 inversions stayed below particle Reynolds number 0.03684 and reproduced target
residence within 6.74e-16 relative. The two published slip fits differed in inferred
diameter by at most 1.448%. Cinder's hypothetical ten-year range was only 0.584–2.919 nm,
near molecular-cluster scale; moreover its evolving authored haze needs a sink, so the
localized source premise does not apply there.

This evidence rejects a universal ten-year gameplay constant. A production candidate
needs world-specific size/composition classes, optical efficiency, vertical mixing and
source/sink constraints before conservative multi-class transport or save schema changes
are justified. Defaults and Claude-owned assets remain unchanged.

[Method, sources and limits](EnvironmentValidation/ParticleResidence.md) ·
[72-row inversion output](EnvironmentValidation/particle_residence.csv)

### Official LFS availability after 02258c2

The concurrent climate branch advanced to `7e21e6a` with an authenticated GitHub Actions
verifier for the root Unreal LFS inventory. Rather than copying its implementation, this
checkpoint inspected the workflow, its live run and its retained artifact, then replayed
the offline protocol tests and inventory in a no-smudge detached worktree.

[Run 47052159313](https://github.com/zhanbo1208/STAR-PROJECT/actions/runs/47052159313)
downloaded every official batch action and checked payload byte count and SHA-256 against
the canonical pointer. It reported 122 verified paths, including all 75 entries from the
historical missing list. The artifact archive was 8,116 bytes with SHA-256
`852f5d8f63919c1f83e54a314a0627c31c0cc572c481f7c7f18e2a6f2265cad0`.

All five offline protocol fixtures passed locally. Inventory-only replay reproduced 122
paths and 75 historical records. A direct comparison found zero differences between the
mission and climate root `Content/**` path/OID/size inventories. The hosted result thus
covers the exact LFS objects referenced by this mission head.

The earlier missing-asset result is a local hydration/connectivity/credential failure,
not remote object loss. No owner re-upload is required. The Linux workspace still contains
pointers and has no UE 5.8.4 or Windows graphics runtime, so it cannot claim cook or game
acceptance. The exact next gate is Windows `git lfs pull`, `git lfs fsck`, build/cook,
automation, six-process restart, express route and piloted surface-to-station traversal.

[Evidence and native commands](EnvironmentValidation/RemoteLFS.md)

### Size-dependent particle optics after 94899cf

The next independent checkpoint connected all 72 quiet-air residence inversions to green
extinction without changing production weather or renderer values. Exact homogeneous-sphere
Mie series were evaluated at 550 nm for two published weak/strong absorbing terrestrial
mineral analogues. Particle density, viscosity, diameter and authored optical depth came
directly from the preceding committed residence table.

The 144 cases show that the production 430 m²/kg coefficient cannot close both ends of the
residence sensitivity. For ten-year particles, analogue mass extinction was 1,092.98–
8,385.06 m²/kg on Meridian, 7.23–436.83 on Ferrum and 995.27–7,443.44 on Rime. Relative
to the game coefficient these are 2.542–19.500, 0.0168–1.016 and 2.315–17.310. The same
two-day calculation was below the production coefficient for all three source worlds,
at 5.6–71.2% of 430. Ten-year single-scattering albedo ranged from 0.00195 on Ferrum's
small absorbing analogue to 0.991 on Rime, rejecting one universal nominal 93/7 scale
split as well.

The series recovered the independent Rayleigh limit within 6.77e-7 relative, conserved
energy for lossless spheres across size parameter 0.003–350 and changed by at most
1.65e-10 when extended by 20 orders. The 144 production rows span size parameter
0.00334–333.37. These analogues do not determine fictional composition, nonspherical
shape or a size distribution, so no gameplay coefficient or Claude-owned asset changed.

[Method, sources and decision boundary](EnvironmentValidation/ParticleOptics.md) ·
[144-row optical output](EnvironmentValidation/particle_optics.csv)

### Lognormal particle modes after c790f27

The next independent checkpoint replaced each ten-year monodisperse size with a
mass-conserving lognormal number mode at geometric widths 1.0, 1.2, 1.6 and 2.0. For each
of the 18 Meridian/Ferrum/Rime density and viscosity rows, the number median was solved so
the mass-weighted Davies settling loss retained exactly the same 3,650-day column
residence. Both optical analogues were then integrated over the same mass distribution.

At width 2.0, the solved number medians were only 15.0–16.1% of the monodisperse size on
Meridian, 18.3–18.6% on Ferrum and 15.2–16.8% on Rime. This broadening changed individual
mass-extinction coefficients by factors of 0.534–2.391, but did not create one common
closure. Meridian still spanned 1.614–17.260 times the game coefficient, Ferrum
0.0176–1.463 and Rime 1.593–17.133. Ferrum's single-scattering albedo remained as low as
0.0082 while Meridian and Rime stayed above 0.874 for the same broad width.

All 144 distribution cases reproduced the target residence within 9.97e-13 relative.
The width-one limit reproduced every monodisperse diameter within 1.01e-11. A 512-point
normal-coordinate optical integral excludes only about 2.56e-12 probability beyond seven
standard deviations; comparison with 384 points differed by at most 4.66e-4 for either
extinction or scattering. Game defaults and Claude-owned assets remain unchanged.

[Method and decision boundary](EnvironmentValidation/ParticleDistribution.md) ·
[144-row distribution output](EnvironmentValidation/particle_distribution.csv)

### Altitude-dependent visibility envelope after 63f99df

The next independent checkpoint converted all 144 ten-year particle-distribution cases
into locally uniform aerosol visibility at 0, 3 and 7 km while retaining the column mass
implied by each world's unchanged authored optical depth and 430 m²/kg game coefficient.
The resulting 432 rows report local extinction, 2%-contrast range, 10 km horizontal
transmission and the analytic remaining vertical optical depth.

At the surface, the diagnostic 2%-contrast ranges were 7.65–92.44 km on Meridian,
20.14–1,752 km on Ferrum and 38.03–433.35 km on Rime, compared with unchanged 430-based
ranges of 149.20, 29.47 and 690.22 km. At 7 km, the diagnostic ranges became
88.42–1,068 km, 46,472–4,043,403 km and 535.62–6,102.95 km. Ferrum's very large upper
range follows from its 0.904 km dust scale height, not from a claim of infinite total
atmospheric visibility.

The column-depth and inverse-visibility scaling identities both closed within 2e-11
relative. The report now specifies a native Windows test at the three altitudes with
logged column mass, scale height, coefficient, local extinction, transmission and range;
runtime recomputation must agree within 1e-5 relative. These are aerosol-only diagnostics.
No composition was selected, no default changed and no Claude-owned renderer asset was
modified.

[Method, result and native gate](EnvironmentValidation/ParticleVisibility.md) ·
[432-row visibility output](EnvironmentValidation/particle_visibility.csv)

### Owner-merged flight baseline after e4bfcc2

Upstream main advanced to `ea9d7d6` by merging PR #15's independent
`Playtests/OrbitsAndFlight` UE 5.8.4 project. The change added 2,263 paths. Only the root
README overlapped the environment mission, and its resolution retains both project
entries. No flight-project source or asset was changed.

A disposable combined-tree replay passed the complete one-rotation host workflow. The
residence, distribution and visibility CSVs remained byte-identical. Fresh-process
checkpoint replay, all 10 Windows evidence-parser tests and the gameplay preview smoke
also passed. Existing whitespace warnings inside the new project's generated and source
files were not rewritten.

The new native scope is materially larger: the flight project contains 1,706 LFS pointer
paths, 1,703 unique objects and 2.085 GB of expected payload. Combined with the root
inventory, acceptance now covers 1,828 paths, 1,815 unique objects and 2.250 GB. The
previous hosted proof covers the 122 root objects only. PR #15 records 65 clean and 9
warning passes for package revision 30, but explicitly leaves later changes awaiting a
full packaged retest.

The flight project has an independent weather copy and local visibility path. It was not
silently replaced by the mission kernel. The Windows gate now requires both projects to
hydrate, build and package; a complete flight automation run; both restart protocols;
the instrumented surface-to-station route; and a reviewed adapter that preserves the
flight save, ephemeris, Redbank and airframe behavior without double-applying haze.

[Compatibility evidence and exact native gate](EnvironmentValidation/UpstreamFlightCompatibility.md)
