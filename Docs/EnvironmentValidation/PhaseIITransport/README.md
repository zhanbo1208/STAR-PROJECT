# Spherical mineral transport and resolution changes

Two opt-in dust reconstructions now execute in the same `FGlobe::Step` as the root world and the Mission Guidance edition. On the default 290-cell globe, both reduce the error of a plume swept across a pole. The centred reconstruction keeps more of its peak. The upwind reconstruction gives a more accurate quarter-turn position. Existing callers continue to use donor transport and the original journal format. The experiments used the source inherited at `501e34a571500a4502b29bcb23eb30a84d8b4d28`.

## Transport experiment

A manufactured wind of 60 m/s rigidly rotates a 30° cosine bell or a smooth dipole about the polar axis, the equatorial y axis, or an oblique axis. Each run integrates a full 5,236-step revolution on Meridian. The mineral diffusivity, lifting and settling are zero for this test. Packed winds are prescribed before each call to the production step. The face-integrated wind policy is identical for all four methods. Every tracer cell is compared with independently evaluated area means. The compact bell uses 32 × 32 midpoint samples in longitude and sine latitude, including full-longitude caps. The dipole uses analytic integrals. The quarter-turn centroid uses the existing normal-weighted diagnostic so its angles can be compared directly with the prior experiment. The full-turn relative L1 divides absolute integrated error by the original integrated mass. Scaled RMS divides cell error by the 0.001 kg/m² fixture amplitude.

| Scheme on 290 cells, through both poles | Bell peak retained | Bell quarter-turn centroid error | Bell full-turn relative L1 | Dipole full-turn scaled RMS |
| --- | ---: | ---: | ---: | ---: |
| Donor | 6.44% | 4.75° | 1.6764 | 0.21124 |
| Existing flux correction | 19.91% | 6.58° | 1.3889 | 0.06462 |
| Linear upwind | 24.92% | 1.50° | 1.0848 | 0.01038 |
| Linear centred | 32.53% | 3.28° | 0.8521 | 0.01671 |

Both reconstructions improved compact-plume RMS over existing flux correction in all nine grid/trajectory pairs. Across the 80 manufactured runs, the minimum observed column was exactly zero, the largest relative mass residual was 2.92e−14 and the largest overshoot was 4.04e−17 kg/m². The four uniform-field controls had relative L1 errors of 3.37e−15. All eight ten-rotation, four-world stress cases include evolving winds, diffusion, sources, sinks, bounded inventories and an exact next-step restart from packed state using the same policy. The maximum terminal species or dust inventory residual was 5.39e−15. These are host measurements of the shared solver. [All trajectories](transport.csv) · [Upwind stress](stress_upwind.csv) · [Centred stress](stress_centred.csv)

A separate GCC 16.2 pass exercised both policies on every supported grid, from 4 to 48 rings (34 to 4,610 cells). It initialized adjacent cells with discontinuous and near-empty mineral columns, random 95.99 m/s tangent winds and the maximum allowed diffusivity. Each of 90 runs took 32 maximum-length steps, retained a nonnegative minimum and closed mass within 5.00e−15. After switching the same instance back to donor transport, its next packed state matched a newly initialized default globe exactly in all cases. The full transport and remap suite also passed against the combined kernel with the stiff sensible-exchange correction. [Supported-grid sweep](limits.csv)

### Reconstruction and limitations

For each equal-area cell, coordinates are the Cartesian area mean of its unit radial vector. For a ring bounded by two sine latitudes, the horizontal mean factor separates into a longitude sinc and the average of `sqrt(1-z²)` over the band. A cap centroid lies on the polar axis halfway between its boundary and the pole in sine latitude. At initialization, each cell fits a two-component gradient in its east/north tangent frame to all face-neighbour differences, weighted by inverse squared projected centroid distance. The symmetric 2 × 2 least-squares inverse and the weights multiplying the differences are precomputed. Exact line means of the unit radial vector locate the centre of each curved face in the reconstruction. Each face stores two gradient weights and two displacements.

