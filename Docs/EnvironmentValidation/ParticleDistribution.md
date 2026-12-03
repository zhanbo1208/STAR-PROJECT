# Lognormal particle-distribution sensitivity

## Question and boundary

The monodisperse optical experiment showed that one particle diameter cannot connect the
tested ten-year residence threshold to the game's fixed 430 m²/kg green-opacity
coefficient on all three localized-source worlds. This experiment asks whether a
finite-width particle population removes that conflict.

It does not select a planetary composition or change production weather. Terrestrial
aerosol measurements commonly fit accumulation and coarse modes with lognormal
distributions; reported modes span narrow and broad geometric standard deviations.
[Reid et al. (2005)](https://doi.org/10.1016/j.atmosres.2004.09.002) report fitted
lognormal modes and Mie-derived optical properties for major aerosol species, while
[Grini et al. (2007)](https://doi.org/10.1029/2005JD006797) describe three mineral-dust
modes with geometric widths 1.5–1.7. The tested \(\sigma_g=1.0,1.2,1.6,2.0\) sweep is a
sensitivity bracket, not a claim about the fictional worlds.

Only the ten-year rows for Meridian, Ferrum and Rime are evaluated. Cinder is excluded
because the current global budget requires a net sink and its ten-year inversion is near
molecular-cluster scale.

## Mass-weighted settling and optics

Number diameter is lognormally distributed:

\[
\ln D\sim\mathcal N(\ln D_g,\ln^2\sigma_g).
\]

For constant particle density, mass weighting multiplies the number distribution by
\(D^3\). The corresponding normal distribution in \(\ln D\) has mean shifted by
\(3\ln^2\sigma_g\). The driver solves the number median \(D_g\) so that the mass-weighted
settling velocity gives the target column residence:

\[
{1\over\tau}={\mathbb E_N[D^3v_s(D)]\over H_d\mathbb E_N[D^3]}
={\mathbb E_M[v_s(D)]\over H_d}.
\]

It then integrates the exact-sphere efficiencies from the preceding experiment over the
same mass distribution:

\[
\kappa_{ext}=\mathbb E_M\left[{3Q_{ext}(D)\over2\rho_pD}\right],\qquad
\omega_0={\mathbb E_M[3Q_{sca}/(2\rho_pD)]\over\kappa_{ext}}.
\]

The mass-median and effective diameters are
\(D_{M}=D_g\exp(3\ln^2\sigma_g)\) and
\(D_{eff}=D_g\exp(2.5\ln^2\sigma_g)\), respectively.

## Quantitative result

All 18 ten-year physical rows are paired with four widths and two optical analogues,
giving 144 distribution cases.

| Width \(\sigma_g\) | World | \(D_g/D_{mono}\) | Mass-median diameter (µm) | \(\kappa_{ext}/430\) |
|---:|---|---:|---:|---:|
| 1.0 | Meridian | 1.000 | 0.287–1.026 | 2.542–19.500 |
| 1.0 | Ferrum | 1.000 | 0.0109–0.0539 | 0.0168–1.016 |
| 1.0 | Rime | 1.000 | 0.275–1.042 | 2.315–17.310 |
| 1.2 | Meridian | 0.877–0.882 | 0.279–0.995 | 2.516–18.585 |
| 1.2 | Ferrum | 0.889–0.890 | 0.0107–0.0530 | 0.0168–1.038 |
| 1.2 | Rime | 0.878–0.885 | 0.268–1.012 | 2.341–17.587 |
| 1.6 | Meridian | 0.419–0.433 | 0.238–0.838 | 2.064–18.756 |
| 1.6 | Ferrum | 0.459–0.461 | 0.0097–0.0481 | 0.0170–1.198 |
| 1.6 | Rime | 0.421–0.442 | 0.231–0.858 | 1.989–18.148 |
| 2.0 | Meridian | 0.150–0.161 | 0.189–0.659 | 1.614–17.260 |
| 2.0 | Ferrum | 0.183–0.186 | 0.0085–0.0420 | 0.0176–1.463 |
| 2.0 | Rime | 0.152–0.168 | 0.187–0.681 | 1.593–17.133 |

Broadening the mode changes individual mass-extinction coefficients by factors of
0.534–2.391 relative to the corresponding monodisperse case. It does not produce one
cross-world closure. Across every tested width and analogue, Meridian remains at least
1.614 times 430 and Rime at least 1.593 times 430. Ferrum spans about 83-fold, from
almost two orders of magnitude below 430 to 1.463 times it. At \(\sigma_g=2\),
single-scattering albedo still ranges from 0.0082–0.8337 on
Ferrum, compared with 0.8756–0.9870 on Meridian and 0.8748–0.9870 on Rime.

## Numerical evidence and decision

- Setting \(\sigma_g=1\) reproduces all 18 monodisperse diameters within 1.01e-11
  relative.
- Every solved mass-weighted residence reproduces 3,650 days within 9.97e-13 relative.
- Settling uses 32-node Gauss–Hermite inversion and an independent 40-node evaluation.
- Optical integration uses 512-point Gauss–Legendre quadrature over standard-normal
  coordinates from −7 to +7; the omitted two-sided probability is about 2.56e-12.
- Comparing 384 and 512 points changes extinction or scattering by at most 4.66e-4
  relative across all 144 rows.

The distribution width is not the missing universal tuning parameter. A physical
gameplay candidate still needs independently authored composition and modal mass
fractions per world. It should then transport those modes conservatively and derive
optical coefficients from the transported class masses. Until those inputs and native
visibility acceptance exist, the 430 m²/kg coefficient, nominal global Mie scales,
weather state, saves and Claude-owned assets remain unchanged.

## Reproduction

```sh
python3 Tools/WeatherValidation/run.py /tmp/star-particle-distribution \
  --rotations 1 --particle-residence --particle-distribution
cmp /tmp/star-particle-distribution/particle_distribution.csv \
  Docs/EnvironmentValidation/particle_distribution.csv
```

Committed output: [particle_distribution.csv](particle_distribution.csv).
