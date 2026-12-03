# Horizontal mixing sensitivity for localized haze support

## Question and model boundary

The active-area experiment showed that a 50% source footprint can preserve the authored
global aerosol mass while leaving the inactive half nearly clear. This experiment asks
whether the production globe's existing opt-in dust diffusivity range can redistribute
that source over 100 rotations. It is a numerical sensitivity study, not a calibrated
turbulence model and not a request to change the 800 m²/s game default.

`FGlobe::Initialize` accepts a dust diffusivity and clamps it to 0–1.0×10⁶ m²/s. The
driver tests 800, 8,000, 80,000, 400,000, 800,000 and 1,000,000 m²/s. Values above the
cap are deliberately not reported as distinct experiments.

## Method

`Tools/WeatherValidation/AerosolMixing.cpp` uses the same nested spherical farthest-point
source map as the coverage study. Exactly 145 of 290 cells are active. Every 15 s, the
unchanged production globe advances dust transport, settling and weather; the driver then
transfers the global airborne deficit from the active cells' existing surface reservoirs.
The correction is capped by available stock and conserves total mineral mass.

Each calm world runs for 100 rotations. Cinder remains outside this source experiment
because its winds naturally lift more than its authored airborne target and require a net
sink. For scale only, the table reports the free-diffusion RMS length

\[
L_D=\sqrt{2Dt},
\]

and its ratio to planetary circumference. This is not the finite-volume solver's exact
mixing distance; it is an interpretation aid for comparing coefficients and durations.

## Century results

| World | Diffusivity (m²/s) | RMS error | Local minimum | Local maximum | RMS length / circumference |
|---|---:|---:|---:|---:|---:|
| Meridian | 800 | 98.53% | 0.00447 | 2.0038 | 0.0137 |
| Meridian | 1,000,000 | 13.73% | 0.7390 | 1.4049 | 0.4848 |
| Ferrum | 800 | 95.10% | 0.00284 | 2.0118 | 0.00340 |
| Ferrum | 1,000,000 | 50.56% | 0.3100 | 1.9690 | 0.1201 |
| Rime | 800 | 99.41% | 0.00203 | 2.0005 | 0.0115 |
| Rime | 1,000,000 | 21.68% | 0.6241 | 1.5734 | 0.4072 |

Local values are airborne columns divided by the authored global target. Raising diffusion
through the supported range monotonically reduced RMS error in every world, but the maximum
coefficient did not homogenize any 50%-coverage case. Ferrum remained the least mixed: its
100-rotation duration is shortest and its circumference is largest, so the RMS length at
the cap spans only 12.0% of a circuit.

All 18 cases supplied the ideal global budget without a stock shortfall. The active surface
retained at least 88.13% of its initial mineral on Meridian, 92.71% on Ferrum and 96.72% on
Rime. Maximum relative total-dust error was 1.27e-14. Winds remained below the production
6 m/s lifting threshold. The default-diffusivity rows reproduce the 50%-coverage results
from `aerosol_coverage.csv` at printed precision.

## Decision boundary

The current API range cannot make a steady 50%-coverage source resemble a uniform authored
haze under the two-day settling law. This does not justify lifting the 1.0×10⁶ m²/s cap:
such a coefficient is an unresolved numerical mixing parameter, not measured turbulence,
and it still fails the tested target. A defensible production model needs at least one
additional constraint or mechanism: broader source coverage, longer particle residence,
resolved transport events, size-dependent settling, or a validated subgrid mixing closure.

World building must define an acceptable local optical-depth envelope before choosing among
those mechanisms. Any candidate should retain the closed ledger, demonstrate grid and time
convergence, preserve deterministic saves and pass native Windows surface/flight visibility
acceptance. The production coefficient, haze initialization and Claude-owned visuals remain
unchanged.

## Reproduction

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/AerosolMixing.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-aerosol-mixing
/tmp/star-aerosol-mixing 100
```

The optional integrated runner path is:

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-mixing --rotations 100 --aerosol-mixing
```

Committed numerical output: [aerosol_mixing.csv](aerosol_mixing.csv).
