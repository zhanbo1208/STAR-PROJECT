# Particle-size feasibility envelope for aerosol residence

## Question and boundary

The localized-source experiment found that an uncalibrated ten-year residence was the
first tested value below 5% spatial RMS error on Meridian, Ferrum and Rime. This study
asks what quiet-air spherical particle sizes would correspond to that residence under
the current authored planetary columns. It does not add particle classes to gameplay,
choose a material, or change the two-day production exchange law.

The calculation uses each production planet's pressure, temperature, density, gravity
and optical dust height at the equal-area reference latitude. Particle density is swept
from 1,000 to 5,000 kg/m³. Because the dynamic viscosity of the fictional gas mixtures
has not been calibrated, the driver brackets it from 1.0e-5 to 2.0e-5 Pa s instead of
asserting a world-specific value.

## Model

For gas specific constant \(R_s\), the estimated molecular mean free path is

\[
\lambda={\mu\over p}\sqrt{{\pi R_s T\over2}}.
\]

The quiet-air terminal speed uses creeping-flow settling with a slip correction:

\[
v_s={ (\rho_p-\rho_g)g d^2 C_c\over18\mu},\qquad
C_c=1+{2\lambda\over d}\left[\alpha+\beta
\exp\left(-{\gamma d\over2\lambda}\right)\right].
\]

The driver solves \(H_d/v_s=\tau\) for diameter \(d\), where \(H_d\) is the exact
optical dust scale height used by the game and \(\tau\) is 2, 365 or 3,650 days.
It reports both the Davies coefficients (1.257, 0.4, 1.1) and the later
Allen–Raabe fit (1.14, 0.521, 0.895). The primary sources are
[Davies (1945)](https://doi.org/10.1088/0959-5309/57/4/301) and
[Allen & Raabe (1985)](https://doi.org/10.1080/02786828508959055).

This is a settling-only feasibility envelope. It omits vertical turbulence, aggregation,
charging, nonspherical shape, chemical evolution and size-dependent optical efficiency.
Those effects can change both residence and extinction.

## Inverted diameter ranges

Ranges below span all six combinations of the density and viscosity bounds and use the
Davies law.

| World | Residence | Diameter range |
|---|---:|---:|
| Meridian | 2 d | 16.66–52.83 µm |
| Meridian | 365 d | 1.129–3.699 µm |
| Meridian | 3,650 d | 0.287–1.026 µm |
| Ferrum | 2 d | 4.527–14.824 µm |
| Ferrum | 365 d | 0.104–0.486 µm |
| Ferrum | 3,650 d | 0.0109–0.0539 µm |
| Rime | 2 d | 18.39–58.36 µm |
| Rime | 365 d | 1.202–3.994 µm |
| Rime | 3,650 d | 0.275–1.042 µm |

Ferrum's ten-year range is only about 11–54 nm, while Meridian and Rime remain mostly
submicron. A single universal residence constant therefore does not describe one shared
particle population across the three authored atmospheres. Ferrum's ten-year Knudsen
number is 14.1–138, so its result is controlled by the slip/free-molecule extrapolation
and must be treated as an order-of-magnitude bound until the gas and particle interaction
are specified.

Cinder is reported for completeness but is not part of the localized source experiment:
its current winds require a net sink. A hypothetical ten-year settling inversion gives
0.000584–0.002919 µm (0.584–2.919 nm), approaching molecular-cluster scale and outside a
defensible bulk spherical-particle interpretation.

Across all 72 rows, particle Reynolds number stayed below 0.03684 and the residence
inversion error stayed below 6.74e-16. The two published slip fits changed inferred
diameter by at most 1.448%. This agreement does not remove the larger uncertainty from
unmeasured viscosity, density, optical efficiency and high-Knudsen physics.

## Decision boundary

The ten-year numerical threshold cannot become a global gameplay default on this evidence.
A production candidate needs world-specific particle composition and size distribution,
sources and sinks, size-dependent extinction, and a validated vertical mixing closure.
It should then be rerun as multiple conservative transported classes and checked against
an agreed regional optical-depth envelope. Cinder needs a sink model independently.

The next [exact-sphere optical experiment](ParticleOptics.md) evaluates the missing
size-dependent extinction term and shows that neither the fixed 430 m²/kg coefficient nor
the universal scattering/absorption split can represent both the two-day and ten-year
diameter envelopes. It still cannot select a default without world-specific composition
and size-distribution inputs.

Any native candidate must preserve existing saves or provide versioned migration, keep
the four-body inventory ledger closed, and pass the packaged UE 5.8.4 surface/flight
visibility, six-process restart and Claude-renderer compositing acceptance already listed
in the A–L handoff.

## Reproduction

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/ParticleResidence.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-particle-residence
/tmp/star-particle-residence
```

The optional integrated runner path is:

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-particles --rotations 1 --particle-residence
```

Committed numerical output: [particle_residence.csv](particle_residence.csv).
