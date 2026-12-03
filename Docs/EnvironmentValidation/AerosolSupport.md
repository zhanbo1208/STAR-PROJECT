# Planetary aerosol support budget

## Question and scope

The authored airborne mineral columns are used as the initial optical depths, but the
production exchange law settles dust on calm worlds and lifts it where winds exceed
6 m/s. This experiment asks how much **supplemental surface/air transfer** would be
needed to hold each world's initial global-mean airborne column for 100 rotations.
It does not select a physical emission process, spatial source map or new game default.

The driver in `Tools/WeatherValidation/AerosolSupport.cpp` evolves two independent
production `SurveyWeather::FGlobe` instances at the default 12-ring resolution and
15 s step. The reference globe is untouched. After each production step, the controlled
globe transfers the global airborne mismatch between `SurfaceDust` and `AirDust`:

\[
\Delta q = \bar q_{\mathrm{authored}}-\bar q_{\mathrm{air}}.
\]

If \(\Delta q>0\), the controller entrains surface stock in proportion to each cell's
available surface reservoir. If \(\Delta q<0\), it deposits airborne stock in proportion
to each cell's airborne reservoir. Every local transfer is equal and opposite, so the
planetary mineral inventory is closed. Because dust is not radiatively or dynamically
coupled in the current kernel, the controlled and reference globes must remain bitwise
identical in every non-dust column field; this is asserted after every step.

This controller measures the minimum signed global correction for the chosen authored
mean and 15 s cadence. It is a budget diagnostic, not a claim that real emissions are
globally uniform or respond instantaneously.

## Century result

The committed output is [aerosol_support.csv](aerosol_support.csv). The paired run
completed 6,000,000 production weather steps.

| World | Reference airborne fraction after 100 rotations | Net supplemental transfer (kg/m²/s) | Global net (kg/s) | Interpretation |
|---|---:|---:|---:|---|
| Meridian | 5.77e-27 | +1.0093e-9 | +28,537.94 | entrainment required |
| Ferrum | 6.44e-18 | +1.6149e-9 | +487,250.43 | entrainment required |
| Rime | 1.55e-40 | +2.0186e-10 | +12,277.66 | entrainment required |
| Cinder | 6.0381 | -2.9286e-10 | -42,542.26 | additional deposition required |

Meridian, Ferrum and Rime never reached the 6 m/s lifting threshold in either paired
run. Their required rate is therefore 0.9999566 of the exact continuous zero-wind
settling flux; the small difference is the finite 15 s exponential step average. Over
100 rotations, gross recycled entrainment was 13.17%, 13.81% and 4.00% of the initial
surface reservoir respectively. Cinder reached 9.765 m/s and naturally stabilized at
6.038 times its authored airborne mean. Holding the lower authored mean therefore
required net deposition. Its small gross entrainment rate was 9.62e-14 kg/m²/s, while
gross supplemental deposition was 2.9295e-10 kg/m²/s.

The controlled mean returned to the target within the printed double precision after
every step. Maximum relative total-dust drift was 1.20e-13 across the four century runs.
All controlled reservoirs remained nonnegative, and the non-dust state matched its
reference exactly after every step. The final surface depletion is zero to roundoff:
the diagnostic recycles the material that the production exchange deposits, rather
than consuming an external reservoir.

## Decision boundary

These results reject a single passive authored haze as a long-term default under the
current exchange law. They do **not** justify automatically enabling the controller.
Before changing gameplay, world building needs to choose and constrain a source/sink
mechanism—such as localized saltation, volcanism, frost scavenging or a finite active
surface layer—and provide an acceptable optical-depth range for each planet. A proposed
mechanism should reproduce or intentionally replace the signed budgets above, preserve
the closed dust ledger, remain stable for 100 rotations and pass the Windows native
surface/flight visibility route. Until then, the initial optical depths and production
exchange law remain unchanged.

## Reproduction

Run the complete host suite and compare the generated CSV:

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-aerosol --rotations 100
```

For the isolated experiment:

```sh
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone -I Source/StarProject \
  Tools/WeatherValidation/AerosolSupport.cpp Source/StarProject/SurveyWeather.cpp \
  Source/StarProject/SurveyAtmosphereModel.cpp -o /tmp/star-aerosol-support
/tmp/star-aerosol-support 100
```