With donor cell i, oriented Courant volume v, angular displacement d_i from its centroid to the face, tangent gradient g_i, wind u_i and planet radius R, the upwind candidate adds this transfer to its donor flux:

```text
correction = v * g_i · (d_i - u_i * dt / (2R))
```

The centred candidate instead averages the two separately reconstructed face concentrations at the half step. Both pass their correction through the existing multidimensional flux limiter. The available correction at either side depends on all face requests, the bounded donor-cell solution and old neighbourhood extrema. Each accepted transfer has a single signed value. The correction also checks the actual remaining donor inventory before subtraction. An earlier run rounded a subnormal request upward and produced −2e−323 kg/m² without this last check. The strict zero lower bound is now exercised on every step. The midpoint predictor assumes locally translating scalar structure. Diverging flows can physically compress columns, and their half-step gradient prediction omits divergence. The low-order provisional solution accounts for compression in the permitted interval. Face-averaged velocity times reconstructed concentration also omits within-face covariance. Neither variant changes gas or enthalpy transport.

The observed orders for the polar dipole were 1.64, then 1.46 for upwind and 1.21, then 1.37 for centred, using a grid spacing proportional to 1/√N and successive grids of 74, 290 and 1,154 cells. For the compact bell, the corresponding orders were 0.19/0.40 and 0.31/0.42. At 290 cells the upwind dipole RMS changed from 0.010381 to 0.010406 when halving the time interval. The centred value changed from 0.016707 to 0.016655. Resolving the small plume gradient and the singleton polar caps matters more here than another timestep refinement. The finer two grids' zonal dipoles favour the existing flux-corrected method. Its finest-grid RMS is 0.00751, against 0.03710 for linear upwind and 0.03856 for centred. Limited extrema, elongated polar ring cells and unresolved within-cap gradients impede uniform high-order convergence. No universal winner follows from these fixtures.

| 290-cell evolving globe | Median step, µs | p95, µs | Host array capacity, bytes |
| --- | ---: | ---: | ---: |
| Donor | 37.42 | 55.77 | 182,312 |
| Existing flux correction | 43.18 | 61.76 | 196,392 |
| Linear upwind | 49.53 | 70.83 | 260,952 |
| Linear centred | 57.92 | 79.06 | 260,952 |

Timings come from a Windows x64 Intel Core Ultra 5 125H with MSVC 14.44, C++20, /O2. Each distribution contains 124 block means of 32 steps, across four independently warmed runs in rotated policy order. Tail latency refers to block means. OS scheduling and concurrent tasks contribute noise. The host allocator counts live vector capacity including allocation slack. For the 290-cell globe the candidates add 64,560 requested bytes over the existing flux-correction buffers: 600 × 96 bytes per face plus 290 × 24 bytes per gradient. Save payload length is unchanged. The chosen research policy must be supplied at restore. No production switch or runtime LOD transition is recommended on this evidence. [All timing distributions summarized](cost.csv)

### Baseline regression

The old dust suite's 18 trajectories, 11 tilted-heat experiments, 12 face quadrature cases and five zonal tracer/settling cases were rerun. The verifier matches scientific results against the prerevision tables with relative tolerance 2e−7 and absolute tolerance 2e−12, allowing printed precision and compiler rounding. The earlier peak-versus-centroid trade-off is reproduced in the first two rows above. [Dust](baseline_dust.csv) · [Heat](baseline_heat.csv) · [Integrated faces](baseline_faces.csv) · [Zonal wave](baseline_zonal.csv)

## Conservative resolution changes

`ConservativeGridRemap.py` maps a piecewise-constant column between any two supported ring counts. It intersects bands in `(1+sin(latitude))/2` and longitude sectors in turns, including wrapped sector zero and the two complete polar caps. Integer common denominators give exact overlap areas in both coordinates. Each area is accumulated once, and exact source/target coverage is checked before the sparse weights are formed. A target mean is the sum of source means times overlap area divided by target area. This preserves globally integrated columns, positive bounds and constant fields to rounding. It supports mass and energy per area. Temperatures, wind vectors and specific concentrations require separate physical reconstruction.

