# Two-layer thermal and mineral-column experiments

The opt-in harness attaches a reduced vertical model to the actual root `FGlobe` and runs the same initial conditions with and without the extension. Its only inputs from the game are the current column, terrain-independent datum gas properties, and the original fixed-step dynamics. It never installs a second world clock. The experiment does not change shipped physics, renderer data or save formats.

## Vertical formulation

A fixed gas-mass fraction $f=0.3$ occupies the lower layer. Homogeneous gas composition gives heat capacities $fC$ and $(1-f)C$, where $C$ is the current column heat capacity in J m⁻² K⁻¹. The prognostic variables are lower-minus-upper temperature and two components of horizontal wind shear in the local tangent plane. The published game column retains the mass-weighted mean temperature and wind. Define $D=T_l-T_u$, mean $T$, and $k=1/7200$ s⁻¹. The reconstructed temperatures are $T_l=T+(1-f)D$ and $T_u=T-fD$.

A linear interfacial conductance $G=kCf(1-f)$ W m⁻² K⁻¹ transfers $GD$ upward. The two layers receive equal and opposite internal flux. The imposed pre-step sensible heat $Q=2.8(T_s-T)$ enters the lower layer. Over a step with frozen coefficients, the contrast satisfies

```text
dD/dt = Q/$fC$ - kD
D(t+h) = exp(-kh)D(t) + (1-exp(-kh)) Q/(kfC).
```

The implementation uses `expm1` and the exact zero-rate limit. The constant-rate propagator is reused for all cells and both wind components. For pure mixing, wind shear decays with the same time constant, preserving weighted tangent momentum for fixed layer masses. The result assumes a common scalar mixing rate and imposes no vertical wind source. The gas is closed at both vertical boundaries. For the manufactured isolated reservoir, the mean gains $Qh/C$. For a real game step we use the game's updated mean, which already includes sensible heat, phase exchange and horizontal transport. The contrast receives only the partitioning effect. Pre-step sensible heating approximates the parent’s within-step flux. Heat transported horizontally has no resolved vertical partition. The extension has no additional radiative forcing, latent physics, convection or cloud model. At zero gas, the experiment permits an inert empty column and rejects an imposed heat source. Low-capacity cases require a heat source commensurate with the gas inventory.

