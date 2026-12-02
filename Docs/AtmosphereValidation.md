# Atmospheric numerical validation

The Linux executable links the production root atmosphere columns and the same weather kernel compiled into both Unreal projects. A small host adapter implements vectors, linear algebra operations, spans and arrays in C++20. It has no atmospheric equations. The checks measure numerical behavior on this host. Unreal build, serialization, render and gameplay acceptance are separate tests.

## Reproduction

Run from the repository root with Python 3 and a C++20 compiler.

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-weather
python3 Tools/WeatherValidation/run.py /tmp/star-weather-stress --rotations 100
```

The first command runs the equilibrium, clock, replay and operator assertions, integrates all four profiles for ten rotations on the medium grid and one rotation on each other grid, and measures timestep refinement for every grid and body. The second extends the medium runs to 100 rotations. Set `CXX` to the compiler executable to override `c++`. The script uses temporary binaries and fails on a failed assertion. The reference kernel is in [published solver checkpoint 866080b](https://github.com/zhanbo1208/STAR-PROJECT/commit/866080b66a3268b6fe576c508586d4b44e7d5bb8). A fixed stellar direction at epoch, the authored rotation periods and midpoint solar forcing define the scenario.

[Numerical results](EnvironmentValidation/Numerics/summary.csv) · [Timestep refinement](EnvironmentValidation/Numerics/refinement.csv) · [Century stress test](EnvironmentValidation/Numerics/century.csv) · [Hourly-phase site samples](EnvironmentValidation/Numerics/rings-12)

## Long-duration weather

Ten rotations per planet represent 300,000 fixed steps of 15 s across the four worlds. An additional 100 rotations per planet represent three million steps. The harness samples all cells 24 times per rotation for extrema, positivity, tangent velocity and inventory drift. The following extrema cover the ten-rotation sampled states on the default grid.

| Planet | Surface K | Air K | Peak horizontal wind m/s | Peak relative inventory error |
|---|---:|---:|---:|---:|
| Meridian | 199.93–277.29 | 220.77–252.43 | 5.33 | 6.90e-15 |
| Ferrum | 206.59–358.06 | 222.51–312.82 | 4.99 | 6.46e-15 |
| Rime | 104.17–128.42 | 105.96–125.92 | 4.16 | 3.62e-15 |
| Cinder | 171.65–325.41 | 175.38–322.14 | 9.77 | 6.22e-15 |

Inventory error is the largest relative change of total nitrogen, carbon dioxide, inert gas or dust. Totals include the surface or condensed reservoir. The denominator is at least 1 kg for absent species. During the 100-rotation run all four worlds remained finite and loadable. Sampled inventories stayed nonnegative and the maximum inventory error reached 6.98e-13. The observed radial wind component remained within 2.1e-15 m/s. A bitwise comparison of packed host doubles after restoring and taking another step passed on all three grids.

The model predicts substantial dust settling on three bodies. After 100 rotations, minimum suspended mass reached 9.84e-31, 1.74e-21 and 5.27e-45 kg/m² on Meridian, Ferrum and Rime. Their sampled winds stayed below the authored 6 m/s entrainment threshold. Cinder reached 9.77 m/s and sustained local uplift. These diagnostics expose a calibration decision for persistent haze. Replenishment would need a physical source and budget. The current run provides no measured comparison with a real climate.

At the fixed equatorial site during the tenth rotation, ground temperature peaked about 0.125 rotations after maximum insolation on Ferrum and Cinder and 0.167 rotations afterwards on Meridian and Rime. The air peaked later than the surface on every planet. Temporal sampling for this comparison is one twenty-fourth of a rotation.

## Accuracy and checks

- Equilibrium assertions span latitudes −1.57 to +1.57 rad, negative datum heights, the lapse/isothermal junction, upper atmosphere and vacuum. Central differencing the pressure across a 1 m interval gave a maximum relative hydrostatic residual of 3.60e-6. Independent gravity, density, Rayleigh channel ordering, Beer–Lambert composition and one locker e-folding check passed.
- Independent warmed-column tests at fixed column mass returned a maximum hydrostatic residual below 7.82e-10. The polar pulse test with maximum tested diffusivity and 4,610 cells preserved positivity and gave a relative residual of −6.11e-15. A one-step uniform-pressure momentum experiment checks signs, drag decay and tangent vectors against the continuous damped inertial oscillation in both hemispheres.
- At 74, 290 and 1,154 cells the grid area summed to the sphere's area within 1e-13 relative error. The coordinate queries reproduced cell-center temperatures and stayed tangent. The climate clock replay compares the complete packed weather state after 30 and 144 FPS, including a hitch, outstanding time debt, pause and restore.
- Pairwise equal-area RMS differences at two hours decreased after refinement from 30/15 s to 15/7.5 s for surface temperature, wind and suspended dust for each of the 12 planet/grid combinations. On the 290-cell grid, the larger 15/7.5 s differences were 0.00233 K, 0.0128 m/s and 7.91e-9 kg/m². These are pairwise errors, with the 7.5 s solution a finer discrete comparator.
- Spatial refinement changes local wind and dust. On Cinder's first rotation, the sampled peak wind on the 74-cell grid was 8.00 m/s versus 12.36 m/s on the 1,154-cell grid. Use the weather grid for regional forcing and treat the detailed shape of a local dust plume as resolution-sensitive.

### Spatial and initial-condition sensitivity

At the equatorial site, all four bodies showed smaller RMS differences when increasing resolution from 12 to 24 latitude rings than from 6 to 12. Comparisons use 25 aligned observations through the first rotation. For Meridian the ground-temperature difference fell from 0.599 to 0.159 K, the wind-speed difference from 0.259 to 0.0745 m/s and the dust optical-depth difference from 0.000165 to 0.000114. This tests local resolution sensitivity, not global grid convergence. [Four-profile comparisons](EnvironmentValidation/Numerics/spatial.csv)

An independent pair of integrations warmed one near-equatorial column's air by 1 K at unchanged mass. After one rotation the largest absolute air-temperature differences from the controls were 0.918, 0.826, 0.942 and 0.0116 K on Meridian, Ferrum, Rime and Cinder respectively. Cinder's thin air lost most of the initial perturbation in this model. Global species and dust inventories agreed to 1e-10 relative in all four pairs. [Initial-condition experiment](EnvironmentValidation/Numerics/initial_sensitivity.csv)

## CPU and memory

Reference measurements used an AMD EPYC 9V74 virtual CPU, Linux x86-64 and GCC 14.2.0 with `-std=c++20 -O2`. Each planet runs sequentially for the main table. Step time includes solar direction, dispatch and complete solver advancement, with observations outside the interval. The 100-rotation runs ran concurrently and their timings should be excluded from comparisons. Each sampling measurement uses 100,000 direction/height queries. The 1,000 pack calls reuse a host buffer. Each planet has one initialization measurement. The cost of the UE renderer, disk writes and scheduler are outside the host measurements.

| Cells per planet | Mean µs per 15 s step, range over planets | Bytes per live globe | Bytes per packed globe |
|---:|---:|---:|---:|
| 74 | 5.44–7.52 | 31,496 | 7,104 |
| 290 | 20.79–31.94 | 123,656 | 27,840 |
| 1,154 | 93.71–135.89 | 492,296 | 110,784 |

Live bytes count the host object and measured array capacities after initialization. Four default globes occupy 494,624 such bytes and produce 111,360 bytes of packed doubles before metadata. For the default grid a single altitude query averaged 0.27–0.31 µs and a pack averaged 1.05–1.29 µs per planet. The 290-cell grid preserves the existing save layout and is a practical default for the next UE profiling pass. Measure catch-up bursts, subsystem sampling, sky updates and checkpoints on the target PC before assigning a frame budget.

The optional [integrated face-wind experiment](EnvironmentValidation/FaceQuadrature/README.md) adds a container header (24 host bytes per globe on this runner) to support a separate stencil. In the final default configuration, four globes occupy 494,720 measured host bytes, with the same 111,360 packed field bytes. The default stencil allocates no optional face weights.