Six manufactured pairs included an identity and a non-nested 100 → 340 case. The largest tested impulse or dipole inventory residual was 2.23e−16. On the real four-body state after 24 simulated hours, transferring eight mass/energy columns from 290 cells to 74 or 1,154 produced a maximum relative inventory residual of 2.34e−16 across 64 cases. In the reverse transfer, Cinder showed an important failure for automatic switching. Its local airborne dust changed by up to 0.000492 kg/m² after coarsening and returning, corresponding to an optical-depth change of about 0.212 using the current opacity. Even a refine-and-return pass displaced up to 0.000464 kg/m² because the grids' cap boundaries and sector boundaries differ. The sparse overlap operation repeats deterministically with identical inputs and preserves exact identity for an unchanged grid. Round trips between different grids erase information even when total mass is exact. This scalar prototype is unsuitable for switching active gameplay on that world without a local error criterion, time alignment and a separately verified momentum/energy migration. [Manufactured transitions and CPU measurements](remap.csv) · [Four-world column transitions](native_remap.csv)

## Coupled horizontal and vertical transport

The host experiment moves eight quantities across the same spherical faces used by the production donor-cell simulation. Each atmospheric layer contributes heat capacity, enthalpy, airborne fine mineral mass and airborne coarse mineral mass. Both layers use the diagnosed horizontal wind. The face transfer is applied alongside vertical relaxation. Ground mineral stocks stay local. [Exchange implementation](../../../Tools/WeatherValidation/LayerTransport/Exchange.h) · [Experiment and assertions](../../../Tools/WeatherValidation/LayerTransport/Experiment.cpp)

Eight cases cover authored wind on all four planets, a manufactured polar flow on 74, 290 and 1,154 cells, and still air on Meridian. The largest relative global budget error was 5.78 × 10⁻¹⁵. The largest normalized column difference from the independent native passive-tracer calculation was 3.00 × 10⁻¹⁴. Every case preserved the ground stocks exactly and kept the mobile quantities nonnegative. In still air the temperature contrast agreed with the analytic vertical relaxation solution within 1.59 × 10⁻¹¹ K. These comparisons test the exchange of two layers sharing one wind. Layer-dependent winds, phase changes and persistent gameplay coupling require additional experiments. The runner below regenerates all eight cases. [Measured results](layer_transport.csv)

## Reproduce

From the repository root, use a C++20 compiler and Python 3.10+. The runner builds in a temporary directory, executes the production kernel and checks the comparative accuracy and archived baselines before copying result tables. The local plot or display layer is not needed.

```sh
python Tools/WeatherValidation/run_phase2_transport.py --compiler g++ transport-results
python Tools/WeatherValidation/run_phase2_transport.py --check-only Docs/EnvironmentValidation/PhaseIITransport
```

In a Visual Studio x64 developer shell replace `g++` with `cl`. The checkpoint-restart check here packs and restores to a second globe within the same host executable. Native journal process-restart acceptance is covered by the project's Windows driver. The two selectable reconstruction values are the sixth argument of `FGlobe::Initialize`. To investigate the plume in isolation, compile `PhaseIITransport.cpp` with the same sources as `DustAdvection.cpp` and run its `quick` mode. A useful next experiment measures reconstructed face-product quadrature and an intra-cap moment against a finer reference, particularly for Cinder's concentrated dust.

The reconstruction follows the established finite-volume principle of extrapolating a cell mean to a shared face. The project retains its existing Zalesak correction limiter. The overlap prototype specializes area-conservative spherical remapping to the game's grid and uses exact integer intersections. [NASA finite-volume scalar reconstruction discussion](https://ntrs.nasa.gov/api/citations/20110003629/downloads/20110003629.pdf) · [Zalesak 1979](https://doi.org/10.1016/0021-9991(79)90051-2) · [Jones 1999](https://journals.ametsoc.org/doi/10.1175/1520-0493%281999%29127%3C2204%3AFASOCR%3E2.0.CO%3B2)