Under thin-shell hydrostatic balance the upper boundary pressure is zero, the interlayer pressure is $(1-f)mg$, and the ground pressure is $mg$, where $m$ is total column gas mass in kg/m². These pressure surfaces do not specify a terrain height. An isothermal integration down through the lower layer independently reproduces the pressure jump. Using a mass coordinate avoids moving interfaces or remapping. Free pressure-coordinate layers could support vertically varying horizontal winds but require layer-resolved horizontal transport and a closure for mass crossing moving interfaces. Terrain-following height layers could resolve valleys but would require additional topography and a validated metric near steep terrain. A diagnostic hydrostatic column remains the lowest-cost choice for altitude queries. The reduced model tests how much physics the three additional scalar histories can represent. [Existing numerical methods](../../AtmosphereNumericalMethods.md) · [Geoffroy et al., 2013, linear thermal reservoirs](https://doi.org/10.1175/JCLI-D-12-00195.1)

Independent RK4 integration of both layer temperatures covered $C=10^{-9},3\times10^5,10^9$ J m⁻² K⁻¹, positive and negative thermal gradients, heating, cooling, and zero forcing. The maximum difference was **1.37 × 10⁻¹² K**. A single mean used to represent both layers differed from this manufactured solution by up to **23.25 K**. That comparison tests representation of imposed gradients, not a real-world calibration. Tests also cover complete relaxation, zero exchange, hydrostatic continuity, momentum decay, and vacuum. No time-step restriction arises for the linear internal operator with constant coefficients. For changing forcing or gas mass, accuracy still requires resolving the forcing timescale. [Verification](verification.csv)

## Mineral budget

Each of two size classes owns a surface, lower-air and upper-air reservoir in kg/m². The lower and upper *local* reservoirs use prescribed effective mixing depths of 60 and 140 m; they represent a 200 m near-surface slab. They are independent of the global thermal model’s pressure-layer heights. Initializing a slab from a parent dust inventory is an explicit research initial condition. These shadow inventories must not be added to parent stocks or written into a production save.

| Mechanism | Modeled transfer |
|---|---|
| Threshold lifting | Surface to lower air with rate `max(0, 0.5 rho u² / thresholdPa - 1) / 3600` s⁻¹. The test uses effective dynamic pressure, not a measured bed friction stress. |
| Turbulent exchange | Redistributes suspended mineral toward the gas mass fraction on a 1,200 s timescale, conserving each bin separately. |
| Gravitational settling | Upper to lower air at rate `v / H_upper`. Lower to ground at `capture * v / H_lower`. The terrain capture factor is a synthetic sensitivity input. |
| Geological supply | A specified nonnegative flux to the surface with an explicit duration and ledger. All closed cases set it to zero. |
| Horizontal transport | Conservative upwind flux between four equal-area local boxes arranged periodically. Both suspended layers move with the same prescribed face velocity. The source and circulation are local experiments. |

For a spherical particle of diameter $d$ and density $\rho_p$, the settling speed is $v=(\rho_p-\rho_g)gd^2 C_c/(18\mu)$. The experiment assumes a fixed dynamic viscosity of 1.8 × 10⁻⁵ Pa s, uses the local modeled density and pressure, and computes a gas-kinetic mean free path $\lambda=\mu\sqrt{\pi/(2p\rho_g)}$. Knudsen number is $2\lambda/d$; the Cunningham factor is $1+Kn[1.257+0.4\exp(-1.1/Kn)]$. The experiment declines numerical claims about settling at Kn ≥ 10 or particle Re ≥ 0.1. This is a study envelope. It does not establish the validity of using terrestrial slip or viscosity coefficients for a fictional gas. The 2 µm and 12 µm grains share a density of 2,600 kg/m³ and an illustrative broadband extinction efficiency of 2. Dividing extinction area $Q\pi d^2/4$ by grain mass $\rho_p\pi d^3/6$ gives mass-specific extinction $3Q/(2\rho_p d)$, in m²/kg. Local extinction in m⁻¹ is the lower layer’s sum of mass columns times their coefficients, divided by its depth. Direct transmission over a uniform path of length $s$ is `exp(-extinction*s)`. Equal mass yields six times the extinction for the fine class under these assumptions. No global haze is added to this diagnostic. [University of Iowa aerosol formulae](https://myweb.uiowa.edu/tpeters/IH1/Aerosols/AerosolFormulae.pdf) · [Kok et al., 2017, size-resolved mineral dust optical budget](https://pmc.ncbi.nlm.nih.gov/articles/PMC7398272/)

Each transfer moves a finite fraction of the donor. Symmetric operator splitting composes the exact frozen-rate transfers. An independent three-reservoir RK4 integration at constant positive replenishment gave maximum absolute errors of 5.06 × 10⁻⁵, 1.27 × 10⁻⁵, 3.16 × 10⁻⁶, and 3.52 × 10⁻⁷ kg/m² at 60, 30, 15 and 5 s respectively. The largest relative reservoir or supply ledger discrepancy in that experiment was 2.87 × 10⁻¹⁴. The exact vertical tracer relaxation comparison covered initial quantities from 10⁻¹⁸ to 10 kg/m² and had relative error below 1.45 × 10⁻¹⁶. The regional advection uses an explicit Courant bound of one, checked at every step. It introduces numerical diffusion and does not resolve turbulent filaments. [Verification](verification.csv)

## Ferrum regional event

Five deterministic runs sample a 290-cell Ferrum globe at its positive-X finite-volume site for 12 simulated hours. The four equal-area local boxes form a periodic 8 km line. The background wind is 15% of the parent’s eastward wind. Initial mineral comes from the parent’s surface-plus-air stock placed on the ground and divided equally by **mass** across grain sizes. A synthetic 30-minute pulse adds 28 m/s for lifting at box zero plus 10 m/s of circulation around the ring. All parameter changes are recorded in `Globe.cpp`. The open case supplies 10⁻⁷ kg m⁻² s⁻¹ to box zero for one hour. Sums in the CSV are sums of equal-area column loads. Multiplying by one box's area converts to kg.

| Run | Emission summed over boxes (kg/m²) | Downwind peak lower load (kg/m²) | Total deposited (kg/m²) |
|---|---:|---:|---:|
| Sheltered background | 0 | 0 | 0 |
| Gust, 8 Pa threshold | 0.07624 | 0.01202 | 0.03901 |
| Twice the local capture at box one | 0.07623 | 0.01183 | 0.04082 |
| Gust, 16 Pa threshold | 0.05429 | 0.00833 | 0.02758 |
| Gust plus explicit replenishment | 0.07636 | 0.01203 | 0.03907 |

At hour twelve, the reference gust retained **90.3%** of peak airborne fine mineral and **10.6%** of peak coarse mineral. The peak regional relative mass residual was **2.77 × 10⁻¹⁵**, including explicit supply in the open case. This comparison supports size-dependent visibility after a local event within the prescribed experiment. It does not predict whether an actual mine has the assumed wind exposure or grain distribution. Regional airborne material is passive; changes in atmospheric opacity do not feed back on radiation in this experiment. [Summary](regional_summary.csv) · [Time series and optical extinction](regional.csv)

![Ferrum mineral and visibility response to a 30-minute gust](ferrum.svg)

Replot these measurements with `python Tools/WeatherValidation/LayeredMineral/plot.py results/layered-mineral ferrum.svg` (matplotlib).

## Global feasibility and one-rotation background

For each planet the harness advanced paired globes for 900 steps (3.75 h), alternating execution order. The first 100 steps warmed caches. The table reports median microseconds per whole-globe step over the remaining 800 on an Intel Core Ultra 5 125H under Windows; workload and CPU scheduling affect tail latency. All 12 configurations also report p95. Timing excludes Unreal, rendering and disk I/O. Caching the fixed relaxation factors allows one rate-coefficient calculation per step, shared across cells.

| Planet at 290 cells | Baseline median (µs) | With thermal/shear history (µs) | Maximum absolute layer contrast (K) |
|---|---:|---:|---:|
| Meridian | 22.9 | 23.9 | 0.0486 |
| Ferrum | 26.8 | 28.0 | 2.0153 |
| Rime | 32.7 | 34.1 | 0.0040 |
| Cinder | 34.0 | 35.8 | 28.0500 |

Three doubles per cell add 6,960 bytes per 290-cell globe. Six more doubles would add 13,920 bytes for global mineral reservoirs. These are raw state payload sizes compared with the existing packed column payload of 27,840 bytes. Optional persistence would need schema/configuration metadata as well. The shipped journal incurs zero growth. Maximum contrast depends strongly on total heat capacity. A 28 K contrast on Cinder under the synthetic exchange parameters warrants a dedicated mixing calibration. There are no observations for diagnosing the true layer temperatures of these fictional worlds. [All resolutions and packed-state hashes](global.csv)

Over one full rotation of each 290-cell globe, the largest equatorial-site dynamic pressure was 0.835 Pa on Meridian, 0.074 Pa on Ferrum and 0.233 Pa on Rime, all below the experimental 8 Pa lifting threshold. The dry, unreplenished shadow columns emitted zero mineral and deposited different amounts. This explains the sign at these three sites for the tested threshold. Sampling additional sites, sizes and measured thresholds is essential before a planet-wide inference. Cinder's full-rotation parent trace is available. At the 3.75 h sample the fine and coarse Knudsen numbers on Cinder were 61.3 and 10.2 at standard resolution. Its atmospheric drag falls outside the study envelope, so the Cinder trial skips both shadow settling estimates. [One-rotation cycles](background.csv)

With the opt-in horizontal reconstruction available but disabled, all 333 rows of numerical output reproduced the independent build of Phase I commit `501e34a571500a4502b29bcb23eb30a84d8b4d28`. All twelve final parent snapshots also agreed bit-for-bit between the paired whole globes in each run. The published hashes enable equivalent replay on this toolchain. Cross-platform bit identity is untested. Acceptance for this experiment is **PASS** for host numerics, **NOT RUN** for Unreal integration of the experimental methods, and **BLOCKED** for physical calibration on Cinder. [Reference parity checks](parity.csv)


## Restartable paired state

The isolated research archive stores the native packed column and nine sidecar doubles for each cell, at one completed 15 s tick. The sidecar comprises the temperature contrast, east and north shear, and the ground/lower/upper mineral masses for each size class. Configuration 1 fixes the gas fraction, time step, body-fixed sun at epoch, exchange coefficients, slot layout and deterministic manufactured wind schedule in [ArchiveReplay.cpp](../../../Tools/WeatherValidation/LayeredMineral/ArchiveReplay.cpp). Body identity and ring count must match the destination. The fixture uses an effective specific gas constant derived from the authored datum to approximate carrier density for drag. This is a restart stress scenario. It does not install the slab as the game's mineral authority.

[Archive.h](../../../Tools/WeatherValidation/LayeredMineral/Archive.h) defines the format as little-endian integers and IEEE binary64 values. It includes an eight-byte magic, layout version, configuration, body, ring count, completed tick, a parent fingerprint, both data arrays, and a checksum of the entire preceding record. The parent fingerprint binds the packed parent bytes to their configuration, grid and epoch. FNV-1a detects accidental corruption and is not authentication. Samples can be restored only after the exact byte length, parent validity, layer temperatures, finite momenta and nonnegative per-bin stocks pass validation. The reader constructs the entire candidate before swapping live state. A valid legacy game checkpoint remains owned by its existing reader.

The native harness advanced to tick 87, saved, exited, resumed for 183 ticks in a fresh process, and reached the same final byte stream as an uninterrupted 270-step run. Meridian at 74 cells used 12,480 bytes, Ferrum at 290 cells used 48,768 bytes, and Rime at 1,154 cells used 193,920 bytes. Fifteen corrupted candidates were rejected while another live world remained byte-identical. Mutations with recomputed checksums exercised schema, identity, epoch, cross-field consistency, negative/nonfinite physical data and the geometry bounds. Truncating the latest slot at 100 bytes triggered fallback to the older checkpoint. The recovered Ferrum result had SHA-256 `a1aa4b9e9662657b96645e2923bfa86b1b386a0931a03041c8be25dc111b189e`. The independent Phase I build reproduced the fresh-process results. [Restart and corruption evidence](archive.json)

The research file is a whole-globe transaction under one synchronous owner. The replay tool simulates application-level two-slot recovery. It makes no claim about filesystem power-loss durability or cross-platform bit identity. Cinder was excluded from this mineral continuation experiment because its drag regime exceeds the model envelope. Runtime game integration would need a combined snapshot across all four globes and local domains with independently versioned conversion from the root game journal.


## Reproduction and restart

Run from the repository root using Python 3 and a C++20 compiler. On Windows use an x64 Visual Studio developer prompt and `set CXX=cl` if an alternative compiler precedes it on PATH. The Windows results use MSVC 19.44, x64, `/O2`, a 15 s weather step and default donor-cell transport. The reference replay reads Git objects from the SHA. Tests stop on numerical or compilation failure.

```sh
python Tools/WeatherValidation/LayeredMineral/run.py results/layered-mineral --compare-ref 501e34a571500a4502b29bcb23eb30a84d8b4d28
```

[Build provenance](build.json) records the compiler and exact binary hashes of the confirming replay.

The operators live in [Column.h](../../../Tools/WeatherValidation/LayeredMineral/Column.h), independent checks in [Verification.cpp](../../../Tools/WeatherValidation/LayeredMineral/Verification.cpp), and production-kernel experiments in [Globe.cpp](../../../Tools/WeatherValidation/LayeredMineral/Globe.cpp). Each new test directory is separate from the game journal. A production decision still needs a phase-aware vertical mass/enthalpy remap for horizontal transport, material-specific viscosity and extinction, an independently constrained mixing time and lower fraction, and topographic forcing measurements. At present the single-layer model remains the game default.

