# Redbank inlet sensitivity

The terrain-coupled Redbank experiment fixes the ore-road geometry, parent Ferrum weather and
two-way inventory ledger. Its remaining free input is how far above the road the inlet can
collect parent aerosol. This experiment varies that effective depth from 0.25 to 30 m and
compares three nonnegative profiles with the same integrated reach. It is a controlled scenario
range, not an empirical confidence interval.

Across this range the modeled import changes by a factor of 118.17, from 0.003762 to 0.444565 kg
over ten crusher cycles. At a fixed depth, changing the profile shape changes import by 0.013%
at 0.25 m and 1.534% at 30 m. The authored 1.747 m terrain elevation multiplies every tested
capture fraction by 0.998177 relative to a datum-level inlet. Capture depth therefore dominates
both the profile shape and the measured terrain correction in this model.

All 18 runs remain net exporters. Even the largest import, 0.444565 kg, is below the corresponding
1.215296 kg export. This supports the direction of the previous conclusion across the tested
scenario range. It does not determine a physically correct import rate.

## Matched profiles

Let the parent aerosol density above datum be

\[
\rho(z)=\frac{q}{H}e^{-z/H},
\]

where \(q\) is the suspended column and Ferrum's experimental aerosol scale height is
\(H=957.461\) m. For inlet floor altitude \(a\), height \(s=z-a\) above the road and effective
depth \(l\), the three capture efficiencies are

\[
E_{\rm exp}(s)=e^{-s/l},\qquad
E_{\rm box}(s)=\mathbf 1_{0\le s<l},\qquad
E_{\rm tri}(s)=\max\!\left(0,1-\frac{s}{2l}\right).
\]

Each has \(\int_0^\infty E(s)\,ds=l\). Their analytic captured fractions for \(a\ge0\) are

\[
f_{\rm exp}=e^{-a/H}\frac{l}{H+l},
\]

\[
f_{\rm box}=e^{-a/H}\left(1-e^{-l/H}\right),
\]

\[
f_{\rm tri}=e^{-a/H}\left[1-\frac{1-e^{-2l/H}}{2l/H}\right].
\]

The implementation uses a series expansion for the triangular expression when \(2l/H<10^{-3}\)
to avoid subtractive cancellation. It samples the real inlet at 928 width-weighted points and
averages the local fractions. Because every expression contains the same \(e^{-a/H}\) factor,
the previously derived equivalent terrain altitude applies to all three shapes.

## Results

| Effective depth | Import range across profiles | Maximum shape spread | Terrain reduction |
|---:|---:|---:|---:|
| 0.25 m | 0.0037621–0.0037626 kg | 0.013% | 0.1823% |
| 0.5 m | 0.0075222–0.0075241 kg | 0.026% | 0.1823% |
| 1 m | 0.0150365–0.0150443 kg | 0.052% | 0.1823% |
| 3 m | 0.0450156–0.0450859 kg | 0.156% | 0.1823% |
| 10 m | 0.1489662–0.1497387 kg | 0.519% | 0.1823% |
| 30 m | 0.4378471–0.4445649 kg | 1.534% | 0.1823% |

The complete output is in [redbank_sensitivity.csv](redbank_sensitivity.csv). The published 3 m
exponential case reproduces the earlier 0.0450156 kg import. Parent-cell changes and road inventory
close to within \(1.68\times10^{-7}\) kg across all cases.

The analytic fractions were checked against 65,536-interval midpoint integrations. The largest
relative difference was \(1.66\times10^{-8}\), arising in the exponentially truncated numerical
reference. A GCC 14.2 undefined-behavior-sanitized build reproduced the optimized CSV byte for byte.
The full one-rotation host suite also generated the same sensitivity table.

## Interpretation and next measurement

The comparison removes a profile-shape ambiguity by matching all profiles on integrated reach. It
does not establish that the inlet efficiency reaches one at the road or that 0.25–30 m is a
probability range. Enabling this exchange in gameplay still needs a near-surface Ferrum velocity
or entrainment model that predicts \(l\), plus a versioned journal for the coupled parent and road
inventories. Until then, the closed 320 kg gameplay inventory remains the supported setting.

Reproduce the isolated experiment with:

```sh
expdir=Playtests/MissionGuidance/Source/StarProject
c++ -std=c++20 -O2 -I Tools/WeatherValidation/Standalone/Terrain \
  -I Tools/WeatherValidation/Standalone -I "$expdir" \
  Tools/WeatherValidation/RedbankSensitivity.cpp "$expdir"/RedbankDust.cpp \
  "$expdir"/SurveyTerrain.cpp "$expdir"/SurveySystemCoordinates.cpp \
  "$expdir"/SurveyWeather.cpp "$expdir"/SurveyAtmosphereModel.cpp \
  -o /tmp/redbank-sensitivity
/tmp/redbank-sensitivity
```
