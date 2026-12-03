# Bounded mineral transport on the globe

On the 290-cell globe, a dust plume crossing both poles retained 19.91% of its original peak after one circuit under flux correction and 6.44% under donor-cell transport. Its quarter-turn centroid error increased from 4.75° to 6.58°. Both methods used exactly the same integrated face winds. The root game and expedition continue to select donor-cell transport. The new option is available to standalone experiments through the sixth argument of `FGlobe::Initialize`. [All 18 cases](dust_advection.csv)

## Discrete operator

Each cell stores suspended dust in kg/m². Equal-area cells share one signed transfer per face. Let $v=u_n \ell\Delta t/A$ denote the signed Courant number for the edge oriented from cell $a$ to cell $b$. Its absolute value is bounded by the existing outgoing CFL check. Let $q_a,q_b$ denote the old dust columns. For each face the solver proposes an additional transfer

$$ D_{ab}=\tfrac12 |v|(1-|v|)(q_b-q_a). $$

This is the difference between a one-dimensional Lax–Wendroff flux and the upwind flux along the edge. The solver first applies the existing upwind and diffusive contributions. For each cell the acceptable interval includes its own resulting low-order column and all old columns in its face-neighbourhood, including itself. Including the low-order column permits physical accumulation or dilution in converging or diverging flow. Its interval is nonnegative when the low-order solution is nonnegative. Sources and deposition operate after the transport step.

The solver sums proposed gains and losses separately for each cell and divides the available space to the corresponding bound by each total request. Each face receives the smaller of its donor's allowed loss fraction and its receiver's allowed gain fraction, each capped at one. A single signed, limited transfer is then subtracted and added on opposite sides of the face. This preserves area-integrated mass without rescaling. Allowances have a relative roundoff margin of 1e−13 for multi-edge cap sums. When the old field is constant all proposals are zero. This implements the multidimensional limiting principle described by [Zalesak (1979)](https://doi.org/10.1016/0021-9991(79)90051-2).

The per-face proposal omits multidimensional cross terms. Formal second-order accuracy on this spherical grid has not been established. In compressible flow the bounds apply relative to the low-order candidate and old neighbours. The area-integrated mineral column is the conserved variable. No additional cap is imposed on its ratio to the evolving gas mass.

## Experiments

The controlled 30° cosine bell starts at the equator. The probe computes initial cell averages using a 32 × 32 equal-area quadrature and checks their sum against the analytic spherical integral. Winds are prescribed at every step. A circuit comprises 5,236 steps of approximately 30 s. During each step the probe checks positivity, global extrema and mass. The quarter-turn centroid check distinguishes forward from reversed motion. The geometry adapts the [Williamson solid-rotation benchmark as used by E3SM](https://docs.e3sm.org/CMDV-testing/SWTC1.html).

| 290-cell trajectory | Upwind peak retained | Limited peak retained | Upwind quarter-turn centroid error | Limited quarter-turn centroid error |
|---|---:|---:|---:|---:|
| Equatorial | 16.73% | 37.11% | 1.01° | 5.40° |
| Through both poles | 6.44% | 19.91% | 4.75° | 6.58° |
| Oblique | 6.37% | 27.41% | 2.47° | 4.42° |

The limited scheme improved full-turn normalized L1 error in all nine matched grid/route pairs. Maximum relative mass drift was 2.31e−14. All trajectories remained nonnegative. Two separate temporary builds with reversed wind and disabled correction triggered their respective regression checks. The coarse grid still loses most of the polar peak, so this option cannot resolve mine-scale plumes.

With evolving winds, deposition and entrainment, all four default-size globes completed ten rotations each using the integrated-wind and limited-dust options together. Worst final inventory drift was 5.17e−15. Packing and restoring the same numerical configuration reproduced the next step exactly. The standard game journal assumes its default numerical policies. Research drivers must retain their chosen configuration out of band. [Four-body stress](dust_stress.csv)

On the Linux x86-64 AMD EPYC 9V74 runner, GCC 14.2 at -O2, each cost sample timed 2,000 steps after 250 warm-up steps. The order alternated over five pairs and the table reports medians. On Meridian, the 290-cell integrated-wind step rose from 21.94 to 26.23 µs with the dust option enabled. Correction scratch space at this resolution uses 290 × 4 doubles plus 600 face doubles (14,080 bytes of requested elements). The buffers are sized at initialization and reused on every substep. A freshly created default game globe holds two empty array headers with no correction elements. CPU timings exclude rendering, save I/O and engine thread scheduling. [Paired timing](dust_cost.csv)

## Reproduction

From the repository root on Linux:

```sh
c++ -std=c++20 -O2 -ITools/WeatherValidation/Standalone -ISource/StarProject \
  Tools/WeatherValidation/DustAdvection.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-dust
/tmp/star-dust
c++ -std=c++20 -O2 -ITools/WeatherValidation/Standalone -ISource/StarProject \
  Tools/WeatherValidation/FaceQuadrature.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-faces
/tmp/star-faces stress-dust
/tmp/star-faces cost-dust
```
