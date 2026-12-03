# Four-planet climate budgets and Ferrum's terminator

The root weather kernel exports more absolute enthalpy from Ferrum’s night side than it imports in all 84 reference rotation–resolution samples. Re-expressing the same flow relative to 310 K makes its sign positive in every sample. Splitting the flux by direction shows why. The night side exports more gas, and that exported gas is below 310 K. In every reference sample the incoming gas is also cooler than the outgoing gas on a heat-capacity-flux-weighted basis.

![Ferrum transport and reference sensitivity](ferrum_transport.png)

## Run and inputs

From the repository root with Python 3 and a C++20 compiler on PATH:

```sh
python Tools/WeatherValidation/PhaseIIClimate.py Docs/EnvironmentValidation/PhaseIIClimate --jobs 3
python Tools/WeatherValidation/PlotPhaseIIClimate.py Docs/EnvironmentValidation/PhaseIIClimate
```

The plot requires matplotlib. On Windows prepend the MinGW-w64 UCRT bin directory to PATH and set CXX to its g++.exe. An existing compatible executable may be passed with `--binary`. The measured Windows host run used MSYS2 UCRT GCC 16.2.0. A separate MSVC 19.44 build verified the first Ferrum rotation and the Rime frost case during development. The reference root weather implementation descends from `501e34a571500a4502b29bcb23eb30a84d8b4d28`. The climate experiment exercises `Source/StarProject/SurveyWeather.cpp` and `SurveyAtmosphereModel.cpp` without a runtime configuration change. `ClimateGridFaces.h` shares the historical day/night validator's independently reconstructed grid geometry; its original twelve first-rotation net heat fluxes reproduced to the reported digits.

| File | Observables |
|---|---|
| [energy.csv](energy.csv) | 699 global, night-side and high-latitude budgets, one row per region and rotation |
| [climate.csv](climate.csv) | 233 planet rotations, including ground and air temperature, wind RMS, mineral mass, latitude contrasts and the equatorial solar harmonic |
| [ferrum.csv](ferrum.csv) | Directional donor temperatures, reference-independent counterflow, net mass/capacity transport and the reference temperature that changes the anomaly sign |
| [harmonic.csv](harmonic.csv) | Independent forced two-reservoir sensitivity to rotation period, ground heat capacity and atmospheric heat capacity |
| [ClimateLedger.cpp](../../../Tools/WeatherValidation/ClimateLedger.cpp) | Substep audit, independent endpoint closure and state checks |
| [PhaseIIClimate.py](../../../Tools/WeatherValidation/PhaseIIClimate.py) | Case matrix, independent budget and baseline checks, harmonic solution and data export |

Twenty-two cases cover 74, 290 and 1,154 cells. Reference runs span 32/4/1 authored rotations for Meridian, Rime and Cinder, and 64/16/4 for Ferrum. Additional coarse-grid cases start all four worlds 3 K warmer. Ferrum varies initial column mass (75%), composition (20% of initial N₂ and CO₂ mass reassigned to argon), stellar inclination, timestep (30 s versus 15 s) or solar motion (twice the original rate, with unchanged rotation in the momentum equation). Rime receives 12% of its initial nitrogen mass as substitute CO₂ in the synthetic `frost` case. These synthetic input states are isolated from game saves. In the mass perturbation the potential still uses the authored reference column mass. Thus the test represents perturbed inventory in that gravitational/pressure reference rather than a newly authored planet.

## Energy ledger

Let $C_s$ include the mineral-free skin and the sensible heat capacity of condensed N₂ and CO₂. The audited model stores surface sensible energy $C_sT_s$, air enthalpy $H_a$, and phase-potential energy $-L_Nm_N^c-L_Cm_C^c$, with gas as the zero for that potential. Let $D$ be the signed increase of condensed latent content during a step. For regional import $F_H$, positive upward sensible heat $Q$, and sensible enthalpy $J$ carried by condensing mass, the integrated identities are

```text
Δ(surface sensible) = absorbed shortwave + prescribed down IR − surface emission − Q + D + J
Δ(air enthalpy)     = F_H + Q − J
Δ(phase potential)  = −D
```

The harness reconstructs pre-exchange air temperature from donor enthalpy and gas heat-capacity advection to evaluate $Q=2.8(T_s-T_a)$ after horizontal transport, in the same operator order as the kernel. Latent release $D$ comes from observed changes of condensed masses. The separate phase sensible term $J$ is diagnosed from air storage and pre-phase transport/exchange. Total-system closure uses direct energy, radiation and signed face fluxes, independently of this last diagnostic. The first synthetic Rime frost rotation averaged **178.6874 W/m²** of latent release and **30.4955 W/m²** of phase-carried sensible heat to the surface.

Every rate uses the area of the whole planet as denominator, including regional contributions. To express a regional rate per unit of its own area, divide by `area_fraction`. `high_latitude` is the fixed union of cells centered at |latitude| ≥ 45°. Night is the cell-center mask at each substep midpoint. For the night endpoint budget, the independently summed `swept_storage_W_m2` adds energy of cells entering the moving mask and subtracts energy of cells leaving. Mass has the same separate geometric term. This excludes apparent transport due solely to the moving terminator from the material flux.

The solver supplies **absorbed** shortwave only. Incident and reflected shortwave are unidentifiable separately. For any assumed albedo $0\le a<1$ the admissible pair is $S_{in}=S_{abs}/(1-a)$, $S_{refl}=aS_{abs}/(1-a)$. For example, Ferrum's 290-cell global first-rotation absorption of 326.403 W/m² permits both (326.403, 0) and (466.290, 139.887) W/m². Neither pair establishes its physical albedo. Surface emission is explicit. Direct atmospheric longwave cooling has no separate operator, and prescribed downward IR has no offsetting modeled atmospheric debit. The ledger therefore describes effective thermal storage, not a closed stellar-to-space radiation budget including atmospheric emissivity or wind kinetic energy.

