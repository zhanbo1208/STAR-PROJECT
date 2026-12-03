# Particle residence sensitivity for localized haze support

## Question and model boundary

The active-area and diffusivity experiments showed that the authored two-day mineral
settling time leaves a 50%-coverage steady source strongly nonuniform. This experiment
asks how much longer an otherwise identical particle residence would have to be before
the production transport approaches a globally uniform haze over 100 rotations. It is
a sensitivity bound, not a particle-size calibration and not a request to change a game
default.

The production globe retains its 800 m²/s dust diffusivity, 15 s step, winds, spherical
advection and all non-dust weather. Its built-in phase exchange is disabled so the driver
can apply the exact first-order settling law

\[
  A(t+\Delta t)=A(t)\exp(-\Delta t/\tau)
\]

for residence time \(\tau\). Each local transfer reconstructs the receiving reservoir
from the pre-transfer local total, avoiding loss of sub-ulp deposits into a much larger
surface stock. The unchanged total-dust tolerance is \(5\times10^{-12}\) relative.

## Method

`Tools/WeatherValidation/AerosolResidence.cpp` uses the same nested spherical
farthest-point map as the previous experiments. Exactly 145 of 290 cells can return
surface mineral to the air. After production transport and exact settling, the driver
transfers only the global airborne deficit from those active cells. It caps the transfer
by available stock, records any shortfall, and closes the combined air/surface ledger.

Meridian, Ferrum and Rime each run for 100 of their own rotations at residence times of
2, 7, 30, 100, 365, 1,000 and 3,650 days. Cinder is excluded because its current winds
naturally raise the authored airborne target and therefore require a net sink rather
than this source experiment. RMS and local values below are airborne column divided by
the authored global target.

## Century results

| World | Residence | RMS error | Local minimum | Local maximum | Support rate vs 2 d |
|---|---:|---:|---:|---:|---:|
| Meridian | 2 d | 98.53% | 0.00447 | 2.0038 | 1.0000 |
| Meridian | 365 d | 19.77% | 0.7363 | 1.3150 | 0.005480 |
| Meridian | 1,000 d | 8.11% | 0.8807 | 1.1967 | 0.002000 |
| Meridian | 3,650 d | 3.26% | 0.9500 | 1.1403 | 0.000548 |
| Ferrum | 2 d | 95.10% | 0.00284 | 2.0118 | 1.0000 |
| Ferrum | 365 d | 10.30% | 0.7996 | 1.2598 | 0.005480 |
| Ferrum | 1,000 d | 5.10% | 0.9050 | 1.2423 | 0.002000 |
| Ferrum | 3,650 d | 3.87% | 0.9533 | 1.2351 | 0.000548 |
| Rime | 2 d | 99.41% | 0.00203 | 2.0005 | 1.0000 |
| Rime | 365 d | 31.64% | 0.6237 | 1.4132 | 0.005480 |
| Rime | 1,000 d | 13.35% | 0.8274 | 1.2238 | 0.002000 |
| Rime | 3,650 d | 4.43% | 0.9328 | 1.1259 | 0.000548 |

The two-day rows reproduce the previous 50%-coverage RMS and local extrema at printed
precision. One-year residence is still above 10% RMS on every world and above 30% on
Rime. Ten years is the first tested residence that brings all three RMS errors below
5%, but the largest local value remains 1.235 times target on Ferrum. The experiment
does not define a perceptual acceptance envelope, so this numerical threshold alone is
not a production criterion.

Every case supplied the ideal global budget without a stock shortfall. The maximum
relative total-dust error was 1.26e-14. Winds stayed below the production 6 m/s lifting
threshold. The ten-year cases retained more than 99.992% of their initially active
surface reservoir because the required support rate is only 0.0548% of the two-day rate.

## Decision boundary

Extending residence can reduce the source discontinuity without increasing horizontal
diffusivity, but the tested threshold is physically unconstrained and spans a large
change from the authored two-day law. A gameplay change therefore needs particle-size
or composition evidence, a world-specific source/sink budget, an agreed local optical
envelope, and target-platform visibility acceptance. A size distribution may require
multiple residence classes rather than one global constant. Cinder still needs a
separate sink analysis. Production residence, diffusivity, initial haze and
Claude-owned visual assets remain unchanged.

## Reproduction

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/AerosolResidence.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-aerosol-residence
/tmp/star-aerosol-residence 100
/tmp/star-aerosol-residence 100 long
```

The optional integrated runner combines and sorts both ranges:

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-residence --rotations 100 --aerosol-residence
```

Committed numerical output: [aerosol_residence.csv](aerosol_residence.csv).
