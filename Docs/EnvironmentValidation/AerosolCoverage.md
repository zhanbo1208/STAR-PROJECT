# Finite active-area support for calm-world haze

## Question

The century support budget shows that Meridian, Ferrum and Rime need continuous
surface-to-air recycling to retain their authored global aerosol columns. This follow-up
asks whether a localized finite surface source can supply that budget without producing
large spatial opacity contrasts. It does not choose a geological mechanism or change a
game default.

Cinder is excluded from this experiment because its production winds exceed the lifting
threshold and its authored mean requires a net sink rather than an added source.

## Method

`Tools/WeatherValidation/AerosolCoverage.cpp` advances the unchanged 290-cell production
globe for 100 rotations at 15 s. Active source cells are selected by a deterministic
farthest-point sequence on the sphere: the first site is nearest the +X axis and every
later site maximizes its angular distance from the selected set. The tested active-area
fractions are 5.17%, 10%, 15.17%, 25.17%, 50%, 75.17%, 90%, 95.17% and 100%.

After each normal weather step, the driver computes the global airborne deficit relative
to the authored mean. It transfers as much of that deficit as possible from the active
cells' existing `SurfaceDust`, in proportion to their available surface stock. No dust
is created. If the active stock cannot supply the correction, the run records the first
shortfall and continues with the capped transfer. Every run checks nonnegative fields,
the no-lift condition and the closed planetary dust ledger.

The `no_return_lower_bound_fraction` column is the cumulative ideal entrainment over
100 rotations divided by the initial global surface reservoir. It would be the minimum
active coverage if emitted material never returned to an active cell. The actual model
can recycle mineral that settles locally, so this is deliberately a conservative stock
bound rather than a predicted threshold.

## Results

All 27 cases supplied the ideal global budget for all 100 rotations. There was no stock
shortfall. Even the 5.17% cases retained 84.45–98.94% of their initial active surface
reservoir because concentrated airborne mineral settled back into the same source cells.
The limiting result was spatial uniformity, not total stock.

| Active area | Meridian local min–max | Ferrum local min–max | Rime local min–max |
|---:|---:|---:|---:|
| 5.17% | 2.27e-7–19.278 | 1.48e-6–19.910 | 1.90e-8–19.313 |
| 50% | 0.00447–2.004 | 0.00284–2.012 | 0.00203–2.000 |
| 75.17% | 0.00636–1.331 | 0.00729–1.333 | 0.00283–1.330 |
| 90% | 0.0103–1.112 | 0.0281–1.113 | 0.00420–1.111 |
| 95.17% | 0.0103–1.051 | 0.0336–1.052 | 0.00404–1.051 |
| 100% | 0.9998–1.0015 | 0.9988–1.0079 | 0.9999–1.0004 |

Values are final local airborne columns divided by the authored global target. At 5.17%
coverage, the active cells reach roughly 19–20 times the target while most inactive cells
become effectively clear. At 50%, the source half approaches twice the target while the
inactive half remains near zero. Even 95.17% coverage leaves the unsupplied cells at only
0.4–3.4% of the target after 100 rotations. The final spatial RMS error is 21.3–22.4% at
95.17% coverage, compared with at most 0.081% under global activation.

Maximum relative total-dust error over all runs was 6.13e-13. Winds remained below the
6 m/s production lifting threshold, with maxima of 5.325, 5.003 and 4.524 m/s. The full
numerical output is [aerosol_coverage.csv](aerosol_coverage.csv).

## Interpretation and decision boundary

The current 800 m²/s diffusion and modeled calm-world circulation do not spread a
localized steady source across planetary distances before the two-day settling law
removes it. A globally correct source rate can therefore produce a severely incorrect
regional visibility field. The result does not prove that 100% of the physical surface
must emit: stronger unresolved mixing, intermittent transport, multiple particle sizes
or a longer residence time could change the distribution. Those changes need independent
constraints and cannot be inferred from a desired visual haze.

Before enabling a source in gameplay, a candidate must specify its spatial footprint,
active-layer stock, particle residence time and acceptable local optical-depth range.
It should then reproduce the global budget without the concentrated peaks measured here,
pass a 100-rotation closed ledger, and be inspected along the native Windows surface and
flight routes. Until those inputs exist, the authored initial opacity and production
exchange remain unchanged.

## Reproduction

The optional full runner path writes the combined, coverage-sorted CSV:

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-coverage --rotations 100 --aerosol-coverage
```

The isolated sparse and near-global sweeps are:

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/AerosolCoverage.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-aerosol-coverage
/tmp/star-aerosol-coverage 100
/tmp/star-aerosol-coverage 100 dense
```