Normalize the signed closure error by the sum of absorbed shortwave, prescribed downward IR, surface emission and unsigned gross boundary heat flows. The largest absolute rotation-mean mismatch was **2.62 × 10⁻⁹ W/m²** (rounded up), largest normalized mismatch **4.74 × 10⁻¹²**, and largest substep, single-cell mismatch **5.00 × 10⁻⁷ W/m²**. Largest relative species/mineral inventory change at the checked rotation endpoints was **6.90 × 10⁻¹³**, close to the archival 100-rotation baseline. These errors reflect discrete budget closure. Spatial errors and uncertain forcing remain larger.

## Why the sign changes

Let positive directional capacity fluxes $C_i,C_o$ weight donor temperatures $T_i,T_o$. They are in W m⁻² K⁻¹. The signed anomaly flux $F(T_0)=C_i(T_i-T_0)-C_o(T_o-T_0)$ crosses zero at $T_*=(C_iT_i-C_oT_o)/(C_i-C_o)$ when net capacity transport is nonzero. To hold transported capacity equal in both directions, compare (F_{matched}=\min$C_i,C_o$(T_i-T_o)). The remaining capacity travels at the mean donor temperature of its dominant direction. These are an exact algebraic decomposition of the resolved flow, and do not require assuming an equilibrated hemisphere.

| Grid, rotation | Absolute flux | Anomaly at 310 K | Matched-capacity flux | Crossing temperature |
|---|---:|---:|---:|---:|
| 74, 1 | −1.03361 | +0.05422 | −0.03383 | 294.55 K |
| 290, 1 | −1.03287 | +0.04863 | −0.05224 | 296.06 K |
| 1,154, 1 | −0.93261 | +0.03098 | −0.06192 | 300.03 K |
| 74, 64 | −1.53046 | +0.13690 | −0.04141 | 284.55 K |

Fluxes are W/m² into the night region. At rotation 64, the excess outflow carries the 310 K anomaly contribution **+0.17831 W/m²**, outweighing the negative matched flow. Gas exported across faces averages **6.334 × 10⁻⁶ kg m⁻² s⁻¹** net. The moving mask adds **6.348 × 10⁻⁶ kg m⁻² s⁻¹** of mass and **136.272 W/m²** of thermal storage. Thus bulk export through the instantaneous terminator can persist while the total mass of the moving night region changes little. Every first-rotation net flux agrees with the historical independently storage-inferred benchmark within 5 × 10⁻⁶ W/m². Finite grid resolution affects magnitudes and crossing temperatures. Continuum circulation remains an open question.

## Climate response and calibration

| World | Rotation at 74 cells | Mean soil/air (K) | Tropics minus high latitudes (K) | Equatorial diurnal range (K) | Harmonic lag after noon (h) | Whole-system storage rate (W/m²) |
|---|---:|---:|---:|---:|---:|---:|
| Meridian | 32 | 242.33 / 242.74 | 22.81 | 32.30 | 5.742 | −1.170 |
| Ferrum | 64 | 289.25 / 289.26 | 35.34 | 74.23 | 3.113 | −0.0366 |
| Rime | 32 | 119.54 / 119.56 | 11.31 | 3.22 | 9.075 | −0.0823 |
| Cinder | 32 | 261.02 / 261.02 | 31.29 | 67.05 | 6.177 | −9.68 × 10⁻⁹ |

These are averages over the indicated single rotation. Tropics means |latitude| ≤ 30° by cell center. Lag is the phase of the first Fourier harmonic of ground temperature sampled at the equator, longitude zero, relative to local solar noon. A clipped daylight cycle can have its actual maximum at a different time. The independent two-reservoir linear model sets $z=i\omega$ and solves $(z C_s+4\sigma T^3+h)T_s-hT_a=1$, $-hT_s+(z C_a+h)T_a=0$ per W/m² sinusoidal forcing. Its authored-profile lags are 5.764, 3.098, 9.073 and 6.165 h respectively. The consistency of phase does not calibrate atmospheric opacity or circulation.

For a +3 K initial air and ground perturbation, air temperatures remained 2.887, 1.912, 2.951 and 0.009 K warmer than their controls after four rotations, respectively, measured as rotation means. Cinder approaches a repeating bulk thermal cycle rapidly. Meridian and Rime still retain most of the perturbation. Ferrum’s reference control still loses a small amount of thermal energy at rotation 64. None of these finite tests establishes a steady solution for every field.

As **model regression ranges**, first-rotation global mean ground temperatures span 242.39–242.72 K (Meridian), 291.03–291.62 K (Ferrum), 119.37–119.53 K (Rime) and 262.14–262.70 K (Cinder) over 74–1,154 cells (rounded outward). The corresponding final coarse-run suspended masses are 9.62 × 10⁻¹³, 3.41 × 10⁻¹⁵, 1.04 × 10⁻¹⁷ and 1.25 × 10⁻⁴ kg/m². Calibration of these fictional environments against physical data needs separate stellar luminosity, surface albedo/emissivity, measured thermal inertia, and source inventories. Defer default parameter changes. The next discriminating experiment is a fixed-geometry Ferrum grid refinement with higher-accuracy enthalpy advection and matched mass-flow diagnostics.

Reference material consulted for the storage and atmospheric-versus-surface flux conventions: [Rose, The surface energy balance](https://brian-rose.github.io/ClimateLaboratoryBook/courseware/surface-energy-balance/), [Rose, Heat transport decomposition](https://brian-rose.github.io/ClimateLaboratoryBook/courseware/advanced-heat-transport/).
